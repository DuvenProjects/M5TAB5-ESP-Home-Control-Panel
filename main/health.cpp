// ============================================================================
//  health.cpp  -  Stability guard (see health.h)
//
//  Diagnosis of an unexpected restart:
//   1. A record in the RTC memory (RTC_NOINIT, LP SRAM). Unlike the normal
//      RAM it survives every restart except power-on / low voltage, also the
//      deeper "system" watchdog resets. It holds
//        * the stage markers of the main loop and of the background tasks,
//        * every 2 s a snapshot of the system: running time, free RAM / PSRAM
//          and their minimum, longest pause of the main loop and its passes,
//          Wi-Fi / Blynk, age of the last outdoor unit packet and the three
//          tasks that used the most CPU time (FreeRTOS run time statistics),
//        * the same snapshot about 60 s earlier (trend).
//   2. The core dump that ESP-IDF writes to flash at a watchdog / crash
//      (task name, pc, ra, mcause) - or why there is none.
//   3. The monitor task (high priority, any core) prints the stages when the
//      main loop stands still for 10 s.
//  After an unexpected restart all of it is stored in NVS: Settings > System >
//  Information > Last fault (short) and its "Details" window (complete).
// ============================================================================
#include <Arduino.h>
#include <Preferences.h>
#include <esp_system.h>
#include <esp_task_wdt.h>
#include <esp_heap_caps.h>
#include <esp_attr.h>
#include <esp_memory_utils.h>
#include <esp_timer.h>
#if __has_include(<esp_core_dump.h>)
#include <esp_core_dump.h>
#endif
#include "health.h"
#include "lang.h"
#include "settings.h"          // settings_wifi_connected()
#include "blynk.h"             // blynk_connected()
#include "udp_th.h"            // udp_th_last_rx_ms()
#include "events.h"         // event log
#include <time.h>

static const char* const TASK_NAME[HT_COUNT] = {"loop", "wifi", "blynk", "weather", "cam", "telegram", "ota"};

// ---------------------------------------------------------------- RTC record
#define NI_MAGIC  0x54354833u          // "T5H3" (layout changed: more tasks)
#define SNAP_TOP  3

typedef struct {
  uint32_t up_s;                       // running time
  uint16_t ram_kb, ram_min_kb, ram_blk_kb;   // internal RAM: free, lowest ever, largest block
  uint16_t ps_kb, ps_blk_kb;           // PSRAM: free, largest block (KB)
  uint32_t loop_max_ms;                // longest pause of the main loop in the last 2 s
  uint16_t loops;                      // main loop passes in the last 2 s
  uint16_t udp_age_s;                  // last outdoor unit packet, 0xFFFF = none yet
  uint8_t  flags;                      // bit 0 Wi-Fi, bit 1 Blynk
  uint8_t  ntasks;
  char     top_name[SNAP_TOP][16];     // tasks with the most CPU time in the last 2 s
  uint8_t  top_pct[SNAP_TOP];          // % of one core
} Snap;

typedef struct {
  uint32_t             magic;
  volatile const char* stage[HT_COUNT];   // string literals in flash
  volatile uint32_t    loopIdleS;         // seconds the main loop stood still
  Snap                 now;               // every 2 s
  Snap                 before;            // ~60 s earlier
  uint32_t             seq;
} NiState;
static RTC_NOINIT_ATTR NiState s_ni;

// Copy of the previous run, made before setup()
static char     s_prevStage[HT_COUNT][32];
static uint32_t s_prevIdleS = 0;
static bool     s_prevValid = false;
static Snap     s_prevNow, s_prevBefore;
static bool     s_prevSnap = false;

static void copy_stage(char* dst, size_t n, const char* p) {
  dst[0] = 0;
  if (!p || !esp_ptr_in_drom(p)) return;           // only literals of this program
  size_t i = 0;
  for (; i + 1 < n && p[i]; i++) {
    if (p[i] < 0x20 || p[i] > 0x7E) { dst[0] = 0; return; }
    dst[i] = p[i];
  }
  dst[i] = 0;
}

