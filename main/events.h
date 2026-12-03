// ============================================================================
//  events.h  -  Event log, photo archive and history window
//
//  Every important event (alarm, arming, power cut, HVAC on / off, Quick,
//  schedule, window open, photos, Wi-Fi, updates, restarts) is written with
//  date and time to the internal flash (LittleFS, partition "spiffs":
//  /ev.log, 128 KB, then /ev1.log). The last 12 camera photos are kept in
//  /ph/ as well. Optional copy to a microSD card (Settings > System).
//  Window: Settings > System > History - events by category and the photos
//  (shown on the panel with the hardware JPEG decoder).
// ============================================================================
#pragma once
#include <Arduino.h>
#include <stdint.h>
#include <stddef.h>

enum EvCat : uint8_t { EV_ALARM = 0, EV_HVAC, EV_POWER, EV_SYSTEM, EV_CAMERA, EV_NET, EV_CAT_COUNT };

void events_begin();                                   // ui.init(), early
void event_log(EvCat cat, const char* fmt, ...);       // any task (printf format)
bool events_save_photo(const uint8_t* jpg, size_t len, const char* caption);   // camera task
void events_json(String& out, int max);              // newest first, JSON array (web page, any task)
void events_open();                                    // history window (main thread)
bool events_sd_enabled();
void events_set_sd_enabled(bool on);
void events_sd_status(char* buf, size_t n);            // "Card: 15.9 GB" / "No card" (translated)
// P4 hardware JPEG decoder -> RGB565 (size rounded up to 16); free() the result
uint8_t* jpeg_decode_rgb565(const uint8_t* jpg, size_t len, uint32_t* w, uint32_t* h);
