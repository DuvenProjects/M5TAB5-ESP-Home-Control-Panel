// ============================================================================
//  events.cpp  -  Event log, photo archive and history window (see events.h)
// ============================================================================
#include <Arduino.h>
#include <FS.h>
#include <LittleFS.h>
#include <SD_MMC.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <stdarg.h>
#include <time.h>
#include "driver/jpeg_decode.h"
#include "events.h"
#include "ui.h"                // ui_label(), colours, tr()
#include "health.h"

#define LOG_FILE      "/ev.log"
#define LOG_OLD       "/ev1.log"
#define LOG_MAX       (128 * 1024)
#define PHOTO_DIR     "/ph"
#define PHOTO_MAX     12
#define RING_N        200

struct EvRec { uint32_t t; uint8_t cat; char text[100]; };

static EvRec*        s_ring = nullptr;      // PSRAM, newest at s_head - 1
static int           s_head = 0, s_count = 0;
static SemaphoreHandle_t s_mtx = nullptr;
static QueueHandle_t s_q = nullptr;
static bool          s_fsOk = false;
static Preferences   s_prefs;
static bool          s_sdOn = false;
static volatile int  s_sdState = 0;          // 0 off / not tried, 1 mounted, -1 no card
static volatile uint32_t s_seq = 0;          // changes with every new event (window refresh)

// ------------------------------------------------------------ storage task
static void sd_try() {
  if (!s_sdOn || s_sdState != 0) return;
  health_task_stage(HT_CAM, "sd mount");
  // 1-bit mode on slot 0 (IOMUX pins of the Tab5 card slot)
  if (SD_MMC.begin("/sdcard", true)) {
    s_sdState = 1;
    SD_MMC.mkdir("/tab5");
    SD_MMC.mkdir("/tab5/photos");
    Serial.printf("[EV] SD card %.1f GB\n", SD_MMC.cardSize() / 1e9);
  } else {
    s_sdState = -1;
    Serial.println("[EV] no SD card");
  }
}

static void ev_task(void*) {
  EvRec r;
  for (;;) {
    if (xQueueReceive(s_q, &r, pdMS_TO_TICKS(5000)) != pdTRUE) { sd_try(); continue; }
    sd_try();
    char line[140];
    int n = snprintf(line, sizeof(line), "%lu|%u|%s\n", (unsigned long)r.t, r.cat, r.text);
    if (s_fsOk) {
      File f = LittleFS.open(LOG_FILE, FILE_APPEND);
      if (f) {
        f.write((const uint8_t*)line, n);
        size_t sz = f.size();
        f.close();
        if (sz > LOG_MAX) { LittleFS.remove(LOG_OLD); LittleFS.rename(LOG_FILE, LOG_OLD); }
      }
    }
    if (s_sdState == 1) {
      File f = SD_MMC.open("/tab5/events.csv", FILE_APPEND);
      if (f) {
        char d[24] = "";
        time_t t = r.t; struct tm lt;
        if (t > 1700000000) { localtime_r(&t, &lt); strftime(d, sizeof(d), "%Y-%m-%d %H:%M:%S", &lt); }
        f.printf("%s;%u;%s\n", d, r.cat, r.text);
        f.close();
      } else {
        s_sdState = -1;                               // card removed
      }
    }
  }
}

// Last events of the file into the RAM ring (start-up)
static void load_tail() {
  File f = LittleFS.open(LOG_FILE, FILE_READ);
  if (!f) return;
  size_t sz = f.size();
  const size_t want = 24 * 1024;
  if (sz > want) { f.seek(sz - want); f.readStringUntil('\n'); }   // skip a cut line
  while (f.available()) {
    String l = f.readStringUntil('\n');
    int a = l.indexOf('|'), b = l.indexOf('|', a + 1);
    if (a < 0 || b < 0) continue;
    EvRec& r = s_ring[s_head];
    r.t = (uint32_t)l.substring(0, a).toInt();
    r.cat = (uint8_t)l.substring(a + 1, b).toInt();
    strlcpy(r.text, l.substring(b + 1).c_str(), sizeof(r.text));
    s_head = (s_head + 1) % RING_N;
    if (s_count < RING_N) s_count++;
  }
  f.close();
}

