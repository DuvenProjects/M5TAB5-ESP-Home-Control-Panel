// ============================================================================
//  ota.cpp  -  Update over Wi-Fi + web page (see ota.h)
// ============================================================================
#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoOTA.h>
#include <WebServer.h>
#include <HTTPUpdateServer.h>
#include <Update.h>
#include <esp_heap_caps.h>
#include <lvgl.h>
#include "user_config.h"
#include "ota.h"
#include "health.h"
#include "settings.h"          // settings_wifi_connected(), SETTINGS_VERSION
#include "telegram.h"
#include <LittleFS.h>
#include "ai.h"               // model upload
#include <esp_partition.h>     // speech model partition (voice build)
#include "lang.h"
#include "theme.h"
#include "events.h"         // event log
#include "ui.h"             // ui_prepare_restart()
#include "web_page.h"       // panel page
#include <esp_ota_ops.h>

#define OTA_PW_PH  "YOUR_OTA_PASSWORD"

static char   s_modelErr[96] = "";          // /model upload error for the reply
static size_t s_modelBytes = 0;
static volatile bool     s_active = false;
static volatile int      s_pct = 0;
static volatile int      s_result = 0;       // 0 running / idle, 1 done, -1 failed
static bool              s_started = false;  // services started (after Wi-Fi)
static WebServer*        s_web = nullptr;
static HTTPUpdateServer* s_upd = nullptr;

bool ota_enabled() { return strcmp(OTA_PASSWORD, OTA_PW_PH) != 0 && strlen(OTA_PASSWORD) >= 8; }
bool ota_active()  { return s_active; }

// ------------------------------------------------------------ web panel (web_page.h)
static volatile bool s_restartReq = false;   // /api/restart -> ota_process() (main thread)

static bool auth() {
  if (s_web->authenticate("admin", OTA_PASSWORD)) return true;
  s_web->requestAuthentication(BASIC_AUTH, "Tab5 Home");
  return false;
}

static void jstr(String& o, const char* key, const char* v, bool comma = true) {
  o += '"'; o += key; o += "\":\"";
  for (const char* p = v ? v : ""; *p; p++) {
    char c = *p;
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if (c == '\n') o += "\\n";
    else if ((uint8_t)c >= 0x20) o += c;
  }
  o += '"';
  if (comma) o += ',';
}
static void jnum(String& o, const char* key, long long v) {
  char b[48];
  snprintf(b, sizeof(b), "\"%s\":%lld,", key, v);
  o += b;
}

static void page_root() {
  if (!auth()) return;
  s_web->sendHeader("Cache-Control", "no-store");
  s_web->send_P(200, "text/html; charset=utf-8", WEB_PAGE);
}

