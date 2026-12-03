// ============================================================================
//  guard.cpp  -  Power cut alarm and panel tamper alarm (see guard.h)
// ============================================================================
#include <M5Unified.h>
#include <Preferences.h>
#include <math.h>
#include "guard.h"
#include "ui.h"                // ui_power(), alarm trigger, tr()
#include "app_data.h"          // g_data.alarm_armed / alarm_active
#include "alarm_sound.h"       // ASRC_MOTION
#include "camera_mail.h"       // cam_i2c_try_lock(), photo
#include "blynk.h"             // blynk_log_event()
#include "telegram.h"
#include "settings.h"          // auto rotation, knock to wake
#include "events.h"            // event log

// ------------------------------------------------------------ settings
static Preferences s_prefs;
static bool s_tamperOn = true;

void guard_begin() {
  s_prefs.begin("guard", false);
  s_tamperOn = s_prefs.getBool("tamper", true);
}

bool guard_tamper_enabled() { return s_tamperOn; }
void guard_set_tamper_enabled(bool on) {
  if (on == s_tamperOn) return;
  s_tamperOn = on;
  s_prefs.putBool("tamper", on);
}

static void notify(const char* blynkCode, const char* icon, const char* text) {
  Serial.printf("[GUARD] %s\n", text);
  event_log(EV_POWER, "%s", text);
  blynk_log_event(blynkCode, text);
  char b[200];
  snprintf(b, sizeof(b), "%s %s", icon, text);
  telegram_send_text(nullptr, b);
}

// ------------------------------------------------------------ power cut
#define PWR_DEBOUNCE_MS  10000UL
#define PWR_START_MS     20000UL               // readings settle after the start

static bool     s_cut = false;
static uint32_t s_cutStart = 0;
static uint32_t s_stateSince = 0;
static bool     s_lastOnBat = false;
static uint8_t  s_lowSent = 0;                 // 1: 20 % sent, 2: 10 % sent

bool guard_power_cut() { return s_cut; }

static void power_tick(uint32_t now) {
  if (now < PWR_START_MS) return;
  const PowerInfo& p = ui_power();
  bool onBat = p.level >= 0 && p.src == PWR_BATTERY;
  if (onBat != s_lastOnBat) { s_lastOnBat = onBat; s_stateSince = now; }
  if (now - s_stateSince < PWR_DEBOUNCE_MS) return;

  char b[160];
  if (onBat && !s_cut) {
    s_cut = true;
    s_cutStart = s_stateSince;
    s_lowSent = 0;
    snprintf(b, sizeof(b), tr(S_NT_POWER_CUT), p.level);
    notify(BLYNK_POWER_EVENT, "\xE2\x9A\xA0\xEF\xB8\x8F", b);           // ⚠️
  } else if (!onBat && s_cut) {
    s_cut = false;
    uint32_t m = (s_stateSince - s_cutStart) / 60000UL;
    char d[24];
    if (m >= 60) snprintf(d, sizeof(d), "%lu h %lu min", (unsigned long)(m / 60), (unsigned long)(m % 60));
    else         snprintf(d, sizeof(d), "%lu min", (unsigned long)(m ? m : 1));
    snprintf(b, sizeof(b), tr(S_NT_POWER_BACK), d);
    notify(BLYNK_POWER_EVENT, "\xE2\x9C\x85", b);                       // ✅
  } else if (s_cut) {
    uint8_t lv = p.level <= 10 ? 2 : p.level <= 20 ? 1 : 0;
    if (lv > s_lowSent) {
      s_lowSent = lv;
      snprintf(b, sizeof(b), tr(S_NT_BATTERY_LOW), p.level);
      notify(BLYNK_POWER_EVENT, "\xF0\x9F\xAA\xAB", b);
    }
  }
}

// ------------------------------------------------------------ tamper
#define TAMPER_SETTLE_MS  15000UL              // after arming: time to step away from the panel
#define TAMPER_LIMIT_G    0.30f                // change of the acceleration vector
#define TAMPER_COUNT      3                    // samples in a row (200 ms each)

static bool  s_imuOk = false, s_imuChecked = false;
static bool  s_watch = false;
static uint32_t s_watchSince = 0;
static float s_ref[3] = {0, 0, 0};
static int   s_refN = 0, s_over = 0;

bool guard_imu_ok() { return s_imuOk; }