namespace {
struct NiCapture {
  NiCapture() {
    if (s_ni.magic == NI_MAGIC) {
      s_prevValid = true;
      for (int i = 0; i < HT_COUNT; i++) copy_stage(s_prevStage[i], sizeof(s_prevStage[i]), (const char*)s_ni.stage[i]);
      s_prevIdleS = s_ni.loopIdleS;
      s_prevNow = s_ni.now;
      s_prevBefore = s_ni.before;
      s_prevSnap = s_ni.seq > 0;
      for (int k = 0; k < SNAP_TOP; k++) {         // never trust strings from RAM blindly
        s_prevNow.top_name[k][15] = 0;
        s_prevBefore.top_name[k][15] = 0;
      }
    } else {
      for (int i = 0; i < HT_COUNT; i++) s_prevStage[i][0] = 0;
    }
    memset((void*)&s_ni, 0, sizeof(s_ni));
    s_ni.magic = NI_MAGIC;
    s_ni.stage[HT_LOOP] = "setup";
  }
};
NiCapture s_niCapture;                              // runs before setup()
}

// ---------------------------------------------------------------- state
static esp_reset_reason_t s_reason = ESP_RST_UNKNOWN;
static uint32_t           s_unexpected = 0;        // watchdog / crash / brownout restarts (NVS)
static bool               s_wdt = false;
static uint32_t           s_lastLogMs = 0;
static volatile uint32_t  s_feedMs = 0;
static volatile uint32_t  s_gapMax = 0;            // longest loop pause since the last snapshot
static volatile uint32_t  s_loops = 0;
// Last unexpected restart (NVS, kept until cleared)
static uint8_t            s_lfReason = 0;
static uint32_t           s_lfTime = 0;              // epoch, 0 = clock not set
static char               s_lfStage[32] = "";        // main loop stage
static char               s_lfTask[20] = "";         // task of the core dump
static char               s_lfTop[20] = "";          // task with the most CPU time before the restart
static String             s_lfDetail;                // complete text (Details window)

void health_stage(const char* s) { s_ni.stage[HT_LOOP] = s; }
const char* health_stage_get() { return (const char*)s_ni.stage[HT_LOOP]; }
void health_task_stage(int t, const char* s) { if (t > 0 && t < HT_COUNT) s_ni.stage[t] = s; }

static void print_stages(const char* head) {
  Serial.printf("[SYS] %s:", head);
  for (int i = 0; i < HT_COUNT; i++) {
    const char* s = (const char*)s_ni.stage[i];
    Serial.printf(" %s=%s", TASK_NAME[i], s ? s : "-");
  }
  Serial.println();
}

// ---------------------------------------------------------------- CPU use per task
#define MAX_TASKS 64
static TaskStatus_t* s_ts[2] = {nullptr, nullptr};
static UBaseType_t   s_tsN[2] = {0, 0};
static configRUN_TIME_COUNTER_TYPE s_tsTotal[2] = {0, 0};
static int           s_tsCur = 0;

static void sample_cpu(Snap& sn) {
  sn.ntasks = 0;
  for (int k = 0; k < SNAP_TOP; k++) { sn.top_name[k][0] = 0; sn.top_pct[k] = 0; }
  if (!s_ts[0]) {
    for (int i = 0; i < 2; i++)
      s_ts[i] = (TaskStatus_t*)heap_caps_malloc(sizeof(TaskStatus_t) * MAX_TASKS, MALLOC_CAP_SPIRAM);
    if (!s_ts[0] || !s_ts[1]) return;
  }
  int cur = s_tsCur, prev = cur ^ 1;
  configRUN_TIME_COUNTER_TYPE total = 0;
  s_tsN[cur] = uxTaskGetSystemState(s_ts[cur], MAX_TASKS, &total);
  s_tsTotal[cur] = total;
  s_tsCur = prev;                                   // next sample goes into the other buffer
  sn.ntasks = (uint8_t)s_tsN[cur];
  configRUN_TIME_COUNTER_TYPE dt = total - s_tsTotal[prev];
  if (!s_tsN[prev] || dt == 0) return;

  for (UBaseType_t i = 0; i < s_tsN[cur]; i++) {
    const TaskStatus_t& t = s_ts[cur][i];
    if (!strncmp(t.pcTaskName, "IDLE", 4)) continue;
    for (UBaseType_t j = 0; j < s_tsN[prev]; j++) {
      const TaskStatus_t& p = s_ts[prev][j];
      if (p.xHandle != t.xHandle) continue;
      uint32_t pct = (uint32_t)((uint64_t)(t.ulRunTimeCounter - p.ulRunTimeCounter) * 100ULL / dt);
      if (pct > 100) pct = 100;
      for (int k = 0; k < SNAP_TOP; k++) {          // insert into the top 3
        if (pct > sn.top_pct[k] || (!sn.top_name[k][0] && pct > 0)) {
          for (int m = SNAP_TOP - 1; m > k; m--) {
            sn.top_pct[m] = sn.top_pct[m - 1];
            memcpy(sn.top_name[m], sn.top_name[m - 1], 16);
          }
          sn.top_pct[k] = (uint8_t)pct;
          strlcpy(sn.top_name[k], t.pcTaskName, 16);
          break;
        }
      }
      break;
    }
  }
}

