// ============================================================================
//  smart.cpp  -  Smart HVAC functions (see smart.h)
// ============================================================================
#include <Arduino.h>
#include <Preferences.h>
#include <math.h>
#include <time.h>
#include "smart.h"
#include "ui.h"                // ui_label(), colours, tr()
#include "hvac.h"
#include "app_data.h"          // g_data.indoor_temp, hvac_setpoint
#include "udp_th.h"            // g_outdoor
#include "weather.h"           // night forecast
#include "aq.h"                // eCO2
#include "sysinfo.h"           // HVAC run time of the month
#include "settings.h"          // temperature unit
#include "telegram.h"
#include "events.h"         // event log

// ------------------------------------------------------------ configuration (NVS "smart")
#define CFG_VER       1
#define NPOINT        4
struct SchedPoint { uint16_t min; uint8_t t2; uint8_t on; };      // minute of day, °C x 2
struct SmartCfg {
  uint8_t    ver;
  uint8_t    schedOn, preheatOn, windowOn, co2On;
  SchedPoint p[2][NPOINT];                 // [0] Mon-Fri, [1] Sat-Sun
  uint16_t   heatW, coolW;                 // power of the device (W)
  uint16_t   price100;                     // price per kWh x 100
};
struct MonthUse { uint32_t month, heat_s, cool_s; };

static Preferences s_prefs;
static SmartCfg    C;
static MonthUse    s_hist[12];
static float       s_rate = 0.10f;          // °C / min while heating
static bool        s_cfgDirty = false, s_histDirty = false, s_rateDirty = false;
static uint32_t    s_cfgDirtyMs = 0;

static void cfg_defaults() {
  memset(&C, 0, sizeof(C));
  C.ver = CFG_VER;
  C.schedOn = 0; C.preheatOn = 1; C.windowOn = 1; C.co2On = 1;
  const SchedPoint wd[NPOINT] = {{6 * 60 + 30, 42, 1}, {8 * 60 + 30, 36, 1}, {17 * 60, 42, 1}, {23 * 60, 36, 1}};
  const SchedPoint we[NPOINT] = {{8 * 60, 42, 1}, {23 * 60 + 30, 36, 1}, {12 * 60, 42, 0}, {15 * 60, 42, 0}};
  memcpy(C.p[0], wd, sizeof(wd));
  memcpy(C.p[1], we, sizeof(we));
  C.heatW = 2000; C.coolW = 1200; C.price100 = 300;
}

static void cfg_changed() { s_cfgDirty = true; s_cfgDirtyMs = millis(); }

float smart_heat_rate() { return s_rate; }

void smart_begin() {
  s_prefs.begin("smart", false);
  if (s_prefs.getBytes("cfg", &C, sizeof(C)) != sizeof(C) || C.ver != CFG_VER) cfg_defaults();
  if (s_prefs.getBytes("hist", s_hist, sizeof(s_hist)) != sizeof(s_hist)) memset(s_hist, 0, sizeof(s_hist));
  s_rate = s_prefs.getFloat("rate", 0.10f);
  if (!(s_rate >= 0.01f && s_rate <= 1.0f)) s_rate = 0.10f;
}

// ------------------------------------------------------------ helpers
static bool local_now(struct tm& lt) {
  time_t now = time(nullptr);
  if (now < 1700000000) return false;
  localtime_r(&now, &lt);
  return true;
}

static void fmt_t(char* b, size_t n, float c) {
  float v = settings_fahrenheit() ? c * 9.0f / 5.0f + 32.0f : c;
  snprintf(b, n, "%.1f %s", v, settings_temp_unit());
}

// ------------------------------------------------------------ energy history
static void energy_update() {
  const HvacRuntime& rt = sysinfo_hvac_runtime();
  if (!rt.month) return;
  int idx = -1, oldest = 0;
  for (int i = 0; i < 12; i++) {
    if (s_hist[i].month == rt.month) { idx = i; break; }
    if (s_hist[i].month < s_hist[oldest].month) oldest = i;
  }
  if (idx < 0) { idx = oldest; s_hist[idx].month = rt.month; }
  if (s_hist[idx].heat_s != rt.heat_s || s_hist[idx].cool_s != rt.cool_s) {
    s_hist[idx].heat_s = rt.heat_s;
    s_hist[idx].cool_s = rt.cool_s;
    s_histDirty = true;
  }
}

