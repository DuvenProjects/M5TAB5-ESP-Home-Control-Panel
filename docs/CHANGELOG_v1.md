# Changelog 1.x (detailed)

Detailed history of the 1.x versions of **ESP Home Control Panel** (M5Stack Tab5), from 1.0.0 to 1.9.5.
The summary of all these changes is the **2.0.0** entry in [CHANGELOG.md](../CHANGELOG.md).
File names refer to the version in question (for example `net_config.h`, merged into `user_config.h` in 1.8.2).

## [1.9.5] - 2026-12-03

### Fixed
- Telegram never read messages ("no connection · no answer") while photos and texts still went out: the read timeout was set as `setTimeout(12)`, which is 12 ms (milliseconds in this Arduino core), not 12 s. Every answer of Telegram came "too late". Now 12000 ms. Commands (/durum, /foto, keyboard) work.

## [1.9.4] - 2026-12-03

### Removed
- Lower display refresh rate of v1.9.2 (`display_tune.cpp`, web panel card): the panel lost its picture (grey, washed-out screen that did not recover) after the rate changed during an alarm photo. The display runs at its original rate again. The Telegram changes of v1.9.3 stay.

## [1.9.3] - 2026-12-03

### Fixed
- Telegram: when reading messages fails, the reason is shown (Settings > Information, web panel): "getUpdates 409 another device uses this bot token" (two devices / programs with the same bot), "webhook active", "token refused". Before only "no connection" while photos still went out.
- A webhook left on the bot (blocks reading messages) is removed automatically.

### Added
- Web panel: Telegram status tile.

## [1.9.2] - 2026-12-03

### Fixed
- Short blue / cyan flash of the screen (camera picture, update over Wi-Fi, sometimes in normal use): "MIPI-DSI underrun", the display data could not be read from PSRAM in time (Espressif FAQ: insufficient PSRAM bandwidth, fix: lower DPI clock). New `display_tune.cpp`: the pixel clock is lowered after start (~66 Hz -> ~50 Hz by default, DSI line timing adjusted) and to ~40 Hz while the camera streams or an update runs.

### Added
- Web panel: "Display refresh rate" ~66 / ~50 / ~40 Hz (stored).

## [1.9.1] - 2026-12-03

### Fixed
- Internal RAM ran out (web panel: lowest 2 KB free): every allocation up to 4 KB (all LVGL objects, Strings, JSON) came from the internal RAM that Wi-Fi, TLS and the task stacks need. Now only blocks up to 64 bytes do; the rest goes to PSRAM. Cause of the failed e-mail upload ("upload 44/190 KB, TLS ... RAM 46 KB") and a likely cause of the system watchdog resets.
- E-mail upload waits for the Wi-Fi to send queued data when the internal RAM gets low instead of failing.

## [1.9.0] - 2026-12-03

### Fixed
- E-mail photo: up to 3 attempts; the Telegram link is closed while the mail goes out (RAM, Wi-Fi); short writes are continued.
- E-mail errors now say how far the upload came, the TLS error and the free RAM (History, web panel) instead of the last SMTP reply ("upload: 354 Go ahead").

### Changed
- Camera: MIPI PHY power handling back as before v1.8.9 (it did not stop the cyan flash; the flash comes from the camera stream itself).

## [1.8.9] - 2026-12-03

### Fixed
- Restart: the screen goes dark (backlight off, panel asleep) before every software restart (Settings, web page, update, Telegram) instead of showing a bright cyan picture while the display signal is missing.
- Camera no longer acquires / releases the MIPI PHY power (LDO 3, shared with the display) on every start / stop; a possible cause of a short cyan flash of the screen.

## [1.8.8] - 2026-12-03

### Changed
- Top bar: the close (X) button of every page has exactly the size and place of the Settings button of Home (62 px, same right edge), so nothing jumps when changing pages.
- Home top bar: wider gap between the Blynk and motion badges (24 px).

## [1.8.7] - 2026-12-03

### Changed
- HVAC page: the smart climate (gear) and info buttons are 20 % larger (72 px landscape, 76 px portrait) with a 32 px gap between them and a slightly larger touch area.

## [1.8.6] - 2026-12-03

### Changed
- Home: the blue Settings button is 20 % smaller (62 px, gear 32 px); it stays blue.

## [1.8.5] - 2026-12-03

### Changed
- Settings > Display > Screen sleep: the slider now rises from left to right (Never, 5 s, 15 s, 30 s, 1 min, 5 min, 15 min, 30 min). The stored choice is converted once, nothing has to be set again.

## [1.8.4] - 2026-12-03