static void take_snapshot(uint32_t nowMs) {
  Snap sn;
  memset(&sn, 0, sizeof(sn));
  sn.up_s       = (uint32_t)(esp_timer_get_time() / 1000000ULL);
  sn.ram_kb     = heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024;
  sn.ram_min_kb = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024;
  sn.ram_blk_kb = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024;
  sn.ps_kb      = heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024;
  sn.ps_blk_kb  = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) / 1024;
  uint32_t gap = nowMs - s_feedMs;                 // a pause that is still going on counts too
  sn.loop_max_ms = gap > s_gapMax ? gap : s_gapMax;
  sn.loops      = (uint16_t)(s_loops > 65535 ? 65535 : s_loops);
  s_gapMax = 0;
  s_loops = 0;
  uint32_t rx = udp_th_last_rx_ms();
  sn.udp_age_s  = rx ? (uint16_t)min<uint32_t>((nowMs - rx) / 1000, 65534) : 0xFFFF;
  sn.flags      = (settings_wifi_connected() ? 1 : 0) | (blynk_connected() ? 2 : 0);
  sample_cpu(sn);
  s_ni.now = sn;
  if ((s_ni.seq % 30) == 0) s_ni.before = sn;     // every 60 s
  s_ni.seq++;
}

// Watches the main loop and records the snapshots; high priority and no core
// affinity, so a busy task on one core cannot keep it from running
static void monitor_task(void*) {
  bool told = false;
  uint32_t lastSnap = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(500));
    uint32_t now = millis();
    uint32_t idle = now - s_feedMs;
    s_ni.loopIdleS = idle / 1000;
    if (now - lastSnap >= 2000) { lastSnap = now; take_snapshot(now); }
    if (idle < 10000UL) { told = false; continue; }
    if (told) continue;
    told = true;                                    // once per freeze (10 s: early warning)
    char h[48];
    snprintf(h, sizeof(h), "main loop stands still for %lu s", (unsigned long)(idle / 1000));
    print_stages(h);
  }
}

static const char* reason_name(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON:   return "power on";
    case ESP_RST_SW:        return "software restart";
    case ESP_RST_PANIC:     return "CRASH (panic)";
    case ESP_RST_INT_WDT:   return "WATCHDOG (interrupt)";
    case ESP_RST_TASK_WDT:  return "WATCHDOG (task)";
    case ESP_RST_WDT:       return "WATCHDOG (system / RTC)";
    case ESP_RST_BROWNOUT:  return "LOW VOLTAGE (brownout)";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    case ESP_RST_EXT:       return "reset pin";
    case ESP_RST_USB:       return "USB reset (program upload / serial monitor)";
    case ESP_RST_JTAG:      return "JTAG";
    case ESP_RST_SDIO:      return "SDIO";
    case ESP_RST_EFUSE:     return "efuse error";
    case ESP_RST_PWR_GLITCH:return "POWER GLITCH";
    case ESP_RST_CPU_LOCKUP:return "CRASH (CPU lock-up)";
    default:                return "other";
  }
}

static const char* reason_short(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_PANIC:      return "PANIC";
    case ESP_RST_INT_WDT:    return "INT_WDT";
    case ESP_RST_TASK_WDT:   return "TASK_WDT";
    case ESP_RST_WDT:        return "SYS_WDT";
    case ESP_RST_BROWNOUT:   return "BROWNOUT";
    case ESP_RST_PWR_GLITCH: return "PWR_GLITCH";
    case ESP_RST_CPU_LOCKUP: return "CPU_LOCKUP";
    default:                 return "";
  }
}

