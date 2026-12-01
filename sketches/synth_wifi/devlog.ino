// Problem reports (2026-11-24): a log of the last lines the Turemin printed, for "Report a problem" in the app.
// - devLog: the last DEVLOG_LINES lines of this run (PSRAM), without the fast measurement lines (sensor readings,
//   levels, parameter lists ...), each with the seconds since the start
// - devRtc: the last RTC_LINES lines in RTC memory: it survives a crash / watchdog / software restart (not a power
//   cut), so after a crash the lines just before it are still there ("previous run")
//   report            REPORT begin / info / settings that differ from the defaults / LOG / PREV / REPORT end
// The home WiFi name is replaced by <home-wifi> in the report (the app shows the whole text before it is sent).
#include <esp_attr.h>
#include <esp_core_dump.h>

static const int DEVLOG_LINES = 300, DEVLOG_W = 96, RTC_LINES = 24, RTC_W = 72;
static char (*devLog)[DEVLOG_W] = nullptr;
static int devHead = 0, devCount = 0;
static char (*devPrev)[RTC_W] = nullptr;  // copy of the previous run's RTC lines
static int devPrevCount = 0;
static bool devReporting = false;
static portMUX_TYPE devMux = portMUX_INITIALIZER_UNLOCKED;
struct DevRtc {
  uint32_t magic;
  uint16_t head, count;
  char lines[RTC_LINES][RTC_W];
};
RTC_NOINIT_ATTR static DevRtc devRtc;
static const uint32_t DEVRTC_MAGIC = 0x7E1A0601u;

void devlogSetup() {  // first thing in setup(): keep what the last run left in RTC memory
  devLog = (char(*)[DEVLOG_W])heap_caps_calloc(DEVLOG_LINES, DEVLOG_W, MALLOC_CAP_SPIRAM);
  devPrev = (char(*)[RTC_W])heap_caps_calloc(RTC_LINES, RTC_W, MALLOC_CAP_SPIRAM);
  if (devRtc.magic == DEVRTC_MAGIC && devRtc.count <= RTC_LINES && devRtc.head < RTC_LINES && devPrev) {
    for (int i = 0; i < devRtc.count; i++) {
      int k = (devRtc.head - devRtc.count + i + RTC_LINES) % RTC_LINES;
      memcpy(devPrev[i], devRtc.lines[k], RTC_W);
      devPrev[i][RTC_W - 1] = 0;
    }
    devPrevCount = devRtc.count;
  }
  devRtc.magic = DEVRTC_MAGIC;
  devRtc.head = devRtc.count = 0;
}

static bool devlogSkip(const char *l) {  // fast or bulky lines: not worth keeping
  if ((l[0] >= '0' && l[0] <= '9') || l[0] == ' ') return true;  // sensor readings "  1234 ms ..."
  static const char *const SKIP[] = {"S1 ", "S2 ", "H ", "LVL", "ST ", "BEAT", "P ", "PD ", "PRESET", "UPDNOTE", "SHARE",
                                     "WIFISCAN", "HS ", "TASK", "KR106", "SOUNDNAME", "LOAD ", "CLK", "AUTOJAM", "REPORT"};
  for (auto s : SKIP)
    if (!strncmp(l, s, strlen(s))) return true;
  return false;
}

void devlogAdd(const char *line) {  // from emit(), any task
  if (!devLog || devReporting || devlogSkip(line)) return;
  uint32_t ms = millis();
  portENTER_CRITICAL(&devMux);
  snprintf(devLog[devHead], DEVLOG_W, "%lu.%01lu %s", ms / 1000, (ms / 100) % 10, line);
  devHead = (devHead + 1) % DEVLOG_LINES;
  if (devCount < DEVLOG_LINES) devCount++;
  snprintf(devRtc.lines[devRtc.head], RTC_W, "%lu %s", ms / 1000, line);
  devRtc.head = (devRtc.head + 1) % RTC_LINES;
  if (devRtc.count < RTC_LINES) devRtc.count++;
  portEXIT_CRITICAL(&devMux);
}