### Added
- New web panel at `http://tab5-home.local/` (`web_page.h`, works without internet, dark / light, phone and desktop): status tiles (uptime, Wi-Fi, RAM, PSRAM, file space, firmware slot), last fault with copy / clear, recent events, firmware update, person detection model and speech model upload with drag and drop, progress bar, speed and remaining time, restart button.
- Uploads are checked in the browser first: firmware must be an ESP32 image (0xE9) that fits the update slot (merged.bin is refused), the model must be an `.espdl` file that fits the free file space.
- JSON endpoints `/api/status`, `/api/events`, `/api/clearfault`, `/api/restart` (user `admin`, `OTA_PASSWORD`).
- Turkish page when the panel language is Turkish, English otherwise.

### Changed
- The whole web page now asks for the password (it shows the fault details and the uploads). `/model` and `/voicemodel` lead to the panel page.

## [1.8.3] - 2026-12-03

### Changed
- Home top bar: the Settings button stands out - larger (78 px), blue with a soft glow, bigger white gear.

## [1.8.2] - 2026-12-03

### Added
- `user_config.h`: every personal setting in one file - Wi-Fi, OpenWeatherMap key, city / coordinates / time zone, alarm PIN, Blynk, e-mail sender, Telegram, MQTT, Wi-Fi update password.

### Changed
- `net_config.h` removed; the credentials of `app_data.h`, `blynk.h` and `mail_config.h` moved to `user_config.h` (those files keep pins, virtual pins and camera options).
- Home top bar: Blynk and motion are round icon badges (Blynk "B" with a state ring and dot, motion eye) instead of text pills.
- Top bar: 12 px gap between the Wi-Fi icon and the battery / USB symbol (they touched).
- HVAC page: the smart climate (gear) and info buttons moved from the top bar into the card, left of the Quick button (portrait: right end of the card header).

## [1.8.1] - 2026-12-03

### Added
- `extras/partitions/partitions.csv`: 16 MB layout for builds above 6.5 MB (2 × 7.25 MB app with Wi-Fi update, 1.4 MB LittleFS named `spiffs`, NVS at the same address so settings are kept).
- `extras/partitions/partitions_no_ota.csv`: 8 MB app and 7.9 MB LittleFS, USB update only.

### Changed
- `/model` upload reports the real reason when it fails (no file system, flash full) instead of "Upload failed".
- Serial log says when LittleFS is missing because the partition table has no `spiffs` partition.

## [1.8.0] - 2026-12-01

### Added
- **Doorbell** (`doorbell.cpp`): UDP packet `{"id":"doorbell","ev":"ring","cam":"…"}` on the shared port 4210 (`doorbell_packet()` in `udp_poll()`); ding-dong on the speaker (channel 0, not while the microphone runs), screen wake, full-screen picture window fed by a task that fetches the JPEG (`HTTPClient`, 3 s timeout) every second for 60 s and decodes it with the P4 hardware decoder; the first picture to Telegram and the photo archive; buttons *Send to Telegram* / *Close*; History entry.
- `jpeg_decode_rgb565()` (events.cpp): shared hardware JPEG decoding (one engine, mutex).
- **ESP32-CAM doorbell sketch** `extras/doorbell_cam/` (button GPIO 13, `/capture` JPEG, `/` live page in the browser).
- **Voice commands** (`voice.cpp`, `VOICE_ENABLE`, default 0): ESP-SR of the core via `sr_start()` with the M5Unified microphone as audio source (two queued 16 kHz buffers, no gaps); wake word "Hi ESP", 12 English MultiNet 7 commands (HVAC, Quick, arm, photo, pages, RGB light, blinds; disarm deliberately not); bubble on the screen, History entry.
- `AI_ENABLE` (ai.h, default 1) to build without ESP-DL; partition table `extras/voice/partitions.csv` (2 × 5.5 MB app, 3.25 MB `model`, 1.6 MB LittleFS); web upload of the speech models `/voicemodel` (written to the `model` partition).

### Changed
- Software version **1.8.0**.

## [1.7.0] - 2026-12-01

### Added
- **Person check** (`ai.cpp`, ESP-DL of the core: `dl::Model` + `ImagePreprocessor` + `PicoPostprocessor`, stages 8 / 16 / 32): the PIR motion of an armed alarm starts `cam_request_verify()`; the camera task loads the model (from `/littlefs/person.espdl`, header `EDL` checked), runs it on the settled RGB565 frame and only with a person (score ≥ 0.60) calls `ui_alarm_trigger_src()` with *"(person 87 %)"* and sends the photo; without a person the photo goes to the History only. Fail-safe: no model / camera off / busy / no picture → alarm at once. Switch and state in the Alarm settings window (NVS `ai`).
- **Model upload page** `http://tab5-home.local/model` (basic auth `admin` / `OTA_PASSWORD`), written to `/person.tmp`, then renamed.
- **MQTT / Home Assistant** (`mqtt.cpp`, ESP-IDF MQTT client, settings `MQTT_URI / MQTT_USER / MQTT_PASSWORD / MQTT_DISCOVERY` in `net_config.h`): discovery of climate, alarm_control_panel, 8 sensors, 5 binary sensors, camera switch, *Take photo* / *Quick* buttons and an MQTT camera; state JSON `tab5home/<id>/state` (on change, at least every 60 s), commands `tab5home/<id>/cmd/<name>` applied in the main thread, LWT `tab5home/<id>/avail`, photos to `tab5home/<id>/photo`.
- `hvac_set_mode()`; Information window row *MQTT / Home Assistant*.

