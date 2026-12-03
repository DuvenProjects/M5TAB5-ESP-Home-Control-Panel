// ============================================================================
//  voice.cpp  -  Offline voice commands with ESP-SR (see voice.h)
// ============================================================================
#include "voice.h"

#if !VOICE_ENABLE
void voice_begin() {}
void voice_process() {}
bool voice_available() { return false; }
#else

#include <M5Unified.h>
#include <esp_heap_caps.h>
#include "esp32-hal-sr.h"          // ESP_SR library of the core (sr_start with an own audio source)
#include "ui.h"
#include "hvac.h"
#include "camera_mail.h"
#include "lights.h"
#include "rgb.h"
#include "settings.h"
#include "events.h"

enum VoiceCmd { VC_HEAT_ON, VC_HEAT_OFF, VC_QUICK, VC_ARM, VC_PHOTO, VC_WEATHER, VC_CLIMATE, VC_HOME,
                VC_LIGHT_ON, VC_LIGHT_OFF, VC_BLINDS_OPEN, VC_BLINDS_CLOSE, VC_COUNT };

static const sr_cmd_t CMDS[] = {
  {VC_HEAT_ON, "turn on the heater"},     {VC_HEAT_OFF, "turn off the heater"},
  {VC_QUICK, "quick heat"},               {VC_ARM, "arm the alarm"},
  {VC_PHOTO, "take a photo"},             {VC_WEATHER, "show the weather"},
  {VC_CLIMATE, "show the climate"},       {VC_HOME, "go home"},
  {VC_LIGHT_ON, "turn on the light"},     {VC_LIGHT_OFF, "turn off the light"},
  {VC_BLINDS_OPEN, "open the blinds"},    {VC_BLINDS_CLOSE, "close the blinds"},
};

static volatile int  s_cmd = -1;               // recognised command (main thread applies it)
static volatile bool s_wake = false, s_timeout = false;
static bool          s_started = false;

// ---- audio from the M5Unified microphone (double buffer, no gaps)
static int16_t* s_buf[2] = {nullptr, nullptr};
static size_t   s_bufLen = 0;
static int      s_next = 0;

static esp_err_t fill(void*, void* out, size_t len, size_t* bytes_read, uint32_t) {
  size_t n = len / 2;                            // 16-bit mono samples
  if (n != s_bufLen) {                           // first call: buffers of the AFE chunk size
    for (int i = 0; i < 2; i++) { free(s_buf[i]); s_buf[i] = (int16_t*)heap_caps_malloc(len, MALLOC_CAP_INTERNAL); }
    s_bufLen = n;
    s_next = 0;
  }
  if (!M5.Mic.isRunning()) {                      // microphone off (siren): silence
    memset(out, 0, len);
    *bytes_read = len;
    vTaskDelay(pdMS_TO_TICKS(n / 16));
    return ESP_OK;
  }
  while (M5.Mic.isRecording() < 2) {              // keep two buffers queued
    M5.Mic.record(s_buf[s_next], n, 16000);
    s_next ^= 1;
  }
  while (M5.Mic.isRecording() >= 2) vTaskDelay(1); // the older one is complete
  memcpy(out, s_buf[s_next], len);               // the buffer recorded first
  *bytes_read = len;
  return ESP_OK;
}

static void on_event(void*, sr_event_t ev, int cmd, int) {
  switch (ev) {
    case SR_EVENT_WAKEWORD:
    case SR_EVENT_WAKEWORD_CHANNEL: s_wake = true; sr_set_mode(SR_MODE_COMMAND); break;
    case SR_EVENT_COMMAND:          s_cmd = cmd; sr_set_mode(SR_MODE_WAKEWORD); break;
    case SR_EVENT_TIMEOUT:          s_timeout = true; sr_set_mode(SR_MODE_WAKEWORD); break;
    default: break;
  }
}

void voice_begin() {
  if (sr_start(fill, nullptr, SR_CHANNELS_MONO, SR_MODE_WAKEWORD, "M", CMDS, sizeof(CMDS) / sizeof(CMDS[0]),
               on_event, nullptr) == ESP_OK) {
    s_started = true;
    Serial.println("[VOICE] listening for \"Hi ESP\"");
  } else {
    Serial.println("[VOICE] ESP-SR did not start (model partition?)");
  }
}

bool voice_available() { return s_started; }

static lv_obj_t* s_bubble = nullptr;
static uint32_t  s_bubbleMs = 0;

static void bubble(const char* txt) {
  if (!s_bubble) {
    s_bubble = lv_obj_create(lv_layer_top());
    lv_obj_set_size(s_bubble, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(s_bubble, ui_col(0x1E5AA0), 0);
    lv_obj_set_style_radius(s_bubble, 30, 0);
    lv_obj_set_style_pad_hor(s_bubble, 32, 0);
    lv_obj_set_style_pad_ver(s_bubble, 16, 0);
    lv_obj_set_style_border_width(s_bubble, 0, 0);
    lv_obj_align(s_bubble, LV_ALIGN_BOTTOM_MID, 0, -40);
    ui_label(s_bubble, "", FONT_28, ui_col(0xFFFFFF));
  }
  lv_label_set_text(lv_obj_get_child(s_bubble, 0), txt);
  lv_obj_remove_flag(s_bubble, LV_OBJ_FLAG_HIDDEN);
  s_bubbleMs = millis();
}

void voice_process() {
  if (!s_started) return;
  if (s_wake) { s_wake = false; settings_wake(true); bubble(LV_SYMBOL_AUDIO "  Hi ESP ..."); }
  if (s_timeout) { s_timeout = false; if (s_bubble) lv_obj_add_flag(s_bubble, LV_OBJ_FLAG_HIDDEN); }
  int c = s_cmd;
  if (c >= 0) {
    s_cmd = -1;
    char b[96];
    snprintf(b, sizeof(b), LV_SYMBOL_OK "  %s", c < VC_COUNT ? CMDS[c].str : "?");
    bubble(b);
    event_log(EV_SYSTEM, "Voice: %s", c < VC_COUNT ? CMDS[c].str : "?");
    char m[96];
    switch (c) {
      case VC_HEAT_ON:      hvac_set_power(true); break;
      case VC_HEAT_OFF:     hvac_set_power(false); break;
      case VC_QUICK:        hvac_quick_remote(m, sizeof(m)); bubble(m); break;
      case VC_ARM:          ui_alarm_set_armed(true); break;
      case VC_PHOTO:        cam_request(CAM_REQ_REMOTE, nullptr); break;
      case VC_WEATHER:      ui.show(PAGE_WEATHER); break;
      case VC_CLIMATE:      ui.show(PAGE_HVAC); break;
      case VC_HOME:         ui.show(PAGE_HOME); break;
      case VC_LIGHT_ON:     rgb_set(true, g_data.rgb_r, g_data.rgb_g, g_data.rgb_b, g_data.rgb_brightness ? g_data.rgb_brightness : 80, g_data.rgb_effect); break;
      case VC_LIGHT_OFF:    rgb_set(false, g_data.rgb_r, g_data.rgb_g, g_data.rgb_b, g_data.rgb_brightness, g_data.rgb_effect); break;
      case VC_BLINDS_OPEN:  blinds_set_target(-1, 100); break;
      case VC_BLINDS_CLOSE: blinds_set_target(-1, 0); break;
    }
  }
  if (s_bubble && !lv_obj_has_flag(s_bubble, LV_OBJ_FLAG_HIDDEN) && millis() - s_bubbleMs > 4000)
    lv_obj_add_flag(s_bubble, LV_OBJ_FLAG_HIDDEN);
}
#endif