void events_begin() {
  s_prefs.begin("events", false);
  s_sdOn = s_prefs.getBool("sd", false);
  s_ring = (EvRec*)heap_caps_calloc(RING_N, sizeof(EvRec), MALLOC_CAP_SPIRAM);
  s_mtx = xSemaphoreCreateMutex();
  s_q = xQueueCreate(16, sizeof(EvRec));
  s_fsOk = LittleFS.begin(true);                     // formats an empty partition once
  if (s_fsOk) {
    LittleFS.mkdir(PHOTO_DIR);
    if (s_ring) load_tail();
    Serial.printf("[EV] flash log: %u KB used of %u KB, %d events loaded\n",
                  (unsigned)(LittleFS.usedBytes() / 1024), (unsigned)(LittleFS.totalBytes() / 1024), s_count);
  } else {
    Serial.println("[EV] LittleFS not available - partition table needs a data partition named \"spiffs\"");
  }
  xTaskCreatePinnedToCore(ev_task, "events", 4096, nullptr, 1, nullptr, 0);
}

// JSON string escape for the web page
static void json_esc(String& o, const char* s) {
  for (; *s; s++) {
    char c = *s;
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 0x20) o += ' ';
    else o += c;
  }
}

void events_json(String& out, int max) {
  out = "[";
  if (s_ring && s_mtx && xSemaphoreTake(s_mtx, pdMS_TO_TICKS(200)) == pdTRUE) {
    for (int k = 0; k < s_count && k < max; k++) {
      const EvRec& r = s_ring[(s_head - 1 - k + RING_N) % RING_N];
      char d[24] = "--.-- --:--";
      if (r.t) { time_t t = r.t; struct tm lt; localtime_r(&t, &lt); strftime(d, sizeof(d), "%d.%m %H:%M", &lt); }
      if (k) out += ',';
      out += "{\"t\":\""; out += d; out += "\",\"c\":"; out += (int)(r.cat < EV_CAT_COUNT ? r.cat : EV_SYSTEM);
      out += ",\"x\":\""; json_esc(out, r.text); out += "\"}";
    }
    xSemaphoreGive(s_mtx);
  }
  out += "]";
}

