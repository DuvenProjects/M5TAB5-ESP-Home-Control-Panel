// ============================================================================
//  telegram.cpp  -  Telegram bot of the panel (see telegram.h)
//
//  One TLS connection to api.telegram.org is kept open (HTTP/1.1 keep-alive):
//  the task sends the waiting messages / photos first, then asks for new
//  messages (getUpdates, every 2 s). A broken connection is opened again.
//  Only chats listed in TELEGRAM_CHAT_IDS are obeyed; any other chat gets its
//  chat ID as the answer (set-up help).
// ============================================================================
#include <Arduino.h>
#include <WiFi.h>
#include <NetworkClientSecure.h>
#include <ArduinoJson.h>
#include <esp_heap_caps.h>
#include <math.h>
#include "user_config.h"
#include "telegram.h"
#include "health.h"            // stage marker (watchdog diagnosis)
#include "settings.h"          // settings_wifi_connected(), temperature unit
#include "app_data.h"          // g_data
#include "udp_th.h"            // g_outdoor
#include "hvac.h"
#include "ui.h"                // alarm functions, tr()
#include "udp_alarm.h"         // fire / smoke / gas unit
#include "aq.h"                // air quality
#include "camera_mail.h"       // photo
#include "ota.h"               // no traffic during an update
#include "events.h"         // event log

#define TG_HOST            "api.telegram.org"
#define TG_TOKEN_PH        "YOUR_TELEGRAM_BOT_TOKEN"
#define TG_POLL_MS         2000UL
#define TG_RETRY_MS        15000UL
#define TG_MAX_BODY        16384


// ------------------------------------------------------------ queues
struct TgOut {                 // task <- any thread
  char     chat[24];           // "" = every allowed chat
  char*    text;               // PSRAM, freed by the task (may be nullptr with a photo)
  uint8_t* jpg;                // PSRAM, freed by the task
  size_t   len;
  bool     keyboard;           // add the button keyboard
};
enum TgCmdId : uint8_t { TC_HELP, TC_START, TC_STATUS, TC_PHOTO, TC_ARM, TC_DISARM,
                         TC_HVAC_ON, TC_HVAC_OFF, TC_QUICK, TC_TARGET, TC_UNKNOWN, TC_DENIED };
struct TgCmd {                 // main thread <- task
  TgCmdId id;
  float   arg;
  char    chat[24];
};

static QueueHandle_t s_out = nullptr;
static QueueHandle_t s_cmd = nullptr;
static bool          s_started = false;
static volatile bool s_online = false;
static volatile uint32_t s_lastOkMs = 0;
static char          s_lastErr[96] = "";
static NetworkClientSecure* s_cli = nullptr;
static int64_t       s_offset = 0;
static volatile bool s_hold = false;      // e-mail upload running, TLS link closed

// ------------------------------------------------------------ helpers
static bool token_set() {
  return strcmp(TELEGRAM_BOT_TOKEN, TG_TOKEN_PH) != 0 && strlen(TELEGRAM_BOT_TOKEN) > 20;
}

bool telegram_ready() { return token_set() && strlen(TELEGRAM_CHAT_IDS) > 0; }
bool telegram_online() { return s_online; }
void telegram_hold(bool on) {
  s_hold = on;
  if (on && s_started) vTaskDelay(pdMS_TO_TICKS(300));   // let the task close its link
}

static bool chat_allowed(const char* id) {
  if (!id || !id[0]) return false;
  const char* p = TELEGRAM_CHAT_IDS;
  size_t n = strlen(id);
  while (*p) {
    while (*p == ' ' || *p == ',') p++;
    const char* e = p;
    while (*e && *e != ',' && *e != ' ') e++;
    if ((size_t)(e - p) == n && !strncmp(p, id, n)) return true;
    p = e;
  }
  return false;
}

static char* ps_strdup(const char* s) {
  size_t n = strlen(s) + 1;
  char* d = (char*)heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
  if (d) memcpy(d, s, n);
  return d;
}

static void json_escape(String& o, const char* s) {
  for (; *s; s++) {
    char c = *s;
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if (c == '\n') o += "\\n";
    else if (c == '\r') {}
    else if ((uint8_t)c < 0x20) {}
    else o += c;
  }
}