static void api_status() {
  if (!auth()) return;
  static uint32_t sketch = 0;                         // reading the image size takes a moment: once
  if (!sketch) sketch = ESP.getSketchSize();
  const esp_partition_t* run = esp_ota_get_running_partition();
  const esp_partition_t* nxt = esp_ota_get_next_update_partition(nullptr);
  const esp_partition_t* vo = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "model");
  String o;
  o.reserve(3072);
  char b[200];
  o += '{';
  jstr(o, "v", SETTINGS_VERSION);
  jstr(o, "host", OTA_HOSTNAME);
  jstr(o, "ip", WiFi.localIP().toString().c_str());
  jstr(o, "ssid", WiFi.SSID().c_str());
  jstr(o, "lang", lang_get() == LANG_TR ? "tr" : "en");
  jnum(o, "up", millis() / 1000);
  jnum(o, "rssi", WiFi.RSSI());
  jnum(o, "heap", heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  jnum(o, "heapMin", heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
  jnum(o, "heapTot", heap_caps_get_total_size(MALLOC_CAP_INTERNAL));
  jnum(o, "psram", heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  jnum(o, "psramTot", heap_caps_get_total_size(MALLOC_CAP_SPIRAM));
  jnum(o, "fsUsed", LittleFS.usedBytes());
  jnum(o, "fsTot", LittleFS.totalBytes());
  jnum(o, "appUsed", sketch);
  jnum(o, "appSlot", run ? run->size : 0);
  jnum(o, "appNext", nxt ? nxt->size : 0);
  jstr(o, "part", run ? run->label : "?");
  jnum(o, "model", ai_model_present() ? 1 : 0);
  {
    File f = LittleFS.open(AI_MODEL_FILE, FILE_READ);
    jnum(o, "modelSize", f ? f.size() : 0);
    if (f) f.close();
  }
  ai_status_text(b, sizeof(b));          jstr(o, "ai", b);
  jnum(o, "voice", vo ? 1 : 0);
  jnum(o, "voiceSize", vo ? vo->size : 0);
  health_reset_text(b, sizeof(b));      jstr(o, "reset", b);
  jnum(o, "faults", health_fault_count());
  telegram_status_text(b, sizeof(b));   jstr(o, "tg", b);
  time_t now = time(nullptr);
  if (now > 1700000000) { struct tm lt; localtime_r(&now, &lt); strftime(b, sizeof(b), "%d.%m.%Y %H:%M", &lt); }
  else b[0] = 0;
  jstr(o, "time", b);
  snprintf(b, sizeof(b), "%s rev %d.%d · %u MB flash", ESP.getChipModel(), ESP.getChipRevision() / 100,
           ESP.getChipRevision() % 100, (unsigned)(ESP.getFlashChipSize() >> 20));
  jstr(o, "chip", b);
  jstr(o, "fault", health_fault_detail(), false);
  o += '}';
  s_web->sendHeader("Cache-Control", "no-store");
  s_web->send(200, "application/json", o);
}

static void api_events() {
  if (!auth()) return;
  String o;
  events_json(o, 60);
  s_web->sendHeader("Cache-Control", "no-store");
  s_web->send(200, "application/json", o);
}

static void start_services() {
  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() { s_active = true; s_pct = 0; s_result = 0; Serial.println("[OTA] start"); event_log(EV_SYSTEM, "Update over Wi-Fi started"); });
  ArduinoOTA.onProgress([](unsigned int p, unsigned int t) { if (t) s_pct = (int)((uint64_t)p * 100 / t); });
  ArduinoOTA.onEnd([]() { s_pct = 100; s_result = 1; Serial.println("[OTA] done, restarting"); });
  ArduinoOTA.onError([](ota_error_t e) { s_result = -1; s_active = false; Serial.printf("[OTA] error %u\n", (unsigned)e); });
  ArduinoOTA.begin();

  s_web = new WebServer(80);
  s_upd = new HTTPUpdateServer();
  s_upd->setup(s_web, "/update", "admin", OTA_PASSWORD);
  s_web->on("/", HTTP_GET, page_root);
  s_web->on("/api/status", HTTP_GET, api_status);
  s_web->on("/api/events", HTTP_GET, api_events);
  s_web->on("/api/clearfault", HTTP_POST, []() {
    if (!auth()) return;
    health_clear_faults();
    event_log(EV_SYSTEM, "Fault record cleared (web)");
    s_web->send(200, "text/plain", "ok");
  });
  s_web->on("/api/restart", HTTP_POST, []() {
    if (!auth()) return;
    event_log(EV_SYSTEM, "Restart (web)");
    s_web->send(200, "text/plain", "ok");
    s_restartReq = true;
  });
  // ---- person detection model upload: /model
  // the old upload pages now live on the panel page
  s_web->on("/model", HTTP_GET, []() { s_web->sendHeader("Location", "/"); s_web->send(302); });
  s_web->on("/voicemodel", HTTP_GET, []() { s_web->sendHeader("Location", "/"); s_web->send(302); });
  s_web->on("/voicemodel", HTTP_POST, []() {
    if (!auth()) return;
    if (!esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "model")) {
      s_web->send(500, "text/plain", "Upload failed: no partition \"model\" (voice build not installed)");
      return;
    }
    s_web->send(200, "text/plain", "Speech models written. Restart the panel.");
    event_log(EV_SYSTEM, "Speech models uploaded");
  }, []() {
    static const esp_partition_t* p = nullptr;
    static size_t off = 0;
    static bool okAuth = false;
    HTTPUpload& up = s_web->upload();
    if (up.status == UPLOAD_FILE_START) {
      okAuth = s_web->authenticate("admin", OTA_PASSWORD);
      p = okAuth ? esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "model") : nullptr;
      off = 0;
      if (p) esp_partition_erase_range(p, 0, p->size);
    } else if (up.status == UPLOAD_FILE_WRITE) {
      if (p && off + up.currentSize <= p->size) { esp_partition_write(p, off, up.buf, up.currentSize); off += up.currentSize; }
    }
  });
  s_web->on("/model", HTTP_POST, []() {
    if (!s_web->authenticate("admin", OTA_PASSWORD)) { s_web->requestAuthentication(); return; }
    ai_reload();
    char msg[200];
    if (s_modelErr[0]) snprintf(msg, sizeof(msg), "Upload failed: %s", s_modelErr);
    else if (!ai_model_present()) snprintf(msg, sizeof(msg), "Upload failed");
    else snprintf(msg, sizeof(msg), "Model saved (%u KB). The next motion uses it.", (unsigned)(s_modelBytes / 1024));
    s_web->send(s_modelErr[0] ? 500 : 200, "text/plain", msg);
    event_log(EV_SYSTEM, "Person detection model uploaded");
  }, []() {
    static File f;
    static bool okAuth = false;
    HTTPUpload& up = s_web->upload();
    if (up.status == UPLOAD_FILE_START) {
      okAuth = s_web->authenticate("admin", OTA_PASSWORD);
      s_modelErr[0] = 0;
      s_modelBytes = 0;
      if (!okAuth) return;
      if (LittleFS.totalBytes() == 0) {
        strlcpy(s_modelErr, "no file system - the partition table has no 'spiffs' partition", sizeof(s_modelErr));
      } else {
        LittleFS.remove("/person.tmp");
        f = LittleFS.open("/person.tmp", FILE_WRITE);
        if (!f) strlcpy(s_modelErr, "cannot create the file", sizeof(s_modelErr));
      }
      Serial.printf("[OTA] model upload, LittleFS %u/%u KB used\n",
                    (unsigned)(LittleFS.usedBytes() / 1024), (unsigned)(LittleFS.totalBytes() / 1024));
    } else if (up.status == UPLOAD_FILE_WRITE) {
      if (okAuth && f && !s_modelErr[0]) {
        size_t w = f.write(up.buf, up.currentSize);
        s_modelBytes += w;
        if (w != up.currentSize) {
          snprintf(s_modelErr, sizeof(s_modelErr), "flash full after %u KB (LittleFS %u KB in total)",
                   (unsigned)(s_modelBytes / 1024), (unsigned)(LittleFS.totalBytes() / 1024));
          f.close();
          LittleFS.remove("/person.tmp");
        }
      }
    } else if (up.status == UPLOAD_FILE_END) {
      if (s_modelErr[0]) Serial.printf("[OTA] model upload failed: %s\n", s_modelErr);
      if (okAuth && f && !s_modelErr[0]) {
        f.close();
        LittleFS.remove(AI_MODEL_FILE);
        LittleFS.rename("/person.tmp", AI_MODEL_FILE);
      }
    } else if (up.status == UPLOAD_FILE_ABORTED) {
      if (f) f.close();
      LittleFS.remove("/person.tmp");
    }
  });
  Update.onProgress([](size_t p, size_t t) {           // web upload (size unknown: t = 0)
    s_active = true;
    s_result = 0;
    s_pct = t ? (int)((uint64_t)p * 100 / t) : (int)(p / 40960) % 100;
  });
  s_web->begin();
  Serial.printf("[OTA] ready: %s.local (%s), Arduino IDE port + http://%s/update\n",
                OTA_HOSTNAME, WiFi.localIP().toString().c_str(), WiFi.localIP().toString().c_str());
}