void event_log(EvCat cat, const char* fmt, ...) {
  if (!s_ring || !s_q) return;
  EvRec r;
  time_t now = time(nullptr);
  r.t = now > 1700000000 ? (uint32_t)now : 0;
  r.cat = cat;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(r.text, sizeof(r.text), fmt, ap);
  va_end(ap);
  for (char* p = r.text; *p; p++) if (*p == '\n' || *p == '|') *p = ' ';
  if (xSemaphoreTake(s_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
    s_ring[s_head] = r;
    s_head = (s_head + 1) % RING_N;
    if (s_count < RING_N) s_count++;
    s_seq = s_seq + 1;
    xSemaphoreGive(s_mtx);
  }
  xQueueSend(s_q, &r, 0);
}

bool events_sd_enabled() { return s_sdOn; }
void events_set_sd_enabled(bool on) {
  s_sdOn = on;
  s_prefs.putBool("sd", on);
  if (on && s_sdState < 0) s_sdState = 0;            // try again
}
void events_sd_status(char* buf, size_t n) {
  if (!s_sdOn) snprintf(buf, n, "%s", tr(S_OFF));
  else if (s_sdState == 1) snprintf(buf, n, "%s  %.1f GB", tr(S_EV_SD_OK), SD_MMC.cardSize() / 1e9);
  else if (s_sdState < 0) snprintf(buf, n, "%s", tr(S_EV_SD_NONE));
  else snprintf(buf, n, "...");
}

// ------------------------------------------------------------ photos (camera task)
bool events_save_photo(const uint8_t* jpg, size_t len, const char* caption) {
  if (!s_fsOk) return false;
  time_t now = time(nullptr);
  char path[40];
  snprintf(path, sizeof(path), PHOTO_DIR "/%lu.jpg", (unsigned long)(now > 1700000000 ? now : millis() / 1000));
  // keep PHOTO_MAX photos: remove the oldest (smallest number)
  for (;;) {
    File d = LittleFS.open(PHOTO_DIR);
    if (!d) break;
    int cnt = 0;
    unsigned long oldest = 0xFFFFFFFF;
    String oldName;
    for (File f = d.openNextFile(); f; f = d.openNextFile()) {
      cnt++;
      unsigned long v = strtoul(f.name(), nullptr, 10);
      if (v < oldest) { oldest = v; oldName = f.name(); }
      f.close();
    }
    d.close();
    bool tight = LittleFS.totalBytes() - LittleFS.usedBytes() < len + 64 * 1024;
    if ((cnt < PHOTO_MAX && !tight) || !cnt) break;
    LittleFS.remove(String(PHOTO_DIR "/") + oldName);
  }
  File f = LittleFS.open(path, FILE_WRITE);
  if (!f) return false;
  size_t w = f.write(jpg, len);
  f.close();
  if (s_sdState == 1) {
    char sp[64];
    snprintf(sp, sizeof(sp), "/tab5/photos/%lu.jpg", (unsigned long)(now > 1700000000 ? now : 0));
    File g = SD_MMC.open(sp, FILE_WRITE);
    if (g) { g.write(jpg, len); g.close(); }
  }
  event_log(EV_CAMERA, "%s", caption ? caption : "Photo");
  return w == len;
}

// ============================================================ WINDOW
static const char* const CAT_ICON[EV_CAT_COUNT] = {LV_SYMBOL_WARNING, "\xC2\xB0", LV_SYMBOL_CHARGE,
                                                   LV_SYMBOL_SETTINGS, LV_SYMBOL_IMAGE, LV_SYMBOL_WIFI};
static const uint32_t CAT_COL[EV_CAT_COUNT] = {0xFF453A, 0xFF8A50, 0xFFD60A, 0xA0A0A8, 0x5AC8FA, 0x34C759};

static struct {
  lv_obj_t *bg, *tabBtn[2], *page[2], *filt[5], *list, *plist, *viewer;
  uint8_t* img;                                       // decoded photo (RGB565)
  lv_image_dsc_t dsc;
  int filter;                                         // -1 all, else filter index
  uint32_t seq;
} H;

static lv_obj_t* hpill(lv_obj_t* parent, const char* txt, lv_event_cb_t cb, void* ud) {
  lv_obj_t* b = lv_obj_create(parent);
  lv_obj_remove_style_all(b);
  lv_obj_set_size(b, LV_SIZE_CONTENT, 56);
  lv_obj_set_style_pad_hor(b, 22, 0);
  lv_obj_set_style_radius(b, 28, 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(b, C_TILE2, 0);
  lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t* l = ui_label(b, txt, FONT_24, C_TEXT);
  lv_obj_center(l);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
  return b;
}

static void hsel(lv_obj_t* b, bool sel) {
  lv_obj_set_style_bg_color(b, sel ? C_ORANGE : C_TILE2, 0);
  lv_obj_set_style_text_color(lv_obj_get_child(b, 0), sel ? ui_col(0x000000) : C_TEXT, 0);
}

static bool cat_match(uint8_t c, int f) {
  switch (f) {
    case 0: return true;
    case 1: return c == EV_ALARM || c == EV_CAMERA;
    case 2: return c == EV_HVAC;
    case 3: return c == EV_POWER;
    default: return c == EV_SYSTEM || c == EV_NET;
  }
}

static void fill_list() {
  if (!H.list) return;
  lv_obj_clean(H.list);
  if (xSemaphoreTake(s_mtx, pdMS_TO_TICKS(100)) != pdTRUE) return;
  int shown = 0;
  for (int k = 0; k < s_count && shown < 120; k++) {
    const EvRec& r = s_ring[(s_head - 1 - k + RING_N) % RING_N];
    if (!cat_match(r.cat, H.filter)) continue;
    lv_obj_t* row = lv_obj_create(H.list);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 12, 0);
    lv_obj_set_style_pad_ver(row, 6, 0);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    char d[24] = "--.-- --:--";
    if (r.t) { time_t t = r.t; struct tm lt; localtime_r(&t, &lt); strftime(d, sizeof(d), "%d.%m %H:%M", &lt); }
    lv_obj_t* dl = ui_label(row, d, FONT_20, C_TEXT2);
    lv_obj_set_width(dl, 150);
    uint8_t c = r.cat < EV_CAT_COUNT ? r.cat : EV_SYSTEM;
    ui_label(row, CAT_ICON[c], FONT_24, ui_col(CAT_COL[c]));
    lv_obj_t* tl = ui_label(row, r.text, FONT_20, C_TEXT);
    lv_obj_set_flex_grow(tl, 1);
    lv_label_set_long_mode(tl, LV_LABEL_LONG_WRAP);
    shown++;
  }
  xSemaphoreGive(s_mtx);
  if (!shown) ui_label(H.list, tr(S_EV_EMPTY), FONT_24, C_TEXT2);
  H.seq = s_seq;
}

static void filt_cb(lv_event_t* e) {
  H.filter = (int)(intptr_t)lv_event_get_user_data(e);
  for (int k = 0; k < 5; k++) hsel(H.filt[k], k == H.filter);
  fill_list();
}

// ---- photo viewer (hardware JPEG decoder)
static void viewer_close(lv_event_t*) {
  if (H.viewer) { lv_obj_delete(H.viewer); H.viewer = nullptr; }
  if (H.img) { free(H.img); H.img = nullptr; }
}

// Hardware JPEG decoder of the P4 -> RGB565 (little endian), size rounded up
// to 16. The result is allocated with jpeg_alloc_decoder_mem(): free() it.
uint8_t* jpeg_decode_rgb565(const uint8_t* jpg, size_t len, uint32_t* w_out, uint32_t* h_out) {
  jpeg_decode_memory_alloc_cfg_t ic = {};
  ic.buffer_direction = JPEG_DEC_ALLOC_INPUT_BUFFER;
  size_t inCap = 0;
  uint8_t* in = (uint8_t*)jpeg_alloc_decoder_mem(len, &ic, &inCap);
  if (!in) return nullptr;
  memcpy(in, jpg, len);
  jpeg_decode_picture_info_t info;
  if (jpeg_decoder_get_info(in, len, &info) != ESP_OK || !info.width || !info.height) { free(in); return nullptr; }
  uint32_t w = (info.width + 15) & ~15u, h = (info.height + 15) & ~15u;
  jpeg_decode_memory_alloc_cfg_t oc = {};
  oc.buffer_direction = JPEG_DEC_ALLOC_OUTPUT_BUFFER;
  size_t outCap = 0;
  uint8_t* out = (uint8_t*)jpeg_alloc_decoder_mem(w * h * 2, &oc, &outCap);
  if (!out) { free(in); return nullptr; }
  static jpeg_decoder_handle_t dec = nullptr;          // one engine, kept
  static SemaphoreHandle_t lock = xSemaphoreCreateMutex();
  bool ok = false;
  if (xSemaphoreTake(lock, pdMS_TO_TICKS(2000)) == pdTRUE) {
    jpeg_decode_engine_cfg_t ec = {};
    ec.timeout_ms = 200;
    if (!dec) jpeg_new_decoder_engine(&ec, &dec);
    if (dec) {
      jpeg_decode_cfg_t dc = {};
      dc.output_format = JPEG_DECODE_OUT_FORMAT_RGB565;
      dc.rgb_order = JPEG_DEC_RGB_ELEMENT_ORDER_BGR;
      dc.conv_std = JPEG_YUV_RGB_CONV_STD_BT601;
      uint32_t outLen = 0;
      ok = jpeg_decoder_process(dec, &dc, in, len, out, outCap, &outLen) == ESP_OK;
    }
    xSemaphoreGive(lock);
  }
  free(in);
  if (!ok) { free(out); Serial.println("[EV] JPEG decode failed"); return nullptr; }
  *w_out = w; *h_out = h;
  return out;
}

static void photo_open(const char* name) {
  String path = String(PHOTO_DIR "/") + name;
  File f = LittleFS.open(path, FILE_READ);
  if (!f) return;
  size_t len = f.size();
  uint8_t* buf = (uint8_t*)heap_caps_malloc(len, MALLOC_CAP_SPIRAM);
  if (!buf) { f.close(); return; }
  f.read(buf, len);
  f.close();
  uint32_t w = 0, h = 0;
  uint8_t* out = jpeg_decode_rgb565(buf, len, &w, &h);
  free(buf);
  if (!out) return;
  viewer_close(nullptr);
  H.img = out;
  static uint8_t gen = 0;                             // alternate the descriptor: no stale image cache
  static lv_image_dsc_t dscs[2];
  gen ^= 1;
  lv_image_dsc_t& D = dscs[gen];
  memset(&D, 0, sizeof(D));
  D.header.magic = LV_IMAGE_HEADER_MAGIC;
  D.header.cf = LV_COLOR_FORMAT_RGB565;
  D.header.w = w;
  D.header.h = h;
  D.header.stride = w * 2;
  D.data = out;
  D.data_size = w * h * 2;

  H.viewer = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(H.viewer);
  lv_obj_set_size(H.viewer, ui_scr_w(), ui_scr_h());
  lv_obj_set_style_bg_opa(H.viewer, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(H.viewer, ui_col(0x000000), 0);
  lv_obj_add_flag(H.viewer, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(H.viewer, viewer_close, LV_EVENT_CLICKED, nullptr);   // tap = close
  lv_obj_t* im = lv_image_create(H.viewer);
  lv_image_set_src(im, &D);
  float sx = (float)ui_scr_w() / w, sy = (float)ui_scr_h() / h;
  float sc = sx < sy ? sx : sy;
  lv_image_set_scale(im, (uint32_t)(sc * 256));
  lv_obj_center(im);
  lv_obj_t* hint = ui_label(H.viewer, tr(S_EV_TAP_CLOSE), FONT_20, ui_col(0xFFFFFF));
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -12);
}

static void photo_cb(lv_event_t* e) {
  const char* n = (const char*)lv_event_get_user_data(e);
  if (n) photo_open(n);
}

static void photo_free_cb(lv_event_t* e) { free(lv_event_get_user_data(e)); }

static void fill_photos() {
  if (!H.plist) return;
  lv_obj_clean(H.plist);
  int shown = 0;
  if (s_fsOk) {
    // newest first: collect the numbers
    unsigned long v[PHOTO_MAX * 2];
    int n = 0;
    File d = LittleFS.open(PHOTO_DIR);
    if (d) {
      for (File f = d.openNextFile(); f && n < (int)(sizeof(v) / sizeof(v[0])); f = d.openNextFile()) {
        v[n++] = strtoul(f.name(), nullptr, 10);
        f.close();
      }
      d.close();
    }
    for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) if (v[j] > v[i]) { unsigned long t = v[i]; v[i] = v[j]; v[j] = t; }
    for (int i = 0; i < n; i++) {
      char d2[32] = "?";
      if (v[i] > 1700000000) { time_t t = v[i]; struct tm lt; localtime_r(&t, &lt); strftime(d2, sizeof(d2), "%d.%m.%Y  %H:%M:%S", &lt); }
      char txt[64];
      snprintf(txt, sizeof(txt), LV_SYMBOL_IMAGE "   %s", d2);
      char* name = (char*)malloc(24);
      snprintf(name, 24, "%lu.jpg", v[i]);
      lv_obj_t* b = hpill(H.plist, txt, photo_cb, name);
      lv_obj_set_width(b, LV_PCT(100));
      lv_obj_add_event_cb(b, photo_free_cb, LV_EVENT_DELETE, name);
      shown++;
    }
  }
  if (!shown) ui_label(H.plist, tr(S_EV_NO_PHOTOS), FONT_24, C_TEXT2);
}

static void htab(int t) {
  for (int k = 0; k < 2; k++) {
    hsel(H.tabBtn[k], k == t);
    if (k == t) lv_obj_remove_flag(H.page[k], LV_OBJ_FLAG_HIDDEN);
    else        lv_obj_add_flag(H.page[k], LV_OBJ_FLAG_HIDDEN);
  }
  if (t == 0) fill_list(); else fill_photos();
}
static void htab_cb(lv_event_t* e) { htab((int)(intptr_t)lv_event_get_user_data(e)); }

static void hclose_cb(lv_event_t*) {
  viewer_close(nullptr);
  if (H.bg) lv_obj_delete_async(H.bg);
  memset(&H, 0, sizeof(H));
}

static void refresh_timer(lv_timer_t* t) {
  if (!H.bg) { lv_timer_delete(t); return; }
  if (H.list && !lv_obj_has_flag(H.page[0], LV_OBJ_FLAG_HIDDEN) && H.seq != s_seq) fill_list();
}

void events_open() {
  if (H.bg) return;
  const bool port = ui_portrait();
  H.bg = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(H.bg);
  lv_obj_set_size(H.bg, ui_scr_w(), ui_scr_h());
  lv_obj_set_style_bg_opa(H.bg, LV_OPA_70, 0);
  lv_obj_set_style_bg_color(H.bg, ui_col(0x000000), 0);
  lv_obj_add_flag(H.bg, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_remove_flag(H.bg, LV_OBJ_FLAG_SCROLLABLE);

  const int pw = port ? 696 : 1200, ph = port ? 1180 : 680;
  lv_obj_t* p = lv_obj_create(H.bg);
  lv_obj_remove_style_all(p);
  lv_obj_set_size(p, pw, ph);
  lv_obj_center(p);
  lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(p, C_TILE, 0);
  lv_obj_set_style_radius(p, 28, 0);
  lv_obj_set_style_pad_all(p, 24, 0);
  lv_obj_set_style_pad_row(p, 10, 0);
  lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN);
  lv_obj_remove_flag(p, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* r = lv_obj_create(p);
  lv_obj_remove_style_all(r);
  lv_obj_set_size(r, LV_PCT(100), 64);
  lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(r, 12, 0);
  lv_obj_t* t = ui_label(r, tr(S_EV_TITLE), FONT_28, C_TEXT);
  lv_obj_set_flex_grow(t, 1);
  H.tabBtn[0] = hpill(r, tr(S_EV_TAB_EVENTS), htab_cb, (void*)0);
  H.tabBtn[1] = hpill(r, tr(S_EV_TAB_PHOTOS), htab_cb, (void*)1);
  lv_obj_t* x = ui_icon_circle(r, LV_SYMBOL_CLOSE, 60, C_TILE2, C_TEXT);
  lv_obj_add_flag(x, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(x, 12);
  lv_obj_add_event_cb(x, hclose_cb, LV_EVENT_CLICKED, nullptr);

  // events page: filters + list
  H.page[0] = lv_obj_create(p);
  lv_obj_remove_style_all(H.page[0]);
  lv_obj_set_width(H.page[0], LV_PCT(100));
  lv_obj_set_flex_grow(H.page[0], 1);
  lv_obj_set_flex_flow(H.page[0], LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(H.page[0], 8, 0);
  lv_obj_remove_flag(H.page[0], LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t* fr = lv_obj_create(H.page[0]);
  lv_obj_remove_style_all(fr);
  lv_obj_set_size(fr, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(fr, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_style_pad_column(fr, 10, 0);
  lv_obj_set_style_pad_row(fr, 8, 0);
  const StrId fn[5] = {S_EV_ALL, S_ALARM, S_EV_CLIMATE, S_EV_POWER, S_EV_SYSTEM};
  for (int k = 0; k < 5; k++) H.filt[k] = hpill(fr, tr(fn[k]), filt_cb, (void*)(intptr_t)k);
  H.list = lv_obj_create(H.page[0]);
  lv_obj_remove_style_all(H.list);
  lv_obj_set_width(H.list, LV_PCT(100));
  lv_obj_set_flex_grow(H.list, 1);
  lv_obj_set_flex_flow(H.list, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_scroll_dir(H.list, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(H.list, LV_SCROLLBAR_MODE_ACTIVE);

  // photos page
  H.page[1] = lv_obj_create(p);
  lv_obj_remove_style_all(H.page[1]);
  lv_obj_set_width(H.page[1], LV_PCT(100));
  lv_obj_set_flex_grow(H.page[1], 1);
  lv_obj_set_flex_flow(H.page[1], LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(H.page[1], 8, 0);
  lv_obj_set_scroll_dir(H.page[1], LV_DIR_VER);
  H.plist = H.page[1];

  H.filter = 0;
  for (int k = 0; k < 5; k++) hsel(H.filt[k], k == 0);
  htab(0);
  lv_timer_create(refresh_timer, 2000, nullptr);
}
