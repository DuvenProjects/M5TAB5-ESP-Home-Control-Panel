// ============================================================================
//  doorbell.cpp  -  Doorbell with camera picture (see doorbell.h)
// ============================================================================
#include <M5Unified.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <esp_heap_caps.h>
#include "doorbell.h"
#include "ui.h"                // ui_label(), colours, tr()
#include "settings.h"          // settings_wake(), Wi-Fi
#include "events.h"            // log, photo archive, JPEG decoder
#include "telegram.h"
#include "health.h"

#define DB_SHOW_MS     60000UL     // picture refreshed this long
#define DB_REFRESH_MS  1000UL
#define DB_MAX_JPEG    (400 * 1024)

static volatile bool s_ring = false;
static char          s_url[96] = "";
static SemaphoreHandle_t s_mtx = nullptr;
static TaskHandle_t  s_task = nullptr;
static volatile bool s_active = false;          // window open: keep refreshing
static volatile bool s_sendTg = false;          // send the next picture to Telegram
// newest decoded picture, handed from the task to the main thread (s_mtx)
static uint8_t*      s_newImg = nullptr;
static uint32_t      s_newW = 0, s_newH = 0;
static uint8_t*      s_lastJpg = nullptr;       // last JPEG (for "send to Telegram")
static size_t        s_lastLen = 0;
static uint32_t      s_since = 0;

static bool jstr(const char* json, const char* key, char* out, size_t n) {
  char pat[24];
  snprintf(pat, sizeof(pat), "\"%s\":\"", key);
  const char* p = strstr(json, pat);
  if (!p) return false;
  p += strlen(pat);
  const char* e = strchr(p, '"');
  if (!e) return false;
  size_t k = (size_t)(e - p) < n - 1 ? (size_t)(e - p) : n - 1;
  memcpy(out, p, k);
  out[k] = 0;
  return true;
}

bool doorbell_packet(const char* json, const char* remote) {
  char id[20], ev[12], cam[96];
  if (!jstr(json, "id", id, sizeof(id)) || strcmp(id, DOORBELL_ID) != 0) return false;
  if (!jstr(json, "ev", ev, sizeof(ev)) || strcmp(ev, "ring") != 0) return true;   // ours, nothing to do
  if (!jstr(json, "cam", cam, sizeof(cam))) snprintf(cam, sizeof(cam), "http://%s/capture", remote);
  strlcpy(s_url, cam, sizeof(s_url));
  s_ring = true;
  return true;
}

// ------------------------------------------------------------ picture task
static uint8_t* fetch(size_t* len) {
  *len = 0;
  if (!settings_wifi_connected() || !s_url[0]) return nullptr;
  HTTPClient http;
  http.setTimeout(3000);
  http.setConnectTimeout(2000);
  if (!http.begin(s_url)) return nullptr;
  int code = http.GET();
  uint8_t* buf = nullptr;
  if (code == 200) {
    int size = http.getSize();
    size_t cap = (size > 0 && size < DB_MAX_JPEG) ? size : DB_MAX_JPEG;
    buf = (uint8_t*)heap_caps_malloc(cap, MALLOC_CAP_SPIRAM);
    if (buf) {
      WiFiClient* st = http.getStreamPtr();
      uint32_t t0 = millis();
      while (*len < cap && (http.connected() || st->available()) && millis() - t0 < 4000) {
        int a = st->available();
        if (a <= 0) { delay(5); continue; }
        *len += st->readBytes(buf + *len, (size_t)a < cap - *len ? a : cap - *len);
        if (size > 0 && (int)*len >= size) break;
      }
      if (*len < 100) { free(buf); buf = nullptr; *len = 0; }
    }
  } else {
    Serial.printf("[DOOR] %s -> HTTP %d\n", s_url, code);
  }
  http.end();
  return buf;
}

static void db_task(void*) {
  for (;;) {
    health_task_stage(HT_CAM, "idle");
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(DB_REFRESH_MS));
    if (!s_active) continue;
    health_task_stage(HT_CAM, "doorbell picture");
    size_t len;
    uint8_t* jpg = fetch(&len);
    if (!jpg) continue;
    uint32_t w = 0, h = 0;
    uint8_t* img = jpeg_decode_rgb565(jpg, len, &w, &h);
    if (s_sendTg) {                                   // first picture of a ring: Telegram + archive
      s_sendTg = false;
      uint8_t* cp = (uint8_t*)heap_caps_malloc(len, MALLOC_CAP_SPIRAM);
      if (cp) { memcpy(cp, jpg, len); telegram_send_photo(nullptr, cp, len, tr(S_DB_RING)); }
      events_save_photo(jpg, len, tr(S_DB_RING));
    }
    xSemaphoreTake(s_mtx, portMAX_DELAY);
    if (s_lastJpg) free(s_lastJpg);
    s_lastJpg = jpg; s_lastLen = len;
    if (img) {
      if (s_newImg) free(s_newImg);
      s_newImg = img; s_newW = w; s_newH = h;
    }
    xSemaphoreGive(s_mtx);
  }
}

void doorbell_begin() {
  s_mtx = xSemaphoreCreateMutex();
  xTaskCreatePinnedToCore(db_task, "doorbell", 6144, nullptr, 1, &s_task, 0);
}

// ------------------------------------------------------------ window (main thread)
static lv_obj_t* s_win = nullptr;
static lv_obj_t* s_img = nullptr;
static uint8_t*  s_shown = nullptr;               // pixels of the lv_image
static lv_image_dsc_t s_dscBuf[2];           // two descriptors in turn: a new address = no stale cache
static int s_dscIdx = 0;