static void ota_task(void*) {
  for (;;) {
    health_task_stage(HT_OTA, "idle");
    vTaskDelay(pdMS_TO_TICKS(20));
    if (!settings_wifi_connected()) continue;
    if (!s_started) { s_started = true; start_services(); }
    health_task_stage(HT_OTA, "ota");
    ArduinoOTA.handle();
    health_task_stage(HT_OTA, "web");
    s_web->handleClient();
  }
}

void ota_begin() {
  if (!ota_enabled()) { Serial.println("[OTA] off: set OTA_PASSWORD (8+ characters) in user_config.h"); return; }
  xTaskCreatePinnedToCore(ota_task, "ota", 8192, nullptr, 1, nullptr, 0);
}

void ota_status_text(char* buf, size_t n) {
  if (!ota_enabled()) { snprintf(buf, n, "%s", tr(S_OTA_OFF)); return; }
  if (!s_started)     { snprintf(buf, n, "%s.local", OTA_HOSTNAME); return; }
  snprintf(buf, n, "http://%s.local   ·   %s", OTA_HOSTNAME, WiFi.localIP().toString().c_str());
}

// ------------------------------------------------------------ progress window (main thread)
static lv_obj_t* s_win = nullptr;
static lv_obj_t* s_bar = nullptr;
static lv_obj_t* s_lbl = nullptr;

