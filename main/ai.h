// ============================================================================
//  ai.h  -  Person detection with the ESP-DL library
//
//  Motion alarm with "person check": the PIR sensor no longer rings the
//  siren at once. The camera takes a picture, the P4 runs the Espressif
//  pedestrian detection model on it (~0.1 s) and only when a person is found
//  the alarm rings and the photo is sent. Without a person (cat, curtain,
//  sunlight) the event is only logged (History) with the photo.
//  If the model is missing or the camera fails, the alarm rings as before.
//
//  Model file: pedestrian_detect_pico_s8_v1.espdl (ESP32-P4 version) from
//    https://github.com/espressif/esp-dl  ->  models/pedestrian_detect/models/p4/
//  Upload it in the browser: http://tab5-home.local/model  (stored in the
//  flash as /person.espdl, survives updates).
// ============================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

#ifndef AI_ENABLE
#define AI_ENABLE       1                        // 0 = without ESP-DL (1.4 MB smaller, e.g. for voice)
#endif
#define AI_MODEL_PATH   "/littlefs/person.espdl"
#define AI_MODEL_FILE   "/person.espdl"          // LittleFS name
#define AI_SCORE_MIN    0.60f                    // person if the score is at least this

void  ai_begin();                    // ui.init() (after events_begin: LittleFS)
bool  ai_model_present();            // model file uploaded
bool  ai_enabled();                  // person check switched on (Alarm settings)
void  ai_set_enabled(bool on);
bool  ai_ready();                    // enabled and model present
void  ai_reload();                   // after a new model upload
// Camera task: RGB565 frame (little endian). Returns true when a person is
// found; *score = best score (0 if none). Loads the model on first use.
bool  ai_detect(const uint16_t* rgb565, int w, int h, float* score);
bool  ai_preload();                  // camera task: model into memory before the picture
void  ai_status_text(char* buf, size_t n);   // for the Alarm settings window
