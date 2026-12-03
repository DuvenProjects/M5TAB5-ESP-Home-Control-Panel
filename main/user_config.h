// ============================================================================
//  user_config.h  -  ALL your personal settings in one place
//
//  Fill in this file only, then compile and upload. Everything that is left
//  as a placeholder ("YOUR_...") or empty simply stays switched off; the panel
//  works without it.
//
//  Never publish this file with your real passwords / tokens (e.g. on GitHub).
//  Tip: keep a copy of your filled-in user_config.h outside the project
//  folder and copy it back after extracting a new version.
// ============================================================================
#pragma once

// ---- 1. Wi-Fi ----------------------------------------------------------------
//  Default network on the first start. It can also be chosen on the device:
//  Settings > Wi-Fi (the network chosen there is stored and wins).
#define DEF_WIFI_SSID        "YOUR_WIFI_SSID"
#define DEF_WIFI_PASS        "YOUR_WIFI_PASSWORD"

// ---- 2. Weather (openweathermap.org, free account > API keys) ---------------------
#define DEF_OWM_API_KEY      "OPENWEATHERMAP_API_KEY"
#define DEF_CITY             "Canakkale"
#define DEF_LATITUDE         40.1553f
#define DEF_LONGITUDE        26.4142f
#define DEF_TZ_OFFSET        (3 * 3600)       // seconds east of UTC (Turkey: 3 h)

// ---- 3. Alarm ----------------------------------------------------------------
#define DEF_ALARM_PIN        "1234"           // first start only; change it on the device

// ---- 4. Blynk IoT (Blynk.Console > Device > Device info) ------------------------
//  Placeholder token = Blynk off. Virtual pins: see blynk.h.
#define BLYNK_TEMPLATE_ID    "TMPLxxxxxxxxx"
#define BLYNK_TEMPLATE_NAME  "Tab5 Home"
#define BLYNK_AUTH_TOKEN     "YOUR_BLYNK_AUTH_TOKEN"

// ---- 5. E-mail sender for the camera photos (SMTP, SSL port 465) ------------------
//  Recipient: on the device, Alarm page > gear > E-mail address.
//  Gmail: Google account > Security > 2-Step Verification on > App passwords,
//  create one ("Tab5") and enter the 16 characters below (NOT your Gmail password).
//  Others: Yandex smtp.yandex.com, Yahoo smtp.mail.yahoo.com, GMX mail.gmx.net.
#define MAIL_SMTP_HOST       "smtp.gmail.com"
#define MAIL_SMTP_PORT       465
#define MAIL_SMTP_USER       "YOUR_SENDER@gmail.com"
#define MAIL_SMTP_PASSWORD   "YOUR_APP_PASSWORD"
#define MAIL_FROM_NAME       "Tab5 Home"      // name shown as the sender

// ---- 6. Telegram bot ---------------------------------------------------------
//  1. Telegram > @BotFather > /newbot: you get a token like 123456789:AAE...
//  2. Upload, open your bot, send /start: the panel answers with your chat ID.
//  3. Enter the ID(s) below (several: "11111111,22222222") and upload again.
#define TELEGRAM_BOT_TOKEN   "YOUR_TELEGRAM_BOT_TOKEN"
#define TELEGRAM_CHAT_IDS    ""

// ---- 7. MQTT / Home Assistant (empty URI = off) ----------------------------------
//  e.g. "mqtt://192.168.1.10:1883" (Mosquitto add-on). The panel appears in
//  Home Assistant by itself (MQTT discovery).
#define MQTT_URI             ""
#define MQTT_USER            ""
#define MQTT_PASSWORD        ""
#define MQTT_DISCOVERY       "homeassistant"

// ---- 8. Update over Wi-Fi (OTA) and web page ------------------------------------
//  http://tab5-home.local/  (/update, /model) - user "admin", this password.
//  At least 8 characters, otherwise OTA and the web page stay off.
#define OTA_HOSTNAME         "tab5-home"
#define OTA_PASSWORD         "YOUR_OTA_PASSWORD"