### Changed
- Program size 5.5 MB (ESP-DL), still fits the 6.5 MB OTA slots of the default partition scheme.
- Software version **1.7.0**.

## [1.6.0] - 2026-12-01

### Added
- **Event log** (`events.cpp`): `event_log(category, printf...)` from any task; RAM ring of 200 events (PSRAM) + writer task appending to `/ev.log` on LittleFS (partition `spiffs`, rotation to `/ev1.log` at 128 KB); the tail is loaded at start-up. Logged: alarms and their reasons, motion alarm / fire-smoke-gas arming, disarm all, power cut / back / low battery, tamper, HVAC on / off, Quick start / cancel, schedule times, pre-heating, window open, fresh air, photos (and send errors), Wi-Fi reconnects, Telegram commands, OTA start, every start with its reset reason.
- **Photo archive:** every camera photo is kept in `/ph/<epoch>.jpg` (last 12, oldest removed, also when the flash runs low).
- **History window** (Settings → System → History): events newest first with category filter, photos list; a photo is decoded by the P4 hardware JPEG decoder and shown full screen.
- **microSD copy** (switch, NVS `events/sd`, default off): `SD_MMC` slot 0, 1-bit, mounted by the writer task; `/tab5/events.csv` and `/tab5/photos/`.
- **Automatic brightness** (Settings → Display, NVS `abr`): factor 30–100 % of the set brightness from sunrise / sunset of the weather data (07:00 / 19:00 fallback), ±45 min transition, every minute.
- **Automatic 180° rotation** (NVS `arot`): gravity in the screen plane compared with the reference taken when switching on (or after a manual turn); 2 s steady below −0.5 g turns the screen (`settings_set_rotation()`).
- **Knock to wake** (NVS `knock`, default on): jolt > 0.12 g between two samples while the screen is dark.
- One BMI270 sample every 200 ms is shared by tamper alarm, rotation and knock (only read while one of them needs it).

### Changed
- Software version **1.6.0**.

## [1.5.0] - 2026-12-01

### Added
- **Smart climate window** (`smart.cpp`, HVAC page → ⚙ left of ⓘ) with the tabs *Schedule*, *Energy* and *Options*; settings in NVS `smart` (`cfg`, `hist`, `rate`).
- **Weekly schedule:** Mon–Fri and Sat–Sun, 4 times a day each (on / off, ±15 min, ±0.5 °); at every time `hvac_apply_setpoint()` sets the target of the active mode (Heat / Cool / Auto), a manual change stays until the next time. The current period is applied at start-up.
- **Learned pre-heating:** heat-up speed measured every 5 min while heating (from the 5th minute), averaged (EMA 0.3) and saved; the next warmer period starts early by `(target − room) / speed × factor`, factor 1.0–2.0 from the outdoor temperature (+0.2 with a frost forecast for today), at most 3 h.
- **Window open detection:** room temperature every 30 s; a drop (heating) / rise (cooling) of 1 ° within 3 min after the 3rd minute of a run → `hvac_pause(15 min)`, caption *WINDOW OPEN – PAUSED*, toast and Telegram; not again within 30 min.
- **Fresh air reminder:** eCO2 ≥ 1200 ppm for 5 min → toast + Telegram, at most once an hour, reset below 1000 ppm.
- **Energy:** heating / cooling run time of the last 12 months, kWh from the device power (W), cost from the price per kWh, bar chart.
- HVAC API: `hvac_pause()`, `hvac_paused()`, `hvac_mode()`, `hvac_toast()`, `hvac_open_smart()`.

### Changed
- Software version **1.5.0**.

## [1.4.0] - 2026-12-01

