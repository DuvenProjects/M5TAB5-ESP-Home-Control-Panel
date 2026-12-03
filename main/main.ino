// ============================================================================
//  main.ino  -  M5Stack Tab5 (ESP32-P4)  +  LVGL 9.x  display / touch driver
//
//  This file contains ONLY the display driver and the instance of the global
//  data structure. The whole user interface is started by ui.init(); every
//  page lives in its own .cpp file.
//
//  Tab5 Home v2.0.0 - see README.md for the complete set-up.
//
//  Personal settings : user_config.h (Wi-Fi, keys, tokens, passwords)
//  Libraries         : M5Unified, M5GFX, lvgl 9.2.x, ArduinoJson 7.x,
//                      Blynk, DFRobot_ENS160, ESP_Video (camera),
//                      ESP-DL (person check, optional)
//  Board             : esp32 by Espressif 3.3+  ->  "M5Tab5"
//                      PSRAM: Enabled, Flash: 16 MB
//  Partitions        : the Default scheme (2 x 6.5 MB) is enough for this
//                      build; for larger builds copy
//                      extras/partitions/partitions.csv next to this file
//  lv_conf.h         : copy the lv_conf.h of this project to the
//                      Arduino/libraries folder (next to the lvgl folder).
// ============================================================================
#include <M5Unified.h>
#include <lvgl.h>
#include "app_data.h"
#include "ui.h"
#include "settings.h"    // settings_portrait(): orientation saved in Settings > Display
#include "camera_mail.h" // internal I2C bus guard (camera)
#include "health.h"      // main loop watchdog, reset reason, health log
#include <esp_system.h>   // esp_register_shutdown_handler()
#include <esp_heap_caps.h> // heap_caps_malloc_extmem_enable()

// -------------------------------------------- global structure (30 parameters)
AppData g_data;

// -------------------------------------------- display settings
// Landscape 1280 x 720 or portrait 720 x 1280 (Settings > Display > Orientation)
#define SCREEN_LONG 1280
#define BUF_LINES   120                     // partial render buffers: 120 lines of 1280 px
                                            // (213 lines of 720 px in portrait)

static lv_display_t* disp;
static lv_indev_t*   touch;
static uint8_t*      buf1;
static uint8_t*      buf2;

static uint32_t my_tick() { return millis(); }

// LVGL -> M5GFX
static void disp_flush(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
  HSTAGE("display");
  int32_t w = lv_area_get_width(a);
  int32_t h = lv_area_get_height(a);
  M5.Display.pushImage(a->x1, a->y1, w, h, (lgfx::rgb565_t*)px);
  lv_display_flush_ready(d);
}

// GT911 touch -> LVGL
static void touch_read(lv_indev_t* indev, lv_indev_data_t* data) {
  static bool was_pressed = false;
  // The camera shares the internal I2C bus: no touch reading while it takes a
  // photo (about 2 s, camera_mail.cpp)
  HSTAGE("touch");
  if (!cam_i2c_try_lock()) {
    data->state = LV_INDEV_STATE_RELEASED;
    was_pressed = false;
    return;
  }
  M5.update();
  cam_i2c_unlock();
  if (M5.Touch.getCount() > 0) {
    auto t = M5.Touch.getDetail(0);
    if (t.isPressed()) {
      data->point.x = t.x;
      data->point.y = t.y;
      data->state   = LV_INDEV_STATE_PRESSED;
      if (!was_pressed) ui_touch_click();    // new touch: click sound
      was_pressed = true;
      ui_user_activity();                    // screen sleep timer
      return;
    }
  }
  was_pressed = false;
  data->state = LV_INDEV_STATE_RELEASED;
}

// Before every software restart (Settings, web page, update, Telegram):
// backlight off and panel to sleep. Without it the panel shows a bright
// cyan picture while the DSI signal is missing during the restart.
static void panel_off_before_restart() {
  M5.Display.sleep();                 // backlight 0 + SLPIN (black panel)
  esp_rom_delay_us(80000);            // panel needs a few frames to switch off
}

void setup() {
  ui.early();                                // first: every output to 0 (safe start)

  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  M5.begin(cfg);
  esp_register_shutdown_handler(panel_off_before_restart);
  // Blocks larger than 64 bytes come from PSRAM (before: up to 4 KB
  // from internal RAM). LVGL objects, Strings and JSON documents no longer
  // fill the internal RAM, which Wi-Fi, TLS (Telegram, e-mail) and the task
  // stacks need (the web panel showed only 2 KB left at the lowest point).
  heap_caps_malloc_extmem_enable(64);
  // Orientation from NVS: landscape 1280 x 720 (rotation 1) or portrait
  // 720 x 1280 (rotation 0). Settings applies 0 / 180 deg afterwards.
  M5.Display.setRotation(settings_portrait() ? 0 : 1);
  M5.Display.fillScreen(TFT_BLACK);

  lv_init();
  lv_tick_set_cb(my_tick);

  size_t buf_size = SCREEN_LONG * BUF_LINES * sizeof(uint16_t);
  buf1 = (uint8_t*)heap_caps_malloc(buf_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  buf2 = (uint8_t*)heap_caps_malloc(buf_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);

  disp = lv_display_create(M5.Display.width(), M5.Display.height());
  lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
  lv_display_set_flush_cb(disp, disp_flush);
  lv_display_set_buffers(disp, buf1, buf2, buf_size, LV_DISPLAY_RENDER_MODE_PARTIAL);

  touch = lv_indev_create();
  lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(touch, touch_read);

  ui.init();                                 // the whole application starts here
  health_begin();                            // last: reset reason + main loop watchdog
}

void loop() {
  health_stage("lvgl");
  lv_timer_handler();
  health_stage("loop");
  health_loop();                             // feeds the watchdog (restart after 30 s of standstill)
  delay(5);
}