static bool unexpected(esp_reset_reason_t r) {
  return r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT ||
         r == ESP_RST_WDT || r == ESP_RST_BROWNOUT || r == ESP_RST_PWR_GLITCH ||
         r == ESP_RST_CPU_LOCKUP;
}

// Core dump in flash: failing task and registers, then erased.
// Returns a short text why there is none.
static void read_core_dump(char* task, size_t tn, char* regs, size_t rn) {
  task[0] = 0; regs[0] = 0;
#if defined(CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH) && defined(CONFIG_ESP_COREDUMP_DATA_FORMAT_ELF)
  esp_err_t e = esp_core_dump_image_check();
  if (e != ESP_OK) { snprintf(regs, rn, "no core dump (%s)", esp_err_to_name(e)); return; }
  esp_core_dump_summary_t* sm = (esp_core_dump_summary_t*)heap_caps_malloc(sizeof(esp_core_dump_summary_t), MALLOC_CAP_SPIRAM);
  if (!sm) sm = (esp_core_dump_summary_t*)malloc(sizeof(esp_core_dump_summary_t));
  if (sm) {
    e = esp_core_dump_get_summary(sm);
    if (e == ESP_OK) {
      strlcpy(task, sm->exc_task, tn);
#if CONFIG_IDF_TARGET_ARCH_RISCV
      snprintf(regs, rn, "pc=0x%08lx ra=0x%08lx mcause=0x%lx",
               (unsigned long)sm->exc_pc, (unsigned long)sm->ex_info.ra, (unsigned long)sm->ex_info.mcause);
#else
      snprintf(regs, rn, "pc=0x%08lx", (unsigned long)sm->exc_pc);
#endif
    } else {
      snprintf(regs, rn, "core dump unreadable (%s)", esp_err_to_name(e));
    }
    free(sm);
  }
  esp_core_dump_image_erase();                     // next fault starts clean
#else
  snprintf(regs, rn, "core dump off");
#endif
}

static void snap_text(String& o, const char* head, const Snap& s) {
  char b[200];
  snprintf(b, sizeof(b), "%s (running %lu h %lu min):\n", head,
           (unsigned long)(s.up_s / 3600), (unsigned long)((s.up_s / 60) % 60));
  o += b;
  snprintf(b, sizeof(b), "  RAM %u KB (lowest %u, block %u) - PSRAM %u KB (block %u)\n",
           s.ram_kb, s.ram_min_kb, s.ram_blk_kb, s.ps_kb, s.ps_blk_kb);
  o += b;
  char udp[24];
  if (s.udp_age_s == 0xFFFF) strlcpy(udp, "none", sizeof(udp));
  else snprintf(udp, sizeof(udp), "%u s ago", s.udp_age_s);
  snprintf(b, sizeof(b), "  main loop: %u passes / 2 s, longest pause %lu ms - Wi-Fi %s, Blynk %s, outdoor unit %s\n",
           s.loops, (unsigned long)s.loop_max_ms, (s.flags & 1) ? "on" : "OFF", (s.flags & 2) ? "on" : "off", udp);
  o += b;
  o += "  CPU:";
  bool any = false;
  for (int k = 0; k < SNAP_TOP; k++) {
    if (!s.top_name[k][0]) continue;
    snprintf(b, sizeof(b), "%s %s %u%%", any ? "," : "", s.top_name[k], s.top_pct[k]);
    o += b;
    any = true;
  }
  snprintf(b, sizeof(b), "%s  (%u tasks)\n", any ? "" : " -", s.ntasks);
  o += b;
}

static void build_detail(String& o, esp_reset_reason_t r, uint32_t t, const char* task, const char* regs) {
  char b[200];
  o = "";
  snprintf(b, sizeof(b), "Reason: %s [%s]\n", reason_name(r), reason_short(r));
  o += b;
  if (t) {
    time_t tt = t; struct tm lt; localtime_r(&tt, &lt);
    strftime(b, sizeof(b), "Restart: %d.%m.%Y %H:%M:%S\n", &lt);
    o += b;
  }
  if (s_prevValid) {
    snprintf(b, sizeof(b), "Main loop: \"%s\", standing still %lu s\n",
             s_prevStage[HT_LOOP][0] ? s_prevStage[HT_LOOP] : "-", (unsigned long)s_prevIdleS);
    o += b;
    o += "Tasks:";
    for (int i = 1; i < HT_COUNT; i++) {
      snprintf(b, sizeof(b), " %s=%s", TASK_NAME[i], s_prevStage[i][0] ? s_prevStage[i] : "-");
      o += b;
    }
    o += "\n";
  } else {
    o += "Main loop: no record (RTC memory empty)\n";
  }
  o += "Core dump: ";
  if (task[0]) { o += "task "; o += task; if (regs[0]) o += " "; }
  o += regs[0] || task[0] ? regs : "-";
  o += "\n";
  if (s_prevSnap) {
    snap_text(o, "Last 2 s", s_prevNow);
    snap_text(o, "About 1 min before", s_prevBefore);
  } else {
    o += "No system snapshot\n";
  }
}