void ota_process() {
  if (s_restartReq) {                                  // /api/restart: like Settings > System > Restart
    static uint32_t t0 = 0;
    if (!t0) t0 = millis();
    if (millis() - t0 > 600) { ui_prepare_restart(); delay(100); ESP.restart(); }
  }
  // a web upload that broke off leaves no end signal: give up after 30 s without progress
  static int lastPct = -1;
  static uint32_t lastChange = 0;
  if (s_active && s_result == 0) {
    if (s_pct != lastPct) { lastPct = s_pct; lastChange = millis(); }
    else if (millis() - lastChange > 30000) { s_active = false; lastPct = -1; }
  }
  if (!s_active && s_result == 0) {
    if (s_win) { lv_obj_delete(s_win); s_win = s_bar = s_lbl = nullptr; }
    return;
  }
  if (!s_win) {
    s_win = lv_obj_create(lv_layer_top());
    lv_obj_set_size(s_win, ui_scr_w(), ui_scr_h());
    lv_obj_set_style_radius(s_win, 0, 0);
    lv_obj_set_style_border_width(s_win, 0, 0);
    lv_obj_set_style_bg_color(s_win, ui_col(0x000000), 0);
    lv_obj_set_style_bg_opa(s_win, LV_OPA_80, 0);
    lv_obj_add_flag(s_win, LV_OBJ_FLAG_CLICKABLE);        // blocks the touches
    lv_obj_remove_flag(s_win, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t* t = lv_label_create(s_win);
    lv_label_set_text(t, tr(S_OTA_TITLE));
    lv_obj_set_style_text_font(t, FONT_32, 0);
    lv_obj_set_style_text_color(t, ui_col(0xFFFFFF), 0);
    lv_obj_align(t, LV_ALIGN_CENTER, 0, -80);
    s_bar = lv_bar_create(s_win);
    lv_obj_set_size(s_bar, UI_LP(640, 560), 28);
    lv_bar_set_range(s_bar, 0, 100);
    lv_obj_set_style_bg_color(s_bar, ui_col(0x3A3A40), LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_bar, ui_col(0x34C759), LV_PART_INDICATOR);
    lv_obj_align(s_bar, LV_ALIGN_CENTER, 0, 0);
    s_lbl = lv_label_create(s_win);
    lv_obj_set_style_text_font(s_lbl, FONT_24, 0);
    lv_obj_set_style_text_color(s_lbl, ui_col(0xA0A0A8), 0);
    lv_obj_align(s_lbl, LV_ALIGN_CENTER, 0, 60);
  }
  lv_bar_set_value(s_bar, s_pct, LV_ANIM_OFF);
  if (s_result < 0) {
    lv_label_set_text(s_lbl, tr(S_OTA_FAIL));
    static uint32_t since = 0;
    if (!since) since = millis();
    if (millis() - since > 5000) { since = 0; s_result = 0; s_active = false; }
  } else if (s_result > 0) {
    lv_label_set_text(s_lbl, tr(S_OTA_DONE));
  } else {
    lv_label_set_text_fmt(s_lbl, "%d %%", s_pct);
  }
}
