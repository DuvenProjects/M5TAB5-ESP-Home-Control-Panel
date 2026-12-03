// ============================================================================
//  mqtt.cpp  -  MQTT link with Home Assistant discovery (see mqtt.h)
//
//  The ESP-IDF MQTT client runs in its own task; its events only queue the
//  commands. The main thread (mqtt_process) applies them and publishes the
//  state JSON when it changes (at least every 60 s).
// ============================================================================
#include <Arduino.h>
#include <WiFi.h>
#include <math.h>
#include "mqtt_client.h"
#include "user_config.h"
#include "mqtt.h"
#include "settings.h"
#include "app_data.h"
#include "udp_th.h"
#include "udp_alarm.h"
#include "hvac.h"
#include "ui.h"
#include "aq.h"
#include "guard.h"
#include "camera_mail.h"
#include "events.h"

#ifndef MQTT_URI
#define MQTT_URI ""
#endif

static esp_mqtt_client_handle_t s_cli = nullptr;
static volatile bool s_conn = false;
static volatile bool s_sendDiscovery = false;
static QueueHandle_t s_cmd = nullptr;
static char s_id[16] = "";                  // last 3 bytes of the MAC
static char s_base[40] = "";                // tab5home/<id>

struct MqCmd { char name[16]; char val[32]; };

static String topic(const char* sub) { return String(s_base) + "/" + sub; }

static void pub(const String& t, const String& v, bool retain) {
  if (s_cli && s_conn) esp_mqtt_client_publish(s_cli, t.c_str(), v.c_str(), v.length(), 0, retain);
}

// ------------------------------------------------------------ discovery
static String dev_json() {
  return String("\"dev\":{\"ids\":[\"tab5home_") + s_id + "\"],\"name\":\"Tab5 Home\",\"mf\":\"M5Stack\",\"mdl\":\"Tab5\",\"sw\":\"" SETTINGS_VERSION "\"}";
}

static void disc(const char* comp, const char* obj, const String& body) {
  String t = String(MQTT_DISCOVERY) + "/" + comp + "/tab5home_" + s_id + "/" + obj + "/config";
  String p = String("{\"uniq_id\":\"tab5home_") + s_id + "_" + obj + "\",\"avty_t\":\"" + topic("avail") + "\"," +
             dev_json() + "," + body + "}";
  pub(t, p, true);
}

static void send_discovery() {
  String st = topic("state");
  disc("climate", "hvac", String("\"name\":\"HVAC\",\"mode_cmd_t\":\"") + topic("cmd/mode") +
       "\",\"mode_stat_t\":\"" + st + "\",\"mode_stat_tpl\":\"{{value_json.mode}}\","
       "\"modes\":[\"off\",\"auto\",\"heat\",\"cool\",\"dry\",\"fan_only\"],"
       "\"temp_cmd_t\":\"" + topic("cmd/target") + "\",\"temp_stat_t\":\"" + st + "\",\"temp_stat_tpl\":\"{{value_json.target}}\","
       "\"curr_temp_t\":\"" + st + "\",\"curr_temp_tpl\":\"{{value_json.t_in}}\","
       "\"act_t\":\"" + st + "\",\"act_tpl\":\"{{value_json.action}}\","
       "\"min_temp\":5,\"max_temp\":32,\"temp_step\":0.5,\"temp_unit\":\"C\"");
  disc("alarm_control_panel", "alarm", String("\"name\":\"Alarm\",\"cmd_t\":\"") + topic("cmd/alarm") +
       "\",\"stat_t\":\"" + st + "\",\"val_tpl\":\"{{value_json.alarm}}\",\"code_arm_required\":false,"
       "\"code_disarm_required\":false,\"supported_features\":[\"arm_away\"]");
  struct S { const char* obj; const char* name; const char* key; const char* unit; const char* cls; };
  const S sens[] = {
    {"t_in", "Room temperature", "t_in", "\xC2\xB0" "C", "temperature"}, {"h_in", "Room humidity", "h_in", "%", "humidity"},
    {"t_out", "Outdoor temperature", "t_out", "\xC2\xB0" "C", "temperature"}, {"h_out", "Outdoor humidity", "h_out", "%", "humidity"},
    {"eco2", "eCO2", "eco2", "ppm", "carbon_dioxide"}, {"tvoc", "TVOC", "tvoc", "ppb", ""},
    {"aqi", "Air quality index", "aqi", "", "aqi"}, {"bat", "Battery", "bat", "%", "battery"}};
  for (auto& s : sens) {
    String b = String("\"name\":\"") + s.name + "\",\"stat_t\":\"" + st + "\",\"val_tpl\":\"{{value_json." + s.key + "}}\"";
    if (s.unit[0]) b += String(",\"unit_of_meas\":\"") + s.unit + "\",\"stat_cla\":\"measurement\"";
    if (s.cls[0]) b += String(",\"dev_cla\":\"") + s.cls + "\"";
    disc("sensor", s.obj, b);
  }
  struct B { const char* obj; const char* name; const char* key; const char* cls; };
  const B bins[] = {{"motion", "Motion", "motion", "motion"}, {"power_cut", "Power cut", "pcut", "problem"},
                    {"fire", "Fire", "fire", "heat"}, {"smoke", "Smoke", "smoke", "smoke"}, {"gas", "Gas", "gas", "gas"}};
  for (auto& b : bins)
    disc("binary_sensor", b.obj, String("\"name\":\"") + b.name + "\",\"stat_t\":\"" + st + "\",\"val_tpl\":\"{{value_json." +
         b.key + "}}\",\"pl_on\":\"ON\",\"pl_off\":\"OFF\",\"dev_cla\":\"" + b.cls + "\"");
  disc("switch", "camera", String("\"name\":\"Camera\",\"cmd_t\":\"") + topic("cmd/camera") + "\",\"stat_t\":\"" + st +
       "\",\"val_tpl\":\"{{value_json.cam}}\",\"icon\":\"mdi:cctv\"");
  disc("button", "photo", String("\"name\":\"Take photo\",\"cmd_t\":\"") + topic("cmd/photo") + "\",\"icon\":\"mdi:camera\"");
  disc("button", "quick", String("\"name\":\"Quick\",\"cmd_t\":\"") + topic("cmd/quick") + "\",\"icon\":\"mdi:flash\"");
  disc("camera", "photo_img", String("\"name\":\"Last photo\",\"t\":\"") + topic("photo") + "\"");
  Serial.println("[MQTT] Home Assistant discovery sent");
}

