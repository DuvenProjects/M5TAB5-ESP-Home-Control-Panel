// ============================================================================
//  telegram.h  -  Telegram bot of the panel
//
//  Account: user_config.h (TELEGRAM_BOT_TOKEN, TELEGRAM_CHAT_IDS).
//  Commands (or the buttons below the chat):
//    /status  /durum        temperatures, HVAC, alarms, air quality, power
//    /photo   /foto         camera photo to this chat
//    /arm     /alarm_kur    arm the motion alarm
//    /disarm  /alarm_kapat  every alarm off (also a ringing one)
//    /hvac_on /klima_ac     HVAC on        /hvac_off /klima_kapat   HVAC off
//    /quick   /hizli        Quick start (or cancel a running heating / cooling)
//    /target 22.5  /hedef 22.5   temperature target of the active mode
//    /help    /yardim       command list
//  Notifications to every allowed chat: alarms (with photo), power cut / back,
//  low battery, panel moved / removed.
//
//  Threads: the "telegram" task (core 0) talks to api.telegram.org over one
//  kept-alive TLS connection; commands are applied in the main thread by
//  telegram_process() (ui.cpp, every 100 ms).
// ============================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

void telegram_begin();                 // ui.init(): starts the task when a token is set
void telegram_process();               // main thread, every 100 ms
bool telegram_ready();                 // token and at least one chat ID set
bool telegram_online();                // last request to Telegram succeeded
void telegram_hold(bool on);           // e-mail upload: close the kept-alive link for a moment

// Any task. chat = "" / nullptr: every allowed chat.
bool telegram_send_text(const char* chat, const char* text);
// Takes the PSRAM buffer (heap_caps_malloc) in any case and frees it.
bool telegram_send_photo(const char* chat, uint8_t* jpg, size_t len, const char* caption);

void telegram_status_text(char* buf, size_t n);   // Settings > Information
