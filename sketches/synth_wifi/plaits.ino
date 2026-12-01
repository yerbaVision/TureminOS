// Plaits as an instrument (wave 23): Mutable Instruments' macro oscillator by Emilie Gillet (MIT, src/plaits +
// src/stmlib, copied by tools/vendor_plaits.py, sample rate set to 44.1 kHz). 24 engines (plmodel, PLAITS_NAMES), its
// three sound knobs harmonics / timbre / morph (also mod targets 26-28 and the OSC knob page) and the decay of the
// struck engines. Plaits makes the raw voice; Turemin's envelope, filter and effects follow as with any synth wave.
// The engines that have their own envelope (DX7 banks, string, modal, drums) are struck when Turemin strikes a note
// (hand comes in, new note); the others play continuously and follow the hand.
// Measured on the S3 (sketches/plaits_bench): 6-33 % of one core per engine; voice + work memory sit in PSRAM, which
// costs nothing (data cache), so no internal RAM is used.

#include <new>
#include "src/plaits/dsp/voice.h"

static plaits::Voice *plVoice = nullptr;
static plaits::Patch plPatch = {};
static plaits::Modulations plMod = {};

void plaitsRender(float note, bool gate, bool strike, float *out, int n);

// Plaits runs on core 0 in its own task: in Turemin (display, WiFi, PSRAM traffic) a block cost ~470-670 us even
// with -O2, too much next to the effects on the audio core (2026-10-24: 1480 us > 1451 us budget). The task keeps a
// ring of PL_AHEAD blocks filled ahead of the audio task, so WiFi bursts on core 0 do not leave gaps (with only one
// block ahead, 3-9 % came late = clicks). Latency PL_AHEAD x 1.45 ms; the newest note goes into the next block.
const int PL_RING = 4, PL_AHEAD = 3;
static TaskHandle_t plTask = nullptr;
static float plRing[PL_RING][BLOCK];
static volatile int plRead = 0, plWrite = 0;  // blocks taken / blocks rendered (counters, ring index = count % PL_RING)
static volatile float plNoteNext = 60;
static volatile bool plGateNext = false, plStrikeNext = false;

static void plaitsTaskFn(void *) {
  for (;;) {
    while (plWrite - plRead < PL_AHEAD) {  // fill up to PL_AHEAD blocks ahead
      uint32_t t0 = micros();
      bool strike = plStrikeNext;
      plStrikeNext = false;
      plaitsRender(plNoteNext, plGateNext, strike, plRing[plWrite % PL_RING], BLOCK);
      plaitsUsSum += micros() - t0;
      plaitsBlocks = plaitsBlocks + 1;
      plWrite = plWrite + 1;
    }
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(20));
  }
}

// Audio task, once per block while wave 23 sounds: the oldest rendered block out, the newest note in
void plaitsExchange(float note, bool gate, bool strike, float *out) {
  plNoteNext = note;
  plGateNext = gate;
  if (strike) plStrikeNext = true;
  if (plWrite - plRead > 0) {
    memcpy(out, plRing[plRead % PL_RING], sizeof(plRing[0]));
    plRead = plRead + 1;
  } else {
    memset(out, 0, sizeof(plRing[0]));  // ring empty: core 0 fell behind
    if (plWrite > 0) plaitsLate = plaitsLate + 1;
  }
  xTaskNotifyGive(plTask);
}

void plaitsSetup() {
  char *work = (char *)ps_malloc(16384);
  void *mem = ps_malloc(sizeof(plaits::Voice));
  if (!work || !mem) {
    Serial.println("Plaits alloc FAILED - wave 23 silent");
    return;
  }
  stmlib::BufferAllocator allocator(work, 16384);
  plaits::Voice *v = new (mem) plaits::Voice;
  v->Init(&allocator);
  plPatch.lpg_colour = 0.5f;
  plVoice = v;
  Serial.printf("Plaits ready (%u + 16384 bytes PSRAM; its task starts when wave 23 is chosen)\n", (unsigned)sizeof(plaits::Voice));
}

// From loop(): the task (2.5 KB internal stack) only exists once Plaits is played - that RAM belongs to WiFi (#43)
void plaitsTick() {
  if (plTask || !plVoice || (int)params[P_WAVE] != W_PLAITS) return;
  // priority 20: above the sensors (19), below WiFi (23); the block must be ready within 1.45 ms
  xTaskCreatePinnedToCore(plaitsTaskFn, "plaits", 2560, nullptr, 20, &plTask, 0);
}

bool plaitsReady() {
  return plVoice != nullptr && plTask != nullptr;
}

static bool plaitsStruck(int engine) {  // engines with their own envelope: a trigger strikes them
  return engine == 2 || engine == 3 || engine == 4 || engine >= 19;
}

// One block: note = MIDI note (fractional, glide and vibrato included), gate = the hand is there, strike = a new note.
// The struck engines get the gate as their trigger input (the DX7 banks hold their note while it is high), low for the
// first part of a block with a new note so that it rises.
void plaitsRender(float note, bool gate, bool strike, float *out, int n) {
  int engine = constrain((int)params[P_PLMODEL], 0, 23);
  plPatch.engine = engine;
  plPatch.note = note;
  plPatch.harmonics = params[P_PLHARM];
  plPatch.timbre = params[P_PLTIMB];
  plPatch.morph = params[P_PLMORPH];
  plPatch.decay = params[P_PLDECAY];
  bool struck = plaitsStruck(engine);
  plMod.trigger_patched = struck;
  plMod.level_patched = false;
  plaits::Voice::Frame frames[plaits::kMaxBlockSize];
  for (int done = 0; done < n;) {
    int len = min((int)plaits::kMaxBlockSize, n - done);
    plMod.trigger = struck && gate && !(strike && done == 0) ? 1.0f : 0.0f;
    plVoice->Render(plPatch, plMod, frames, len);
    for (int i = 0; i < len; i++) out[done + i] = frames[i].out * (1.0f / 32768.0f);
    done += len;
  }
}