static bool queue_out(const char* chat, char* text, uint8_t* jpg, size_t len, bool kb) {
  if (!s_out) { if (text) free(text); if (jpg) free(jpg); return false; }
  TgOut m;
  memset(&m, 0, sizeof(m));
  if (chat) strlcpy(m.chat, chat, sizeof(m.chat));
  m.text = text; m.jpg = jpg; m.len = len; m.keyboard = kb;
  if (xQueueSend(s_out, &m, 0) != pdTRUE) { if (text) free(text); if (jpg) free(jpg); return false; }
  return true;
}

bool telegram_send_text(const char* chat, const char* text) {
  if (!telegram_ready() || !text) return false;
  char* t = ps_strdup(text);
  return t && queue_out(chat, t, nullptr, 0, false);
}

static bool send_text_kb(const char* chat, const char* text) {
  char* t = ps_strdup(text);
  return t && queue_out(chat, t, nullptr, 0, true);
}

bool telegram_send_photo(const char* chat, uint8_t* jpg, size_t len, const char* caption) {
  if (!telegram_ready()) { free(jpg); return false; }
  char* c = caption ? ps_strdup(caption) : nullptr;
  return queue_out(chat, c, jpg, len, false);
}

// ------------------------------------------------------------ HTTP over the kept TLS link (task)
static void link_close() {
  if (s_cli) s_cli->stop();
}

static bool link_open() {
  if (s_cli->connected()) return true;
  s_cli->stop();
  s_cli->setInsecure();                              // encrypted, server certificate not checked
  s_cli->setTimeout(12000);                          // milliseconds per read (Stream timeout is in ms)
  health_task_stage(HT_TELEGRAM, "connect");
  if (!s_cli->connect(TG_HOST, 443, 10000)) { strlcpy(s_lastErr, "connect failed", sizeof(s_lastErr)); return false; }
  return true;
}

// Reads one HTTP response; body (up to TG_MAX_BODY) into out. Returns the status code, -1 = error.
static int read_response(String& out) {
  out = "";
  uint32_t t0 = millis();
  String line = s_cli->readStringUntil('\n');
  if (!line.startsWith("HTTP/1.")) { strlcpy(s_lastErr, "no answer", sizeof(s_lastErr)); return -1; }
  int code = line.substring(9, 12).toInt();
  long clen = -1;
  bool chunked = false, close = false;
  for (;;) {
    line = s_cli->readStringUntil('\n');
    if (line.length() == 0 && !s_cli->connected()) return -1;
    line.trim();
    if (!line.length()) break;
    String l = line; l.toLowerCase();
    if (l.startsWith("content-length:")) clen = l.substring(15).toInt();
    else if (l.startsWith("transfer-encoding:") && l.indexOf("chunked") > 0) chunked = true;
    else if (l.startsWith("connection:") && l.indexOf("close") > 0) close = true;
    if (millis() - t0 > 20000) return -1;
  }
  auto readn = [&](long n) -> bool {
    char buf[256];
    while (n > 0) {
      int k = s_cli->readBytes(buf, n > (long)sizeof(buf) ? sizeof(buf) : (size_t)n);
      if (k <= 0) return false;
      if (out.length() < TG_MAX_BODY) out.concat(buf, k);
      n -= k;
    }
    return true;
  };
  if (chunked) {
    for (;;) {
      line = s_cli->readStringUntil('\n');
      long n = strtol(line.c_str(), nullptr, 16);
      if (n <= 0) { s_cli->readStringUntil('\n'); break; }
      if (!readn(n)) return -1;
      s_cli->readStringUntil('\n');
    }
  } else if (clen >= 0) {
    if (!readn(clen)) return -1;
  } else {
    close = true;                                   // body until the server closes
    while (s_cli->connected() || s_cli->available()) {
      int c = s_cli->read();
      if (c < 0) { delay(5); if (millis() - t0 > 20000) break; continue; }
      if (out.length() < TG_MAX_BODY) out += (char)c;
    }
  }
  if (close) link_close();
  return code;
}

static int api_json(const char* method, const String& json, String& resp) {
  if (!link_open()) return -1;
  String hdr;
  hdr.reserve(200);
  hdr += "POST /bot" TELEGRAM_BOT_TOKEN "/";
  hdr += method;
  hdr += " HTTP/1.1\r\nHost: " TG_HOST "\r\nConnection: keep-alive\r\nContent-Type: application/json\r\nContent-Length: ";
  hdr += json.length();
  hdr += "\r\n\r\n";
  if (s_cli->print(hdr) != hdr.length() || s_cli->print(json) != json.length()) { link_close(); return -1; }
  int code = read_response(resp);
  if (code < 0) link_close();
  return code;
}

