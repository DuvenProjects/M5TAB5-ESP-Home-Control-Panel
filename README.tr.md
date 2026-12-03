# ESP Home Control Panel

**M5Stack Tab5 (ESP32-P4, 5" 1280 × 720 dokunmatik ekran) için Arduino C++ ve LVGL 9 ile yazılmış akıllı ev kontrol paneli.**

Tek bir dokunmatik ekranda klima kontrolü, hava durumu, panjurlar, RGB aydınlatma, senaryolar, kameralı ve kişi algılamalı alarm sistemi ve iç ortam hava kalitesi. Panel telefondan **Telegram** ve **Blynk** ile yönetilir, MQTT üzerinden **Home Assistant**'a bağlanır ve tarayıcıdan kendi **web paneli** ile kontrol edilir. İsteğe bağlı kablosuz üniteler dış ortam sensörü, yangın / duman / gaz dedektörü ve kameralı kapı zili ekler.

![Platform](https://img.shields.io/badge/platform-M5Stack%20Tab5%20(ESP32--P4)-blue)
![Framework](https://img.shields.io/badge/framework-Arduino-00979D)
![LVGL](https://img.shields.io/badge/LVGL-9.2-orange)
![Languages](https://img.shields.io/badge/UI-6%20dil-green)
![Version](https://img.shields.io/badge/s%C3%BCr%C3%BCm-2.0.0-brightgreen)
![License](https://img.shields.io/badge/lisans-MIT-lightgrey)

🇬🇧 [English: README.md](README.md)

![Ekranlar](docs/overview.png)

> ### 🆕 Sürüm 2.0.0
> - **Tek ayar dosyası:** bütün şifreler, anahtarlar ve token'lar `user_config.h` içinde.
> - **Web paneli:** `http://tab5-home.local/` adresinde durum, son arıza, olaylar, yazılım ve model yükleme.
> - **Telegram botu:** telefondan durum, fotoğraf, alarm ve klima kontrolü, bildirimler.
> - **Kişi algılama (yapay zekâ):** hareket alarmı sadece kamera bir kişi görürse çalar.
> - **Akıllı klima:** haftalık program, öğrenen ön ısıtma, pencere açık algılama, enerji maliyeti.
> - **Daha kararlı:** iç RAM boş tutuluyor, yeniden başlatma teşhisi, watchdog.
>
> Tüm liste: [Sürüm geçmişi](#sürüm-geçmişi) · [CHANGELOG.md](CHANGELOG.md)

---

## İçindekiler

- [Genel bakış](#genel-bakış)
- [Ekran görüntüleri](#ekran-görüntüleri)
- [Özellikler](#özellikler)
- [Donanım](#donanım)
- [Yazılım gereksinimleri](#yazılım-gereksinimleri)
- [Hızlı başlangıç](#hızlı-başlangıç)
- [Yapılandırma (`user_config.h`)](#yapılandırma-user_configh)
- [Bölüm tablosu (partitions.csv)](#bölüm-tablosu-partitionscsv)
- [Klima (HVAC)](#klima-hvac)
- [Alarm sistemi](#alarm-sistemi)
- [Kamera, e-posta ve kişi algılama](#kamera-e-posta-ve-kişi-algılama)
- [Telegram botu](#telegram-botu)
- [Web paneli ve Wi-Fi ile güncelleme](#web-paneli-ve-wi-fi-ile-güncelleme)
- [Home Assistant (MQTT)](#home-assistant-mqtt)
- [Blynk](#blynk)
- [Geçmiş, ekran ve güç](#geçmiş-ekran-ve-güç)
- [Kablosuz üniteler (UDP)](#kablosuz-üniteler-udp)
- [Kapı zili ve sesli komut](#kapı-zili-ve-sesli-komut)
- [Proje yapısı](#proje-yapısı)
- [Geliştirme](#geliştirme)
- [Sorun giderme](#sorun-giderme)
- [Güvenlik ve emniyet](#güvenlik-ve-emniyet)
- [Sürüm geçmişi](#sürüm-geçmişi)
- [Teşekkürler ve lisans](#teşekkürler-ve-lisans)

---

## Genel bakış

```mermaid
flowchart LR
  subgraph Tab5["M5Stack Tab5 (ESP32-P4)"]
    UI["Dokunmatik arayüz (LVGL 9)"]
    CAM["Kamera + yapay zekâ"]
    WEB["Web paneli"]
  end
  AHT["AHT10<br/>sıcaklık / nem"] -- I2C --> Tab5
  ENS["ENS160<br/>hava kalitesi"] -- I2C --> Tab5
  PIR["PIR sensörü"] --> Tab5
  Tab5 --> OUT["Röleler · panjurlar · RGB şerit<br/>klima LED / PWM"]
  OU["Dış ünite"] -- "UDP 4210" --> Tab5
  AU["Yangın / duman / gaz ünitesi"] -- "UDP 4210" --> Tab5
  DB["Kapı zili (ESP32-CAM)"] -- "UDP 4210" --> Tab5
  OWM["OpenWeatherMap"] -- HTTP --> Tab5
  Tab5 <-- "Blynk IoT" --> APP["Blynk uygulaması"]
  Tab5 <-- "Bot API" --> TG["Telegram"]
  Tab5 <-- MQTT --> HA["Home Assistant"]
  Tab5 -- SMTP --> MAIL["E-posta"]
```

---

## Ekran görüntüleri

*Gerçek LVGL kodundan, örnek verilerle masaüstü simülatöründe üretildi; tüm görüntüler [`docs/`](docs/) klasöründe.*

### Yatay

| | |
|---|---|
| **Ana sayfa**<br>![Ana sayfa](docs/01_home.png) | **Ana sayfa (açık tema)**<br>![Açık tema](docs/14_home_light.png) |
| **Saat stilleri**<br>![Saat stilleri](docs/02_clock_styles.png) | **Klima (HVAC)**<br>![Klima](docs/03_hvac.png) |
| **Hava durumu**<br>![Hava durumu](docs/04_weather.png) | **Panjurlar**<br>![Panjurlar](docs/05_blinds.png) |
| **RGB ışık**<br>![RGB](docs/06_rgb.png) | **Senaryolar**<br>![Senaryolar](docs/07_scenes.png) |
| **Alarm**<br>![Alarm](docs/08_alarm.png) | **Alarm ayarları**<br>![Alarm ayarları](docs/16_alarm_settings.png) |
| **Hava kalitesi**<br>![Hava kalitesi](docs/09_air_quality.png) | **Ayarlar – Ekran**<br>![Ayarlar – Ekran](docs/10_settings.png) |
| **Ayarlar – Wi-Fi**<br>![Ayarlar – Wi-Fi](docs/11_settings_wifi.png) | **Ayarlar – Yerelleştirme**<br>![Ayarlar – Yerelleştirme](docs/12_settings_localization.png) |
| **Ayarlar – Sistem**<br>![Ayarlar – Sistem](docs/13_settings_system.png) | **Açılış ekranı**<br>![Açılış](docs/00_splash.png) |

### Dikey

*Ayarlar → Ekran → Yönlendirme → Dikey (720 × 1280). Görüntüler [`docs/portrait/`](docs/portrait/) klasöründe.*

![Dikey sayfalar](docs/overview_portrait.png)

---

## Özellikler

| Bölüm | Açıklama |
|---|---|
| **Ana sayfa** | 10 stilden birinde saat (dokunarak seçilir), klima animasyonlu iç ortam kutusu ve *Hızlı* düğmesi, 3 günlük tahminli dış ortam değerleri, panjur, RGB, hava kalitesi, senaryo ve alarm kutuları. Üst çubuk: Blynk ve hareket rozetleri, Wi-Fi, pil / USB, Ayarlar. |
| **Klima (HVAC)** | Otomatik / Isıtma / Soğutma / Nem alma / Fan, otomatik + 3 fan hızı, ayrı ısıtma ve soğutma hedefi, nem alma modunda nem hedefi. Onaylı *Hızlı* başlatma, güvenlik durdurmaları, aylık çalışma süresi. **Akıllı klima:** haftalık program, öğrenen ön ısıtma, pencere açık beklemesi, temiz hava hatırlatması, enerji ve maliyet. |
| **Hava durumu** | OpenWeatherMap: anlık değerler, 24 saat grafiği, 5 günlük tahmin, ayrıntılar, hava kirliliği, gün doğumu / batımı. |
| **Dış ortam değerleri** | Kendi dış ünitenizden (UDP), yedek olarak OpenWeatherMap. |
| **Panjurlar** | Animasyonlu pencere olarak çizilen iki motorlu panjur; sürükleyerek konum ayarı. |
| **RGB ışık** | Renk çemberi, parlaklık, hazır renkler, efektler (nefes, gökkuşağı, mum). |
| **Senaryolar** | Sabah, Gündüz, Dışarıda, Film, Dinlenme, Parti, Gece, Hepsi kapalı. |
| **Alarm** | Hareket (PIR) ve yangın / duman / gaz grupları, tek PIN ile hepsini kapatma, ayrı ses seviyeli sirenler, **söküldü alarmı** (panel yerinden oynatıldı), **elektrik kesintisi alarmı**. |
| **Kamera** | Alarmda veya istek üzerine fotoğraf; e-posta ve Telegram, fotoğraf arşivi, **kişi algılama** (ESP-DL). |
| **Hava kalitesi** | ENS160: AQI, eCO2, TVOC, 2 saatlik grafik. |
| **Uzaktan erişim** | **Telegram** botu, **Blynk** uygulaması, **Home Assistant** (MQTT keşfi), **web paneli**, Wi-Fi ile güncelleme. |
| **Geçmiş** | Filtreli olay kaydı, son 12 fotoğraf, isteğe bağlı microSD kopyası. |
| **Ayarlar** | Ekran (parlaklık veya otomatik, uyku, yönlendirme, döndürme veya otomatik, tıklatarak uyandırma, tema, °C / °F, hareket sensörü), Wi-Fi, 6 dil, saat dilimi ve biçimler, sistem (ses, mikrofon, geçmiş, bilgi, yeniden başlatma). |
| **Teşhis** | Ana döngü watchdog'u, başlama sebebi, tüm ayrıntılarıyla son arıza (web panelinde de), sistem anlık görüntüleri. |
| **Diller** | English, Türkçe, Deutsch, Français, Español, 中文 - tüm metinler çevrilmiştir. |

Tüm ayarlar ve durumlar flash belleğe (NVS) kaydedilir ve açılışta geri yüklenir. Açılışta bütün çıkışlar kapatılır.

---

## Donanım

### Ana ünite

| Parça | Not |
|---|---|
| **M5Stack Tab5** | ESP32-P4 + ESP32-C6 (Wi-Fi 6), 1280 × 720 dokunmatik ekran, kamera, BMI270, pil |
| **AHT10 / AHT20** | İç ortam sıcaklık / nem, I2C 0x38 |
| **ENS160** | Hava kalitesi, I2C 0x53 (aynı hat) |
| **PIR sensörü** | ör. HC-SR501 / AM312 |
| **Röle kartı, H-köprü, MOSFET** | Isıtma / soğutma röleleri, panjur motorları, RGB şerit |

| İşlev | GPIO | Tanımlandığı yer |
|---|---|---|
| AHT10 + ENS160 SDA / SCL | G7 / G6 | `hvac.h` |
| Isıtma / soğutma rölesi | G17 / G45 | `hvac.h` |
| Isıtma / soğutma LED | G52 / G5 | `hvac.h` |
| Fan PWM / Nem alma PWM | G19 / G18 | `hvac.h` |
| PIR hareket sensörü | G16 | `app_data.h` |
| RGB kırmızı / yeşil / mavi (PWM) | G2 / G48 / G47 | `app_data.h` |
| Panjur 1 aç / kapat | G3 / G4 | `app_data.h` |
| Panjur 2 aç / kapat | G35 / G51 | `app_data.h` |

> ⚠️ GPIO'lar 3,3 V mantık seviyesindedir. Motorları, LED şeritleri ve şebeke cihazlarını sadece röle kartı, H-köprü veya MOSFET üzerinden sürün.

### İsteğe bağlı kablosuz üniteler

| Ünite | Donanım | Çizim |
|---|---|---|
| Dış ünite | Sıcaklık / nem sensörlü herhangi bir ESP32 / ESP8266 | kendi çiziminiz (paket biçimi aşağıda) |
| Yangın / duman / gaz ünitesi | LOLIN ESP32-S2 mini + KY-026, MQ-2, MQ-5 | [`extras/alarm_unit/`](extras/alarm_unit/alarm_unit.ino) |
| Kameralı kapı zili | AI-Thinker ESP32-CAM + buton | [`extras/doorbell_cam/`](extras/doorbell_cam/doorbell_cam.ino) |

---

## Yazılım gereksinimleri

**Arduino IDE 2.x** ve **esp32 by Espressif 3.3.11 veya üstü** (3.3.13 ile denendi).

| Kart ayarı | Değer |
|---|---|
| Kart | **M5Tab5** |
| PSRAM | Enabled |
| Flash boyutu | 16 MB |
| Bölüm şeması | Default (2 × 6,5 MB program) - ya da projenin kendi tablosu, bkz. [Bölüm tablosu](#bölüm-tablosu-partitionscsv) |

| Kütüphane (Kütüphane Yöneticisi) | Sürüm |
|---|---|
| M5Unified (+ M5GFX) | en yeni |
| **lvgl** | **9.2.x** (8.x değil) |
| ArduinoJson | 7.x |
| DFRobot_ENS160 | en yeni |
| Blynk (Volodymyr Shymanskyy) | 1.3+ |

Kamera (`ESP_Video`), JPEG motoru, ESP-DL (kişi algılama), ESP-SR (ses) ve MQTT istemcisi esp32 paketiyle birlikte gelir.

> 💡 Bir kütüphane bağımlılıklarını kurmayı önerir ve bu LVGL 9'u 8.x ile değiştirecekse **"Install without dependencies"** seçin.

---

## Hızlı başlangıç

1. Projeyi indirin. Klasörün adı `.ino` dosyasıyla aynı olmalı (`main/main.ino`).
2. **`lv_conf.h`** dosyasını `Belgeler/Arduino/libraries/` içine, `lvgl` klasörünün yanına kopyalayın.
3. **`user_config.h`** dosyasını doldurun (aşağıda). Yer tutucu olarak kalan her şey sadece kapalı kalır.
4. Yukarıdaki kart ayarlarını seçin, derleyin ve ilk seferde **USB ile** yükleyin.
5. Varsayılan ağ girmediyseniz Tab5'te **Ayarlar → Wi-Fi** menüsünden ağ seçin.
6. Tarayıcıda **`http://tab5-home.local/`** adresini açın (kullanıcı `admin`, şifre `OTA_PASSWORD`). Sonraki güncellemeler Wi-Fi ile yapılabilir.

> 1.x'ten geçiş: önce eski proje klasörünü silin, sonra değerlerinizi yeni `user_config.h` dosyasına kopyalayın. Cihazda kayıtlı ayarlar korunur.

---

## Yapılandırma (`user_config.h`)

Tüm kişisel ayarlar **tek dosyada**:

| Bölüm | Ayarlar |
|---|---|
| 1. Wi-Fi | `DEF_WIFI_SSID`, `DEF_WIFI_PASS` (ilk açılış; cihazdan değiştirilebilir) |
| 2. Hava durumu | `DEF_OWM_API_KEY`, `DEF_CITY`, `DEF_LATITUDE`, `DEF_LONGITUDE`, `DEF_TZ_OFFSET` |
| 3. Alarm | `DEF_ALARM_PIN` (ilk açılış; cihazdan değiştirin) |
| 4. Blynk | `BLYNK_TEMPLATE_ID`, `BLYNK_TEMPLATE_NAME`, `BLYNK_AUTH_TOKEN` |
| 5. E-posta gönderen | `MAIL_SMTP_HOST`, `MAIL_SMTP_PORT`, `MAIL_SMTP_USER`, `MAIL_SMTP_PASSWORD`, `MAIL_FROM_NAME` |
| 6. Telegram | `TELEGRAM_BOT_TOKEN`, `TELEGRAM_CHAT_IDS` |
| 7. MQTT | `MQTT_URI`, `MQTT_USER`, `MQTT_PASSWORD`, `MQTT_DISCOVERY` |
| 8. Web paneli / OTA | `OTA_HOSTNAME`, `OTA_PASSWORD` (en az 8 karakter) |

> 💡 Doldurduğunuz `user_config.h` dosyasının bir kopyasını proje klasörünün dışında saklayın; yeni sürümü açtıktan sonra geri kopyalamanız yeterli.

Diğer seçenek dosyaları (kişisel veri yok):

| Dosya | Ayarlar |
|---|---|
| `app_data.h` | Pinler (PIR, RGB, panjur) |
| `hvac.h` | Klima ve sensör pinleri, röle / LED aktif seviyesi |
| `blynk.h` | Blynk sanal pinleri |
| `udp_th.h` | Tab5'in sabit IP'si, dış ünite kimliği / portu |
| `udp_alarm.h` | Alarm ünitesi kimliği / portu, çevrimdışı süresi |
| `mail_config.h` | Kamera döndürme, JPEG kalitesi, beyaz dengesi, `CAM_ENABLE`, SMTP kök sertifikası |
| `ai.h` / `voice.h` | `AI_ENABLE` (kişi algılama), `VOICE_ENABLE` (sesli komut derlemesi) |
| `smart.h` | Enerji maliyetinin para birimi |

---

## Bölüm tablosu (partitions.csv)

16 MB flash; programı, ayarları (NVS) ve dosya alanını (LittleFS: olay kaydı, fotoğraf arşivi, kişi modeli) tutar.

| Tablo | Program | Dosya alanı | Wi-Fi güncelleme | Kullanım |
|---|---|---|---|---|
| Default (kart menüsü) | 2 × 6,5 MB | 3,4 MB | var | normal derleme (~5,5 MB) |
| [`extras/partitions/partitions.csv`](extras/partitions/partitions.csv) | 2 × 7,25 MB | 1,4 MB | var | 6,5 MB'tan büyük derlemeler |
| [`extras/partitions/partitions_no_ota.csv`](extras/partitions/partitions_no_ota.csv) | 8 MB | 7,9 MB | yok (sadece USB) | çok büyük derlemeler |
| [`extras/voice/partitions.csv`](extras/voice/partitions.csv) | 2 × 5,5 MB | 1,6 MB + 3,25 MB ses modeli | var | sesli komut derlemesi |

Kullanmak için dosyayı **`main.ino` yanına `partitions.csv` adıyla** kopyalayın (Arduino çekirdeği otomatik kullanır) ve **bir kez USB ile** yükleyin. Ayarlar (0x9000'deki NVS) korunur; dosya alanı bir kez biçimlendirilir (kişi modelini yeniden yükleyin). Dosya alanı bölümünün adı mutlaka **`spiffs`** olmalı. IDE hâlâ *"Maximum is 6553600 bytes"* diyorsa esp32 paketinin `boards.txt` dosyasında `m5stack_tab5.menu.PartitionScheme.default.upload.maximum_size=7602176` yapın.

---

## Klima (HVAC)

- **Modlar:** Otomatik (ısıtma ve soğutma hedefi), Isıtma, Soğutma, Nem alma (nem hedefi), Fan; otomatik veya 3 fan hızı.
- AHT10 / AHT20 ile **histerezis kontrolü** (kendi sürücüsü; I2C hatasında donma yok).
- **Güvenlik:** sensör hatasında bütün çıkışlar kapanır, 30 °C üstünde ısıtma durur, ısıtma / soğutma / nem alma 2 saat kesintisiz çalışınca durur.
- **Hızlı:** histerezis kuralları izin veriyorsa ısıtma / soğutmayı hemen başlatır. Isıtma veya soğutma çalışırken basılırsa *Devam et / İptal et* diye sorar; iptal edilen çalışma 1 dakika kapalı kalır, sonra termostat yeniden karar verir.
- **Akıllı klima** (kartta ⓘ yanındaki ⚙ düğmesi):

| Sekme | İşlev |
|---|---|
| **Program** | Pzt–Cum ve Cmt–Paz, günde en fazla 4 zaman; her zamanda etkin modun hedefi ayarlanır. |
| **Enerji** | Cihaz gücü ve kWh fiyatından son 12 ayın kWh'i ve maliyeti. |
| **Seçenekler** | **Öğrenen ön ısıtma** (bir sonraki sıcak döneme yetişecek kadar erken başlar), **pencere açık algılama** (sıcaklık düşüşü → 15 dk bekleme), **temiz hava hatırlatması** (eCO2 ≥ 1200 ppm). |

---

## Alarm sistemi

| Grup | Tetikleyen | Açma / kapama | Blynk |
|---|---|---|---|
| **Hareket alarmı** | PIR sensörü (açıksa kişi kontrolüyle), söküldü alarmı | Alarm sayfası, Telegram, HA | V11 |
| **Yangın, duman ve gaz** | kablosuz alarm ünitesi | Alarm sayfası | V18 |

- **Açmak** için PIN gerekmez; **kapatmak** için PIN gerekir. Tek PIN girişi **bütün** grupları kapatır ve sireni susturur (Blynk V19 ve Telegram `/alarm_kapat` da aynısını yapar).
- Alarmda panel Alarm sayfasını açar, yanıp söner, sireni çalar (hareket: iki tonlu, yangın / duman / gaz: temporal-3), sebebini yazar ve Blynk, Telegram ve Home Assistant'a bildirir. Kamera fotoğraf çeker.
- **Sirenler:** alarm başına açma / kapama (hoparlör düğmeleri), **Alarm ayarları** penceresinde (Alarm sayfasındaki dişli) veya Blynk V25 / V26 ile her ton için ayrı ses seviyesi.
- **Söküldü alarmı:** hareket alarmı kuruluyken BMI270 panelin konumunu izler; panel oynatılır, eğilir veya duvardan sökülürse alarm çalar.
- Kendi sensörleriniz koddan alarm verebilir: `ui_alarm_trigger("Ön kapı");`

---

## Kamera, e-posta ve kişi algılama

![Alarm ayarları](docs/16_alarm_settings.png)

**E-posta**
1. Gönderen hesabı `user_config.h` içinde. Gmail: 2 adımlı doğrulamayı açın, bir **uygulama şifresi** oluşturun ve `MAIL_SMTP_PASSWORD` olarak girin. Diğer sağlayıcılar: 465 portunda SSL'li SMTP.
2. Alıcı: Alarm sayfası → ⚙ → *E-posta adresi*.
3. Deneme: *Şimdi fotoğraf gönder*. Durum satırı ve Geçmiş sonucu veya tam hatayı (adım, TLS hatası, boş RAM) gösterir.

**Fotoğraflar:** 1280 × 720 JPEG; pozlama ve renkler oturduktan sonra, kendi beyaz dengesiyle çekilir. Alarm ayarları penceresinde yönlendirme başına *Fotoğraf yönü*. Her fotoğraf ayrıca fotoğraf arşivinde (son 12) saklanır ve Telegram'a gönderilir.

**Kişi algılama (yapay zekâ)** - hareket alarmı sadece kamera bir kişi görürse çalar:
1. [github.com/espressif/esp-dl](https://github.com/espressif/esp-dl) → `models/pedestrian_detect/models/p4/` klasöründen **`pedestrian_detect_pico_s8_v1.espdl`** dosyasını indirin.
2. **Web panelinde** *Kişi algılama modeli* kartından yükleyin.
3. Alarm sayfası → ⚙ → *Kişi kontrolü (yapay zekâ)* durumu ve son skoru gösterir.

Kişi yoksa fotoğraf sadece Geçmiş'e gider. Model yoksa veya kamera kapalıysa alarm hemen çalar (güvenli taraf). Alarm ~3–7 sn gecikmeli gelir (kamera açılışı + pozlama).

---

## Telegram botu

1. Telegram'da **@BotFather**'ı açın, `/newbot` gönderin, token'ı `TELEGRAM_BOT_TOKEN` satırına yazın ve yükleyin.
2. Botunuzu açıp `/start` gönderin: panel **sohbet ID'nizi** yazar. Bunu `TELEGRAM_CHAT_IDS` satırına girin (birden fazla: `"111,222"`) ve yeniden yükleyin.
3. Tekrar `/start` yazınca düğmeli klavye gelir.

| Komut (Türkçe / İngilizce) | İşlem |
|---|---|
| `/durum` · `/status` | İç / dış ortam değerleri, klima, alarmlar, hava kalitesi, güç |
| `/foto` · `/photo` | Bu sohbete kamera fotoğrafı |
| `/alarm_kur` · `/arm` | Hareket alarmını kur |
| `/alarm_kapat` · `/disarm` | Bütün alarmları kapat |
| `/klima_ac`, `/klima_kapat` · `/hvac_on`, `/hvac_off` | Klima aç / kapat |
| `/hizli` · `/quick` | Hızlı başlat / iptal |
| `/hedef 22.5` · `/target 22.5` | Hedef sıcaklık |

**Otomatik mesajlar:** fotoğraflı alarmlar, elektrik kesildi / geldi / pil azaldı, panel oynatıldı, pencere açık, temiz hava, kapı zili. Sadece listedeki sohbet ID'lerinin komutları uygulanır.

> Bir bot token'ını aynı anda **tek** cihaz okuyabilir. İki cihaz veya program aynı botu kullanırsa panel *"another device uses this bot token"* yazar; panel için ayrı bir bot kullanın.

---

## Web paneli ve Wi-Fi ile güncelleme

**`http://tab5-home.local/`** (veya `http://<IP>/`) adresini açın; kullanıcı **`admin`**, şifre **`OTA_PASSWORD`**. Sayfa internetsiz çalışır; koyu / açık temalıdır, telefonda ve bilgisayarda düzgün görünür. Panelin dili Türkçe ise sayfa da Türkçe açılır.

| Kart | İçerik |
|---|---|
| Durum kutuları | Çalışma süresi, Wi-Fi, RAM (boş / en düşük), PSRAM, dosya alanı, program yuvası, Telegram |
| Son arıza | Beklenmeyen son yeniden başlatmanın tam kaydı, *Kopyala*, *Sil* |
| Son olaylar | Olay kaydının en yeni 60 satırı |
| Yazılım güncelleme | `main.ino.bin` (Arduino IDE: *Taslak → Derlenmiş ikili dosyayı dışa aktar*), sürükle-bırak, ilerleme, kontroller (`merged.bin` olmaz, yuva boyutu) |
| Kişi algılama modeli | Başlık ve yer kontrollü `.espdl` yükleme |
| Ses modelleri | `srmodels.bin` (sadece sesli komut derlemesi) |
| Yeniden başlat | Kaydeder, çıkışları kapatır, yeniden başlatır |

**Arduino IDE ile ağ üzerinden:** *Araçlar → Port → tab5-home at 192.168.x.x*, normal şekilde yükleyin (`OTA_PASSWORD` sorulur).

---

## Home Assistant (MQTT)

`MQTT_URI` (ör. `mqtt://192.168.1.10:1883`), `MQTT_USER`, `MQTT_PASSWORD` girin. **Tab5 Home** cihazı kendiliğinden görünür (MQTT keşfi):

| Varlık | İşlev |
|---|---|
| Klima *HVAC* | off / auto / heat / cool / dry / fan_only, hedef, oda sıcaklığı, durum |
| Alarm paneli | kur (away) / kapat, çalarken *triggered* |
| Sensörler | iç / dış sıcaklık ve nem, eCO2, TVOC, hava kalitesi indeksi, pil |
| İkili sensörler | hareket, elektrik kesintisi, yangın, duman, gaz |
| Anahtar / düğmeler | kamera aç / kapat, *Fotoğraf çek*, *Hızlı* |
| Kamera | son fotoğraf |

Apple Home / Google Home / Matter: varlıkları Home Assistant'ın *HomeKit Bridge* veya *Matter Bridge* entegrasyonuna ekleyin.

---

## Blynk

[Blynk.Console](https://blynk.cloud) üzerinde bu veri akışlarıyla bir şablon oluşturun; şablon ID'sini, adını ve cihaz token'ını `user_config.h` dosyasına yazın.

| Pin | Ad | Tür | Yön | Widget |
|---|---|---|---|---|
| V0 | Klima açık | Integer 0–1 | uygulama ↔ cihaz | Switch |
| V1 / V2 | Hedef aşağı / yukarı | Integer 0–1 | uygulama → cihaz | Button (push) |
| V3 | Klima hedefi | Double 10–30 | cihaz → uygulama | Value |
| V4 / V5 | İç sıcaklık / nem | Double | cihaz → uygulama | Value / Gauge |
| V6 / V7 | Dış sıcaklık / nem | Double | cihaz → uygulama | Value / Gauge |
| V8 / V9 / V10 | Klima açık / ısıtma / soğutma LED | Integer 0–255 | cihaz → uygulama | LED |
| V11 | Hareket alarmı açık | Integer 0–1 | uygulama ↔ cihaz | Switch |
| V12 / V13 | Hareket kurulu / alarm çalıyor LED | Integer 0–255 | cihaz → uygulama | LED |
| V14 / V15 / V16 / V17 | AQI / eCO2 / TVOC / hava kalitesi metni | Integer / String | cihaz → uygulama | Value / Label |
| V18 | Yangın / duman / gaz alarmı açık | Integer 0–1 | uygulama ↔ cihaz | Switch |
| V19 | Hepsini kapat | Integer 0–1 | uygulama → cihaz | Button (push) |
| V20 / V21 / V22 / V23 | Yangın / duman / gaz / kurulu LED | Integer 0–255 | cihaz → uygulama | LED |
| V24 | Alarm metni | String | cihaz → uygulama | Label |
| V25 / V26 | Siren sesi hareket / yangın-duman-gaz | Integer 0–100 | uygulama ↔ cihaz | Slider |
| V27 / V28 / V29 | Kamera açık / fotoğraf çek / kamera durumu | Integer / String | ↔ / → / ← | Switch / Button / Label |

**Olaylar** (*Events & Notifications*, bildirim açık): **`alarm`** (her alarm sebebiyle) ve **`power`** (elektrik kesildi / geldi).
Blynk **Ayarlar → Sistem** menüsünden kapatılabilir.

---

## Geçmiş, ekran ve güç

- **Geçmiş** (*Ayarlar → Sistem → Geçmiş*): alarmlar, kurma, klima, güç, fotoğraflar, ağ, Telegram, güncellemeler ve her açılış sebebiyle birlikte; kategoriye göre filtre; *Fotoğraflar* sekmesi son 12 fotoğrafı tam ekran gösterir. LittleFS'te saklanır. İsteğe bağlı **microSD kopyası** (`/tab5/events.csv`, `/tab5/photos/`).
- **Otomatik parlaklık:** gündüz ayarlanan parlaklık, gece %30, gün doğumu / batımı çevresinde yumuşak geçiş.
- Hareket sensöründen **otomatik 180° döndürme**, ekran karanlıkken **tıklatarak uyandırma**.
- **Ekran uykusu:** *Asla, 5 sn … 30 dk* kaydırıcısı; PIR sensörü ve dokunma ekranı uyandırır.
- **Elektrik kesintisi (UPS modu):** pil takılıyken panel çalışmaya devam eder; pille 10 saniye sonra Telegram'a ve Blynk'e (`power`) mesaj gider, elektrik gelince (süresiyle) ve pil %20 / %10'a düşünce tekrar.

---

## Kablosuz üniteler (UDP)

Bütün üniteler küçük JSON paketlerini UDP **4210** portuna gönderir. Tab5 sabit **192.168.1.50** adresini kullanır (`udp_th.h` içinde `UDP_USE_STATIC_IP`; `UDP_LOCAL_IP`, `UDP_GATEWAY`, `UDP_SUBNET`, `UDP_DNS` değerlerini ağınıza uyarlayın ya da DHCP için `0` yapın).

**Dış ünite**
```json
{"id":"s2mini","seq":12,"t":23.45,"h":48.20}
```
1 dakika paket gelmezse ana sayfa OpenWeatherMap değerlerini (turuncu etiket) gösterir, sonraki paketle geri döner.

**Yangın / duman / gaz ünitesi**
```json
{"id":"s2mini_alarm","seq":7,"fire":0,"smoke":1,"gas":0}
```
Her değişiklikte ve 10 saniyede bir gönderilir; 90 saniye paket gelmezse Alarm sayfası *Alarm ünitesi yanıt vermiyor* yazar.

| Sensör | Besleme | Çıkış → ESP32-S2 mini |
|---|---|---|
| KY-026 alev | 3V3 | DO → GPIO 7 |
| MQ-2 duman | 5 V | AO → bölücü (10 kΩ / 20 kΩ) → GPIO 3 |
| MQ-5 gaz | 5 V | AO → bölücü (10 kΩ / 20 kΩ) → GPIO 5 |

> ⚠️ MQ modülleri 5 V'a kadar çıkış verir: gerilim bölücüyü mutlaka kullanın.

**Kapı zili**
```json
{"id":"doorbell","ev":"ring","cam":"http://<IP>/capture"}
```

---

## Kapı zili ve sesli komut

**Kameralı kapı zili** ([`extras/doorbell_cam/`](extras/doorbell_cam/doorbell_cam.ino), ESP32-CAM, GPIO 13 ile GND arasında buton): panelde ding-dong çalar, ekran uyanır ve kapı kamerasını tam ekran gösterir (60 saniye boyunca her saniye yeni resim); ilk resim Telegram'a ve Geçmiş'e gider.

**Sesli komut** (isteğe bağlı derleme, ESP-SR ile internetsiz): **"Hi ESP"** deyin, ardından İngilizce bir komut - *turn on / off the heater, quick heat, arm the alarm, take a photo, show the weather, go home, turn on / off the light, open / close the blinds*. Alarm sesle asla kapatılamaz.
1. `voice.h`: `VOICE_ENABLE 1`, `ai.h`: `AI_ENABLE 0` (ikisi birlikte sığmaz).
2. `extras/voice/partitions.csv` dosyasını `main.ino` yanına kopyalayın, bir kez USB ile yükleyin.
3. Web panelinden `srmodels.bin` yükleyin, yeniden başlatın, *Ayarlar → Sistem → Mikrofon*'u açın.

---

## Proje yapısı

| Dosya | Görevi |
|---|---|
| `main.ino` | Ekran / dokunmatik sürücüsü, global `AppData g_data`, `ui.init()` çağrısı |
| **`user_config.h`** | **Tüm kişisel ayarlar** |
| `ui.*` | Sayfa geçişi, veri saklama, saat, PIR, alarm mantığı, pil durumu, ana döngü işleri |
| `menu.*` · `splash.*` · `theme.*` | Ortak üst çubuk · açılış ekranı · koyu / açık renkler |
| `home.*` `clock.*` `weather.*` `hvac.*` `lights.*` `rgb.*` `scene.*` `alarm.*` `aq.*` `settings.*` | Sayfa başına bir dosya çifti; sayfanın tüm LVGL kodu kendi `.cpp` dosyasında |
| `smart.*` | Akıllı klima: program, ön ısıtma, pencere, temiz hava, enerji |
| `alarm_sound.*` | Siren tonları ve ses seviyeleri (ayrı hoparlör kanalı) |
| `camera_mail.*` · `mail_config.h` | Kamera fotoğrafı, JPEG, e-posta (ayrı görev) · kamera seçenekleri |
| `ai.*` | Kişi algılama (ESP-DL) |
| `guard.*` | Elektrik kesintisi, söküldü alarmı, otomatik döndürme, tıklatma (BMI270) |
| `telegram.*` | Telegram botu (ayrı görev, açık tutulan TLS bağlantısı) |
| `ota.*` · `web_page.h` | Web sunucusu, Wi-Fi güncelleme, yüklemeler · web paneli sayfası |
| `mqtt.*` | MQTT ile Home Assistant |
| `blynk.*` | Blynk IoT (ayrı görev, LVGL kodu yok) |
| `events.*` | Olay kaydı, fotoğraf arşivi, Geçmiş penceresi, donanım JPEG çözücü |
| `doorbell.*` · `voice.*` | Kapı zili penceresi · sesli komut (isteğe bağlı) |
| `udp_th.*` · `udp_alarm.*` | Dış ünite ve alarm ünitesi alıcıları |
| `health.*` · `sysinfo.*` | Watchdog, yeniden başlatma teşhisi · CPU yükü, çalışma süresi istatistikleri |
| `lang.*` · `fonts_ui.c` · `*_icons.c` | Çeviriler, fontlar ve ikonlar (üretilmiş) |
| `app_data.h` · `lv_conf.h` | Global veri, varsayılanlar, pinler · LVGL yapılandırması |
| `tools/` | Çeviri, font ve ikon üreten Python betikleri |
| `extras/` | Alarm ünitesi, kapı zili kamerası, bölüm tabloları |
| `docs/` | Ekran görüntüleri, ayrıntılı 1.x geçmişi |

---

## Geliştirme

**Metin eklemek veya değiştirmek**
1. `tools/strings.py` dosyasını düzenleyin (her metin altı dilde tek satır).
2. Çizim klasöründe çalıştırın:
   ```bash
   python3 tools/make_lang.py
   python3 tools/make_fonts.py
   ```
   Python 3 ile **Pillow** ve **fontTools**, ayrıca **Inter** ve **Noto Sans CJK** fontları gerekir (yollar `make_fonts.py` başında).

**Kurallar**
- Her sayfa LVGL kodunu kendi `.cpp` dosyasında tutar.
- Arka plan modülleri (`blynk`, `telegram`, `mqtt`, `udp_*`, `sysinfo`) LVGL çağrısı içermez; işi ana iş parçacığına devreder.
- Arayüze veya klimaya dokunan her şey LVGL (ana) iş parçacığında çalışır.
- Uzun ağ veya kamera işleri kendi görevinde çalışır ve aşamasını `health` modülüne bildirir (watchdog teşhisi).

---

## Sorun giderme

| Sorun | Çözüm |
|---|---|
| `lv_button_create was not declared` gibi hatalar | LVGL 8 kurulu. **lvgl 9.2.x** kurun ve tek bir `lvgl` klasörü bırakın. |
| Güncellemeden sonra "iki kez tanımlı" hataları | Klasörde eski dosyalar kalmış: proje klasörünü silip yeniden açın. |
| Çizim çok büyük / model yüklenmiyor | Bkz. [Bölüm tablosu](#bölüm-tablosu-partitionscsv). |
| Hava durumu gelmiyor | API anahtarını (yeni anahtarlar 2 saate kadar sürebilir) ve Hava durumu sayfasındaki durum satırını kontrol edin. |
| Sabit IP ile internet yok | `udp_th.h` dosyasını ağınıza uyarlayın veya `UDP_USE_STATIC_IP 0` yapın. |
| Dış değerler yok / alarm ünitesi çevrimdışı | Göndericinin hedef IP, port ve `id` değerini kontrol edin; `UDP_DEBUG 1` her paketi yazar. |
| Telegram: *another device uses this bot token* | Aynı botu başka bir cihaz veya program okuyor. Onu durdurun veya panel için yeni bot oluşturun. |
| Telegram: *token refused* | `TELEGRAM_BOT_TOKEN` hatalı. |
| E-posta: `password: 535 …` | Gmail normal şifreyi değil **uygulama şifresini** ister. |
| E-posta: `upload … RAM … KB` | O anda iç RAM yetmedi; web panelindeki RAM kutusuna bakıp değerleri bildirin. |
| Fotoğraf dönük | Alarm sayfası → ⚙ → *Fotoğraf yönü*. |
| Panel kendi kendine yeniden başladı | Web paneli → *Son arıza* (veya Ayarlar → Sistem → Bilgi → Ayrıntılar): *Kopyala* ile gönderin. |
| Kamera çalışırken veya güncelleme sırasında kısa mavi / turkuaz titreme | Erken ESP32-P4'ün bilinen sınırı (ekran için PSRAM bant genişliği); zararsız, hemen düzelir. |
| Yeniden başlatmada parlak turkuaz ekran | Sadece görüntü sinyalinin olmadığı kısa an; yazılımsal yeniden başlatmalar ekranı önce karartır. |

---

## Güvenlik ve emniyet

- **`user_config.h` dosyasını gerçek değerlerle asla paylaşmayın.** Bir anahtar veya şifre yayıldıysa yenisini oluşturun.
- Varsayılan alarm PIN'ini (`1234`) değiştirin ve güçlü bir `OTA_PASSWORD` kullanın - web panelini ve güncellemeleri korur.
- `TELEGRAM_CHAT_IDS` içine sadece kendi sohbet ID'lerinizi yazın.
- Bu proje röleleri, motorları ve ısıtma / soğutma cihazlarını anahtarlar. Donanımı kendi sorumluluğunuzda kurar ve kullanırsınız; şebeke gerilimi işleri yetkin bir kişi tarafından yapılmalıdır.
- Alev / duman / gaz modülleri hobi parçalarıdır ve **sertifikalı duman ve gaz dedektörlerinin yerini tutmaz**. Kişi algılama bir kişiyi kaçırabilir veya olmayan bir kişiyi görebilir.

---

## Sürüm geçmişi

### v2.0.0 - 03.12.2026

1.0.0'dan bu yana yapılan her şeyi bir araya getiren ikinci ana sürüm. Ayrıntılı liste: [CHANGELOG.md](CHANGELOG.md) · her 1.x adımı: [docs/CHANGELOG_v1.md](docs/CHANGELOG_v1.md).

- **Yapılandırma:** bütün kişisel ayarlar `user_config.h` içinde; büyük derlemeler ve ses için hazır bölüm tabloları.
- **Arayüz:** dikey yönlendirme, 10 saat stili, animasyonlu panjurlar, renk çemberi, yenilenen üst çubuk (Blynk / hareket rozetleri, mavi Ayarlar düğmesi, her sayfada aynı yerde kapatma düğmesi), kart içinde akıllı klima / bilgi düğmeleri, soldan sağa artan uyku kaydırıcısı, otomatik parlaklık, tıklatarak uyandırma.
- **Klima:** onaylı Hızlı mod, akıllı klima (haftalık program, öğrenen ön ısıtma, pencere açık algılama, temiz hava, enerji), donmayan kendi AHT sürücüsü.
- **Güvenlik:** ayrı ses seviyeli sirenler, alarmda fotoğraf (e-posta, Telegram, arşiv), kişi algılama (ESP-DL), elektrik kesintisi ve söküldü alarmı, kameralı kapı zili.
- **Bağlantı:** Telegram botu (komutlar, bildirimler, açık hata mesajları), web paneli, Wi-Fi ile güncelleme, Home Assistant (MQTT), sesli komut (isteğe bağlı).
- **Geçmiş:** olay kaydı, fotoğraf arşivi, Geçmiş penceresi, microSD kopyası.
- **Kararlılık:** iç RAM boş tutuluyor (e-posta hatası ve büyük ihtimalle sistem watchdog'u çözüldü), ana döngü watchdog'u ve yeniden başlatmadan sonra da okunan teşhis, kamera ISP görevi ve Wi-Fi istekleri ana döngüyü kilitleyemiyor, yeniden başlatmadan önce ekran kararıyor.
- **Düzeltmeler:** Telegram mesaj okuyamıyordu (12 sn yerine 12 ms bekleme), e-posta yüklemesi RAM bitince kopuyordu, fotoğraflarda yeşil / pembe renk, LVGL 9.2 ile açılışta çökme.
- **Bilinen sınır:** kamera çalışırken veya güncelleme yazılırken çok kısa mavi / turkuaz titreme görülebilir (erken ESP32-P4'te PSRAM bant genişliği); zararsızdır.

**1.x'ten geçiş:** eski proje klasörünü silin, `user_config.h` dosyasını doldurun, cihazdaki ayarlar korunur. 6,5 MB'tan büyük derlemeler için `extras/partitions/partitions.csv` kullanın.

### v1.0.0

İlk yayınlanan sürüm: ana sayfa, klima, hava durumu, dış ünite (UDP), panjurlar, RGB ışık, senaryolar, kablosuz yangın / duman / gaz üniteli alarm sistemi, hava kalitesi (ENS160), Blynk IoT, ayarlar (ekran, Wi-Fi, 6 dil, sistem), açılış ekranı.

---

## Teşekkürler ve lisans

- [LVGL](https://lvgl.io) · [M5Unified / M5GFX](https://github.com/m5stack/M5Unified) · [ArduinoJson](https://arduinojson.org) · [Blynk IoT](https://blynk.io) · [ESP-DL](https://github.com/espressif/esp-dl) · [ESP-SR](https://github.com/espressif/esp-sr) · [OpenWeatherMap](https://openweathermap.org)
- Fontlar: [Inter](https://rsms.me/inter/) ve [Noto Sans CJK](https://github.com/notofonts/noto-cjk) (SIL Open Font License 1.1), Montserrat (LVGL içinde)

Bu proje **MIT Lisansı** ile yayınlanmıştır; ayrıntılar için [LICENSE](LICENSE). Telif hakkı notunu korumak şartıyla projeyi ticari amaçlar dahil kullanabilir, kopyalayabilir, değiştirebilir ve dağıtabilirsiniz. Proje garanti olmadan sunulur. Kütüphaneler ve fontlar kendi lisanslarına tabidir.

---

**Created by Selcuk**