static float kwh(const MonthUse& m) {
  return m.heat_s / 3600.0f * C.heatW / 1000.0f + m.cool_s / 3600.0f * C.coolW / 1000.0f;
}

static const MonthUse* month_entry(int back) {       // 0 = this month, 1 = last month ...
  const HvacRuntime& rt = sysinfo_hvac_runtime();
  if (!rt.month) return nullptr;
  int y = rt.month / 100, m = rt.month % 100 - back;
  while (m < 1) { m += 12; y--; }
  uint32_t want = y * 100 + m;
  for (int i = 0; i < 12; i++) if (s_hist[i].month == want) return &s_hist[i];
  return nullptr;
}

// ------------------------------------------------------------ schedule
// Event = an active schedule time. Key = day number * 1440 + minute.
struct SchedEvent { long key; int min; float t; bool ok; };

static SchedEvent find_event(const struct tm& lt, bool next) {
  SchedEvent best = {0, 0, 0, false};
  long day = (long)(mktime((struct tm*)&lt) / 86400);       // only for unique keys
  int nowMin = lt.tm_hour * 60 + lt.tm_min;
  for (int d = next ? 0 : -1; next ? d <= 1 : d >= -1; d += next ? 1 : -1) {
    int wday = (lt.tm_wday + d + 7) % 7;
    int prof = (wday == 0 || wday == 6) ? 1 : 0;
    for (int i = 0; i < NPOINT; i++) {
      const SchedPoint& p = C.p[prof][i];
      if (!p.on) continue;
      long rel = d * 1440L + p.min;                          // minutes from today 00:00
      if (next ? rel <= nowMin : rel > nowMin) continue;
      if (!best.ok || (next ? rel < best.min : rel > best.min)) {
        best.ok = true; best.min = (int)rel; best.t = p.t2 / 2.0f; best.key = day * 1440L + rel;
      }
    }
    if (best.ok) break;
  }
  return best;
}

static long  s_lastEvent = -1;              // schedule time applied last
static long  s_preheatKey = -1;            // schedule time reached early by the pre-heating

static float night_factor() {
  // colder outside -> longer pre-heating (1.0 .. 2.0)
  float out = g_outdoor.temp;
  float f = 1.0f;
  if (!isnan(out)) f += constrain((15.0f - out) / 25.0f, 0.0f, 0.6f);
  WeatherData w;
  if (weather_get(w) && w.valid && w.ndays > 0 && w.days[0].tmin < 0.0f) f += 0.2f;   // frost tonight
  return constrain(f, 1.0f, 2.0f);
}

static void schedule_tick() {
  if (!C.schedOn || !hvac_power()) return;
  int mode = hvac_mode();
  if (mode > 2) return;                                      // Dry / Fan: no temperature target
  struct tm lt;
  if (!local_now(lt)) return;
  SchedEvent cur = find_event(lt, false);
  if (cur.ok && cur.key != s_lastEvent) {
    if (cur.key != s_preheatKey) {                            // not already set by the pre-heating
      hvac_apply_setpoint(cur.t);
      event_log(EV_HVAC, "%s %02d:%02d -> %.1f", tr(S_SM_TAB_SCHED), ((cur.min % 1440) + 1440) % 1440 / 60,
                ((cur.min % 1440) + 1440) % 1440 % 60, cur.t);
      Serial.printf("[SMART] schedule %02d:%02d -> %.1f C\n", ((cur.min % 1440) + 1440) % 1440 / 60,
                    ((cur.min % 1440) + 1440) % 1440 % 60, cur.t);
    }
    s_lastEvent = cur.key;
  }
  // Learned pre-heating of the next warmer period (Heat / Auto)
  if (!C.preheatOn || mode == 2) return;
  SchedEvent nx = find_event(lt, true);
  if (!nx.ok || nx.key == s_preheatKey) return;
  float in = g_data.indoor_temp;
  if (isnan(in) || !hvac_sensor_ok()) return;
  if (nx.t <= g_data.hvac_setpoint + 0.1f || nx.t <= in + 0.3f) return;
  float lead = (nx.t - in) / s_rate * night_factor();
  if (lead > 180) lead = 180;
  int nowMin = lt.tm_hour * 60 + lt.tm_min;
  if (nx.min - nowMin <= (int)lead) {
    hvac_apply_setpoint(nx.t);
    s_preheatKey = nx.key;
    char t[24], when[8], b[160];
    fmt_t(t, sizeof(t), nx.t);
    snprintf(when, sizeof(when), "%02d:%02d", (nx.min % 1440) / 60, nx.min % 60);
    snprintf(b, sizeof(b), tr(S_NT_PREHEAT), t, when);
    Serial.printf("[SMART] %s (lead %.0f min)\n", b, lead);
    event_log(EV_HVAC, "%s", b);
    hvac_toast(b);
  }
}