static int api_get(const String& pathQuery, String& resp) {
  if (!link_open()) return -1;
  String hdr = "GET /bot" TELEGRAM_BOT_TOKEN "/" + pathQuery +
               " HTTP/1.1\r\nHost: " TG_HOST "\r\nConnection: keep-alive\r\n\r\n";
  if (s_cli->print(hdr) != hdr.length()) { link_close(); return -1; }
  int code = read_response(resp);
  if (code < 0) link_close();
  return code;
}

static int api_photo(const char* chat, const uint8_t* jpg, size_t len, const char* caption, String& resp) {
  if (!link_open()) return -1;
  static const char* B = "----tab5home7d1f";
  String p1 = String("--") + B + "\r\nContent-Disposition: form-data; name=\"chat_id\"\r\n\r\n" + chat + "\r\n";
  if (caption && caption[0])
    p1 += String("--") + B + "\r\nContent-Disposition: form-data; name=\"caption\"\r\n\r\n" + caption + "\r\n";
  p1 += String("--") + B + "\r\nContent-Disposition: form-data; name=\"photo\"; filename=\"tab5.jpg\"\r\n"
        "Content-Type: image/jpeg\r\n\r\n";
  String p3 = String("\r\n--") + B + "--\r\n";
  String hdr = String("POST /bot" TELEGRAM_BOT_TOKEN "/sendPhoto HTTP/1.1\r\nHost: " TG_HOST
                      "\r\nConnection: keep-alive\r\nContent-Type: multipart/form-data; boundary=") + B +
               "\r\nContent-Length: " + String(p1.length() + len + p3.length()) + "\r\n\r\n";
  if (s_cli->print(hdr) != hdr.length() || s_cli->print(p1) != p1.length()) { link_close(); return -1; }
  size_t off = 0;
  while (off < len) {
    size_t k = len - off > 4096 ? 4096 : len - off;
    size_t w = s_cli->write(jpg + off, k);
    if (w == 0) { link_close(); return -1; }
    off += w;
  }
  if (s_cli->print(p3) != p3.length()) { link_close(); return -1; }
  int code = read_response(resp);
  if (code < 0) link_close();
  return code;
}

// ------------------------------------------------------------ button keyboard
// The button texts are matched again when they come back as messages.
static const char* const KB_ICON[7] = {"\xF0\x9F\x93\x8A", "\xF0\x9F\x93\xB7", "\xF0\x9F\x94\x92", "\xF0\x9F\x94\x93",
                                       "\xE2\x9A\xA1", "\xF0\x9F\x8C\xA1", "\xE2\x8F\xBB"};   // 📊 📷 🔒 🔓 ⚡ 🌡 ⏻
static const TgCmdId KB_CMD[7] = {TC_STATUS, TC_PHOTO, TC_ARM, TC_DISARM, TC_QUICK, TC_HVAC_ON, TC_HVAC_OFF};
static const StrId   KB_STR[7] = {S_TG_BTN_STATUS, S_TG_BTN_PHOTO, S_TG_BTN_ARM, S_TG_BTN_DISARM,
                                  S_TG_BTN_QUICK, S_TG_BTN_HVAC_ON, S_TG_BTN_HVAC_OFF};

static String kb_label(int i) { return String(KB_ICON[i]) + " " + tr(KB_STR[i]); }

static void kb_json(String& o) {
  o += ",\"reply_markup\":{\"resize_keyboard\":true,\"is_persistent\":true,\"keyboard\":[";
  static const int rows[3][3] = {{0, 1, -1}, {2, 3, -1}, {4, 5, 6}};
  for (int r = 0; r < 3; r++) {
    o += r ? ",[" : "[";
    bool first = true;
    for (int c = 0; c < 3; c++) {
      int i = rows[r][c];
      if (i < 0) continue;
      o += first ? "{\"text\":\"" : ",{\"text\":\"";
      json_escape(o, kb_label(i).c_str());
      o += "\"}";
      first = false;
    }
    o += "]";
  }
  o += "]}";
}