### Added
- **Telegram bot** (`telegram.cpp`, account in the new `net_config.h`): one kept-alive TLS connection to api.telegram.org in its own task; commands `/status /photo /arm /disarm /hvac_on /hvac_off /quick /target` (Turkish aliases `/durum /foto /alarm_kur /alarm_kapat /klima_ac /klima_kapat /hizli /hedef`) and a button keyboard in the panel language; only the chat IDs of `TELEGRAM_CHAT_IDS` are obeyed, any other chat gets its chat ID (set-up help). Alarm notifications to every allowed chat; camera photos go to Telegram and / or e-mail (`cam_request_to()`, `CAM_DEST_MAIL / CAM_DEST_TELEGRAM`).
- **Update over Wi-Fi** (`ota.cpp`): ArduinoOTA (Arduino IDE network port, password `OTA_PASSWORD`) and `HTTPUpdateServer` at `http://tab5-home.local/update` (user `admin`); status page `/` with version, memory and the complete last fault record. Own task, progress window on the panel, Telegram pauses during the update.
- **Power cut alarm / UPS mode** (`guard.cpp`): after 10 s on battery a notification to Telegram and the Blynk event `power`; again when the power is back (with the duration) and at 20 % / 10 % battery.
- **Panel moved / removed alarm** (`guard.cpp`): the BMI270 learns the rest position 15 s after arming; a change of the acceleration vector > 0.3 g for 3 samples (0.6 s) triggers the alarm like a motion alarm (siren, photo, notifications). Switch in the Alarm settings window (NVS `guard`).
- `blynk_log_event(code, text)`: queued Blynk notifications from any task.
- `hvac_quick_remote()`: Quick from a remote without the window.
- Information window: *Telegram bot* and *Wi-Fi update* rows. Alarm settings window scrolls.

### Changed
- **Mains / battery detection** from the INA226 battery current (+ charging, − discharging): with a full battery on mains power the panel showed "On battery" (VBUS cannot be measured on the Tab5).
- Watchdog record: stages of the `telegram` and `ota` tasks.
- Software version **1.4.0**.

## [1.3.9] - 2026-12-01

Another watchdog restart (01.12. 09:14) after a slow phase (outdoor value switched to OpenWeatherMap, touch very slow), but *Last fault* had neither a stage nor a task: the stage record of v1.3.4 (normal RAM, `.noinit`) did not survive that restart and there was no core dump. Much more detailed diagnosis.

### Added
- **Fault record in the RTC memory** (`RTC_NOINIT`, LP SRAM, survives every restart except power-on / low voltage): stage markers of the main loop and the background tasks plus a **system snapshot every 2 s** - running time, internal RAM (free / lowest / largest block), PSRAM, main loop passes and longest pause, Wi-Fi, Blynk, age of the last outdoor unit packet and the **3 tasks with the most CPU time** (FreeRTOS run time statistics, % of one core). The snapshot of ~1 min earlier is kept too (trend).
- **Last fault → Details** window (Settings → System → Information): complete record - exact reason (`TASK_WDT` / `INT_WDT` / `SYS_WDT` / `PANIC` ...), date / time, main loop stage and standstill time, stages of the tasks, core dump (task, pc, ra, mcause, or why there is none), both snapshots. The short row shows the reason code, *Stopped at*, *Task* and the busiest task (*CPU: name %*). Same text on the serial monitor at start-up.
- `settings_open_info()` (opens the Information window, used by the simulator).

### Fixed
- **Left-over `isp_task`:** after every camera stop the panel waits up to 0.5 s for `isp_task` to disappear; a task that survived the stop is suspended (it would spin at the CPU forever and slow the panel down) - serial warning and stage `cam=isp_task left over (suspended)`. The priority change touches every running `isp_task`, never a suspended left-over one.
- Software version **1.3.9**.

## [1.3.8] - 2026-11-30

### Changed
- **HVAC Quick – cancelled run:** a run cancelled in the Quick window now stays off for **1 minute** only (`QUICK_HOLD_MS`); then the HVAC is back in standby and the hysteresis rules decide again. Before, it stayed in *STOPPED (QUICK)* until a target or the mode was changed.
- Pressing Quick during that minute always leaves the *stopped* state, also when the hysteresis rules do not allow a start (e.g. the room got warm enough after the stop: toast, then standby). Before, the panel stayed *stopped* and Quick seemed not to work.
- Texts of the Quick window and of the toast updated.

### Fixed
- **Last fault text cut off** after the hour ("29.11.2026 16:0"): the date buffer was too small, the stage / task lines did not show. 
- **Battery shown without a battery:** without a battery the INA226 reads ~4.4 V on the battery input and the level jumped between 0 % and 100 % ("on battery"). The Tab5 battery is a 2-cell pack (6.0 … 8.4 V): below 5.5 V the panel now shows *No battery*.
- **Camera white balance at bright light:** the gains of the own white balance fade to 1 towards bright areas (green 40 … 63) instead of a hard limit, lamps and windows no longer get a pink edge.
- Software version **1.3.8**.

## [1.3.7] - 2026-11-29

