// ============================================================================
//  doorbell.h  -  Doorbell with camera picture
//
//  A doorbell unit (e.g. ESP32-CAM, sketch in extras/doorbell_cam/) sends on
//  a button press the UDP packet (port 4210, like the other units)
//      {"id":"doorbell","ev":"ring","cam":"http://192.168.1.60/capture"}
//  The panel rings a chime, wakes the screen and shows the camera picture of
//  the door (refreshed every second for 60 s), sends it to Telegram and logs
//  the ring in the History. "cam" may be left out: then
//  http://<IP of the sender>/capture is used.
// ============================================================================
#pragma once
#include <stdint.h>

#define DOORBELL_ID   "doorbell"

bool doorbell_packet(const char* json, const char* remote);   // udp_th.cpp (main thread)
void doorbell_begin();                                         // ui.init()
void doorbell_process();                                       // main thread, every 100 ms