// ------------------------------------------------------------ task
static bool send_one(const TgOut& m, const char* chat) {
  String resp;
  int code;
  if (m.jpg) {
    health_task_stage(HT_TELEGRAM, "send photo");
    code = api_photo(chat, m.jpg, m.len, m.text, resp);
  } else {
    health_task_stage(HT_TELEGRAM, "send text");
    String j = "{\"chat_id\":";
    j += chat;
    j += ",\"text\":\"";
    json_escape(j, m.text ? m.text : "");
    j += "\"";
    if (m.keyboard) kb_json(j);
    j += "}";
    code = api_json("sendMessage", j, resp);
  }
  if (code != 200) {
    snprintf(s_lastErr, sizeof(s_lastErr), "send: HTTP %d", code);
    Serial.printf("[TG] %s %s\n", s_lastErr, resp.substring(0, 120).c_str());
  }
  return code == 200;
}

static void deliver(TgOut& m) {
  if (m.chat[0]) {
    send_one(m, m.chat);
  } else {                                           // every allowed chat
    const char* p = TELEGRAM_CHAT_IDS;
    while (*p) {
      while (*p == ' ' || *p == ',') p++;
      const char* e = p;
      while (*e && *e != ',' && *e != ' ') e++;
      if (e > p) {
        char id[24];
        size_t n = (size_t)(e - p) < sizeof(id) - 1 ? (size_t)(e - p) : sizeof(id) - 1;
        memcpy(id, p, n); id[n] = 0;
        send_one(m, id);
      }
      p = e;
    }
  }
  if (m.text) free(m.text);
  if (m.jpg) free(m.jpg);
}

static TgCmdId parse_cmd(const char* t, float* arg) {
  *arg = NAN;
  for (int i = 0; i < 7; i++) if (kb_label(i) == t) return KB_CMD[i];
  if (t[0] != '/') return TC_UNKNOWN;
  char c[24];
  size_t n = 0;
  const char* p = t + 1;
  while (*p && *p != ' ' && *p != '@' && n < sizeof(c) - 1) c[n++] = (char)tolower(*p++);
  c[n] = 0;
  while (*p && *p != ' ') p++;
  if (*p == ' ') *arg = strtof(p + 1, nullptr);
  struct { const char* a; const char* b; TgCmdId id; } M[] = {
    {"start", "basla", TC_START}, {"help", "yardim", TC_HELP}, {"status", "durum", TC_STATUS},
    {"photo", "foto", TC_PHOTO}, {"arm", "alarm_kur", TC_ARM}, {"disarm", "alarm_kapat", TC_DISARM},
    {"hvac_on", "klima_ac", TC_HVAC_ON}, {"hvac_off", "klima_kapat", TC_HVAC_OFF},
    {"quick", "hizli", TC_QUICK}, {"target", "hedef", TC_TARGET}};
  for (auto& m : M) if (!strcmp(c, m.a) || !strcmp(c, m.b)) return m.id;
  return TC_UNKNOWN;
}

// Error text from a failed Bot API call: "getUpdates 409 another device uses this bot token"
static void api_error(const char* what, int code, const String& resp) {
  String d;
  int i = resp.indexOf("\"description\":\"");
  if (i >= 0) { i += 15; int e = resp.indexOf('"', i); if (e > i) d = resp.substring(i, e); }
  if (code == 409 && d.indexOf("webhook") >= 0)       d = "webhook active";
  else if (code == 409)                               d = "another device uses this bot token";
  else if (code == 401 || code == 404)                d = "token refused";
  if (code > 0) snprintf(s_lastErr, sizeof(s_lastErr), "%s %d %s", what, code, d.c_str());
  Serial.printf("[TG] %s -> %d %s\n", what, code, d.c_str());
}

static void poll_updates() {
  String resp;
  health_task_stage(HT_TELEGRAM, "poll");
  String q = "getUpdates?timeout=0&limit=5&offset=";
  q += String((long long)s_offset);
  int code = api_get(q, resp);
  if (code != 200) {
    s_online = false;
    api_error("getUpdates", code, resp);
    return;
  }
  s_online = true;
  s_lastOkMs = millis();
  s_lastErr[0] = 0;

  JsonDocument filter;
  filter["result"][0]["update_id"] = true;
  filter["result"][0]["message"]["chat"]["id"] = true;
  filter["result"][0]["message"]["text"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, resp, DeserializationOption::Filter(filter))) return;
  for (JsonObject u : doc["result"].as<JsonArray>()) {
    int64_t id = u["update_id"].as<int64_t>();
    if (id >= s_offset) s_offset = id + 1;
    const char* text = u["message"]["text"] | "";
    long long chatId = u["message"]["chat"]["id"].as<long long>();
    if (!text[0] || !chatId) continue;
    TgCmd c;
    memset(&c, 0, sizeof(c));
    snprintf(c.chat, sizeof(c.chat), "%lld", chatId);
    c.id = chat_allowed(c.chat) ? parse_cmd(text, &c.arg) : TC_DENIED;
    Serial.printf("[TG] from %s: %s\n", c.chat, text);
    event_log(EV_NET, "Telegram %s: %s", c.id == TC_DENIED ? "(denied)" : "", text);
    xQueueSend(s_cmd, &c, 0);
  }
}