// ------------------------------------------------------------ client events (MQTT task)
static void on_event(void*, esp_event_base_t, int32_t id, void* data) {
  esp_mqtt_event_handle_t e = (esp_mqtt_event_handle_t)data;
  switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
      s_conn = true;
      esp_mqtt_client_publish(s_cli, topic("avail").c_str(), "online", 6, 1, 1);
      esp_mqtt_client_subscribe_single(s_cli, topic("cmd/#").c_str(), 0);
      s_sendDiscovery = true;
      Serial.println("[MQTT] connected");
      break;
    case MQTT_EVENT_DISCONNECTED:
      s_conn = false;
      break;
    case MQTT_EVENT_DATA: {
      if (!e->topic || e->data_len > 31 || e->current_data_offset) break;
      String t(e->topic, e->topic_len);
      String pre = topic("cmd/");
      if (!t.startsWith(pre)) break;
      MqCmd c;
      strlcpy(c.name, t.substring(pre.length()).c_str(), sizeof(c.name));
      memcpy(c.val, e->data, e->data_len);
      c.val[e->data_len] = 0;
      if (s_cmd) xQueueSend(s_cmd, &c, 0);
      break;
    }
    default: break;
  }
}

void mqtt_begin() {
  if (!strlen(MQTT_URI)) { Serial.println("[MQTT] off: set MQTT_URI in user_config.h"); return; }
  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(s_id, sizeof(s_id), "%02x%02x%02x", mac[3], mac[4], mac[5]);
  snprintf(s_base, sizeof(s_base), "tab5home/%s", s_id);
  s_cmd = xQueueCreate(8, sizeof(MqCmd));
  static String lwt;
  lwt = topic("avail");
  esp_mqtt_client_config_t cfg = {};
  cfg.broker.address.uri = MQTT_URI;
  if (strlen(MQTT_USER)) cfg.credentials.username = MQTT_USER;
  if (strlen(MQTT_PASSWORD)) cfg.credentials.authentication.password = MQTT_PASSWORD;
  cfg.session.last_will.topic = lwt.c_str();
  cfg.session.last_will.msg = "offline";
  cfg.session.last_will.qos = 1;
  cfg.session.last_will.retain = 1;
  cfg.buffer.size = 2048;
  cfg.task.stack_size = 6144;
  s_cli = esp_mqtt_client_init(&cfg);
  if (!s_cli) return;
  esp_mqtt_client_register_event(s_cli, (esp_mqtt_event_id_t)ESP_EVENT_ANY_ID, on_event, nullptr);
}

bool mqtt_connected() { return s_conn; }

void mqtt_publish_photo(const uint8_t* jpg, size_t len) {
  if (s_cli && s_conn) esp_mqtt_client_publish(s_cli, topic("photo").c_str(), (const char*)jpg, (int)len, 0, 1);
}

