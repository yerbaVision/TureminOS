// KR-106 as an instrument (wave 26, INTERNAL TESTS ONLY): the Ultramaster KR-106 Juno-60/106 emulation
// (src/kr106, GPL-3.0, copied by tools/vendor_kr106.py). GPL would make the whole firmware GPL, so release builds
// (-DTUREMIN_RELEASE) leave it out completely and wave 26 stays silent there.
// One voice, no oversampling (the plugin's default 4x cost 2.5x; measured on a Mac: 14 us per block at 1x, 35 at 4x),
// own task on core 0 like Plaits. 256 factory patches (krpatch: 0-127 Juno-60 tape bank, 128-255 Juno-106 bank)
// with their own envelope, filter and VCA: the hand opens the gate, the pitch follows through the KR-106 bender
// (mRawBend x mBendDco, in octaves) from the note struck when the hand came in. Its own chorus is off (it is stereo,
// Turemin is mono up to its chorus); the patch's chorus setting switches Turemin's JUNO chorus instead.

#ifndef TUREMIN_RELEASE
#include <new>
#include "src/kr106/KR106_DSP.h"
#include "src/kr106/KR106_Presets_JUCE.h"

static KR106DSP<float> *krDsp = nullptr;
const int KR_RING = 4, KR_AHEAD = 3;
static TaskHandle_t krTask = nullptr;
static float krRing[KR_RING][BLOCK];
static volatile int krRead = 0, krWrite = 0;
static volatile float krNoteNext = 60;
static volatile bool krGateNext = false, krStrikeNext = false;
static int krLoaded = -1, krBase = -1;
static volatile int krOscWanted = 1, krOscMode = -1;  // 0 wavetable (tables in PSRAM), 1 PolyBLEP (kSettingOscMode)
volatile uint32_t krProf[8] = {0};       // PROFILING (temporary): CPU cycles per stage of ProcessBlock
static volatile uint32_t krProfBlocks = 0;
static volatile int krStage = 0;            // build progress for "kr106" (1 alloc, 2 constructed, 3 reset, 4 ready)
static volatile uint32_t krStageMs = 0;
static bool krGate = false;

// Patch values are raw 7-bit like the hardware: the 20 sliders as 0-1, switches as they are (as the plugin loads them)
static void krApplyPatch(int p) {
  p = constrain(p, 0, kNumFactoryPresets - 1);
  const KR106FactoryPreset &fp = kFactoryPresets[p];
  for (int i = 0; i < 44; i++) {
    float v = i < 20 ? fp.values[i] / 127.0f : (float)fp.values[i];
    if (i == 5 && p >= 128) v = kr106::Voice<float>::dcoLfoDepth106_inverseTaper(v);  // J106 DCO-LFO taper
    krDsp->SetParam(i, v);
  }
  krDsp->SetParam(44, 0.5);  // master volume
  krDsp->SetParam(26, 1);    // its chorus off (kChorusOff, kChorusI, kChorusII)
  krDsp->SetParam(27, 0);
  krDsp->SetParam(28, 0);
  // the patch's chorus switches (off / I / II, both = I+II) choose Turemin's JUNO chorus
  bool c1 = fp.values[27] != 0, c2 = fp.values[28] != 0;
  params[P_FXCHOR] = c1 || c2 ? 1 : 0;
  params[P_CHTYPE] = c1 && c2 ? 3 : c2 ? 2 : 1;
  krLoaded = p;
  emitf("KR106 patch %d %s", p, fp.name);
}

static void krRender(float note, bool gate, bool strike, float *out) {
  int want = (int)params[P_KRPATCH];
  if (want != krLoaded) krApplyPatch(want);
  if (krOscWanted != krOscMode) {
    krOscMode = krOscWanted;
    krDsp->SetParam(55, krOscMode);  // kSettingOscMode
  }
  bool quantised = params[P_SCALE] > 0.5f;
  if (gate && (!krGate || (strike && quantised))) {  // hand in, or a new note on a scale: strike
    if (krBase >= 0) krDsp->NoteOff(krBase);
    krBase = constrain((int)lroundf(note), 0, 127);
    krDsp->NoteOn(krBase, 127);
  } else if (!gate && krGate && krBase >= 0) {
    krDsp->NoteOff(krBase);
  }
  krGate = gate;
  if (krBase >= 0) {
    float bend = (note - krBase) * (1.0f / 12.0f);
    krDsp->ForEachVoice([bend](kr106::Voice<float> &v) {
      v.mBendDco = 1.0f;
      v.mRawBend = bend;
    });
  }
  static float right[BLOCK];
  float *outs[2] = {out, right};
  krDsp->ProcessBlock(nullptr, outs, 2, BLOCK);
  krProfBlocks = krProfBlocks + 1;
  for (int i = 0; i < BLOCK; i++) out[i] *= 0.3f;  // mean RMS of the patches ~0.84 -> about the other voices' level
}

static void krBuild();