void health_begin() {
  s_reason = esp_reset_reason();
  bool bad = unexpected(s_reason);

  char task[20] = "", regs[80] = "";
  if (bad) read_core_dump(task, sizeof(task), regs, sizeof(regs));

  Preferences p;
  if (p.begin("health", false)) {
    s_unexpected = p.getUInt("bad", 0);
    p.remove("stuck");                               // key of older 1.x versions, no longer used
    if (bad) {
      p.putUInt("bad", ++s_unexpected);
      time_t now = time(nullptr);
      s_lfReason = (uint8_t)s_reason;
      s_lfTime = (now > 1700000000) ? (uint32_t)now : 0;   // RTC time is set before (ui.init)
      strlcpy(s_lfStage, s_prevValid ? s_prevStage[HT_LOOP] : "", sizeof(s_lfStage));
      strlcpy(s_lfTask, task, sizeof(s_lfTask));
      s_lfTop[0] = 0;
      if (s_prevSnap && s_prevNow.top_name[0][0])
        snprintf(s_lfTop, sizeof(s_lfTop), "%s %u%%", s_prevNow.top_name[0], s_prevNow.top_pct[0]);
      build_detail(s_lfDetail, s_reason, s_lfTime, task, regs);
      p.putUChar("lf_r", s_lfReason);
      p.putUInt("lf_t", s_lfTime);
      p.putString("lf_s", s_lfStage);
      p.putString("lf_k", s_lfTask);
      p.putString("lf_c", s_lfTop);
      p.putString("lf_d", s_lfDetail);
      p.remove("lf_x");                              // older 1.x versions
    } else {
      s_lfReason = p.getUChar("lf_r", 0);
      s_lfTime = p.getUInt("lf_t", 0);
      p.getString("lf_s", s_lfStage, sizeof(s_lfStage));
      p.getString("lf_k", s_lfTask, sizeof(s_lfTask));
      p.getString("lf_c", s_lfTop, sizeof(s_lfTop));
      s_lfDetail = p.getString("lf_d", "");
      if (!s_lfDetail.length() && s_lfReason) {     // fault recorded by older 1.x versions
        s_lfDetail = String("Reason: ") + reason_name((esp_reset_reason_t)s_lfReason) + "\n" +
                     p.getString("lf_x", "") + "\n(recorded by an older version: no snapshot)";
      }
    }
    p.end();
  }
  Serial.printf("[SYS] start, reset reason: %s (unexpected restarts so far: %lu)\n",
                reason_name(s_reason), (unsigned long)s_unexpected);
  event_log(EV_SYSTEM, "Start v" SETTINGS_VERSION ": %s%s%s", reason_name(s_reason),
            bad && s_lfStage[0] ? ", loop: " : "", bad ? s_lfStage : "");
  if (s_lfReason) {
    Serial.println("[SYS] last unexpected restart:");
    Serial.println(s_lfDetail);
  }

  // Task watchdog for the main loop: HEALTH_WDT_S seconds, then panic -> restart
  esp_task_wdt_config_t cfg = {};
  cfg.timeout_ms = HEALTH_WDT_S * 1000;
  cfg.idle_core_mask = 0;                // idle tasks are not watched (long TLS / JPEG work is fine)
  cfg.trigger_panic = true;
  esp_err_t e = esp_task_wdt_reconfigure(&cfg);
  if (e == ESP_ERR_INVALID_STATE) e = esp_task_wdt_init(&cfg);   // watchdog not running yet
  if (e == ESP_OK && esp_task_wdt_add(nullptr) == ESP_OK) s_wdt = true;
  s_feedMs = millis();
  s_ni.stage[HT_LOOP] = "loop";
  xTaskCreate(monitor_task, "health", 4096, nullptr, configMAX_PRIORITIES - 3, nullptr);
  Serial.printf("[SYS] main loop watchdog %s (%d s)\n", s_wdt ? "on" : "NOT available", HEALTH_WDT_S);
  health_log("start");
}