// ------------------------------------------------------------ learning the heat-up rate
static void learn_tick(uint32_t now) {
  static bool heating = false;
  static uint32_t since = 0, lastSample = 0;
  static float lastT = NAN;
  bool h = hvac_heating() && hvac_sensor_ok() && !isnan(g_data.indoor_temp);
  if (!h) { heating = false; return; }
  if (!heating) { heating = true; since = now; lastSample = 0; lastT = NAN; return; }
  if (now - since < 5 * 60000UL) return;                     // the heater needs a few minutes
  if (lastSample && now - lastSample < 5 * 60000UL) return;
  float t = g_data.indoor_temp;
  if (!isnan(lastT) && lastSample) {
    float r = (t - lastT) / ((now - lastSample) / 60000.0f);
    if (r > 0.005f && r < 1.0f) {
      s_rate = s_rate * 0.7f + r * 0.3f;
      s_rateDirty = true;
      Serial.printf("[SMART] heat-up %.3f C/min -> learned %.3f\n", r, s_rate);
    }
  }
  lastT = t;
  lastSample = now;
}

// ------------------------------------------------------------ window open
static void window_tick(uint32_t now) {
  static float ring[8];
  static int n = 0, pos = 0;
  static uint32_t lastSample = 0, lastAlarm = 0, runSince = 0;
  static bool wasRunning = false;
  bool run = (hvac_heating() || hvac_cooling()) && hvac_sensor_ok();
  if (run && !wasRunning) runSince = now;
  wasRunning = run;
  if (now - lastSample < 30000UL) return;
  lastSample = now;
  float t = g_data.indoor_temp;
  if (isnan(t) || !hvac_sensor_ok()) { n = 0; return; }
  ring[pos] = t; pos = (pos + 1) % 8; if (n < 8) n++;
  if (!C.windowOn || !run || now - runSince < 3 * 60000UL) return;
  if (lastAlarm && now - lastAlarm < 30 * 60000UL) return;
  if (n < 7) return;
  float mx = -100, mn = 100;
  for (int i = 1; i <= 6; i++) {                             // the last 3 minutes
    float v = ring[(pos - 1 - i + 16) % 8];
    if (v > mx) mx = v;
    if (v < mn) mn = v;
  }
  bool open = hvac_heating() ? (mx - t >= 1.0f) : (t - mn >= 1.0f);
  if (!open) return;
  lastAlarm = now;
  hvac_pause(15 * 60000UL);
  Serial.println("[SMART] window open: pause 15 min");
  event_log(EV_HVAC, "%s", tr(S_NT_WINDOW));
  hvac_toast(tr(S_NT_WINDOW));
  char b[160];
  snprintf(b, sizeof(b), "\xF0\x9F\xAA\x9F %s", tr(S_NT_WINDOW));     // 🪟
  telegram_send_text(nullptr, b);
}