### Fixed
- **Green tint of the photos:** the automatic white balance of the camera library does not take effect with the SC2356 / SC202CS profile (its colour correction values are refused by the ISP, `ISP_CCM ... out of range`), the photos stayed green even with settled exposure. Own "gray world" white balance before the JPEG encoding: red and blue are scaled so that their mean equals the green mean (gain 0.6 … 3.0, lookup tables, ~1 M pixels in a few ms); blown-out light (windows, lamps) stays white. Strength `CAM_SOFT_WB` in `mail_config.h` (100 % default, 0 = off). Serial: `[CAM] white balance: red x2.85, blue x1.70`.
- Software version **1.3.7**.

## [1.3.6] - 2026-11-27

### Fixed
- **Photo colours and brightness:** photos were taken after a fixed 1.5 s, before the automatic exposure and white balance of the ISP had settled (the camera starts from zero for every photo); the results changed from photo to photo (magenta or green tint, too dark). The camera now measures brightness and colour of the frames (every 16th pixel, every 150 ms) and takes the picture when they stay the same for 3 checks, at least `CAM_SETTLE_MS` (now 2000) and at most `CAM_SETTLE_MAX_MS` (new, 7000). Serial: `[CAM] picture after 3150 ms (settled): light 31.2/63, r/g 0.98, b/g 1.03`.
- `isp_task` gets priority 4 while frames come (exposure / white balance at full speed) and priority 1 only when the stream is not running (after the start, before the stop) - the watchdog fix of v1.3.5 stays.
- The capture time limit of v1.3.0 could never trigger; replaced by `CAM_SETTLE_MAX_MS`.
- Software version **1.3.6**.

## [1.3.5] - 2026-11-27

Cause of the watchdog restarts found with the diagnosis of v1.3.4: *Last fault → Task: isp_task*.

### Fixed
- **Watchdog restart after a camera photo:** the ISP pipeline of the camera library (ESP_Video / esp_video) runs in the task `isp_task` with priority 11 on any core. When its frame request fails - while the stream is being stopped after a photo (or did not start) - it retries at once without a pause and takes a whole CPU core. Depending on the core, the main loop (priority 1) or Wi-Fi, Blynk and the camera task itself, which has to delete `isp_task`, could no longer run; after 30 s the watchdog restarted the panel. This happened only now and then (race at the end of every photo: manual, Blynk or motion alarm).
  - `isp_task` now runs with priority 1 (set right after the camera start): it shares the core with the main loop and can never block it.
  - The camera task runs with priority 5 while it takes the photo, so stopping the camera always gets the CPU and deletes `isp_task` at once.
  - Serial warning `[CAM] warning: isp_task still running after stop` if the task survives a stop.
- Software version **1.3.5**.

## [1.3.4] - 2026-11-27

Three more watchdog restarts in two days with v1.3.3, but without a stage in *Last fault*: the monitor task of v1.3.2 (priority 1, core 0) could not run or not write to NVS at that moment. Stronger diagnosis and one more possible cause removed.

### Fixed
- **Wi-Fi requests off the main loop:** reading the signal strength and the automatic reconnect (`WiFi.disconnect` + `WiFi.config` + `WiFi.begin`) are requests to the ESP32-C6 over SDIO that wait up to 5 s each when the chip does not answer, several in a row could stop the main loop for 30 s. They now run in their own task `wifi_bg`; the screen reads the stored values.

### Added
- **Restart diagnosis that survives the restart:**
  - Stage markers of the main loop **and** of the background tasks (`wifi`, `blynk`, `weather`, `cam`) are kept in RAM that a restart does not clear (`.noinit`) and read before `setup()` - they also work for an interrupt watchdog or a crash.
  - The **core dump** that ESP-IDF writes to flash at a watchdog / crash is read at start-up (task name, `pc`, `ra`, `mcause`) and then erased.
  - Monitor task with high priority and no core affinity; it prints the stages of all tasks when the main loop stands still for 10 s.
  - *Last fault* (Settings → System → Information) shows the reason, date, **Stopped at** (main loop stage) and **Task** (task of the core dump); `[SYS] last unexpected restart: ...` / `[SYS]   loop=... task=... idle ..s wifi=... blynk=... weather=... cam=... pc=...` on the serial monitor. An interrupt watchdog is marked `[INT]`.
- Software version **1.3.4**.

## [1.3.3] - 2026-11-25

