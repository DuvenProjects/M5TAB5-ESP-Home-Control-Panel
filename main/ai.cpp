// ============================================================================
//  ai.cpp  -  Person detection with the ESP-DL library (see ai.h)
// ============================================================================
#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include "ai.h"
#include "lang.h"

#if AI_ENABLE && __has_include("dl_model_base.hpp") && __has_include("dl_detect_pico_postprocessor.hpp")
#define AI_HAVE_DL 1
#include "dl_model_base.hpp"
#include "dl_image_preprocessor.hpp"
#include "dl_detect_pico_postprocessor.hpp"
#else
#define AI_HAVE_DL 0
#endif

static Preferences s_prefs;
static bool  s_on = true;
static bool  s_present = false;
static int   s_loadState = 0;            // 0 not loaded, 1 loaded, -1 failed
static float s_lastScore = -1;
static uint32_t s_lastMs = 0;

#if AI_HAVE_DL
static dl::Model* s_model = nullptr;
static dl::image::ImagePreprocessor* s_pre = nullptr;
static dl::detect::PicoPostprocessor* s_post = nullptr;
#endif

void ai_begin() {
  s_prefs.begin("ai", false);
  s_on = s_prefs.getBool("on", true);
  s_present = LittleFS.exists(AI_MODEL_FILE);
  Serial.printf("[AI] person model %s\n", s_present ? "present" : "missing (upload at /model)");
}

bool ai_model_present() { return s_present; }
bool ai_enabled() { return s_on; }
void ai_set_enabled(bool on) { s_on = on; s_prefs.putBool("on", on); }
bool ai_ready() { return AI_HAVE_DL && s_on && s_present && s_loadState >= 0; }

static void unload() {
#if AI_HAVE_DL
  delete s_post; s_post = nullptr;
  delete s_pre;  s_pre = nullptr;
  delete s_model; s_model = nullptr;
#endif
  s_loadState = 0;
}

void ai_reload() {
  unload();                      // the camera task loads it again on the next check
  s_present = LittleFS.exists(AI_MODEL_FILE);
}

#if AI_HAVE_DL
static bool load() {
  if (s_loadState == 1) return true;
  if (s_loadState < 0) return false;
  uint32_t t0 = millis();
  // a wrong file would stop the library: check the header ("EDL1" / "EDL2") first
  File f = LittleFS.open(AI_MODEL_FILE, FILE_READ);
  char hdr[4] = {0, 0, 0, 0};
  size_t sz = f ? f.size() : 0;
  if (f) { f.read((uint8_t*)hdr, 4); f.close(); }
  if (sz < 10000 || hdr[0] != 'E' || hdr[1] != 'D' || hdr[2] != 'L') {
    Serial.println("[AI] model file is not an .espdl model");
    s_loadState = -1;
    return false;
  }
  s_model = new dl::Model(AI_MODEL_PATH, fbs::MODEL_LOCATION_IN_SDCARD);   // = a file path (VFS)
  if (!s_model) { s_loadState = -1; return false; }
  s_model->minimize();
  s_pre = new dl::image::ImagePreprocessor(s_model, {0, 0, 0}, {1, 1, 1});
  s_post = new dl::detect::PicoPostprocessor(s_model, s_pre, 0.5f, 0.5f, 10,
                                             {{8, 8, 4, 4}, {16, 16, 8, 8}, {32, 32, 16, 16}});
  s_loadState = 1;
  Serial.printf("[AI] model loaded in %lu ms\n", (unsigned long)(millis() - t0));
  return true;
}
#endif

bool ai_preload() {
#if AI_HAVE_DL
  return ai_ready() && load();
#else
  return false;
#endif
}

bool ai_detect(const uint16_t* rgb565, int w, int h, float* score) {
  *score = 0;
#if AI_HAVE_DL
  if (!ai_ready() || !load()) return false;
  uint32_t t0 = millis();
  dl::image::img_t img;
  img.data = (void*)rgb565;
  img.width = (uint16_t)w;
  img.height = (uint16_t)h;
  img.pix_type = dl::image::DL_IMAGE_PIX_TYPE_RGB565LE;
  s_pre->preprocess(img);
  s_model->run();
  s_post->clear_result();
  s_post->postprocess();
  std::list<dl::detect::result_t>& res = s_post->get_result(w, h);
  float best = 0;
  for (auto& r : res) if (r.score > best) best = r.score;
  *score = best;
  s_lastScore = best;
  s_lastMs = millis() - t0;
  Serial.printf("[AI] %d box(es), best %.2f, %lu ms\n", (int)res.size(), best, (unsigned long)s_lastMs);
  return best >= AI_SCORE_MIN;
#else
  (void)rgb565; (void)w; (void)h;
  return false;
#endif
}

void ai_status_text(char* buf, size_t n) {
  if (!AI_HAVE_DL)   { snprintf(buf, n, "ESP-DL missing"); return; }
  if (!s_present)    { snprintf(buf, n, "%s", tr(S_AI_NO_MODEL)); return; }
  if (s_loadState < 0) { snprintf(buf, n, "%s", tr(S_AI_LOAD_FAIL)); return; }
  if (s_lastScore >= 0) snprintf(buf, n, tr(S_AI_LAST), (int)(s_lastScore * 100), (unsigned long)s_lastMs);
  else snprintf(buf, n, "%s", tr(S_AI_READY));
}
