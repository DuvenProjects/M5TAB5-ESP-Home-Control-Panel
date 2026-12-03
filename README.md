# ESP Home Control Panel

**A smart-home control panel for the M5Stack Tab5 (ESP32-P4, 5" 1280 × 720 touch screen), written in Arduino C++ with LVGL 9.**

One touch screen for climate control, weather, blinds, RGB lighting, scenes, an alarm system with camera and person detection, and indoor air quality. You can control it from your phone with **Telegram** and **Blynk**, connect it to **Home Assistant** over MQTT, and manage it in the browser on its own **web panel**. Optional wireless units add an outdoor sensor, a fire / smoke / gas detector and a doorbell with a camera.

![Platform](https://img.shields.io/badge/platform-M5Stack%20Tab5%20(ESP32--P4)-blue)
![Framework](https://img.shields.io/badge/framework-Arduino-00979D)
![LVGL](https://img.shields.io/badge/LVGL-9.2-orange)
![Languages](https://img.shields.io/badge/UI-6%20languages-green)
![Version](https://img.shields.io/badge/version-2.0.0-brightgreen)
![License](https://img.shields.io/badge/license-MIT-lightgrey)

🇹🇷 [Türkçe açıklama: README.tr.md](README.tr.md)

![Screens](docs/overview.png)

> ### 🆕 Version 2.0.0
> - **One settings file:** every password, key and token goes into `user_config.h`.
> - **Web panel** at `http://tab5-home.local/`: status, last fault, events, firmware and model upload.
> - **Telegram bot:** status, photo, alarm and climate from your phone, with notifications.
> - **Person detection (AI):** the motion alarm rings only when the camera sees a person.
> - **Smart climate:** weekly schedule, learned pre-heating, window-open detection, energy costs.
> - **More stable:** internal RAM kept free, restart diagnosis, watchdog.
>
> Full list: [CHANGELOG.md](CHANGELOG.md)

---

## Contents

- [Overview](#overview)
- [Screenshots](#screenshots)
- [Features](#features)
- [Hardware](#hardware)
- [Software requirements](#software-requirements)
- [Quick start](#quick-start)
- [Configuration (`user_config.h`)](#configuration-user_configh)
- [Partition table](#partition-table)
- [Climate (HVAC)](#climate-hvac)
- [Alarm system](#alarm-system)
- [Camera, e-mail and person detection](#camera-e-mail-and-person-detection)
- [Telegram bot](#telegram-bot)
- [Web panel and update over Wi-Fi](#web-panel-and-update-over-wi-fi)
- [Home Assistant (MQTT)](#home-assistant-mqtt)
- [Blynk](#blynk)
- [History, display and power](#history-display-and-power)
- [Wireless units (UDP)](#wireless-units-udp)
- [Doorbell and voice commands](#doorbell-and-voice-commands)
- [Project structure](#project-structure)
- [Development](#development)
- [Troubleshooting](#troubleshooting)
- [Security and safety](#security-and-safety)
- [Credits and license](#credits-and-license)

---

## Overview

```mermaid
flowchart LR
  subgraph Tab5["M5Stack Tab5 (ESP32-P4)"]
    UI["Touch UI (LVGL 9)"]
    CAM["Camera + AI"]
    WEB["Web panel"]
  end
  AHT["AHT10<br/>temp / humidity"] -- I2C --> Tab5
  ENS["ENS160<br/>air quality"] -- I2C --> Tab5
  PIR["PIR sensor"] --> Tab5
  Tab5 --> OUT["Relays · blinds · RGB strip<br/>HVAC LEDs / PWM"]
  OU["Outdoor unit"] -- "UDP 4210" --> Tab5
  AU["Fire / smoke / gas unit"] -- "UDP 4210" --> Tab5
  DB["Doorbell (ESP32-CAM)"] -- "UDP 4210" --> Tab5
  OWM["OpenWeatherMap"] -- HTTP --> Tab5
  Tab5 <-- "Blynk IoT" --> APP["Blynk app"]
  Tab5 <-- "Bot API" --> TG["Telegram"]
  Tab5 <-- MQTT --> HA["Home Assistant"]
  Tab5 -- SMTP --> MAIL["E-mail"]
```

---

## Screenshots

*Rendered from the real LVGL code in a desktop simulator with demo data; all images are in [`docs/`](docs/).*

### Landscape

| | |
|---|---|
| **Home**<br>![Home](docs/01_home.png) | **Home (light theme)**<br>![Home (light theme)](docs/14_home_light.png) |
| **Clock styles**<br>![Clock styles](docs/02_clock_styles.png) | **Climate (HVAC)**<br>![Climate (HVAC)](docs/03_hvac.png) |
| **Weather**<br>![Weather](docs/04_weather.png) | **Blinds**<br>![Blinds](docs/05_blinds.png) |
| **RGB light**<br>![RGB light](docs/06_rgb.png) | **Scenes**<br>![Scenes](docs/07_scenes.png) |
| **Alarm**<br>![Alarm](docs/08_alarm.png) | **Alarm settings**<br>![Alarm settings](docs/16_alarm_settings.png) |
| **Air quality**<br>![Air quality](docs/09_air_quality.png) | **Settings – Display**<br>![Settings – Display](docs/10_settings.png) |
| **Settings – Wi-Fi**<br>![Settings – Wi-Fi](docs/11_settings_wifi.png) | **Settings – Localization**<br>![Settings – Localization](docs/12_settings_localization.png) |
| **Settings – System**<br>![Settings – System](docs/13_settings_system.png) | **Splash screen**<br>![Splash screen](docs/00_splash.png) |

### Portrait

*Settings → Display → Orientation → Portrait (720 × 1280). Images in [`docs/portrait/`](docs/portrait/).*

![Portrait pages](docs/overview_portrait.png)

---

## Features

| Area | Description |
|---|---|
| **Home** | Clock in one of 10 styles (tap to choose), indoor climate with HVAC animation and *Quick*, outdoor values with a 3-day forecast, tiles for blinds, RGB, air quality, scenes and alarm. Top bar: Blynk and motion badges, Wi-Fi, battery / USB, Settings. |
| **Climate (HVAC)** | Auto / Heat / Cool / Dry / Fan, fan auto + 3 speeds, heating and cooling targets, humidity target in Dry. *Quick* start with confirmation, safety stops, monthly run time. **Smart climate:** weekly schedule, learned pre-heating, window-open pause, fresh air reminder, energy and cost. |
| **Weather** | OpenWeatherMap: current values, 24 h chart, 5-day forecast, details, air pollution, sunrise / sunset. |
| **Outdoor values** | From your own outdoor unit (UDP), OpenWeatherMap as fallback. |
| **Blinds** | Two motorised blinds drawn as animated windows; drag to set the position. |
| **RGB light** | Colour wheel, brightness, presets, effects (breathe, rainbow, candle). |
| **Scenes** | Morning, Day, Away, Movie, Relax, Party, Night, All off. |
| **Alarm** | Motion (PIR) and fire / smoke / gas groups, one PIN disarms all, sirens with own volume, **tamper alarm** (panel moved / removed), **power cut alarm**. |
| **Camera** | Photo on alarm or on request, by e-mail and Telegram, photo archive, **person detection** (ESP-DL). |
| **Air quality** | ENS160: AQI, eCO2, TVOC, 2-hour chart. |
| **Remote** | **Telegram** bot, **Blynk** app, **Home Assistant** (MQTT discovery), **web panel**, update over Wi-Fi. |
| **History** | Event log with filter, last 12 photos, optional microSD copy. |
| **Settings** | Display (brightness or automatic, sleep, orientation, rotation or automatic, knock to wake, theme, °C / °F, motion sensor), Wi-Fi, 6 languages, time zone and formats, system (volume, microphone, history, information, restart). |
| **Diagnosis** | Main loop watchdog, reset reason, last fault with full details (also on the web panel), system snapshots. |
| **Languages** | English, Türkçe, Deutsch, Français, Español, 中文 - every text is translated. |

All settings and states are stored in the flash (NVS) and restored at power-up. All outputs are switched off at boot.

---

## Hardware

### Main unit

| Part | Notes |
|---|---|
| **M5Stack Tab5** | ESP32-P4 + ESP32-C6 (Wi-Fi 6), 1280 × 720 touch screen, camera, BMI270, battery |
| **AHT10 / AHT20** | Indoor temperature / humidity, I2C 0x38 |
| **ENS160** | Air quality, I2C 0x53 (same bus) |
| **PIR sensor** | e.g. HC-SR501 / AM312 |
| **Relay board, H-bridge, MOSFETs** | Heating / cooling relays, blind motors, RGB strip |

| Function | GPIO | Defined in |
|---|---|---|
| AHT10 + ENS160 SDA / SCL | G7 / G6 | `hvac.h` |
| Heating / cooling relay | G17 / G45 | `hvac.h` |
| Heating / cooling LED | G52 / G5 | `hvac.h` |
| Fan PWM / Dry PWM | G19 / G18 | `hvac.h` |
| PIR motion sensor | G16 | `app_data.h` |
| RGB red / green / blue (PWM) | G2 / G48 / G47 | `app_data.h` |
| Blind 1 open / close | G3 / G4 | `app_data.h` |
| Blind 2 open / close | G35 / G51 | `app_data.h` |

> ⚠️ The GPIOs use 3.3 V logic. Drive motors, LED strips and mains devices only through relay boards, an H-bridge or MOSFETs.

### Optional wireless units

| Unit | Hardware | Sketch |
|---|---|---|
| Outdoor unit | Any ESP32 / ESP8266 with a temperature / humidity sensor | your own (packet format below) |
| Fire / smoke / gas unit | LOLIN ESP32-S2 mini + KY-026, MQ-2, MQ-5 | [`extras/alarm_unit/`](extras/alarm_unit/alarm_unit.ino) |
| Doorbell with camera | AI-Thinker ESP32-CAM + push button | [`extras/doorbell_cam/`](extras/doorbell_cam/doorbell_cam.ino) |

---

## Software requirements

**Arduino IDE 2.x** and **esp32 by Espressif 3.3.11 or newer** (tested with 3.3.13).

| Board setting | Value |
|---|---|
| Board | **M5Tab5** |
| PSRAM | Enabled |
| Flash size | 16 MB |
| Partition scheme | Default (2 × 6.5 MB app) - or the project's own table, see [Partition table](#partition-table) |

| Library (Library Manager) | Version |
|---|---|
| M5Unified (+ M5GFX) | latest |
| **lvgl** | **9.2.x** (not 8.x) |
| ArduinoJson | 7.x |
| DFRobot_ENS160 | latest |
| Blynk (Volodymyr Shymanskyy) | 1.3+ |

The camera (`ESP_Video`), the JPEG engine, ESP-DL (person detection), ESP-SR (voice) and the MQTT client come with the esp32 package.

> 💡 If a library offers to install dependencies that would replace LVGL 9 with 8.x, choose **"Install without dependencies"**.

---

## Quick start

1. Download the project. The folder must have the name of the `.ino` file (`main/main.ino`).
2. Copy **`lv_conf.h`** to `Documents/Arduino/libraries/`, next to the `lvgl` folder.
3. Fill in **`user_config.h`** (see below). Everything left as a placeholder simply stays off.
4. Choose the board settings above, compile and upload **over USB** the first time.
5. On the Tab5 choose a network in **Settings → Wi-Fi** if you did not set one.
6. Open **`http://tab5-home.local/`** in the browser (user `admin`, your `OTA_PASSWORD`). Further updates can go over Wi-Fi.

> Updating from 1.x: delete the old project folder first, then copy your values into the new `user_config.h`. Settings stored on the device are kept.

---

## Configuration (`user_config.h`)

All personal settings are in **one file**:

| Section | Settings |
|---|---|
| 1. Wi-Fi | `DEF_WIFI_SSID`, `DEF_WIFI_PASS` (first start; can be changed on the device) |
| 2. Weather | `DEF_OWM_API_KEY`, `DEF_CITY`, `DEF_LATITUDE`, `DEF_LONGITUDE`, `DEF_TZ_OFFSET` |
| 3. Alarm | `DEF_ALARM_PIN` (first start; change it on the device) |
| 4. Blynk | `BLYNK_TEMPLATE_ID`, `BLYNK_TEMPLATE_NAME`, `BLYNK_AUTH_TOKEN` |
| 5. E-mail sender | `MAIL_SMTP_HOST`, `MAIL_SMTP_PORT`, `MAIL_SMTP_USER`, `MAIL_SMTP_PASSWORD`, `MAIL_FROM_NAME` |
| 6. Telegram | `TELEGRAM_BOT_TOKEN`, `TELEGRAM_CHAT_IDS` |
| 7. MQTT | `MQTT_URI`, `MQTT_USER`, `MQTT_PASSWORD`, `MQTT_DISCOVERY` |
| 8. Web panel / OTA | `OTA_HOSTNAME`, `OTA_PASSWORD` (8+ characters) |

> 💡 Keep a copy of your filled-in `user_config.h` outside the project folder and copy it back after extracting a new version.

Other files with options (no personal data):

| File | Settings |
|---|---|
| `app_data.h` | Pins (PIR, RGB, blinds) |
| `hvac.h` | HVAC and sensor pins, relay / LED active level |
| `blynk.h` | Blynk virtual pins |
| `udp_th.h` | Static IP of the Tab5, outdoor unit id / port |
| `udp_alarm.h` | Alarm unit id / port, offline time |
| `mail_config.h` | Camera rotation, JPEG quality, white balance, `CAM_ENABLE`, SMTP root certificate |
| `ai.h` / `voice.h` | `AI_ENABLE` (person detection), `VOICE_ENABLE` (voice build) |
| `smart.h` | Currency of the energy costs |

---

## Partition table

The 16 MB flash holds the program, the settings (NVS) and the file space (LittleFS: event log, photo archive, person model).

| Table | Program | File space | Wi-Fi update | Use |
|---|---|---|---|---|
| Default (board menu) | 2 × 6.5 MB | 3.4 MB | yes | normal build (~5.5 MB) |
| [`extras/partitions/partitions.csv`](extras/partitions/partitions.csv) | 2 × 7.25 MB | 1.4 MB | yes | builds above 6.5 MB |
| [`extras/partitions/partitions_no_ota.csv`](extras/partitions/partitions_no_ota.csv) | 8 MB | 7.9 MB | no (USB only) | very large builds |
| [`extras/voice/partitions.csv`](extras/voice/partitions.csv) | 2 × 5.5 MB | 1.6 MB + 3.25 MB speech models | yes | voice build |

To use one: copy it **next to `main.ino` as `partitions.csv`** - the Arduino core uses it automatically - and upload **once over USB**. The settings (NVS at 0x9000) are kept; the file space is formatted once (upload the person model again). The file-space partition must be named **`spiffs`**. If the IDE still says *"Maximum is 6553600 bytes"*, set `m5stack_tab5.menu.PartitionScheme.default.upload.maximum_size=7602176` in the esp32 package's `boards.txt`.

---

## Climate (HVAC)

- **Modes:** Auto (heating and cooling targets), Heat, Cool, Dry (humidity target), Fan; fan auto or 3 speeds.
- **Hysteresis control** with the AHT10 / AHT20 (own driver, no freeze on I2C errors).
- **Safety:** every output off on a sensor error, heating stops above 30 °C, heating / cooling / dry stop after 2 h of continuous run.
- **Quick:** starts heating / cooling at once when the hysteresis rules allow it. Pressed while heating or cooling runs it asks *Keep running / Cancel run*; a cancelled run stays off for 1 minute, then the thermostat decides again.
- **Smart climate** (⚙ button in the card, next to ⓘ):

| Tab | Function |
|---|---|
| **Schedule** | Mon–Fri and Sat–Sun, up to 4 times a day; at each time the target of the active mode is set. |
| **Energy** | kWh and cost of the last 12 months from the device power and the price per kWh. |
| **Options** | **Learned pre-heating** (starts early enough for the next warmer period), **window-open detection** (temperature drop → 15 min pause), **fresh air reminder** (eCO2 ≥ 1200 ppm). |

---

## Alarm system

| Group | Triggered by | Switch | Blynk |
|---|---|---|---|
| **Motion alarm** | PIR sensor (with person check if enabled), tamper alarm | Alarm page, Telegram, HA | V11 |
| **Fire, smoke and gas** | wireless alarm unit | Alarm page | V18 |

- Switching **on** needs no PIN; switching **off** needs the PIN. One PIN entry disarms **all** groups and stops the siren (Blynk V19, Telegram `/alarm_kapat` do the same).
- On an alarm the panel opens the Alarm page, blinks, sounds the siren (motion: two-tone warble, fire / smoke / gas: temporal-3), names the cause and notifies Blynk, Telegram and Home Assistant. The camera takes a photo.
- **Sirens:** on / off per alarm (speaker buttons), own volume per tone in the **Alarm settings** window (gear on the Alarm page) or Blynk V25 / V26.
- **Tamper alarm:** while the motion alarm is armed, the BMI270 watches the panel position; moved, tilted or taken off the wall → alarm.
- Own sensors can raise an alarm from code: `ui_alarm_trigger("Front door");`

---

## Camera, e-mail and person detection

![Alarm settings](docs/16_alarm_settings.png)

**E-mail**
1. Sender account in `user_config.h`. Gmail: turn on 2-step verification, create an **app password** and enter it as `MAIL_SMTP_PASSWORD`. Other providers: SMTP over SSL on port 465.
2. Recipient: Alarm page → ⚙ → *E-mail address*.
3. Test: *Send photo now*. The status line and the History show the result or the exact error (step, TLS error, free RAM).

**Photos:** 1280 × 720 JPEG, taken when exposure and colours have settled, with own white balance. *Photo rotation* per orientation in the Alarm settings window. Every photo is also kept in the photo archive (last 12) and sent to Telegram.

**Person detection (AI)** - the motion alarm rings only when the camera sees a person:
1. Download **`pedestrian_detect_pico_s8_v1.espdl`** from [github.com/espressif/esp-dl](https://github.com/espressif/esp-dl) → `models/pedestrian_detect/models/p4/`.
2. Upload it on the **web panel** (card *Person detection model*).
3. Alarm page → ⚙ → *Person check (AI)* shows the state and the last score.

Without a person the photo goes to the History only. Without the model or with the camera off the alarm rings at once (fail-safe). The alarm comes ~3–7 s later (camera start + exposure).

---

## Telegram bot

1. In Telegram open **@BotFather**, send `/newbot`, copy the token into `TELEGRAM_BOT_TOKEN`, upload.
2. Open your bot and send `/start`: the panel answers with your **chat ID**. Enter it in `TELEGRAM_CHAT_IDS` (several: `"111,222"`) and upload again.
3. `/start` again shows the button keyboard.

| Command (Turkish / English) | Action |
|---|---|
| `/durum` · `/status` | Indoor / outdoor values, HVAC, alarms, air quality, power |
| `/foto` · `/photo` | Camera photo to this chat |
| `/alarm_kur` · `/arm` | Motion alarm on |
| `/alarm_kapat` · `/disarm` | Every alarm off |
| `/klima_ac`, `/klima_kapat` · `/hvac_on`, `/hvac_off` | HVAC on / off |
| `/hizli` · `/quick` | Quick start / cancel |
| `/hedef 22.5` · `/target 22.5` | Temperature target |

**Automatic messages:** alarms with photo, power cut / back / low battery, panel moved, window open, fresh air, doorbell. Only the listed chat IDs are obeyed.

> A bot token can be read by **one** device only. If two devices or programs use the same bot, the panel shows *"another device uses this bot token"* - use a separate bot for the panel.

---

## Web panel and update over Wi-Fi

Open **`http://tab5-home.local/`** (or `http://<IP>/`), user **`admin`**, password **`OTA_PASSWORD`**. The page works without internet, in dark / light mode, on the phone and the desktop.

| Card | Content |
|---|---|
| Status tiles | Uptime, Wi-Fi, RAM (free / lowest), PSRAM, file space, firmware slot, Telegram |
| Last fault | Complete record of the last unexpected restart, *Copy*, *Clear* |
| Recent events | Newest 60 entries of the event log |
| Firmware update | `main.ino.bin` (Arduino IDE: *Sketch → Export Compiled Binary*), drag and drop, progress, checks (no `merged.bin`, slot size) |
| Person detection model | `.espdl` upload with header and space check |
| Speech models | `srmodels.bin` (voice build only) |
| Restart | Saves, switches the outputs off, restarts |

**Arduino IDE over the network:** *Tools → Port → tab5-home at 192.168.x.x*, upload as usual (asks for `OTA_PASSWORD`).

---

## Home Assistant (MQTT)

Set `MQTT_URI` (e.g. `mqtt://192.168.1.10:1883`), `MQTT_USER`, `MQTT_PASSWORD`. The device **Tab5 Home** appears by itself (MQTT discovery):

| Entity | Function |
|---|---|
| Climate *HVAC* | off / auto / heat / cool / dry / fan_only, target, room temperature, action |
| Alarm panel | arm (away) / disarm, *triggered* while ringing |
| Sensors | room / outdoor temperature and humidity, eCO2, TVOC, air quality index, battery |
| Binary sensors | motion, power cut, fire, smoke, gas |
| Switch / buttons | camera on / off, *Take photo*, *Quick* |
| Camera | last photo |

Apple Home / Google Home / Matter: add the entities to the *HomeKit Bridge* or *Matter Bridge* of Home Assistant.

---

## Blynk

In [Blynk.Console](https://blynk.cloud) create a template with these datastreams and copy template id, name and auth token into `user_config.h`.

| Pin | Name | Type | Direction | Widget |
|---|---|---|---|---|
| V0 | HVAC power | Integer 0–1 | app ↔ device | Switch |
| V1 / V2 | Target down / up | Integer 0–1 | app → device | Button (push) |
| V3 | HVAC target | Double 10–30 | device → app | Value |
| V4 / V5 | Indoor temperature / humidity | Double | device → app | Value / Gauge |
| V6 / V7 | Outdoor temperature / humidity | Double | device → app | Value / Gauge |
| V8 / V9 / V10 | HVAC on / heating / cooling LED | Integer 0–255 | device → app | LED |
| V11 | Motion alarm on | Integer 0–1 | app ↔ device | Switch |
| V12 / V13 | Motion armed / alarm ringing LED | Integer 0–255 | device → app | LED |
| V14 / V15 / V16 / V17 | AQI / eCO2 / TVOC / air quality text | Integer / String | device → app | Value / Label |
| V18 | Fire / smoke / gas alarm on | Integer 0–1 | app ↔ device | Switch |
| V19 | Disarm all | Integer 0–1 | app → device | Button (push) |
| V20 / V21 / V22 / V23 | Fire / smoke / gas / armed LED | Integer 0–255 | device → app | LED |
| V24 | Alarm text | String | device → app | Label |
| V25 / V26 | Siren volume motion / fire-smoke-gas | Integer 0–100 | app ↔ device | Slider |
| V27 / V28 / V29 | Camera on / take photo / camera status | Integer / String | ↔ / → / ← | Switch / Button / Label |

**Events** (*Events & Notifications*, push on): **`alarm`** (every alarm with its cause) and **`power`** (power cut / back).
Blynk can be switched off in **Settings → System**.

---

## History, display and power

- **History** (*Settings → System → History*): alarms, arming, climate, power, photos, network, Telegram, updates and every start with its reason; filter by category; tab *Photos* shows the last 12 photos full screen. Stored in LittleFS. Optional **copy to microSD** (`/tab5/events.csv`, `/tab5/photos/`).
- **Automatic brightness:** the set brightness by day, 30 % at night, smooth around sunrise / sunset.
- **Automatic 180° rotation** from the motion sensor, **knock to wake** while the screen is dark.
- **Screen sleep:** slider *Never, 5 s … 30 min*; the PIR sensor and a touch wake the screen.
- **Power cut (UPS mode):** with the battery the panel keeps running; after 10 s on battery a message to Telegram and Blynk (`power`), again when the power is back (with duration) and at 20 % / 10 % battery.

---

## Wireless units (UDP)

All units send small JSON packets to UDP port **4210**. The Tab5 uses the static address **192.168.1.50** (`UDP_USE_STATIC_IP` in `udp_th.h`; adapt `UDP_LOCAL_IP`, `UDP_GATEWAY`, `UDP_SUBNET`, `UDP_DNS`, or set `0` for DHCP).

**Outdoor unit**
```json
{"id":"s2mini","seq":12,"t":23.45,"h":48.20}
```
After 1 minute without a packet, Home shows OpenWeatherMap values (orange label) and switches back with the next packet.

**Fire / smoke / gas unit**
```json
{"id":"s2mini_alarm","seq":7,"fire":0,"smoke":1,"gas":0}
```
Sent on every change and every 10 s; after 90 s without a packet the Alarm page shows *Alarm unit not responding*.

| Sensor | Supply | Output → ESP32-S2 mini |
|---|---|---|
| KY-026 flame | 3V3 | DO → GPIO 7 |
| MQ-2 smoke | 5 V | AO → divider (10 kΩ / 20 kΩ) → GPIO 3 |
| MQ-5 gas | 5 V | AO → divider (10 kΩ / 20 kΩ) → GPIO 5 |

> ⚠️ The MQ modules output up to 5 V: always use the voltage divider.

**Doorbell**
```json
{"id":"doorbell","ev":"ring","cam":"http://<IP>/capture"}
```

---

## Doorbell and voice commands

**Doorbell with camera** ([`extras/doorbell_cam/`](extras/doorbell_cam/doorbell_cam.ino), ESP32-CAM, button between GPIO 13 and GND): ding-dong on the panel, the screen wakes and shows the door camera full screen (new picture every second for 60 s), the first picture goes to Telegram and the History.

**Voice commands** (optional build, offline with ESP-SR): say **"Hi ESP"**, then an English command - *turn on / off the heater, quick heat, arm the alarm, take a photo, show the weather, go home, turn on / off the light, open / close the blinds*. Disarming is never possible by voice.
1. `voice.h`: `VOICE_ENABLE 1`, `ai.h`: `AI_ENABLE 0` (both do not fit together).
2. Copy `extras/voice/partitions.csv` next to `main.ino`, upload once over USB.
3. Upload `srmodels.bin` on the web panel, restart, switch on *Settings → System → Microphone*.

---

## Project structure

| File | Purpose |
|---|---|
| `main.ino` | Display / touch driver, global `AppData g_data`, calls `ui.init()` |
| **`user_config.h`** | **All personal settings** |
| `ui.*` | Page switching, data storage, time, PIR, alarm logic, battery state, main loop work |
| `menu.*` · `splash.*` · `theme.*` | Common top bar · start-up screen · dark / light colours |
| `home.*` `clock.*` `weather.*` `hvac.*` `lights.*` `rgb.*` `scene.*` `alarm.*` `aq.*` `settings.*` | One file pair per page; all LVGL code of a page lives in its `.cpp` |
| `smart.*` | Smart climate: schedule, pre-heating, window, fresh air, energy |
| `alarm_sound.*` | Siren tones and volumes (own speaker channel) |
| `camera_mail.*` · `mail_config.h` | Camera photo, JPEG, e-mail (own task) · camera options |
| `ai.*` | Person detection (ESP-DL) |
| `guard.*` | Power cut, tamper alarm, auto rotation, knock to wake (BMI270) |
| `telegram.*` | Telegram bot (own task, kept-alive TLS link) |
| `ota.*` · `web_page.h` | Web server, update over Wi-Fi, uploads · web panel page |
| `mqtt.*` | Home Assistant over MQTT |
| `blynk.*` | Blynk IoT (own task, no LVGL code) |
| `events.*` | Event log, photo archive, History window, hardware JPEG decoder |
| `doorbell.*` · `voice.*` | Doorbell window · voice commands (optional) |
| `udp_th.*` · `udp_alarm.*` | Outdoor unit and alarm unit receivers |
| `health.*` · `sysinfo.*` | Watchdog, restart diagnosis · CPU load, run time statistics |
| `lang.*` · `fonts_ui.c` · `*_icons.c` | Translations, fonts and icons (generated) |
| `app_data.h` · `lv_conf.h` | Global data, defaults, pins · LVGL configuration |
| `tools/` | Python generators for translations, fonts and icons |
| `extras/` | Alarm unit, doorbell camera, partition tables |
| `docs/` | Screenshots, detailed 1.x history |

---

## Development

**Add or change texts**
1. Edit `tools/strings.py` (one line per text with all six languages).
2. Run from the sketch folder:
   ```bash
   python3 tools/make_lang.py
   python3 tools/make_fonts.py
   ```
   Needs Python 3 with **Pillow** and **fontTools**, plus the **Inter** and **Noto Sans CJK** fonts (paths at the top of `make_fonts.py`).

**Rules**
- Each page keeps its LVGL code in its own `.cpp`.
- Background modules (`blynk`, `telegram`, `mqtt`, `udp_*`, `sysinfo`) contain no LVGL calls; they hand work to the main thread.
- Everything that touches the UI or the HVAC runs in the LVGL (main) thread.
- Long network or camera work runs in its own task and reports its stage to `health` (watchdog diagnosis).

---

## Troubleshooting

| Problem | Solution |
|---|---|
| Errors like `lv_button_create was not declared` | LVGL 8 is installed. Install **lvgl 9.2.x** and keep only one `lvgl` folder. |
| "defined twice" errors after an update | Old files left in the folder: delete the project folder, extract again. |
| Sketch too big / model upload fails | See [Partition table](#partition-table). |
| No weather data | Check the API key (new keys need up to 2 h) and the status line on the Weather page. |
| No internet with the static IP | Adapt `udp_th.h` to your network or set `UDP_USE_STATIC_IP 0`. |
| No outdoor values / alarm unit offline | Check target IP, port and `id` of the sender; `UDP_DEBUG 1` prints every packet. |
| Telegram: *another device uses this bot token* | Another device or program reads the same bot. Stop it or create a new bot for the panel. |
| Telegram: *token refused* | Wrong `TELEGRAM_BOT_TOKEN`. |
| E-mail: `password: 535 …` | Gmail needs an **app password**, not the normal password. |
| E-mail: `upload … RAM … KB` | Too little internal RAM at that moment; look at the RAM tile of the web panel and report the values. |
| Photo turned | Alarm page → ⚙ → *Photo rotation*. |
| Panel restarted by itself | Web panel → *Last fault* (or Settings → System → Information → Details): *Copy* and report it. |
| Short blue / cyan flash while the camera works or an update runs | Known limitation of the early ESP32-P4 (PSRAM bandwidth for the display); harmless, recovers at once. |
| Bright cyan screen during a restart | Only for a moment while the display signal is missing; software restarts darken the screen first. |

---

## Security and safety

- **Never publish `user_config.h` with real values.** If a key or password was published, regenerate it.
- Change the default alarm PIN `1234` and use a strong `OTA_PASSWORD` - it protects the web panel and the updates.
- Allow only your own chat IDs in `TELEGRAM_CHAT_IDS`.
- This project switches relays, motors and heating / cooling devices. You build and use the hardware at your own risk; mains-voltage work must be done by a qualified person.
- The flame / smoke / gas modules are hobby parts and **do not replace certified smoke and gas detectors**. The person detection can miss a person or see one where there is none.

---

## Credits and license

- [LVGL](https://lvgl.io) · [M5Unified / M5GFX](https://github.com/m5stack/M5Unified) · [ArduinoJson](https://arduinojson.org) · [Blynk IoT](https://blynk.io) · [ESP-DL](https://github.com/espressif/esp-dl) · [ESP-SR](https://github.com/espressif/esp-sr) · [OpenWeatherMap](https://openweathermap.org)
- Fonts: [Inter](https://rsms.me/inter/) and [Noto Sans CJK](https://github.com/notofonts/noto-cjk) (SIL Open Font License 1.1), Montserrat (part of LVGL)

Released under the **MIT License**, see [LICENSE](LICENSE). Libraries and fonts keep their own licenses.

---

**Created by Selcuk**