// ------------------------------------------------------------ fresh air (CO2)
static void co2_tick(uint32_t now) {
  static uint32_t lastCheck = 0, lastMsg = 0;
  static int high = 0;
  if (now - lastCheck < 30000UL) return;
  lastCheck = now;
  if (!C.co2On || !aq_has_values()) { high = 0; return; }
  uint16_t e = aq_get().eco2;
  if (e >= 1200) high++;
  else if (e < 1000) high = 0;
  if (high >= 10 && (!lastMsg || now - lastMsg > 3600000UL)) {
    lastMsg = now;
    char b[160];
    snprintf(b, sizeof(b), tr(S_NT_CO2), (unsigned)e);
    event_log(EV_HVAC, "%s", b);
    hvac_toast(b);
    char t[180];
    snprintf(t, sizeof(t), "\xF0\x9F\x8C\xAC %s", b);              // 🌬
    telegram_send_text(nullptr, t);
  }
}

// ------------------------------------------------------------ tick
static void smart_refresh_window();

void smart_tick() {
  uint32_t now = millis();
  static uint32_t lastE = 0, lastSched = 0, lastSave = 0;
  if (now - lastE >= 60000UL || !lastE) { lastE = now; energy_update(); }
  if (now - lastSched >= 10000UL || !lastSched) { lastSched = now; schedule_tick(); }
  learn_tick(now);
  window_tick(now);
  co2_tick(now);
  if (s_cfgDirty && now - s_cfgDirtyMs > 2000) { s_cfgDirty = false; s_prefs.putBytes("cfg", &C, sizeof(C)); }
  if (now - lastSave >= 600000UL) {
    lastSave = now;
    if (s_histDirty) { s_histDirty = false; s_prefs.putBytes("hist", s_hist, sizeof(s_hist)); }
    if (s_rateDirty) { s_rateDirty = false; s_prefs.putFloat("rate", s_rate); }
  }
  smart_refresh_window();
}

// ============================================================ WINDOW
static struct {
  lv_obj_t *bg, *tabBtn[3], *page[3];
  lv_obj_t *schedSw, *profBtn[2], *ptOn[NPOINT], *ptTime[NPOINT], *ptTemp[NPOINT], *schedInfo;
  lv_obj_t *eThis, *eLast, *chart, *eRow[3];
  lv_chart_series_t *serH, *serC;
  lv_obj_t *optSw[3];
  int tab, prof;
} W;

static void close_cb(lv_event_t*) {
  if (W.bg) { lv_obj_delete_async(W.bg); }
  memset(&W, 0, sizeof(W));
  if (s_cfgDirty) { s_cfgDirty = false; s_prefs.putBytes("cfg", &C, sizeof(C)); }
}

static lv_obj_t* pill(lv_obj_t* parent, const char* txt, lv_event_cb_t cb, void* ud, int w = 0) {
  lv_obj_t* b = lv_obj_create(parent);
  lv_obj_remove_style_all(b);
  lv_obj_set_size(b, w ? w : LV_SIZE_CONTENT, 56);
  lv_obj_set_style_pad_hor(b, w ? 0 : 18, 0);
  lv_obj_set_style_radius(b, 28, 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(b, C_TILE2, 0);
  lv_obj_set_style_bg_color(b, C_ORANGE, LV_STATE_PRESSED);
  lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(b, 6);
  lv_obj_t* l = ui_label(b, txt, FONT_24, C_TEXT);
  lv_obj_center(l);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
  return b;
}

static void set_pill_sel(lv_obj_t* b, bool sel) {
  lv_obj_set_style_bg_color(b, sel ? C_ORANGE : C_TILE2, 0);
  lv_obj_set_style_text_color(lv_obj_get_child(b, 0), sel ? ui_col(0x000000) : C_TEXT, 0);
}

static lv_obj_t* row(lv_obj_t* parent, int h) {
  lv_obj_t* r = lv_obj_create(parent);
  lv_obj_remove_style_all(r);
  lv_obj_set_size(r, LV_PCT(100), h);
  lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(r, 12, 0);
  lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLLABLE);
  return r;
}