// the home WiFi name out of a line (it can be the family name or the street)
static void devScrub(const char *in, char *out, int len) {
  const char *home = staSsid.c_str();
  int hl = strlen(home), o = 0;
  for (const char *p = in; *p && o < len - 1;) {
    if (hl >= 3 && !strncmp(p, home, hl)) {
      o += snprintf(out + o, len - o, "<home-wifi>");
      p += hl;
    } else {
      out[o++] = *p++;
    }
  }
  out[o < len ? o : len - 1] = 0;
}


// The last crash dump in the coredump partition (it stays until the next crash): task, address, backtrace and the
// program's SHA-256, so a report can be decoded with the release's turemin.elf (private repo, release.yml)
void devCrashSummary(const char *prefix) {
  static esp_core_dump_summary_t sum;
  if (esp_core_dump_image_check() != ESP_OK || esp_core_dump_get_summary(&sum) != ESP_OK) {
    emitf("%s crash dump: none", prefix);
    return;
  }
  char sha[17];
  snprintf(sha, sizeof(sha), "%.16s", (const char *)sum.app_elf_sha256);
  emitf("%s crash dump: task %s pc 0x%08lx app %s", prefix, sum.exc_task, (unsigned long)sum.exc_pc, sha);
  char line[150];
  int n = snprintf(line, sizeof(line), "%s crash backtrace", prefix);
  for (int i = 0; i < (int)sum.exc_bt_info.depth && i < 16; i++)
    n += snprintf(line + n, sizeof(line) - n, " 0x%08lx", (unsigned long)sum.exc_bt_info.bt[i]);
  emit(line);
}

void devReport() {
  devReporting = true;
  batchBegin();
  emit("REPORT begin");
  emitf("REPORT firmware %s built %s %s board %s chip rev %d", FW_VERSION, __DATE__, __TIME__, boardV2 ? "V2" : "DevKit",
        (int)ESP.getChipRevision());
  emitf("REPORT up %lu s, last reset: %s", millis() / 1000, resetReasonText());
  emitf("REPORT memory internal free %u KB, lowest %u KB, largest %u KB; PSRAM free %u KB",
        (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
        (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024),
        (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
        (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
  emitf("REPORT audio %.0f %% load, underruns %lu; WiFi %s; battery %d %%; sound %s", (float)cpuLoadPct,
        (unsigned long)i2sUnderruns, radioOff ? "off" : WiFi.status() == WL_CONNECTED ? "home network" : "own only",
        (int)battPct, presetName);
  devCrashSummary("REPORT");
  // settings that differ from the defaults, several per line
  char line[150];
  int n = snprintf(line, sizeof(line), "REPORT settings");
  for (int i = 0; i < P_COUNT; i++) {
    if (fabsf(params[i] - PARAM_DEFS[i].def) < 1e-4f) continue;
    char kv[32];
    snprintf(kv, sizeof(kv), " %s=%g", PARAM_DEFS[i].key, params[i]);
    if (n + (int)strlen(kv) >= (int)sizeof(line) - 1) {
      emit(line);
      n = snprintf(line, sizeof(line), "REPORT settings");
    }
    n += snprintf(line + n, sizeof(line) - n, "%s", kv);
  }
  emit(line);
  char buf[DEVLOG_W + 40], clean[DEVLOG_W + 60];
  if (devLog) {
    int cnt = devCount, start = (devHead - cnt + DEVLOG_LINES) % DEVLOG_LINES;
    for (int i = 0; i < cnt; i++) {
      portENTER_CRITICAL(&devMux);
      strlcpy(buf, devLog[(start + i) % DEVLOG_LINES], sizeof(buf));
      portEXIT_CRITICAL(&devMux);
      devScrub(buf, clean, sizeof(clean));
      emitf("REPORT LOG %s", clean);
    }
  }
  if (devPrev && devPrevCount) {
    emit("REPORT --- the run before this one (its last lines) ---");
    for (int i = 0; i < devPrevCount; i++) {
      devScrub(devPrev[i], clean, sizeof(clean));
      emitf("REPORT PREV %s", clean);
    }
  }
  emit("REPORT end");
  batchEnd();
  devReporting = false;
}