### Changed
- **HVAC Quick button:**
  - Starts heating / cooling at once in Auto, Heat or Cool mode when the hysteresis rules allow it (as before).
  - Pressed while heating or cooling runs, started by Quick *or by the thermostat*, it opens a confirmation window (*Stop heating? / Stop cooling?*, **Keep running** / **Cancel run**) instead of stopping at once or showing "Already running". Tapping outside the window keeps the run.
  - A cancelled run stays off (`g_hold`, status *STOPPED (QUICK)*, Home: *Stopped*) until Quick is pressed again (the hysteresis rules decide again), the mode or a target changes, or the HVAC is switched off and on. Not kept over a restart.
  - The Quick button reads *Stop* whenever heating or cooling runs; the window also opens from the Quick button of the Home page.
- Software version **1.3.3**.

## [1.3.2] - 2026-11-24

Fix of a main loop watchdog restart ("watchdog: the loop had frozen") after a night of operation.

### Fixed
- **Main loop freeze by the AHT10 sensor:** the Adafruit AHTX0 library waits for the sensor's *busy* bit with an endless loop. A failed I2C read returns `0xFF` (busy bit set), so a single glitch on the Port A cable (interference, loose contact, sensor reset) froze the main loop until the watchdog restarted the panel. The sensor now has its own driver in `hvac.cpp` where every wait has a limit; a failed reading only counts as a sensor error (shown on the HVAC page after 3 failures, new start attempt every 10 s).

### Changed
- The AHT10 measurement runs in two steps (start, then read 100 ms later), the screen no longer waits ~80 ms every 2 s for the sensor.
- The **Adafruit AHTX0 / BusIO / Unified Sensor** libraries are no longer needed.
- Software version **1.3.2**.

### Added
- **Stage marker for the watchdog:** the main loop notes which part runs (touch, display, HVAC sensor, air quality sensor, Wi-Fi, Blynk, UDP, siren, power / RTC, ...). If it stands still for 25 s, a small monitor task prints `[SYS] main loop stopped for 25 s in: ...` and stores the stage in NVS; after the restart it is shown in Settings → System → Information (*Last start*, e.g. "Watchdog (hvac sensor)") and printed as `[SYS] the main loop had stopped in: ...`.
- **Last fault** row in Settings → System → Information: reason, stage and date / time of the last unexpected restart (kept in NVS, also printed at start-up as `[SYS] last unexpected restart: ...`). A **Clear** button sets it and the counter of unexpected restarts back to 0.
- Reset reasons *USB reset (program upload)*, *power glitch* and *CPU lock-up* are named (a USB reset after uploading a program was shown as "Other"; it is not counted as unexpected).

## [1.3.1] - 2026-11-22

Stability release after a freeze (dark screen, Blynk offline) during a night of operation.

### Added
- **Main loop watchdog** (`health.cpp`, `health.h`): if the main loop (screen, touch, pages) stands still for 30 s, the Tab5 restarts by itself instead of staying frozen.
- **Reset reason:** printed at start-up (`[SYS] start, reset reason: ...`) and shown in Settings → System → Information (*Last start*), with a counter of unexpected restarts (watchdog, crash, low voltage; NVS namespace `health`).
- **Health line** every 10 minutes on the serial monitor: uptime, free internal RAM (and its minimum), free PSRAM, Wi-Fi and Blynk state. After every photo the free memory is printed as well.
- **Wi-Fi reconnect watchdog:** when the saved network is not connected for 30 s, a new connection attempt starts every 60 s (the automatic reconnect of the driver can give up, e.g. after a long router outage or a failed connection at start-up). Blynk reconnects by itself afterwards.

### Changed
- The Wi-Fi signal strength is read from the ESP32-C6 at most every 5 s (it was read twice a second; each request can block the screen for up to 5 s when the Wi-Fi chip does not answer).
- Camera: if the camera task holds the internal I2C bus for more than 20 s (stuck camera driver), touch, sound and battery reading use the bus anyway, so the screen can still be woken up. A photo that gets no frame within 9.5 s is aborted. Larger stack for the camera / e-mail task.
- Software version **1.3.1**.

### Fixed (also in the v1.3.0 package after the release)
- Photo upside down after switching Rotation to 180° without a restart; new *Photo rotation* setting per orientation.
- Camera did not start again after the first photo (`ISP_CCM ... out of range`): the camera is started afresh for every photo.
- No sound after switching the microphone on and off (shared I2S port of speaker and microphone).

## [1.3.0] - 2026-11-20

### Added
- **Alarm sirens** (`alarm_sound.cpp`, `alarm_sound.h`):
  - Motion: two-tone warble 1400 / 2100 Hz (300 ms each). Fire / smoke / gas: 3100 Hz temporal-3 (0.5 s beep × 3, 1.5 s pause).
  - Volume per tone 0–100 % on speaker channel 7 (`ALARM_SOUND_CHANNEL`); the system sounds use channels 0–6 with the system volume, the master volume stays at 100 %.
  - Siren switch per alarm (motion, fire, smoke, gas). NVS namespace `alarmsnd`.
  - The microphone is stopped while the siren plays and restored afterwards (shared I2S bus).
