// ============================================================================
//  smart.h  -  Smart HVAC functions
//
//  * Weekly schedule: weekdays (Mon-Fri) and weekend (Sat-Sun), up to 4 times
//    a day with a temperature each. At every time the target of the active
//    mode is set (a change on the screen stays until the next time).
//  * Learned pre-heating: the panel measures how fast the room warms up
//    (°C per minute, averaged over the heating runs) and starts the next
//    warmer period early enough to reach it on time. The colder it is
//    outside (outdoor unit / OpenWeatherMap) and the colder the night
//    forecast, the earlier it starts (at most 3 hours).
//  * Window open: if the room cools down by 1 °C within 3 minutes while
//    heating (or warms up while cooling), heating / cooling pauses for 15
//    minutes. Toast on the screen + Telegram.
//  * Fresh air: eCO2 of the ENS160 >= 1200 ppm for 5 minutes -> "open the
//    window" reminder (screen + Telegram, at most once an hour).
//  * Energy: run time of heating / cooling of the last 12 months ->
//    kWh (power of the device in W) and cost (price per kWh), chart.
//  Window: HVAC page, button left of the information button. NVS "smart".
// ============================================================================
#pragma once
#include <stdint.h>

#ifndef SMART_CURRENCY
#define SMART_CURRENCY   "TL"        // shown after the costs
#endif

void smart_begin();                  // ui.init(), after the HVAC module
void smart_tick();                   // main thread, every second
void smart_open();                   // the window (main thread)
float smart_heat_rate();             // learned °C per minute while heating