static void tg_task(void*) {
  s_cli = new NetworkClientSecure();
  uint32_t lastPoll = 0, lastFail = 0;
  bool first = true;
  for (;;) {
    health_task_stage(HT_TELEGRAM, "idle");
    vTaskDelay(pdMS_TO_TICKS(100));
    if (!settings_wifi_connected() || ota_active()) { s_online = false; link_close(); continue; }
    if (s_hold) { link_close(); continue; }          // RAM + Wi-Fi for the e-mail upload
    if (lastFail && millis() - lastFail < TG_RETRY_MS) continue;

    TgOut m;
    while (xQueueReceive(s_out, &m, 0) == pdTRUE) deliver(m);

    if (first || millis() - lastPoll >= TG_POLL_MS) {
      lastPoll = millis();
      if (first) {                                   // skip messages sent while the panel was off
        String r;
        int rc = api_get("getUpdates?timeout=0&offset=-1&limit=1", r);
        if (rc == 409 && r.indexOf("webhook") >= 0) {     // a webhook blocks getUpdates: remove it once
          String r2;
          int dc = api_get("deleteWebhook", r2);
          Serial.printf("[TG] webhook was set, deleteWebhook -> %d\n", dc);
          rc = api_get("getUpdates?timeout=0&offset=-1&limit=1", r);
        }
        if (rc != 200) api_error("getUpdates", rc, r);
        if (rc == 200) {
          JsonDocument d;
          if (!deserializeJson(d, r)) {
            JsonArray a = d["result"].as<JsonArray>();
            if (a.size()) s_offset = a[0]["update_id"].as<int64_t>() + 1;
          }
          first = false;
          s_online = true;
          Serial.println("[TG] bot connected");
        } else {
          lastFail = millis();
          continue;
        }
      }
      poll_updates();
      lastFail = s_online ? 0 : millis();
    }
  }
}

void telegram_begin() {
  if (s_started) return;
  if (!token_set()) { Serial.println("[TG] off: set TELEGRAM_BOT_TOKEN in user_config.h"); return; }
  s_out = xQueueCreate(10, sizeof(TgOut));
  s_cmd = xQueueCreate(8, sizeof(TgCmd));
  s_started = true;
  xTaskCreatePinnedToCore(tg_task, "telegram", 12288, nullptr, 1, nullptr, 0);
  if (!telegram_ready()) Serial.println("[TG] no chat ID yet: send /start to the bot, the answer shows it");
}

// ------------------------------------------------------------ main thread
static void fmt_temp(char* b, size_t n, float c) {
  if (isnan(c)) { snprintf(b, n, "-"); return; }
  float v = settings_fahrenheit() ? c * 9.0f / 5.0f + 32.0f : c;
  snprintf(b, n, "%.1f %s", v, settings_temp_unit());
}

static void status_text(String& o) {
  char t[32], h[16];
  o = "\xF0\x9F\x8F\xA0 Tab5 Home\n";                // 🏠
  fmt_temp(t, sizeof(t), hvac_sensor_ok() ? g_data.indoor_temp : NAN);
  snprintf(h, sizeof(h), isnan(g_data.indoor_hum) ? "-" : "%.0f %%", g_data.indoor_hum);
  o += String(tr(S_INDOOR)) + ": " + t + "  " + h + "\n";
  fmt_temp(t, sizeof(t), g_outdoor.temp);
  snprintf(h, sizeof(h), isnan(g_outdoor.hum) ? "-" : "%.0f %%", g_outdoor.hum);
  o += String(tr(S_TG_OUTDOOR)) + ": " + t + "  " + h + "\n";
  o += String("HVAC: ") + hvac_summary();
  if (hvac_power()) o += String("  (") + hvac_target_text() + ")";
  o += "\n";
  o += String(tr(S_ALARM)) + ": " + (g_data.alarm_active ? String("\xF0\x9F\x9A\xA8 ") + ui_alarm_reason()
                                                         : String(tr(g_data.alarm_armed ? S_ARMED : S_DISARMED))) + "\n";
  o += String(tr(S_AL_SAFETY)) + ": " + tr(udp_alarm_safety_armed() ? S_ARMED : S_DISARMED) + "\n";
  o += String(tr(S_AIR_QUALITY)) + ": " + aq_state_text() + "\n";
  int lvl = ui_power().level;
  bool bat = ui_power().src == PWR_BATTERY;
  if (lvl < 0) o += String(tr(S_TG_POWER)) + ": " + tr(S_TG_MAINS) + "\n";
  else {
    char b[64];
    snprintf(b, sizeof(b), "%s (%d %%)", tr(bat ? S_TG_ON_BATTERY : S_TG_MAINS), lvl);
    o += String(tr(S_TG_POWER)) + ": " + b + "\n";
  }
}