// Builds the KR-106 here on core 0: in loop() (core 1) it took longer than the 5 s task watchdog (restart, 2026-11-09)
static void krTaskFn(void *) {
  krBuild();
  if (!krDsp) vTaskDelete(nullptr);
  for (;;) {
    while (krWrite - krRead < KR_AHEAD) {
      // Too slow for real time (2 ms per 1.45 ms block, 2026-11-09): without a pause it never slept and starved the
      // sensors (core 0, prio 19 < 20) = no reaction to the hand until the watchdog restarted the board. Behind the
      // audio it now gives way for a tick after every block; it stutters, the rest of the Turemin keeps running.
      if (krWrite > 0 && krWrite - krRead <= 0) vTaskDelay(1);
      uint32_t t0 = micros();
      bool strike = krStrikeNext;
      krStrikeNext = false;
      krRender(krNoteNext, krGateNext, strike, krRing[krWrite % KR_RING]);
      krUsSum += micros() - t0;
      krBlocks = krBlocks + 1;
      krWrite = krWrite + 1;
    }
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(20));
  }
}
#endif

bool kr106Ready() {
#ifndef TUREMIN_RELEASE
  return krDsp != nullptr;
#else
  return false;
#endif
}

// Audio task, every block while wave 26 is chosen: the oldest rendered block out, the newest note in
void kr106Exchange(float note, bool gate, bool strike, float *out) {
#ifndef TUREMIN_RELEASE
  krNoteNext = note;
  krGateNext = gate;
  if (strike) krStrikeNext = true;
  if (krWrite - krRead > 0) {
    memcpy(out, krRing[krRead % KR_RING], sizeof(krRing[0]));
    krRead = krRead + 1;
  } else {
    memset(out, 0, sizeof(krRing[0]));
    if (krWrite > 0) krLate = krLate + 1;
  }
  xTaskNotifyGive(krTask);
#else
  memset(out, 0, BLOCK * sizeof(float));
#endif
}

void kr106Command(const char *arg) {  // "kr106" status + profile, "kr106 osc 0|1" oscillator kind
#ifndef TUREMIN_RELEASE
  if (arg && !strncmp(arg, "osc ", 4)) {
    krOscWanted = atoi(arg + 4) ? 1 : 0;
    emitf("KR106 oscillator %s", krOscWanted ? "PolyBLEP" : "wavetable");
    return;
  }
#endif
  kr106Status();
}

void kr106Status() {
#ifndef TUREMIN_RELEASE
  emitf("KR106 stage %d after %lu ms, ready %d, patch %d, task %s", krStage, krStageMs, krDsp != nullptr, krLoaded,
        krTask ? "yes" : "no");
  static const char *const STAGE[8] = {"lfo+noise", "arp+drift", "voice", "bus+scope", "hpf", "floor noise", "vca+post-lp", "chorus+vol"};
  uint32_t n = krProfBlocks ? krProfBlocks : 1;
  for (int i = 0; i < 8; i++) emitf("KR106 prof %-12s %6lu us/block (%lu blocks)", STAGE[i], krProf[i] / 240 / n, krProfBlocks);
  for (int i = 0; i < 8; i++) krProf[i] = 0;
  krProfBlocks = 0;
#else
  emit("KR106 not in this build");
#endif
}

const char *kr106PatchName(int p) {
#ifndef TUREMIN_RELEASE
  return kFactoryPresets[constrain(p, 0, kNumFactoryPresets - 1)].name;
#else
  return "-";
#endif
}

// loop(): built the first time wave 26 is chosen (its task stack takes 4 KB of internal RAM; nobody else pays)
void kr106Tick() {
#ifndef TUREMIN_RELEASE
  static bool tried = false;
  if (!tried && (int)params[P_WAVE] == W_KR106) {
    tried = true;
    kr106Setup();
  }
#endif
}

void kr106Setup() {
#ifndef TUREMIN_RELEASE
  xTaskCreatePinnedToCore(krTaskFn, "kr106", 4096, nullptr, 18, &krTask, 0);  // below the sensors (19)
#endif
}

#ifndef TUREMIN_RELEASE
static void krBuild() {
  // The DSP object (~200 KB) and its ten voices (~900 B each) go to PSRAM: internal RAM is what WiFi needs.
  // Small mallocs normally stay internal (CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL 4096): lowered while it is built.
  uint32_t t0 = millis();
  void *mem = ps_malloc(sizeof(KR106DSP<float>));
  if (!mem) {
    emit("ERR KR-106 alloc failed - wave 26 silent");
    return;
  }
  size_t before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  krStage = 1; krStageMs = millis() - t0;
  heap_caps_malloc_extmem_enable(16);
  KR106DSP<float> *d = new (mem) KR106DSP<float>(1);
  krStage = 2; krStageMs = millis() - t0;
  d->Reset(SAMPLE_RATE, BLOCK);
  krStage = 3; krStageMs = millis() - t0;
  d->SetOversample(1);
  d->SetParam(45, 1);  // one voice (kSettingVoices)
  heap_caps_malloc_extmem_enable(1024);  // back to the threshold of setup() (#87)
  krStage = 4; krStageMs = millis() - t0;
  krDsp = d;
  krApplyPatch((int)params[P_KRPATCH]);
  emitf("KR106 ready: %u bytes PSRAM, internal used %d, built in %lu ms (internal test, GPL)", (unsigned)sizeof(KR106DSP<float>),
        (int)(before - heap_caps_get_free_size(MALLOC_CAP_INTERNAL)), millis() - t0);
}
#endif