static void tamper_tick(uint32_t now, const float a[3]) {
  if (!s_watch) { s_watch = true; s_watchSince = now; s_refN = 0; s_over = 0; }
  if (now - s_watchSince < TAMPER_SETTLE_MS) {   // reference: mean of the calm panel
    for (int i = 0; i < 3; i++) s_ref[i] = (s_ref[i] * s_refN + a[i]) / (s_refN + 1);
    if (s_refN < 50) s_refN++;
    return;
  }
  if (!s_refN) { for (int i = 0; i < 3; i++) s_ref[i] = a[i]; s_refN = 1; return; }
  float d = sqrtf((a[0] - s_ref[0]) * (a[0] - s_ref[0]) + (a[1] - s_ref[1]) * (a[1] - s_ref[1]) +
                  (a[2] - s_ref[2]) * (a[2] - s_ref[2]));
  if (d < 0.05f) for (int i = 0; i < 3; i++) s_ref[i] += (a[i] - s_ref[i]) * 0.01f;   // slow drift
  s_over = (d > TAMPER_LIMIT_G) ? s_over + 1 : 0;
  if (s_over >= TAMPER_COUNT) {
    s_over = 0;
    Serial.printf("[GUARD] panel moved: %.2f g\n", d);
    ui_alarm_trigger_src(tr(S_AL_TAMPER_REASON), ASRC_MOTION);
    event_log(EV_ALARM, "%s (%.2f g)", tr(S_AL_TAMPER_REASON), d);
    if (cam_enabled()) cam_request(CAM_REQ_ALARM, tr(S_AL_TAMPER_REASON));
  }
}

// ------------------------------------------------------------ auto rotation + knock to wake
// One acceleration sample every 200 ms is shared by all users of the sensor.
static float s_g0[2] = {0, 0};                 // gravity (x, y) of the panel at 0 deg
static bool  s_g0Set = false;
static bool  s_lastAuto = false, s_lastRot = false;
static uint8_t s_rotVotes = 0;
static float s_prevA[3] = {0, 0, 0};
static bool  s_prevValid = false;

static void rotate_knock_tick(const float a[3]) {
  // ---- knock: a short jolt while the screen is dark
  if (s_prevValid && settings_knock_wake() && settings_screen_off()) {
    float d = fabsf(a[0] - s_prevA[0]) + fabsf(a[1] - s_prevA[1]) + fabsf(a[2] - s_prevA[2]);
    if (d > 0.12f) { Serial.printf("[GUARD] knock %.2f g: wake\n", d); settings_wake(false); }
  }
  memcpy(s_prevA, a, sizeof(s_prevA));
  s_prevValid = true;

  // ---- automatic 0 / 180 deg
  bool autoOn = settings_auto_rotate();
  bool rot = settings_rotated_180();
  float sx = rot ? -a[0] : a[0], sy = rot ? -a[1] : a[1];   // as if at 0 deg
  if (autoOn && (!s_lastAuto || rot != s_lastRot || !s_g0Set)) {
    // switched on or turned by hand: the present position is the reference
    s_g0[0] = sx; s_g0[1] = sy; s_g0Set = true;
    s_prefs.putFloat("g0x", sx); s_prefs.putFloat("g0y", sy);
    s_rotVotes = 0;
  }
  s_lastAuto = autoOn;
  s_lastRot = rot;
  if (!autoOn) return;
  float dot = a[0] * s_g0[0] + a[1] * s_g0[1];   // > 0: upright (0 deg), < 0: upside down
  float n = sqrtf(s_g0[0] * s_g0[0] + s_g0[1] * s_g0[1]);
  if (n < 0.3f) return;                          // panel lies flat: no direction
  dot /= n;
  bool want = rot;
  if (dot > 0.5f) want = false;
  else if (dot < -0.5f) want = true;
  if (want == rot) { s_rotVotes = 0; return; }
  if (++s_rotVotes >= 10) {                       // 2 s steady
    s_rotVotes = 0;
    Serial.printf("[GUARD] auto rotation -> %s\n", want ? "180" : "0");
    settings_set_rotation(want);
    s_lastRot = want;
  }
}

static void imu_tick(uint32_t now) {
  if (!s_imuChecked) { s_imuChecked = true; s_imuOk = M5.Imu.isEnabled();
                       Serial.printf("[GUARD] motion sensor %s\n", s_imuOk ? "found" : "NOT found");
                       s_g0[0] = s_prefs.getFloat("g0x", 0); s_g0[1] = s_prefs.getFloat("g0y", 0);
                       s_g0Set = fabsf(s_g0[0]) + fabsf(s_g0[1]) > 0.3f; s_lastAuto = settings_auto_rotate();
                       s_lastRot = settings_rotated_180(); }
  if (!s_imuOk) return;
  bool tamper = s_tamperOn && g_data.alarm_armed && !g_data.alarm_active;
  bool need = tamper || settings_auto_rotate() || (settings_knock_wake() && settings_screen_off());
  if (!need) { s_watch = false; s_prevValid = false; return; }
  if (!cam_i2c_try_lock()) return;               // the camera uses the bus: next time
  float a[3];
  M5.Imu.update();
  bool ok = M5.Imu.getAccel(&a[0], &a[1], &a[2]);
  cam_i2c_unlock();
  if (!ok) return;
  rotate_knock_tick(a);
  if (tamper) tamper_tick(now, a);
  else s_watch = false;
}

void guard_tick() {
  static uint8_t div = 0;
  uint32_t now = millis();
  if (++div % 2 == 0) imu_tick(now);             // 200 ms
  if (div % 10 == 0)  power_tick(now);           // 1 s
}