- **Alarm page:** speaker buttons on the two alarm cards; gear button opens the *Alarm settings* window (siren volumes with *Test*, camera switch, e-mail address with keyboard, *Send photo now*, camera status).
- **Camera photo by e-mail** (`camera_mail.cpp`, `camera_mail.h`, `mail_config.h`):
  - SC2356 (driver SC202CS) over MIPI-CSI through `ESP_Video`, RGB565 1280 × 720, frames dropped for `CAM_SETTLE_MS` (exposure), rotation from `mail_config.h` + Settings rotation, hardware JPEG (`driver/jpeg_encode.h`).
  - SMTP over SSL/TLS (port 465), AUTH LOGIN, multipart/mixed with the JPEG attached, UTF-8 subject; one retry.
  - Worker task on core 0; requests from the motion alarm, Blynk V28 and the device. NVS namespace `camera` (`on`, `mail`).
  - Camera enable: IO expander 0x43 pin 6. The sensor uses the internal I2C bus of M5Unified (`i2c_master_get_bus_handle`).
- **Photo rotation:** taken at the moment of the photo from the screen orientation and *Rotation 180°* (a rotation change in Settings counts at once), plus a turn per orientation chosen in the Alarm settings window (NVS `rot_l` / `rot_p`, defaults in `mail_config.h`). Fixes photos sent upside down after switching to 180°.
- **Internal I2C bus guard** (`cam_i2c_try_lock()`): touch reading, battery, RTC sync and audio set-up skip their access while the camera uses the bus.
- **Blynk** V25–V29 (siren volumes, camera on / off, take photo, camera status).
- Translations (6 languages); Alarm screenshots updated, new `docs/16_alarm_settings.png` (landscape and portrait).

### Changed
- `ui_alarm_trigger_src(reason, sources)`: alarms carry their source (motion, fire, smoke, gas); `ui_alarm_trigger()` = motion.
- Settings → System volume: system sounds only.
- esp32 boards package 3.3.11+ required for the camera (`CAM_ENABLE 0` without it).
- Software version raised to **1.3.0**.

## [1.2.0] - 2026-11-19

### Added
- **Orientation setting** (`settings.cpp`): *Settings → Display → Orientation*, above *Rotation*, with **Landscape** (1280 × 720) and **Portrait** (720 × 1280).
  - Stored in NVS (namespace `settings`, key `portrait`).
  - A change shows a message, saves the data, switches every output off (`ui_prepare_restart()`) and restarts the device in the new orientation.
  - `main.ino` reads the orientation (`settings_portrait()`) before the LVGL display is created: M5GFX rotation 1 (landscape) or 0 (portrait).
  - *Rotation* 0° / 180° works in both orientations: landscape 1 / 3, portrait 0 / 2.
- **Portrait layout for every page:**
  - Home (`home.cpp`): clock + indoor tile, weather with a 5-day forecast, blinds + RGB, air quality + scenes + alarm. The clock face is scaled to the narrower tile.
  - Climate (`hvac.cpp`): Quick / Power in their own row, the two Auto targets under each other, the information button in the card header, the warning banner at the bottom of the card. The information window uses 2 columns.
  - Weather (`weather.cpp`): the 4 panels under each other; the 4 small value cards in one row; details in 2 columns.
  - Blinds (`lights.cpp`), RGB light (`rgb.cpp`), Alarm (`alarm.cpp`), Air quality (`aq.cpp`): cards under each other at full width.
  - Scenes (`scene.cpp`): 2 × 4 cards. Clock styles (`clock.cpp`): 5 × 2 cards, name next to the preview.
  - Settings (`settings.cpp`): the 4 menu cards in a row under the top bar, pages below; information window, pickers and keyboard sized for the narrow screen.
  - Top bar (`menu.cpp`): clock right-aligned next to the Wi-Fi icon; on Home the motion indicator shows its icon only and the clock is hidden (Home has its own clock tile).
  - Splash screen (`splash.cpp`): logo above the title.
- Helpers in `theme.h`: `ui_portrait()`, `ui_scr_w()`, `ui_scr_h()`, `UI_LP(landscape, portrait)`.
- Translations in all 6 languages: orientation, landscape, portrait, restart message. `lang.cpp` / `lang.h` / `fonts_ui.c` regenerated.
- Portrait screenshots in `docs/portrait/` and `docs/overview_portrait.png`.

### Changed
- Settings → Display: the segmented buttons can be as wide as their text (orientation names).
- Software version raised to **1.2.0**.

### Fixed
- Home top bar: the Blynk / motion row is laid out from the left, so its width always follows its content (it could be cut off when the motion text got shorter).