void telegram_process() {
  if (!s_started) return;

  // Alarm notification to every allowed chat (the photo follows from the camera)
  static uint32_t lastSeq = 0;
  if (ui_alarm_seq() != lastSeq && g_data.alarm_active && telegram_ready()) {
    char b[160];
    snprintf(b, sizeof(b), "\xF0\x9F\x9A\xA8 %s: %s", tr(S_ALARM), ui_alarm_reason());
    telegram_send_text(nullptr, b);
  }
  lastSeq = ui_alarm_seq();

  TgCmd c;
  while (s_cmd && xQueueReceive(s_cmd, &c, 0) == pdTRUE) {
    char b[200];
    String s;
    switch (c.id) {
      case TC_DENIED:
        snprintf(b, sizeof(b), tr(S_TG_DENIED), c.chat);
        { char* t = ps_strdup(b); if (t) queue_out(c.chat, t, nullptr, 0, false); }   // also before set-up
        break;
      case TC_START:
      case TC_HELP:
        s = String(tr(S_TG_WELCOME)) + "\n\n" + tr(S_TG_HELP);
        send_text_kb(c.chat, s.c_str());
        break;
      case TC_STATUS:
        status_text(s);
        send_text_kb(c.chat, s.c_str());
        break;
      case TC_PHOTO:
        if (cam_request_to(CAM_REQ_TELEGRAM, nullptr, CAM_DEST_TELEGRAM, c.chat)) {
          telegram_send_text(c.chat, tr(S_TG_PHOTO_WAIT));
        } else {
          char st[120];
          cam_state_text(st, sizeof(st));
          snprintf(b, sizeof(b), tr(S_TG_PHOTO_FAIL), st);
          telegram_send_text(c.chat, b);
        }
        break;
      case TC_ARM:
        ui_alarm_set_armed(true);
        telegram_send_text(c.chat, tr(S_TG_ARMED));
        break;
      case TC_DISARM:
        ui_alarm_disarm_all();
        telegram_send_text(c.chat, tr(S_TG_DISARMED));
        break;
      case TC_HVAC_ON:
      case TC_HVAC_OFF:
        hvac_set_power(c.id == TC_HVAC_ON);
        snprintf(b, sizeof(b), "HVAC: %s", hvac_summary());
        telegram_send_text(c.chat, b);
        break;
      case TC_QUICK:
        hvac_quick_remote(b, sizeof(b));
        telegram_send_text(c.chat, b);
        break;
      case TC_TARGET:
        if (isnan(c.arg) || c.arg < 5 || c.arg > 40) { telegram_send_text(c.chat, tr(S_TG_TARGET_USE)); break; }
        {
          float cel = settings_fahrenheit() ? (c.arg - 32.0f) * 5.0f / 9.0f : c.arg;
          hvac_apply_setpoint(cel);
          snprintf(b, sizeof(b), "HVAC: %s", hvac_target_text());
          telegram_send_text(c.chat, b);
        }
        break;
      default:
        telegram_send_text(c.chat, tr(S_TG_UNKNOWN));
        break;
    }
  }
}

void telegram_status_text(char* buf, size_t n) {
  if (!token_set())          { snprintf(buf, n, "%s", tr(S_TG_ST_OFF)); return; }
  if (!telegram_ready())     { snprintf(buf, n, "%s", tr(S_TG_ST_NO_CHAT)); return; }
  if (s_online)              { snprintf(buf, n, "%s", tr(S_TG_ST_ON)); return; }
  snprintf(buf, n, "%s%s%s", tr(S_TG_ST_OFFLINE), s_lastErr[0] ? "  ·  " : "", s_lastErr);
}