void mqtt_status_text(char* buf, size_t n) {
  if (!strlen(MQTT_URI)) snprintf(buf, n, "%s", tr(S_OFF));
  else snprintf(buf, n, "%s  ·  %s", s_conn ? tr(S_TG_ST_ON) : tr(S_TG_ST_OFFLINE), MQTT_URI);
}

// ------------------------------------------------------------ main thread
static const char* const MODE_NAME[5] = {"auto", "heat", "cool", "dry", "fan_only"};

static void apply(const MqCmd& c) {
  String v(c.val);
  v.trim();
  if (!strcmp(c.name, "mode")) {
    if (v == "off") hvac_set_power(false);
    else for (int m = 0; m < 5; m++) if (v == MODE_NAME[m]) { hvac_set_power(true); hvac_set_mode(m); }
  } else if (!strcmp(c.name, "target")) {
    float t = v.toFloat();
    if (t >= 5 && t <= 35) hvac_apply_setpoint(t);
  } else if (!strcmp(c.name, "alarm")) {
    if (v == "ARM_AWAY" || v == "ARM_HOME" || v == "ARM_NIGHT") ui_alarm_set_armed(true);
    else if (v == "DISARM") ui_alarm_disarm_all();
  } else if (!strcmp(c.name, "camera")) {
    cam_set_enabled(v == "ON");
  } else if (!strcmp(c.name, "photo")) {
    cam_request(CAM_REQ_REMOTE, nullptr);
  } else if (!strcmp(c.name, "quick")) {
    char b[96];
    hvac_quick_remote(b, sizeof(b));
  }
  event_log(EV_NET, "MQTT %s: %s", c.name, c.val);
}

static void jnum(String& o, const char* k, float v, int dec) {
  o += ",\""; o += k; o += "\":";
  if (isnan(v)) o += "null"; else o += String(v, dec);
}

void mqtt_process() {
  if (!s_cli) return;
  static bool started = false;
  if (!started) {                                     // start once Wi-Fi is up (the client reconnects itself)
    if (!settings_wifi_connected()) return;
    started = true;
    esp_mqtt_client_start(s_cli);
  }
  MqCmd c;
  while (xQueueReceive(s_cmd, &c, 0) == pdTRUE) apply(c);
  if (!s_conn) return;
  if (s_sendDiscovery) { s_sendDiscovery = false; send_discovery(); }

  static uint32_t lastPub = 0, lastBuild = 0;
  static String last;
  uint32_t now = millis();
  if (now - lastBuild < 2000) return;                 // checked every 2 s
  lastBuild = now;

  const char* action = !hvac_power() ? "off" : hvac_heating() ? "heating" : hvac_cooling() ? "cooling"
                       : hvac_running() ? (hvac_mode() == 3 ? "drying" : "fan") : "idle";
  const SafetyState& sf = udp_alarm_state();
  bool on = sf.unit == ALARM_UNIT_ONLINE;
  String o = String("{\"mode\":\"") + (hvac_power() ? MODE_NAME[hvac_mode() % 5] : "off") + "\",\"action\":\"" + action + "\"";
  jnum(o, "target", g_data.hvac_setpoint, 1);
  jnum(o, "t_in", hvac_sensor_ok() ? g_data.indoor_temp : NAN, 1);
  jnum(o, "h_in", hvac_sensor_ok() ? g_data.indoor_hum : NAN, 0);
  jnum(o, "t_out", g_outdoor.temp, 1);
  jnum(o, "h_out", g_outdoor.hum, 0);
  bool aqOk = aq_has_values();
  jnum(o, "eco2", aqOk ? aq_get().eco2 : NAN, 0);
  jnum(o, "tvoc", aqOk ? aq_get().tvoc : NAN, 0);
  jnum(o, "aqi", aqOk ? aq_get().aqi : NAN, 0);
  jnum(o, "bat", ui_power().level >= 0 ? (float)ui_power().level : NAN, 0);
  o += String(",\"alarm\":\"") + (g_data.alarm_active ? "triggered" : g_data.alarm_armed ? "armed_away" : "disarmed") + "\"";
  o += String(",\"motion\":\"") + (g_data.motion ? "ON" : "OFF") + "\"";
  o += String(",\"pcut\":\"") + (guard_power_cut() ? "ON" : "OFF") + "\"";
  o += String(",\"fire\":\"") + (on && sf.fire ? "ON" : "OFF") + "\"";
  o += String(",\"smoke\":\"") + (on && sf.smoke ? "ON" : "OFF") + "\"";
  o += String(",\"gas\":\"") + (on && sf.gas ? "ON" : "OFF") + "\"";
  o += String(",\"cam\":\"") + (cam_enabled() ? "ON" : "OFF") + "\"}";
  if (o != last || now - lastPub > 60000) {
    pub(topic("state"), o, true);
    last = o;
    lastPub = now;
  }
}