### Upgrade notes
- No saved setting is reset; the device starts in landscape until portrait is selected.
- If the portrait picture is upside down on your unit, select *Rotation → 180°*.

## [1.1.0] - 2026-11-18

### Added
- **Clock styles** (`clock.cpp`, `clock.h`). A tap on the Home clock opens a page with 10 live previews:
  - Digital: Classic, Neon (glow and seconds bar), Flip cards, LCD (7-segment, blinking colon), Stacked (hours above minutes).
  - Analog (`lv_scale` with line needles): Classic (1–12), Minimal (dots), Roman (cream dial, I–XII), Sport (seconds ring), Hybrid (small dial with digital time and date).
  - A tap selects the style, saves it and returns to Home.
  - The style is stored in NVS (namespace `clock`, key `theme`).
  - Every style follows the 12 / 24 h and date format settings and the dark / light theme.
- **Screenshots** of every page (dark and light Home, all four Settings tabs) in `docs/`. The README has an overview image and a gallery.
- Translations for the clock style names in all 6 UI languages.

### Changed
- **Blinds page:** the position slider is replaced by a window animation.
  - Each blind is drawn as a window (sky, sun, hills, frame) with two folded curtains on a rod.
  - The curtains follow the real motor position and are animated every 100 ms.
  - Dragging on the window sets a new target: the farther from the centre, the more open. The target is shown by two white marks until it is reached.
  - The Open / Stop / Close buttons are unchanged.
- **RGB light page:** the three R / G / B sliders are replaced by one colour wheel.
  - Angle = hue, distance from the centre = saturation (the centre is white).
  - The wheel is drawn once into PSRAM.
  - A ring marker, a colour sample and the hex code show the selected colour.
  - Brightness, presets, effects and Blynk control work as before.
- **Climate (HVAC) page:** the main card now uses the same area as the cards on the other pages (y = 108 … 700, was 130 … 697).
  - The header, targets, measurement line, mode buttons and fan selector were re-positioned with even spacing.
  - All positions are constants at the top of `hvac.cpp` (`HEAD_Y`, `STATUS_Y`, `BLK_Y`, `NOW_Y`, `MODE_Y`, `FAN_Y`).
- Software version raised to **1.1.0**.

### Fixed
- **Crash at start-up with LVGL 9.2:** `updateSegments()` in `settings.cpp` styled the dark / light theme buttons before they were created. `styleSegment()` now ignores buttons that do not exist yet.

### Upgrade notes
- No saved setting is reset; the clock style uses its own NVS namespace.
- Copy the whole project folder: `clock.cpp` / `clock.h` are new and `lang.cpp` / `fonts_ui.c` were regenerated.

## [1.0.0]

First public version.

### Added
- **Home dashboard:** clock, indoor climate, weather, blinds, RGB light, air quality, scenes and alarm tiles. The top bar shows Blynk, motion, Wi-Fi and battery status.
- **Climate (HVAC):** Auto / Heat / Cool / Dry / Fan modes.
  - Quick mode, fan speed selection and heating / cooling animations.
  - Sensor error, lockout and over-temperature safety.
  - Information window with the HVAC run time this month and last month.
- **Weather:** OpenWeatherMap current values, 24-hour chart, 5-day forecast, sunrise / sunset and details.
- **Outdoor unit (UDP 4210):** outdoor temperature shown with one decimal. The panel falls back to OpenWeatherMap 1 minute after the last packet and switches back as soon as a packet arrives.
- **Blinds:** two motorised blinds with open / stop / close, all-blinds control and an adjustable motor travel time.
- **RGB light:** PWM strip with brightness, presets and effects (breathe, rainbow, candle).
- **Scenes** for common situations.
- **Alarm system:**
  - Two groups: motion (PIR) and fire / smoke / gas (wireless alarm unit `s2mini_alarm`).
  - One PIN disarms all groups.
  - Siren on the speaker.
  - Sketch for the alarm unit (`extras/alarm_unit/`, ESP32-S2 mini with KY-026, MQ-2, MQ-5).
- **Air quality:** ENS160 eCO2, TVOC and AQI with history; the values are sent to Blynk.
- **Blynk IoT:** switches, alarm control, alarm LEDs and notifications (V18–V24), air quality datastreams. Blynk can be turned on or off on the device.
- **Settings:**
  - Display: brightness, screen sleep, rotation, dark / light theme.
  - Wi-Fi: scan and connect; the static IP is kept on every network.
  - Localization: 6 languages, time zone, 12 / 24 h and date format.
  - System: volume, microphone, touch sound, Blynk on / off, system information, restart.
- **Other:** splash screen ("ESP HOME CONTROL PANEL", "Created by Selcuk"); README in English and Turkish; MIT license.