static void win_close() {
  s_active = false;
  if (s_win) { lv_obj_delete(s_win); s_win = nullptr; s_img = nullptr; }
  if (s_shown) { free(s_shown); s_shown = nullptr; }
}

static void close_cb(lv_event_t*) { win_close(); }

static void tg_cb(lv_event_t*) {
  xSemaphoreTake(s_mtx, portMAX_DELAY);
  uint8_t* cp = s_lastJpg ? (uint8_t*)heap_caps_malloc(s_lastLen, MALLOC_CAP_SPIRAM) : nullptr;
  size_t len = s_lastLen;
  if (cp) memcpy(cp, s_lastJpg, len);
  xSemaphoreGive(s_mtx);
  if (cp) telegram_send_photo(nullptr, cp, len, tr(S_DB_RING));
}

static void chime() {
  if (M5.Mic.isRunning()) return;                  // speaker and microphone share the I2S bus
  if (!M5.Speaker.isRunning()) M5.Speaker.begin();
  M5.Speaker.tone(988, 350, 0, true);              // "ding" (B5)
  lv_timer_t* t = lv_timer_create([](lv_timer_t* tm) {
    M5.Speaker.tone(784, 700, 0, true);            // "dong" (G5)
    lv_timer_delete(tm);
  }, 400, nullptr);
  (void)t;
}

static void win_open() {
  if (s_win) return;
  const bool port = ui_portrait();
  s_win = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(s_win);
  lv_obj_set_size(s_win, ui_scr_w(), ui_scr_h());
  lv_obj_set_style_bg_opa(s_win, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(s_win, ui_col(0x000000), 0);
  lv_obj_add_flag(s_win, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_remove_flag(s_win, LV_OBJ_FLAG_SCROLLABLE);
  s_img = lv_image_create(s_win);
  lv_obj_center(s_img);
  lv_obj_t* t = ui_label(s_win, tr(S_DB_RING), FONT_32, ui_col(0xFFD60A));
  lv_obj_align(t, LV_ALIGN_TOP_LEFT, 28, 24);
  lv_obj_t* wait = ui_label(s_win, tr(S_DB_LOADING), FONT_24, ui_col(0xA0A0A8));
  lv_obj_center(wait);
  lv_obj_set_user_data(s_win, wait);
  lv_obj_t* row = lv_obj_create(s_win);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, LV_SIZE_CONTENT, 80);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(row, 20, 0);
  lv_obj_align(row, LV_ALIGN_BOTTOM_MID, 0, port ? -40 : -24);
  const char* txt[2] = {tr(S_DB_SEND), tr(S_DB_CLOSE)};
  lv_event_cb_t cb[2] = {tg_cb, close_cb};
  for (int i = 0; i < 2; i++) {
    lv_obj_t* b = lv_obj_create(row);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, LV_SIZE_CONTENT, 72);
    lv_obj_set_style_pad_hor(b, 32, 0);
    lv_obj_set_style_radius(b, 36, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_80, 0);
    lv_obj_set_style_bg_color(b, i ? ui_col(0x3A3A40) : ui_col(0x1E5AA0), 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_center(ui_label(b, txt[i], FONT_28, ui_col(0xFFFFFF)));
    lv_obj_add_event_cb(b, cb[i], LV_EVENT_CLICKED, nullptr);
  }
}

void doorbell_process() {
  if (s_ring) {
    s_ring = false;
    Serial.printf("[DOOR] ring, picture %s\n", s_url);
    event_log(EV_ALARM, "%s", tr(S_DB_RING));
    char b[120];
    snprintf(b, sizeof(b), "\xF0\x9F\x94\x94 %s", tr(S_DB_RING));     // 🔔
    telegram_send_text(nullptr, b);
    settings_wake(true);
    chime();
    win_open();
    s_since = millis();
    s_active = true;
    s_sendTg = true;
    if (s_task) xTaskNotifyGive(s_task);
  }
  if (!s_win) return;
  if (millis() - s_since > DB_SHOW_MS) s_active = false;   // picture stays, no more refreshing
  settings_wake(false);
  // new picture from the task?
  uint8_t* img = nullptr;
  uint32_t w = 0, h = 0;
  if (xSemaphoreTake(s_mtx, 0) == pdTRUE) {
    img = s_newImg; w = s_newW; h = s_newH;
    s_newImg = nullptr;
    xSemaphoreGive(s_mtx);
  }
  if (!img) return;
  lv_obj_t* wait = (lv_obj_t*)lv_obj_get_user_data(s_win);
  if (wait) { lv_obj_add_flag(wait, LV_OBJ_FLAG_HIDDEN); }
  s_dscIdx ^= 1;
  lv_image_dsc_t& s_dsc = s_dscBuf[s_dscIdx];
  memset(&s_dsc, 0, sizeof(s_dsc));
  s_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
  s_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
  s_dsc.header.w = w;
  s_dsc.header.h = h;
  s_dsc.header.stride = w * 2;
  s_dsc.data = img;
  s_dsc.data_size = w * h * 2;
  lv_image_set_src(s_img, &s_dsc);
  float sx = (float)ui_scr_w() / w, sy = (float)ui_scr_h() / h;
  lv_image_set_scale(s_img, (uint32_t)((sx < sy ? sx : sy) * 256));
  lv_obj_center(s_img);
  if (s_shown) free(s_shown);
  s_shown = img;
}
