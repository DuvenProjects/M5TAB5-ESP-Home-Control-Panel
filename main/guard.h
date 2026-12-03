// ============================================================================
//  guard.h  -  Power cut alarm and panel tamper alarm
//
//  Power cut (UPS mode): with a battery the panel keeps working when the mains
//  power fails. After 10 s on battery a notification goes to Blynk (event
//  "power") and Telegram; another one when the power is back (with the
//  duration), and at 20 % / 10 % battery during the cut.
//
//  Tamper: the BMI270 motion sensor of the Tab5 notes the direction of
//  gravity while the motion alarm is armed. If the panel is tilted or shaken
//  (moved, taken off the wall) the alarm rings: "Panel moved or removed",
//  with siren, photo and notifications like a motion alarm. Switch in the
//  Alarm settings window (saved in NVS "guard").
// ============================================================================
#pragma once
#include <stdint.h>

void guard_begin();                  // ui.init()
void guard_tick();                   // main thread, every 100 ms
bool guard_tamper_enabled();
void guard_set_tamper_enabled(bool on);
bool guard_imu_ok();                 // motion sensor found
bool guard_power_cut();              // running on battery because of a power cut
