// ============================================================================
//  voice.h  -  Offline voice commands with ESP-SR (optional)
//
//  Wake word "Hi ESP", then an English command (ESP-SR MultiNet 7 knows only
//  English and Chinese). Runs completely on the panel, no cloud.
//      "turn on the heater" / "turn off the heater"    HVAC on / off
//      "quick heat"                                    Quick
//      "arm the alarm"                                 motion alarm on (never off by voice)
//      "take a photo"                                  camera photo
//      "show the weather" / "show the climate" / "go home"   pages
//      "turn on the light" / "turn off the light"      RGB light
//      "open the blinds" / "close the blinds"          blinds
//  The microphone listens all the time: the speaker is free only for the
//  sirens (they stop the microphone), touch / system sounds are silent.
//
//  NOT compiled by default (VOICE_ENABLE 0): the speech models need their own
//  3.4 MB flash partition, which does not fit next to two 6.5 MB update slots.
//  How to switch it on: README > "Voice commands".
// ============================================================================
#pragma once

#ifndef VOICE_ENABLE
#define VOICE_ENABLE   0
#endif

void voice_begin();                  // ui.init()
void voice_process();                // main thread, every 100 ms
bool voice_available();              // compiled in and started