static lv_obj_t* make_switch(lv_obj_t* parent, bool on, lv_event_cb_t cb, void* ud) {
  lv_obj_t* sw = lv_switch_create(parent);
  lv_obj_set_size(sw, 100, 54);
  lv_obj_set_style_bg_color(sw, ui_col(0x3A3A40), LV_PART_MAIN);
  lv_obj_set_style_bg_color(sw, C_GREEN, (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_CHECKED);
  if (on) lv_obj_add_state(sw, LV_STATE_CHECKED);
  lv_obj_add_event_cb(sw, cb, LV_EVENT_VALUE_CHANGED, ud);
  return sw;
}

static lv_obj_t* text_col(lv_obj_t* r, const char* title, const char* sub) {
  lv_obj_t* c = lv_obj_create(r);
  lv_obj_remove_style_all(c);
  lv_obj_set_flex_grow(c, 1);
  lv_obj_set_height(c, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(c, 2, 0);
  ui_label(c, title, FONT_24, C_TEXT);
  if (sub) {
    lv_obj_t* s = ui_label(c, sub, FONT_16, C_TEXT2);
    lv_obj_set_width(s, LV_PCT(100));
    lv_label_set_long_mode(s, LV_LABEL_LONG_WRAP);
  }
  return c;
}

// ---- schedule page
static void sched_show();
static void sched_sw_cb(lv_event_t* e) {
  C.schedOn = lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED);
  s_lastEvent = -1;                                    // apply the current period at once
  cfg_changed();
}
static void prof_cb(lv_event_t* e) { W.prof = (int)(intptr_t)lv_event_get_user_data(e); sched_show(); }
static void pt_cb(lv_event_t* e) {
  int code = (int)(intptr_t)lv_event_get_user_data(e);     // point * 10 + action
  int i = code / 10, a = code % 10;
  SchedPoint& p = C.p[W.prof][i];
  switch (a) {
    case 0: p.on = !p.on; break;
    case 1: p.min = (p.min + 1440 - 15) % 1440; break;
    case 2: p.min = (p.min + 15) % 1440; break;
    case 3: if (p.t2 > 10) p.t2--; break;                  // 5.0 °C
    case 4: if (p.t2 < 60) p.t2++; break;                  // 30.0 °C
  }
  s_lastEvent = -1;
  cfg_changed();
  sched_show();
}

static void sched_show() {
  if (!W.bg) return;
  for (int k = 0; k < 2; k++) set_pill_sel(W.profBtn[k], W.prof == k);
  for (int i = 0; i < NPOINT; i++) {
    const SchedPoint& p = C.p[W.prof][i];
    set_pill_sel(W.ptOn[i], p.on);
    lv_label_set_text(lv_obj_get_child(W.ptOn[i], 0), p.on ? LV_SYMBOL_OK : LV_SYMBOL_CLOSE);
    lv_label_set_text_fmt(W.ptTime[i], "%02d:%02d", p.min / 60, p.min % 60);
    char t[24];
    fmt_t(t, sizeof(t), p.t2 / 2.0f);
    lv_label_set_text(W.ptTemp[i], t);
    lv_obj_set_style_text_color(W.ptTime[i], p.on ? C_TEXT : C_TEXT2, 0);
    lv_obj_set_style_text_color(W.ptTemp[i], p.on ? C_TEXT : C_TEXT2, 0);
  }
  char b[200];
  snprintf(b, sizeof(b), tr(S_SM_RATE), s_rate * 10.0f);
  struct tm lt;
  if (local_now(lt)) {
    SchedEvent nx = find_event(lt, true);
    if (nx.ok) {
      char t[24];
      fmt_t(t, sizeof(t), nx.t);
      char n[96];
      snprintf(n, sizeof(n), "\n%s %02d:%02d  %s", tr(S_SM_NEXT), (nx.min % 1440) / 60, nx.min % 60, t);
      strlcat(b, n, sizeof(b));
    }
  }
  lv_label_set_text(W.schedInfo, b);
}

static void build_sched(lv_obj_t* pg) {
  lv_obj_t* r = row(pg, 96);
  text_col(r, tr(S_SM_SCHED_ON), tr(S_SM_SCHED_SUB));
  W.schedSw = make_switch(r, C.schedOn, sched_sw_cb, nullptr);
  r = row(pg, 64);
  W.profBtn[0] = pill(r, tr(S_SM_WEEKDAYS), prof_cb, (void*)0, 200);
  W.profBtn[1] = pill(r, tr(S_SM_WEEKEND), prof_cb, (void*)1, 200);
  W.schedInfo = ui_label(r, "", FONT_20, C_TEXT2);          // learned speed, next time
  lv_obj_set_flex_grow(W.schedInfo, 1);
  lv_label_set_long_mode(W.schedInfo, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_align(W.schedInfo, LV_TEXT_ALIGN_RIGHT, 0);
  const bool port = ui_portrait();
  const int pb = port ? 54 : 64;                          // button size
  for (int i = 0; i < NPOINT; i++) {
    r = row(pg, 68);
    if (port) lv_obj_set_style_pad_column(r, 6, 0);
    W.ptOn[i] = pill(r, LV_SYMBOL_OK, pt_cb, (void*)(intptr_t)(i * 10 + 0), pb);
    lv_obj_set_style_pad_hor(W.ptOn[i], 0, 0);
    pill(r, LV_SYMBOL_MINUS, pt_cb, (void*)(intptr_t)(i * 10 + 1), pb);
    W.ptTime[i] = ui_label(r, "", port ? FONT_28 : FONT_32, C_TEXT);
    lv_obj_set_width(W.ptTime[i], port ? 96 : 110);
    lv_obj_set_style_text_align(W.ptTime[i], LV_TEXT_ALIGN_CENTER, 0);
    pill(r, LV_SYMBOL_PLUS, pt_cb, (void*)(intptr_t)(i * 10 + 2), pb);
    lv_obj_t* sp = lv_obj_create(r); lv_obj_remove_style_all(sp); lv_obj_set_size(sp, port ? 4 : 40, 1);
    pill(r, LV_SYMBOL_MINUS, pt_cb, (void*)(intptr_t)(i * 10 + 3), pb);
    W.ptTemp[i] = ui_label(r, "", port ? FONT_28 : FONT_32, C_TEXT);
    lv_obj_set_width(W.ptTemp[i], port ? 124 : 150);
    lv_obj_set_style_text_align(W.ptTemp[i], LV_TEXT_ALIGN_CENTER, 0);
    pill(r, LV_SYMBOL_PLUS, pt_cb, (void*)(intptr_t)(i * 10 + 4), pb);
  }
}

// ---- energy page
static void energy_show();
static void e_cb(lv_event_t* e) {
  int code = (int)(intptr_t)lv_event_get_user_data(e);
  switch (code) {
    case 0: if (C.heatW >= 200) C.heatW -= 100; break;
    case 1: if (C.heatW < 9900) C.heatW += 100; break;
    case 2: if (C.coolW >= 200) C.coolW -= 100; break;
    case 3: if (C.coolW < 9900) C.coolW += 100; break;
    case 4: if (C.price100 >= 10) C.price100 -= 5; break;
    case 5: if (C.price100 < 9995) C.price100 += 5; break;
  }
  cfg_changed();
  energy_show();
}

static void month_text(char* b, size_t n, StrId title, const MonthUse* m) {
  if (!m) { snprintf(b, n, "%s\n-", tr(title)); return; }
  float k = kwh(*m);
  snprintf(b, n, "%s\n%.1f kWh   ·   %.2f %s\n%s %lu h %lu min  ·  %s %lu h %lu min", tr(title), k,
           k * C.price100 / 100.0f, SMART_CURRENCY,
           tr(S_SM_HEAT), (unsigned long)(m->heat_s / 3600), (unsigned long)(m->heat_s / 60 % 60),
           tr(S_SM_COOL), (unsigned long)(m->cool_s / 3600), (unsigned long)(m->cool_s / 60 % 60));
}

static void energy_show() {
  if (!W.bg) return;
  char b[200];
  month_text(b, sizeof(b), S_SM_THIS_MONTH, month_entry(0));
  lv_label_set_text(W.eThis, b);
  const MonthUse* lm = month_entry(1);
  month_text(b, sizeof(b), S_SM_LAST_MONTH, lm);
  lv_label_set_text(W.eLast, b);
  lv_label_set_text_fmt(lv_obj_get_child(W.eRow[0], 1), "%u W", C.heatW);
  lv_label_set_text_fmt(lv_obj_get_child(W.eRow[1], 1), "%u W", C.coolW);
  snprintf(b, sizeof(b), "%.2f %s", C.price100 / 100.0f, SMART_CURRENCY);
  lv_label_set_text(lv_obj_get_child(W.eRow[2], 1), b);
  // chart: oldest month left
  int32_t mx = 1;
  for (int i = 0; i < 12; i++) {
    const MonthUse* m = month_entry(11 - i);
    float h = m ? m->heat_s / 3600.0f * C.heatW / 1000.0f : 0;
    float c = m ? m->cool_s / 3600.0f * C.coolW / 1000.0f : 0;
    lv_chart_set_value_by_id(W.chart, W.serH, i, (int32_t)lroundf(h));
    lv_chart_set_value_by_id(W.chart, W.serC, i, (int32_t)lroundf(c));
    if (h > mx) mx = (int32_t)h + 1;
    if (c > mx) mx = (int32_t)c + 1;
  }
  lv_chart_set_range(W.chart, LV_CHART_AXIS_PRIMARY_Y, 0, mx);
  lv_chart_refresh(W.chart);
}

static void build_energy(lv_obj_t* pg) {
  const bool port = ui_portrait();
  lv_obj_t* top = lv_obj_create(pg);
  lv_obj_remove_style_all(top);
  lv_obj_set_size(top, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(top, port ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(top, 24, 0);
  lv_obj_set_style_pad_row(top, 12, 0);
  W.eThis = ui_label(top, "", FONT_24, C_TEXT);
  W.eLast = ui_label(top, "", FONT_24, C_TEXT2);
  if (!port) { lv_obj_set_width(W.eThis, 520); lv_obj_set_width(W.eLast, 520); }

  ui_label(pg, tr(S_SM_CHART), FONT_20, C_TEXT2);
  W.chart = lv_chart_create(pg);
  lv_obj_set_size(W.chart, LV_PCT(100), port ? 260 : 140);
  lv_chart_set_type(W.chart, LV_CHART_TYPE_BAR);
  lv_chart_set_point_count(W.chart, 12);
  lv_chart_set_div_line_count(W.chart, 3, 0);
  lv_obj_set_style_bg_color(W.chart, C_TILE2, 0);
  lv_obj_set_style_border_width(W.chart, 0, 0);
  lv_obj_set_style_radius(W.chart, 16, 0);
  lv_obj_set_style_pad_column(W.chart, 2, LV_PART_ITEMS);
  lv_obj_set_style_pad_column(W.chart, 10, LV_PART_MAIN);
  W.serH = lv_chart_add_series(W.chart, ui_col(0xFF8A50), LV_CHART_AXIS_PRIMARY_Y);
  W.serC = lv_chart_add_series(W.chart, ui_col(0x4FC3F7), LV_CHART_AXIS_PRIMARY_Y);

  const StrId names[3] = {S_SM_HEAT_POWER, S_SM_COOL_POWER, S_SM_PRICE};
  for (int k = 0; k < 3; k++) {
    lv_obj_t* r = row(pg, 58);
    lv_obj_t* n = ui_label(r, tr(names[k]), FONT_24, C_TEXT);
    lv_obj_set_flex_grow(n, 1);
    lv_obj_t* v = ui_label(r, "", FONT_28, C_TEXT);
    lv_obj_set_width(v, 160);
    lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t* m = pill(r, LV_SYMBOL_MINUS, e_cb, (void*)(intptr_t)(k * 2), 64);
    pill(r, LV_SYMBOL_PLUS, e_cb, (void*)(intptr_t)(k * 2 + 1), 64);
    lv_obj_move_to_index(v, 1);                         // name, value, -, +
    lv_obj_move_to_index(m, 2);
    W.eRow[k] = r;
  }
}

// ---- options page
static void opt_cb(lv_event_t* e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e);
  bool on = lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED);
  if (k == 0) C.preheatOn = on; else if (k == 1) C.windowOn = on; else C.co2On = on;
  cfg_changed();
}

static void build_options(lv_obj_t* pg) {
  const StrId t[3] = {S_SM_PREHEAT, S_SM_WINDOW, S_SM_CO2};
  const StrId s[3] = {S_SM_PREHEAT_SUB, S_SM_WINDOW_SUB, S_SM_CO2_SUB};
  const bool v[3] = {(bool)C.preheatOn, (bool)C.windowOn, (bool)C.co2On};
  for (int k = 0; k < 3; k++) {
    lv_obj_t* r = row(pg, 100);
    text_col(r, tr(t[k]), tr(s[k]));
    W.optSw[k] = make_switch(r, v[k], opt_cb, (void*)(intptr_t)k);
  }
}

// ---- tabs
static void tab_show(int t) {
  W.tab = t;
  for (int k = 0; k < 3; k++) {
    set_pill_sel(W.tabBtn[k], k == t);
    if (k == t) lv_obj_remove_flag(W.page[k], LV_OBJ_FLAG_HIDDEN);
    else        lv_obj_add_flag(W.page[k], LV_OBJ_FLAG_HIDDEN);
  }
  if (t == 0) sched_show();
  if (t == 1) energy_show();
}
static void tab_cb(lv_event_t* e) { tab_show((int)(intptr_t)lv_event_get_user_data(e)); }

void smart_open() {
  if (W.bg) return;
  energy_update();
  const bool port = ui_portrait();
  W.bg = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(W.bg);
  lv_obj_set_size(W.bg, ui_scr_w(), ui_scr_h());
  lv_obj_set_style_bg_opa(W.bg, LV_OPA_70, 0);
  lv_obj_set_style_bg_color(W.bg, ui_col(0x000000), 0);
  lv_obj_add_flag(W.bg, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_remove_flag(W.bg, LV_OBJ_FLAG_SCROLLABLE);

  const int pw = port ? 696 : 1200, ph = port ? 1180 : 680;
  lv_obj_t* p = lv_obj_create(W.bg);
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

  lv_obj_t* r = row(p, 64);
  lv_obj_t* t = ui_label(r, tr(S_SM_TITLE), FONT_28, C_TEXT);
  lv_obj_set_flex_grow(t, 1);
  lv_obj_t* x = ui_icon_circle(r, LV_SYMBOL_CLOSE, 60, C_TILE2, C_TEXT);
  lv_obj_add_flag(x, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(x, 12);
  lv_obj_add_event_cb(x, close_cb, LV_EVENT_CLICKED, nullptr);

  r = row(p, 64);
  const StrId tabs[3] = {S_SM_TAB_SCHED, S_SM_TAB_ENERGY, S_SM_TAB_OPTIONS};
  for (int k = 0; k < 3; k++) W.tabBtn[k] = pill(r, tr(tabs[k]), tab_cb, (void*)(intptr_t)k, port ? 200 : 240);

  for (int k = 0; k < 3; k++) {
    lv_obj_t* pg = lv_obj_create(p);
    lv_obj_remove_style_all(pg);
    lv_obj_set_width(pg, LV_PCT(100));
    lv_obj_set_flex_grow(pg, 1);
    lv_obj_set_flex_flow(pg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(pg, 8, 0);
    lv_obj_set_scroll_dir(pg, LV_DIR_VER);
    W.page[k] = pg;
  }
  build_sched(W.page[0]);
  build_energy(W.page[1]);
  build_options(W.page[2]);
  tab_show(0);
}

void hvac_open_smart() { smart_open(); }

static void smart_refresh_window() {
  if (!W.bg) return;
  static uint32_t last = 0;
  if (millis() - last < 5000) return;
  last = millis();
  if (W.tab == 0) sched_show();
  else if (W.tab == 1) energy_show();
}