void health_log(const char* where) {
  uint32_t s = millis() / 1000;
  Serial.printf("[SYS] %s: up %lu h %lu min, RAM %u KB (min %u KB), PSRAM %u KB (block %u KB), "
                "Wi-Fi %s, Blynk %s\n", where,
                (unsigned long)(s / 3600), (unsigned long)((s / 60) % 60),
                (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
                (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024),
                (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024),
                (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) / 1024),
                settings_wifi_connected() ? "on" : "OFF", blynk_connected() ? "on" : "off");
}

void health_loop() {
  if (s_wdt) esp_task_wdt_reset();
  uint32_t now = millis();
  uint32_t gap = now - s_feedMs;
  if (gap > s_gapMax) s_gapMax = gap;
  s_loops = s_loops + 1;
  s_feedMs = now;
  if (now - s_lastLogMs >= 10UL * 60UL * 1000UL) {
    s_lastLogMs = now;
    health_log("health");
  }
}

static StrId reason_str(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON:  return S_RST_POWERON;
    case ESP_RST_SW:       return S_RST_SW;
    case ESP_RST_PANIC:
    case ESP_RST_CPU_LOCKUP: return S_RST_PANIC;
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return S_RST_WDT;
    case ESP_RST_BROWNOUT: return S_RST_BROWNOUT;
    case ESP_RST_PWR_GLITCH: return S_RST_GLITCH;
    case ESP_RST_USB:
    case ESP_RST_JTAG:     return S_RST_USB;
    default:               return S_RST_OTHER;
  }
}

uint32_t health_fault_count() { return s_unexpected; }

// "Watchdog (...) [TASK_WDT]  ·  01.12.2026 09:14
//  Stopped at: lvgl  ·  Task: isp_task  ·  CPU: isp_task 98%"
bool health_fault_text(char* buf, size_t n) {
  if (!s_lfReason) { snprintf(buf, n, "%s", tr(S_RST_NO_FAULT)); return false; }
  char tm[40] = "", st[64] = "", tk[48] = "", cp[48] = "";
  if (s_lfTime) {
    time_t t = s_lfTime; struct tm lt; localtime_r(&t, &lt);
    strftime(tm, sizeof(tm), "   ·   %d.%m.%Y %H:%M", &lt);
  }
  const char* sep = "\n";
  if (s_lfStage[0]) { snprintf(st, sizeof(st), "%s%s: %s", sep, tr(S_RST_STAGE), s_lfStage); sep = "   ·   "; }
  if (s_lfTask[0])  { snprintf(tk, sizeof(tk), "%s%s: %s", sep, tr(S_RST_TASK), s_lfTask); sep = "   ·   "; }
  if (s_lfTop[0])   { snprintf(cp, sizeof(cp), "%sCPU: %s", sep, s_lfTop); }
  const char* rs = reason_short((esp_reset_reason_t)s_lfReason);
  snprintf(buf, n, "%s%s%s%s%s%s%s%s", tr(reason_str((esp_reset_reason_t)s_lfReason)),
           rs[0] ? " [" : "", rs, rs[0] ? "]" : "", tm, st, tk, cp);
  return true;
}

const char* health_fault_detail() { return s_lfDetail.c_str(); }

void health_clear_faults() {
  s_unexpected = 0; s_lfReason = 0; s_lfTime = 0; s_lfStage[0] = 0; s_lfTask[0] = 0; s_lfTop[0] = 0;
  s_lfDetail = "";
  Preferences p;
  if (p.begin("health", false)) {
    p.putUInt("bad", 0);
    p.remove("lf_r"); p.remove("lf_t"); p.remove("lf_s"); p.remove("lf_k");
    p.remove("lf_c"); p.remove("lf_d"); p.remove("lf_x");
    p.end();
  }
  Serial.println("[SYS] fault counter cleared");
}

void health_reset_text(char* buf, size_t n) {
  snprintf(buf, n, "%s   ·   %s: %lu", tr(reason_str(s_reason)), tr(S_RST_UNEXPECTED), (unsigned long)s_unexpected);
}
