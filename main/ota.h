// ============================================================================
//  ota.h  -  Update over Wi-Fi + small web page of the panel
//
//  * Arduino IDE network port (ArduinoOTA, password OTA_PASSWORD)
//  * Browser: http://tab5-home.local/update  (user "admin", OTA_PASSWORD)
//  * Browser: http://tab5-home.local/        status of the panel and the
//    complete record of the last unexpected restart (no serial cable needed)
//  Settings in user_config.h. Runs in its own task ("ota"); during an update a
//  progress window is shown and the Telegram bot pauses.
// ============================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

void ota_begin();                    // ui.init()
void ota_process();                  // main thread, every 100 ms: progress window
bool ota_active();                   // an update is running
bool ota_enabled();                  // password set in user_config.h
void ota_status_text(char* buf, size_t n);   // Settings > Information
