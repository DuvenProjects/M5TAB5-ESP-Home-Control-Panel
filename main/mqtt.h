// ============================================================================
//  mqtt.h  -  MQTT link with Home Assistant discovery
//
//  Broker in user_config.h (MQTT_URI, empty = off). After connecting, the panel
//  publishes Home Assistant discovery messages, so these entities appear by
//  themselves (device "Tab5 Home"):
//    climate        HVAC (mode off / auto / heat / cool / dry / fan_only,
//                   target temperature, room temperature, action)
//    alarm panel    motion alarm (disarmed / armed_away / triggered)
//    sensors        room / outdoor temperature and humidity, eCO2, TVOC,
//                   air quality index, battery
//    binary sensors motion, power cut, fire, smoke, gas
//    switch         camera        buttons  photo, Quick
//    camera         last photo
//  Home Assistant can pass these on to Apple Home / Google Home / Alexa
//  (HomeKit Bridge, Matter Bridge integrations).
//  Topics: tab5home/<id>/state (JSON), tab5home/<id>/cmd/<name>,
//  tab5home/<id>/avail (online / offline), tab5home/<id>/photo (JPEG).
// ============================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

void mqtt_begin();                   // ui.init()
void mqtt_process();                 // main thread, every 100 ms
bool mqtt_connected();
void mqtt_publish_photo(const uint8_t* jpg, size_t len);   // camera task
void mqtt_status_text(char* buf, size_t n);
