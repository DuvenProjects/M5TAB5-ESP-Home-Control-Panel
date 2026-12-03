// ============================================================================
//  doorbell_cam.ino  -  Doorbell with camera for the Tab5 Home panel
//
//  Board  : AI-Thinker ESP32-CAM (OV2640)   Arduino: "AI Thinker ESP32-CAM"
//           (PSRAM enabled, partition "Huge APP")
//  Button : doorbell push button between GPIO 13 and GND (internal pull-up)
//  Output : on a press the UDP packet to the Tab5
//              {"id":"doorbell","ev":"ring","cam":"http://<this IP>/capture"}
//           The Tab5 rings a chime and shows http://<this IP>/capture
//           (one JPEG picture) every second for 60 s, sends it to Telegram.
//           http://<this IP>/ shows the picture in a browser as well.
//
//  Wiring : button -> GPIO 13 and GND. Power 5 V / 1 A (the camera + Wi-Fi
//           draw current peaks; a weak supply makes the ESP32-CAM restart).
//           Optional: a small LED + 220 Ω on GPIO 12 lights while ringing.
// ============================================================================
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WebServer.h>
#include "esp_camera.h"

// ---------------------------------------------------------------- user settings
static const char* WIFI_SSID = "YOUR_WIFI_SSID";
static const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
static const IPAddress TAB5_IP(192, 168, 1, 50);     // udp_th.h on the Tab5: UDP_LOCAL_IP
static const uint16_t  TAB5_PORT = 4210;              // UDP_PORT
#define PIN_BUTTON   13
#define PIN_LED      12          // -1 = none
#define RING_PAUSE_MS 5000       // presses within this time count once

// ---------------------------------------------------------------- AI-Thinker pins
#define PWDN_GPIO_NUM 32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM 0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27
#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 21
#define Y4_GPIO_NUM 19
#define Y3_GPIO_NUM 18
#define Y2_GPIO_NUM 5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22

static WebServer server(80);
static WiFiUDP   udp;
static uint32_t  lastRing = 0;

static bool camera_init() {
  camera_config_t c = {};
  c.ledc_channel = LEDC_CHANNEL_0;
  c.ledc_timer = LEDC_TIMER_0;
  c.pin_d0 = Y2_GPIO_NUM; c.pin_d1 = Y3_GPIO_NUM; c.pin_d2 = Y4_GPIO_NUM; c.pin_d3 = Y5_GPIO_NUM;
  c.pin_d4 = Y6_GPIO_NUM; c.pin_d5 = Y7_GPIO_NUM; c.pin_d6 = Y8_GPIO_NUM; c.pin_d7 = Y9_GPIO_NUM;
  c.pin_xclk = XCLK_GPIO_NUM; c.pin_pclk = PCLK_GPIO_NUM; c.pin_vsync = VSYNC_GPIO_NUM;
  c.pin_href = HREF_GPIO_NUM; c.pin_sccb_sda = SIOD_GPIO_NUM; c.pin_sccb_scl = SIOC_GPIO_NUM;
  c.pin_pwdn = PWDN_GPIO_NUM; c.pin_reset = RESET_GPIO_NUM;
  c.xclk_freq_hz = 20000000;
  c.pixel_format = PIXFORMAT_JPEG;
  c.frame_size = FRAMESIZE_SVGA;           // 800 x 600: fast enough for 1 picture / s
  c.jpeg_quality = 12;
  c.fb_count = psramFound() ? 2 : 1;
  c.fb_location = psramFound() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  c.grab_mode = CAMERA_GRAB_LATEST;
  return esp_camera_init(&c) == ESP_OK;
}

static void handle_capture() {
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) { server.send(503, "text/plain", "no picture"); return; }
  server.setContentLength(fb->len);
  server.send(200, "image/jpeg", "");
  server.client().write(fb->buf, fb->len);
  esp_camera_fb_return(fb);
}

static void handle_root() {
  server.send(200, "text/html",
              "<html><body style='margin:0;background:#000'><img src='/capture' style='width:100%' "
              "onload=\"setTimeout(()=>{this.src='/capture?'+Date.now()},1000)\"></body></html>");
}

static void ring() {
  char b[128];
  snprintf(b, sizeof(b), "{\"id\":\"doorbell\",\"ev\":\"ring\",\"cam\":\"http://%s/capture\"}",
           WiFi.localIP().toString().c_str());
  for (int i = 0; i < 3; i++) {             // UDP can get lost: three times (the Tab5 takes the first)
    udp.beginPacket(TAB5_IP, TAB5_PORT);
    udp.write((const uint8_t*)b, strlen(b));
    udp.endPacket();
    delay(30);
  }
  Serial.printf("ring: %s\n", b);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  if (PIN_LED >= 0) { pinMode(PIN_LED, OUTPUT); digitalWrite(PIN_LED, LOW); }
  if (!camera_init()) Serial.println("camera init failed");
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) { delay(300); Serial.print('.'); }
  Serial.printf("\nIP %s\n", WiFi.localIP().toString().c_str());
  server.on("/", handle_root);
  server.on("/capture", handle_capture);
  server.begin();
}

void loop() {
  server.handleClient();
  if (WiFi.status() != WL_CONNECTED) { WiFi.reconnect(); delay(1000); return; }
  static bool last = true;
  bool now = digitalRead(PIN_BUTTON);
  if (last && !now && millis() - lastRing > RING_PAUSE_MS) {   // pressed (falling edge)
    lastRing = millis();
    if (PIN_LED >= 0) digitalWrite(PIN_LED, HIGH);
    ring();
  }
  if (PIN_LED >= 0 && millis() - lastRing > 3000) digitalWrite(PIN_LED, LOW);
  last = now;
  delay(10);
}
