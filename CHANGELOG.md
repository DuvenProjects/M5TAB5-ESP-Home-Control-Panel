# Changelog

All notable changes to **ESP Home Control Panel** (M5Stack Tab5) are listed here.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses [Semantic Versioning](https://semver.org/).
The version shown on the device is `SETTINGS_VERSION` in `settings.h`.

🇹🇷 Turkish version: [README.tr.md → Sürüm geçmişi](README.tr.md#sürüm-geçmişi)
📜 Every 1.x step in detail: [docs/CHANGELOG_v1.md](docs/CHANGELOG_v1.md)

## [2.0.0] - 2026-12-03

Second major version. It brings together everything built since 1.0.0, with one
configuration file, a web panel, Telegram, person detection and a much more
stable system. **Upgrade notes** are at the end of this entry.

### Configuration and set-up
- **`user_config.h`:** every personal setting in one file - Wi-Fi, OpenWeatherMap key, city / coordinates / time zone, alarm PIN, Blynk, e-mail sender, Telegram, MQTT and the Wi-Fi update password. Placeholders switch a feature off; the panel works without them.
- **Partition tables** in `extras/partitions/`: 2 × 7.25 MB app with Wi-Fi update and 1.4 MB file space (for builds above 6.5 MB), or 8 MB app and 7.9 MB file space without Wi-Fi update. Voice build: `extras/voice/partitions.csv`.

### User interface
- **Portrait orientation** (720 × 1280) for every page, next to landscape; rotation 0 / 180°, also automatic from the motion sensor.
- **10 clock styles** for the Home clock (5 digital, 5 analog).
- **Blinds** drawn as animated windows (drag to set the position), **RGB colour wheel**.
- **Top bar:** Blynk and motion as round icon badges, a larger blue Settings button on Home, the close button in exactly the same size and place on every page, wider gaps between the icons.
- **Climate page:** smart climate and information buttons inside the card next to Quick, large touch targets.
- **Screen sleep slider** rising from left to right (Never, 5 s ... 30 min).
- **Automatic brightness** from sunrise / sunset, **knock to wake**.

### Climate (HVAC)
- **Quick mode:** starts heating / cooling at once when the hysteresis rules allow it; pressed during a run it asks *Keep running / Cancel run*; a cancelled run stays off for 1 minute, then the thermostat decides again.
- **Smart climate** window: weekly schedule (4 times a day, Mon-Fri / Sat-Sun), learned pre-heating, window-open detection (15 min pause), fresh air reminder (eCO2), energy and cost of the last 12 months.
- Own AHT10 / AHT20 driver with time limits (no freeze on an I2C error).

### Security
- **Alarm sirens** per alarm type with own volume; the microphone pauses while the siren plays.
- **Camera photo** on alarm (SC2356 over MIPI-CSI, hardware JPEG, settled exposure, own white balance), sent by **e-mail** (SMTP over SSL, 3 attempts) and **Telegram**, kept in the photo archive.
- **Person check (AI):** with the ESP-DL pedestrian model the motion alarm rings only when the camera sees a person; otherwise the photo goes to the history only. Fail-safe: no model / no camera → alarm at once.
- **Power cut alarm** (UPS mode) with duration and battery warnings; **tamper alarm** when the panel is moved or removed.
- **Doorbell** with camera picture (ESP32-CAM sketch in `extras/doorbell_cam/`), ding-dong, full-screen picture, Telegram.

### Connectivity
- **Telegram bot:** commands (`/durum`, `/foto`, `/alarm_kur`, `/alarm_kapat`, `/klima_ac`, `/klima_kapat`, `/hizli`, `/hedef 22.5`, English aliases), button keyboard, notifications for alarms, power cut, tamper, window open, fresh air and doorbell; only the allowed chat IDs are obeyed. Clear error texts (another device on the same bot, webhook, token), an old webhook is removed automatically.
- **Web panel** `http://tab5-home.local/` (password protected, works without internet, dark / light, phone and desktop): status tiles (uptime, Wi-Fi, RAM, PSRAM, file space, firmware slot, Telegram), last fault with copy / clear, recent events, firmware update, person model and speech model upload with drag and drop and checks in the browser, restart.
- **Update over Wi-Fi:** Arduino IDE network port and the web panel.
- **MQTT / Home Assistant** with automatic discovery (climate, alarm panel, sensors, camera, buttons).
- **Voice commands** with ESP-SR (optional build, `VOICE_ENABLE`).

### History and storage
- **Event log** of alarms, climate, power, camera, network and system events (LittleFS, 200 in RAM), **photo archive** of the last 12 photos, **History window** with filter and full-screen photos, optional **microSD copy**.

### Stability
- **Internal RAM kept free:** general allocations above 64 bytes go to PSRAM (before, every block up to 4 KB took the internal RAM that Wi-Fi, TLS and the task stacks need; it fell to 2 KB). Fixes failed e-mail uploads and is a likely cause of the system watchdog restarts.
- **Main loop watchdog** (30 s) and **restart diagnosis** that survives the restart: stage markers of the main loop and the tasks, system snapshot every 2 s, core dump summary, *Last fault → Details* on the panel and on the web panel.
- Camera ISP task can no longer block a CPU core; Wi-Fi requests run off the main loop; the internal I2C bus is guarded during camera use.
- The screen goes dark before every software restart (no bright cyan picture while the display signal is missing).
- Mains / battery detection from the battery current; *No battery* below 5.5 V.

### Code
- Comments brought up to date in every file (no more scattered version notes), headers describe each module.
- Builds without compiler warnings.
- `README.md` / `README.tr.md` rewritten by feature, new screenshots, the detailed 1.x history moved to `docs/CHANGELOG_v1.md`.

### Fixed (selection)
- Telegram could send but never read messages (read timeout of 12 ms instead of 12 s).
- E-mail upload broke off when the internal RAM ran out.
- Green / magenta tint and dark photos (exposure not settled, white balance of the camera library not working).
- Crash at start-up with LVGL 9.2 (theme buttons styled before creation).

### Known limitations
- A very short blue / cyan flash of the screen can still appear while the camera streams or an update is written: the display data cannot always be read from PSRAM in time on the early ESP32-P4 (rev < 3). It is harmless and recovers at once. (A lower display refresh rate was tried and removed again: the panel lost its picture.)

### Upgrade notes (from 1.x)
- **Delete the old project folder** before extracting 2.0.0 (old files such as `net_config.h` would cause "defined twice" errors).
- Fill in **`user_config.h`** once (copy your values from the old `app_data.h`, `blynk.h`, `mail_config.h`, `net_config.h`) and keep a copy outside the project folder.
- Saved settings on the device (NVS) are kept; the screen sleep choice is converted automatically.
- Builds larger than 6.5 MB need `extras/partitions/partitions.csv` (upload once over USB, the file space is formatted once: upload the person model again).

## [1.0.0]

First public version: Home dashboard, climate (HVAC), weather, outdoor unit (UDP), blinds, RGB light, scenes, alarm system with the wireless fire / smoke / gas unit, air quality (ENS160), Blynk IoT, settings (display, Wi-Fi, 6 languages, system), splash screen. Details in [docs/CHANGELOG_v1.md](docs/CHANGELOG_v1.md#100).
