// Audio engine: oscillators, reverb, instrument voices, arpeggiator and the audio task (core 1, from RAM).
// loadTick (called from loop) turns the measured processor load into a warning before the sound drops out.
// The shared state (parameters, effect units, buffers, looper and drum state) is declared in synth_wifi.ino.

// ---------- audio ----------
static inline IRAM_ATTR float sineAt(float t) {  // t in [0, 1)
  return sineTable[(uint32_t)(t * SINE_SIZE) & (SINE_SIZE - 1)];
}

// Band-limited step correction for saw/square (reduces aliasing)
static inline IRAM_ATTR float polyBlep(float t, float dt) {
  if (t < dt) {
    t /= dt;
    return t + t - t * t - 1.0f;
  }
  if (t > 1.0f - dt) {
    t = (t - 1.0f) / dt;
    return t * t + t + t + 1.0f;
  }
  return 0.0f;
}

static inline IRAM_ATTR float wrap01(float x) {
  return x - floorf(x);
}

// Breath for the flutes: white noise (xorshift), lowpassed to a soft hiss. Shared by all oscillators that use it,
// which only matters for chords (they breathe together, like one player).
uint32_t windRng = 0x9e3779b9;
float windLp = 0;
static inline IRAM_ATTR float breath() {
  windRng ^= windRng << 13;
  windRng ^= windRng >> 17;
  windRng ^= windRng << 5;
  windLp += ((int32_t)windRng * (1.0f / 2147483648.0f) - windLp) * 0.16f;  // ~1.3 kHz: a soft hiss, not white
  return windLp;
}

static inline IRAM_ATTR float osc(int wave, float ph, float dt) {
  switch (wave) {
    case 1:  // triangle
      return 1.0f - 4.0f * fabsf(ph - 0.5f);
    case 2:  // saw
      return 2.0f * ph - 1.0f - polyBlep(ph, dt);
    case 3: {  // square
      float p2 = ph + 1.0f - oscPw;  // falling edge at ph = oscPw
      if (p2 >= 1.0f) p2 -= 1.0f;
      return 0.8f * ((ph < oscPw ? 1.0f : -1.0f) + polyBlep(ph, dt) - polyBlep(p2, dt));
    }
    case 4:  // organ: fundamental + 2nd + 3rd harmonic
      return (sineAt(ph) + 0.5f * sineAt(fmodf(ph * 2, 1.0f)) +
              0.25f * sineAt(fmodf(ph * 3, 1.0f))) / 1.75f;
    case W_WAVETABLE:
      return wt::sample(ph, dt);
    case W_JUNO: {  // saw and pulse at the same time like a DCO; the sub comes from the main voice (needs its flip-flop)
      float y = junoSaw * (2.0f * ph - 1.0f - polyBlep(ph, dt));
      if (junoPulse > 0) {
        float p2 = ph + 1.0f - oscPw;
        if (p2 >= 1.0f) p2 -= 1.0f;
        y += junoPulse * ((ph < oscPw ? 1.0f : -1.0f) + polyBlep(ph, dt) - polyBlep(p2, dt));
      }
      return y;
    }
    case W_THEREMIN: {  // a sine that phase-modulates itself (brightness) plus even overtones (waveform)
      float m = sineAt(ph);
      float y = sineAt(wrap01(ph + thBri * 0.19f * m));
      return y + thShape * 0.45f * (y * y - 0.5f);
    }
    case W_QUENA: {  // open pipe: all harmonics, falling off; the breath rides on the tone (stronger at the crest)
      float p2 = ph * 2.0f, p3 = ph * 3.0f;
      p2 -= p2 >= 1.0f ? 1.0f : 0.0f;
      p3 -= p3 >= 2.0f ? 2.0f : p3 >= 1.0f ? 1.0f : 0.0f;
      float y = sineAt(ph) + 0.32f * sineAt(p2) + (dt * 3.0f < 0.45f ? 0.13f * sineAt(p3) : 0.0f);
      return 0.75f * y + 0.2f * breath() * (0.55f + 0.45f * sineAt(ph));
    }
    case W_PANFLUTE: {  // stopped pipe: odd harmonics only, hollow, with more air
      float p3 = ph * 3.0f;
      p3 -= p3 >= 2.0f ? 2.0f : p3 >= 1.0f ? 1.0f : 0.0f;
      float y = sineAt(ph) + (dt * 3.0f < 0.45f ? 0.16f * sineAt(p3) : 0.0f);
      return 0.9f * y + 0.38f * breath() * (0.4f + 0.6f * fabsf(sineAt(ph)));
    }
    default:  // sine
      return sineAt(ph);
  }
}

static inline IRAM_ATTR void advance(float &ph, float dt) {
  ph += dt;
  if (ph >= 1.0f) ph -= 1.0f;
}

// Shepard tone (wave 30): seven sines an octave apart under a bell curve over log frequency. They all glide up
// (shrate octaves per second); when they have risen one octave every partial takes the place of the next one up, so
// the sound never arrives. The note sets the middle of the bell (partial 3.5 = the note). Per block: gains and steps.
const int SHEP_N = 7;
float shepPh[SHEP_N], shepDt[SHEP_N], shepGain[SHEP_N], shepShift = 0;
void shepardBlock(float dt, float rate, float blockSec) {
  shepShift += rate * blockSec;
  while (shepShift >= 1.0f) {  // rose an octave: partial k becomes k + 1, a silent one starts at the bottom
    shepShift -= 1.0f;
    for (int k = SHEP_N - 1; k > 0; k--) shepPh[k] = shepPh[k - 1];
    shepPh[0] = 0;
  }
  while (shepShift < 0.0f) {   // falling: the other way round
    shepShift += 1.0f;
    for (int k = 0; k < SHEP_N - 1; k++) shepPh[k] = shepPh[k + 1];
    shepPh[SHEP_N - 1] = 0;
  }
  float sum = 0;
  for (int k = 0; k < SHEP_N; k++) {
    float x = (k + shepShift - 3.5f) * (1.0f / 1.3f);
    float d = dt * exp2f(k + shepShift - 3.5f);
    shepDt[k] = d;
    shepGain[k] = d < 0.45f ? expf(-0.5f * x * x) : 0.0f;
    sum += shepGain[k];
  }
  float norm = sum > 0 ? 0.9f / sum : 0;
  for (int k = 0; k < SHEP_N; k++) shepGain[k] *= norm;
}
static inline IRAM_ATTR float shepardSample() {
  float y = 0;
  for (int k = 0; k < SHEP_N; k++) {
    y += shepGain[k] * sineAt(shepPh[k]);
    advance(shepPh[k], shepDt[k]);
  }
  return y;
}

// The reverb's 16 buffers (~57 KB) live in PSRAM. In internal RAM they are faster (~40 us per block), but
// internal RAM is what WiFi and the web server need: with the buffers there only 7 KB were left, phones
// could not join the access point and pages were not served (2026-10-13).
float *fastCalloc(int n) {
  return (float *)ps_calloc(n, sizeof(float));
}

void allocReverb() {
  for (int i = 0; i < 8; i++) {
    combBuf[i] = fastCalloc(COMB_LEN[i]);
    if (!combBuf[i]) return;
  }
  for (int i = 0; i < 4; i++) {
    apBuf[i] = fastCalloc(AP_LEN[i]);
    apBufR[i] = fastCalloc(AP_LEN[i] + AP_SPREAD);
    if (!apBuf[i] || !apBufR[i]) return;
  }
  reverbReady = true;
}

static inline IRAM_ATTR float noteHz(float semi) {
  return 440.0f * fmExp2((semi - 69.0f + params[P_TUNE] * 0.01f) * (1.0f / 12.0f));  // "tune": cents
}

// Per-sample multiplier that reaches -60 dB after `seconds`
inline float decayCoef(float seconds) {
  return powf(0.001f, 1.0f / (seconds * SAMPLE_RATE));
}

bool allocVoices() {
  for (int i = 0; i < NUM_VOICES; i++) {
    voices[i].ks = (float *)ps_calloc(KS_MAX, sizeof(float));
    if (!voices[i].ks) return false;
  }
  voicesReady = true;
  return true;
}

void noteOn(int type, float semi, float decaySec) {  // IRAM: declared in synth_wifi.ino
  // A free voice if there is one, otherwise the oldest (round robin) is stolen. A stolen
  // voice hands its current level to "tail", which fades out in ~4 ms: no click.
  int pick = nextVoice;
  for (int i = 0; i < NUM_VOICES; i++) {
    int c = (nextVoice + i) % NUM_VOICES;
    if (!voices[c].active) {
      pick = c;
      break;
    }
  }
  Voice &v = voices[pick];
  nextVoice = (pick + 1) % NUM_VOICES;
  if (v.active) {
    v.tail += v.last;
    if (fabsf(v.last) > 0.01f || v.amp > 0.02f) voiceSteals = voiceSteals + 1;
  } else {
    v.tail = 0;  // a free voice starts clean
  }
  v.type = type;
  v.semi = semi;
  v.ph[0] = v.ph[1] = v.ph[2] = 0;
  v.amp = 1;
  v.mod = 1;
  v.dry = false;
  float hz = noteHz(semi);
  switch (type) {
    case I_GUITAR: {
      // Pluck: fill the string with a short burst of lowpassed noise
      v.ksD = constrain(SAMPLE_RATE / hz - 0.5f, 2.0f, KS_MAX - 2.0f);
      int n = (int)v.ksD + 2;
      float lp = 0;
      for (int i = 0; i < n; i++) {
        float r = (float)esp_random() / 2147483648.0f - 1.0f;
        lp += (r - lp) * 0.6f;
        v.ks[i] = lp;
      }
      v.ksW = n;
      v.ksPrev = 0;
      v.ksLoss = powf(0.001f, 1.0f / (decaySec * hz));  // -60 dB after decaySec
      v.ampDecay = 1;
      v.life = decaySec * SAMPLE_RATE;
      break;
    }
    case I_BELL:  // FM with inharmonic 1:3.5 ratio, long ring
      v.ampDecay = decayCoef(decaySec * 1.5f);
      v.modDecay = decayCoef(decaySec * 0.6f);
      v.life = decaySec * 1.5f * SAMPLE_RATE;
      break;
    case I_EPIANO:  // FM 1:1 with a bright attack that softens quickly
      v.ampDecay = decayCoef(decaySec);
      v.modDecay = decayCoef(0.4f);
      v.life = decaySec * SAMPLE_RATE;
      break;
    case I_BASS:  // saw + sub square through a plucked resonant lowpass, one octave down
      v.semi = semi - 12;
      v.ampDecay = decayCoef(decaySec);
      v.modDecay = decayCoef(0.25f);  // filter envelope
      v.fLow = v.fBand = 0;
      v.life = decaySec * SAMPLE_RATE;
      break;
    case I_XYLO: {  // hard rosewood bar: overtones tuned to 3x and ~6x, short and bright, higher notes die sooner
      float len = decaySec * 0.3f * constrain(sqrtf(440.0f / hz), 0.45f, 1.6f);
      v.ampDecay = decayCoef(len);
      v.modDecay = decayCoef(len * 0.3f);
      v.fLow = 1;                         // mallet click: a few ms of bright noise
      v.fBand = (float)(esp_random() & 0xffff);
      v.life = len * SAMPLE_RATE;          // -60 dB after len
      break;
    }
    case I_KALIMBA: {  // steel tine on a wooden box: a long sine, a bright inharmonic partial (~6x) that dies fast,
      // a soft thumb click; low tines ring longer
      float len = decaySec * 0.8f * constrain(sqrtf(440.0f / hz), 0.5f, 1.8f);
      v.ampDecay = decayCoef(len);
      v.modDecay = decayCoef(len * 0.1f);
      v.fLow = 0.6f;
      v.fBand = (float)(esp_random() & 0xffff);
      v.life = len * SAMPLE_RATE;
      break;
    }
    default:  // marimba: few sine partials, upper ones die fast
      v.ampDecay = decayCoef(decaySec * 0.5f);
      v.modDecay = decayCoef(decaySec * 0.12f);
      v.life = decaySec * 0.5f * SAMPLE_RATE;
  }
  v.active = true;
}


inline __attribute__((always_inline)) float renderVoice(Voice &v) {
  float y;
  switch (v.type) {
    case I_GUITAR: {
      float r = v.ksW - v.ksD;
      if (r < 0) r += KS_MAX;
      int i0 = (int)r;
      int i1 = (i0 + 1) & (KS_MAX - 1);
      float fr = r - i0;
      y = v.ks[i0] + fr * (v.ks[i1] - v.ks[i0]);
      // Averaging two samples = the string's natural high-frequency loss
      v.ks[v.ksW] = 0.5f * (y + v.ksPrev) * v.ksLoss;
      v.ksPrev = y;
      v.ksW = (v.ksW + 1) & (KS_MAX - 1);
      y *= 1.5f;
      break;
    }
    case I_BELL:
      y = sineAt(wrap01(v.ph[0] + 0.6f * v.mod * sineAt(v.ph[1])));
      advance(v.ph[0], v.dt);
      advance(v.ph[1], v.dt * 3.5f);
      break;
    case I_EPIANO: {
      y = sineAt(wrap01(v.ph[0] + 0.3f * v.mod * sineAt(v.ph[1])));
      if (v.dt * 14.0f < 0.45f) y += 0.15f * v.mod * sineAt(v.ph[2]);  // metallic tine
      advance(v.ph[0], v.dt);
      advance(v.ph[1], v.dt);
      advance(v.ph[2], v.dt * 14.0f);
      break;
    }
    case I_BASS: {
      float subDt = v.dt * 0.5f;
      float p2 = v.ph[1] + 0.5f;
      if (p2 >= 1.0f) p2 -= 1.0f;
      float saw = 2.0f * v.ph[0] - 1.0f - polyBlep(v.ph[0], v.dt);
      float sub = (v.ph[1] < 0.5f ? 1.0f : -1.0f) + polyBlep(v.ph[1], subDt) - polyBlep(p2, subDt);
      // Chamberlin state-variable lowpass; cutoff opens on the strike and closes fast
      float fc = 90.0f + 2200.0f * v.mod;
      float f = 2.0f * PI_F * fc / SAMPLE_RATE;  // small-angle approximation, fine below ~3 kHz
      float high = (0.6f * saw + 0.5f * sub) - v.fLow - 0.6f * v.fBand;
      v.fBand += f * high;
      v.fLow += f * v.fBand;
      y = 1.3f * v.fLow;
      advance(v.ph[0], v.dt);
      advance(v.ph[1], subDt);
      break;
    }
    case I_XYLO: {
      y = sineAt(v.ph[0]) + 0.5f * v.mod * sineAt(v.ph[1]);
      if (v.dt * 6.15f < 0.45f) y += 0.28f * v.mod * v.mod * sineAt(v.ph[2]);
      if (v.fLow > 0.002f) {  // click: white noise from a tiny LCG, gone after ~5 ms
        uint32_t r = (uint32_t)v.fBand * 1664525u + 1013904223u;
        v.fBand = (float)(r >> 16);
        float n = (float)(r >> 16) * (1.0f / 32768.0f) - 1.0f;
        y += 0.35f * v.fLow * n;
        v.fLow *= 0.975f;
      }
      advance(v.ph[0], v.dt);
      advance(v.ph[1], v.dt * 3.0f);
      advance(v.ph[2], v.dt * 6.15f);
      break;
    }
    case I_KALIMBA: {
      y = sineAt(v.ph[0]) + 0.08f * sineAt(v.ph[1]);         // a touch of 2nd harmonic: the box
      if (v.dt * 5.95f < 0.45f) y += 0.42f * v.mod * sineAt(v.ph[2]);
      if (v.fLow > 0.002f) {  // thumb on the tine: a few ms of noise, darker than the xylophone's mallet
        uint32_t r = (uint32_t)v.fBand * 1664525u + 1013904223u;
        v.fBand = (float)(r >> 16);
        y += 0.25f * v.fLow * ((float)(r >> 16) * (1.0f / 32768.0f) - 1.0f);
        v.fLow *= 0.96f;
      }
      advance(v.ph[0], v.dt);
      advance(v.ph[1], v.dt * 2.0f);
      advance(v.ph[2], v.dt * 5.95f);
      break;
    }
    default:  // marimba
      y = sineAt(v.ph[0]) + 0.35f * v.mod * sineAt(v.ph[1]);
      if (v.dt * 9.2f < 0.45f) y += 0.12f * v.mod * v.mod * sineAt(v.ph[2]);
      advance(v.ph[0], v.dt);
      advance(v.ph[1], v.dt * 3.93f);
      advance(v.ph[2], v.dt * 9.2f);
  }
  y *= v.amp;
  v.amp *= v.ampDecay;
  v.mod *= v.modDecay;
  if (--v.life == 0) v.active = false;
  return y;
}

// Note for arpeggio step `step` built on `root`
float arpNote(int step, float root, int mode, int chord, int octaves) {  // IRAM: declared in synth_wifi.ino
  float notes[12];
  int len = 0;
  for (int o = 0; o < octaves; o++) {
    for (int c = 0; c < 4 && CHORDS[chord][c] >= 0; c++) notes[len++] = root + o * 12 + CHORDS[chord][c];
  }
  int idx;
  if (mode == 1) {
    idx = step % len;
  } else if (mode == 2) {
    idx = len - 1 - step % len;
  } else if (mode == 3) {  // up-down without repeating the turning points
    int period = max(1, 2 * len - 2);
    int k = step % period;
    idx = k < len ? k : period - k;
  } else {
    idx = esp_random() % len;
  }
  return notes[idx];
}

bool allocFx() {
  organ::initTable();
  fxReady = chorus.init() && octaveUp.init() && leslie.init();
  whammyReady = whammy.init();
  freezeReady = freezer.init();
  return fxReady;
}

// The whole audio task runs from RAM (IRAM_ATTR, with the helpers it calls every block). From flash the
// control code alone took ~450 us of every 1451 us block: it is large, runs once per block between
// 64 samples of DSP, and was fetched from flash again every time (instruction cache misses).
// Measured 2026-10-10: idle saw 861 -> 366 us per block, heavy patches back in real time.
void audioTask(void *) {  // IRAM: declared in synth_wifi.ino
  static int32_t out[BLOCK * 2];  // 32-bit I2S frames: the DACs get 24 bits (v1.11.0; 16 bit at low volume was ~11 bits)
  static uint32_t ditherRng = 0x9E3779B9u;
  // The I2S DMA runs empty between i2s.begin() and this task (sensor init etc.):
  // those underruns are silence, not dropouts, so the count starts here.
  i2sUnderruns = 0;
  float phase = 0, lfoPhase = 0;
  float semi = targetSemi;
  float phSub2 = 0, phSub1 = 0, phUp1 = 0;  // octaver oscillators
  float ic1 = 0, ic2 = 0;  // filter state
  float dcX = 0, dcY = 0;  // DC blocker state (asymmetric fuzz adds offset)
  bool wasPresent = false;
  float lastTrigSemi = -100;  // instruments retrigger when the note moves
  int arpStep = 0;               // arpeggio note index (advances on played steps)
  int32_t gateCounter = 0;       // samples until the synth note of a step ends
  float arpCurrent = 0;
  bool stepPlayed = false, stepSlide = false, stepAccent = false;  // pattern: last step played / slides in / accented
  float accGain = 1;             // accent level, smoothed
  float phChord[4] = {0, 0, 0, 0};    // chord oscillators
  float chordGain[4] = {0, 0, 0, 0};  // each fades in/out (~5 ms) when the mod hand changes the chord
  float chordIvHeld[4] = {7, 4, 10, 14};  // interval of each, kept while it fades out
  float phUni[2] = {0.37f, 0.71f};  // unison oscillators (start out of phase)
  uint32_t loopPos = 0, loopLen = 0;  // looper: frame being played / recorded, loop length
  long loopLastBar = -1, loopStartBar = 0;
  uint32_t noiseRng = 0x2545F491u;
  // Shared transport: one beat counter drives metronome, arpeggiator/repeat and tremolo
  // sync, so all of them stay locked together. Beats are metronome clicks (quarter notes
  // in x/4, eighth notes in x/8). Tempo changes only change the speed, never jump.
  double beatPos = 0;
  long lastBeat = -1, lastStep = -1;
  double freeOrigin = 0;  // "start when the hand comes": step 0 at the hand's arrival
  float cutoff = params[P_CUT];
  float delaySamples = params[P_DTIME] * SAMPLE_RATE / 1000.0f;
  float wowPhase = 0, flutterPhase = 0;
  float trPhase = 0, trGain = 1;
  bool ftResetPending = false;  // NaN/inf at the output: core 0 clears echo and reverb
  float clickPhase = 0, clickInc = 0, clickEnv = 0, clickDecay = 0, clickPartial = 0;
  const float blockSec = (float)BLOCK / SAMPLE_RATE;

  while (true) {
    uint32_t blockStart = micros();  // "stats" times the whole block: control code + samples
    uint32_t blockCyc = esp_cpu_get_cycle_count();
    // --- control-rate updates, once per block ---
    int wave = (int)params[P_WAVE];
    bool instrument = wave >= I_GUITAR && wave != W_WAVETABLE && wave != W_ORGAN && wave != W_THEREMIN &&
                      wave != W_PLAITS && wave != W_JUNO && wave != W_KR106 && wave != W_QUENA &&
                      wave != W_PANFLUTE && wave != W_SHEPARD;  // not a synth wave
    if (wave == W_WAVETABLE) {  // morph position glides (~15 ms), sensor 2 updates ~10/s
      static float wtPosNow = params[P_WTPOS];
      wtPosNow += (params[P_WTPOS] - wtPosNow) * 0.1f;
      wt::prepare((int)params[P_WTBANK], wtPosNow);
    }
    bool isStk = stkIsWave(wave);
    stkSelect(isStk ? wave : -1);
    bool testing = testNoteUntil && (int32_t)(testNoteUntil - millis()) > 0;
    autoJamBlock(params[P_MDIV] > 0.5f ? beatPos * 0.5 : beatPos);  // auto jam (jam_auto.ino), position in quarters: plays its phrase like a keyboard, never over a hand
    bool autoKeys = autoHeld && !keyHeld && !handPresent;
    bool keys = keyHeld || autoKeys;  // MIDI in: a keyboard plays, before the test note and the hand
    bool tutQuiet = tutStep >= 0 && tutStep < TUT_HAND;  // the tour: the hands make no sound before the "hand" lesson
    bool present = (handPresent && !tutQuiet) || testing || keys;
    float base = keyHeld ? keyNote + keyBend : autoKeys ? autoNote : testing ? testNote : targetSemi;
    // Pitch sweep (#86): an LFO moves the pitch through the range (lo .. lo + oct); the hand switches the sound on and
    // keeps (1 - amount) of its own position. Snap: steps through swNotes (sensors.ino sweepTableTick), else it slides.
    float swAmt = params[P_SWDEP];
    if (swAmt > 0.001f && handPresent && !keys && !testing) {
      static float swPhase = 0, swPrev = 0, swRand = 0.5f;
      if (params[P_SWSYNC] > 0.5f) {
        static const float SW_QPC[7] = {16, 8, 4, 2, 1, 0.5f, 0.25f};  // quarters per cycle (as the filter LFO)
        double q = params[P_MDIV] > 0.5f ? beatPos * 0.5 : beatPos;
        double cyc = q / SW_QPC[constrain((int)params[P_SWDIV], 0, 6)];
        swPhase = (float)(cyc - (double)fmFloor(cyc));
      } else {
        swPhase += params[P_SWRATE] * blockSec;
        if (swPhase >= 1.0f) swPhase -= 1.0f;
      }
      if (swPhase < swPrev) swRand = (float)(esp_random() >> 8) * (1.0f / 16777216.0f);  // new cycle: new random note
      swPrev = swPhase;
      float l, ph;
      switch ((int)params[P_SWSHAPE]) {
        case 1: ph = swPhase + 0.25f; if (ph >= 1.0f) ph -= 1.0f; l = 0.5f - 0.5f * sineAt(ph); break;  // smooth, from low
        case 2: l = swPhase; break;                                                                     // up
        case 3: l = 1.0f - swPhase; break;                                                              // down
        case 4: l = swRand; break;                                                                      // random
        default: l = swPhase < 0.5f ? 2.0f * swPhase : 2.0f - 2.0f * swPhase;                           // up-down
      }
      float p = (1.0f - swAmt) * handPosNow + swAmt * l;
      p = p < 0 ? 0 : p > 1 ? 1 : p;
      int n = swNoteCount;
      if (params[P_SWSNAP] > 0.5f && n > 0) base = swNotes[(int)(p * (n - 1) + 0.5f)];
      else {
        float tr = params[P_TRANSP];
        base = params[P_LO] + p * params[P_OCT] * 12.0f + (float)(int)(tr + (tr >= 0 ? 0.5f : -0.5f));
      }
    }
    int arpMode = (int)params[P_ARP];

    // Startup chime: rising C major arpeggio on the bell voices
    // It waits for the start logo on the display (eyes close on the first note, open on the last),
    // at most 5 s after boot. Without the chime ("welcome" 0) the logo still blinks at that moment.
    static const float WELCOME_NOTES[] = {72, 76, 79, 84};  // C5 E5 G5 C6
    static const bool welcomeSound = params[P_WELCOME] > 0.5f;
    static int welcomeIdx = 0;
    static int32_t welcomeWait = SAMPLE_RATE * 0.3f;  // let the output settle first
    // "Hero" (welcome 2, 2026-11-19, our own riff): palm-muted power chords on the guitar voice, root + fifth + octave,
    // eighths at 150 BPM: E E . E . G . A . E E . D . | E (rings). {root, seconds to the next hit, ring time}
    static const float HERO[][3] = {{40, 0.2f, 0.25f}, {40, 0.4f, 0.25f}, {40, 0.4f, 0.3f}, {43, 0.4f, 0.3f},
                                    {45, 0.4f, 0.35f}, {40, 0.2f, 0.25f}, {40, 0.4f, 0.25f}, {38, 0.4f, 0.35f},
                                    {40, 0.0f, 2.5f}};
    static const int HERO_N = sizeof(HERO) / sizeof(HERO[0]);
    // Own melody (welcome 3, startmel.ino): the hits at their 16th steps on the guitar voice; "startmel play" replays it
    static const bool ownSound = params[P_WELCOME] > 2.5f && startMelN > 0;
    static int ownIdx = 0;
    static int32_t ownClock = 0;
    static bool ownRun = false;
    if ((ownSound && !ownRun && ownIdx == 0 && voicesReady && (bootLogoShown || millis() > 5000)) || startMelReq) {
      if (!ownRun && !startMelReq) welcomeStartMs = millis() | 1;
      startMelReq = false;
      ownRun = startMelN > 0;
      ownIdx = 0;
      ownClock = 0;
    }
    if (ownRun) {
      float stepSec = 15.0f / (startMelBpm > 20 ? startMelBpm : 120);
      while (ownIdx < startMelN && ownClock >= (int32_t)(startMel[ownIdx].step * stepSec * SAMPLE_RATE)) {
        const StartEv &e = startMel[ownIdx];
        float ring = ownIdx == startMelN - 1 ? 2.5f : fmMax(0.25f, e.len * stepSec + 0.1f);
        for (int k = 0; k < 3; k++) {
          if (!e.n[k]) continue;
          int slot = nextVoice;
          noteOn(I_GUITAR, e.n[k], ring);
          voices[slot].dry = true;
        }
        ownIdx++;
      }
      ownClock += BLOCK;
      if (ownIdx >= startMelN) ownRun = false;
    }
    static const bool heroSound = params[P_WELCOME] > 1.5f && !ownSound;
    if (heroSound && welcomeIdx < HERO_N && voicesReady && (bootLogoShown || millis() > 5000)) {
      welcomeWait -= BLOCK;
      if (welcomeWait <= 0) {
        if (welcomeIdx == 0) welcomeStartMs = millis() | 1;
        const float *h = HERO[welcomeIdx];
        for (int k = 0; k < 3; k++) {
          int slot = nextVoice;
          noteOn(I_GUITAR, h[0] + (k == 0 ? 0 : k == 1 ? 7 : 12), h[2]);
          voices[slot].dry = true;
        }
        if (welcomeIdx == HERO_N - 1) {  // the last chord: a bell on top
          int slot = nextVoice;
          noteOn(I_BELL, 76, 2.5f);
          voices[slot].dry = true;
        }
        welcomeIdx++;
        welcomeWait += SAMPLE_RATE * h[1];
      }
    }
    if (!heroSound && !ownSound && welcomeIdx < 4 && voicesReady && (bootLogoShown || millis() > 5000)) {
      welcomeWait -= BLOCK;
      if (welcomeWait <= 0) {
        if (welcomeIdx == 0) welcomeStartMs = millis() | 1;
        if (welcomeSound) {
          int slot = nextVoice;  // noteOn takes this voice
          noteOn(I_BELL, WELCOME_NOTES[welcomeIdx], welcomeIdx == 3 ? 2.5f : 1.5f);
          voices[slot].dry = true;  // clean, whatever pedals the saved sound uses
        }
        welcomeIdx++;
        welcomeWait += SAMPLE_RATE * 0.11f;
      }
    }

    // --- transport ---
    float tens = params[P_TENSION];  // mod target "Tension": below 1 slower, darker, quieter, fewer drums
    float bpm = params[P_BPM] * (0.8f + 0.2f * tens);
    bool eighthBeats = params[P_MDIV] > 0.5f;  // x/8: the metronome beat is an eighth note
    double extQuarter, jamQuarter;
    float extBpm = midiClockFollow(extQuarter);  // > 0: an external MIDI clock sets the tempo
    // Jam (jam.ino): a leader in the network sets tempo and position (a MIDI clock wins over it)
    float jamBpm = jamFollow(eighthBeats ? beatPos * 0.5 : beatPos, bpm, jamQuarter);
    if (extBpm > 0) bpm = extBpm;
    else if (jamBpm > 0) bpm = jamBpm;
    if (extQuarter >= 0) {  // ... and while it runs (after Start) also the beat position
      double pos = eighthBeats ? extQuarter * 2 : extQuarter;
      if (pos > beatPos || beatPos - pos > 0.5) beatPos = pos;  // hold tiny jitter steps back, jump on Start
    } else {
      beatPos += (double)BLOCK * bpm / 60.0 / SAMPLE_RATE;
      if (jamQuarter >= 0) {  // soft phase lock: 2 % of the difference per block (~70 ms), jump if far off
        double d = (eighthBeats ? jamQuarter * 2 : jamQuarter) - beatPos;
        jamOffsetMs = (float)(d * 60000.0 / bpm);
        if (d > 0.25 || d < -0.25) beatPos += d;
        else beatPos += d * 0.02;
      }
    }
    double quarterPos = eighthBeats ? beatPos * 0.5 : beatPos;
    midiClockTick(quarterPos, eighthBeats);
    int divIdx = constrain((int)params[P_ARPDIV], 0, 8);
    double stepPos = quarterPos * STEPS_PER_QUARTER[divIdx];
    int32_t stepSamples = (int32_t)(SAMPLE_RATE * 60.0f / bpm / (eighthBeats ? 2.0f : 1.0f) /
                                    STEPS_PER_QUARTER[divIdx]);

    // Looper: records a whole number of bars and repeats them. It starts and restarts on bar lines of
    // the shared transport, so it stays with the drums and the arpeggio. A loop keeps its own length:
    // faster tempo cuts its end off, slower tempo leaves a gap before the next round.
    {
      long bar = fmFloor(quarterPos * 0.25);
      bool newBar = bar != loopLastBar;
      loopLastBar = bar;
      int cmd = loopCmd;
      if (cmd && loopBuf) {
        loopCmd = 0;
        if (cmd == 3) {
          loopState = LOOP_EMPTY;
          loopLen = 0;
          loopMuted = false;
        } else if (cmd == 2) {
          if (loopState == LOOP_DUB) loopState = LOOP_PLAY;
          if (loopState == LOOP_PLAY) loopMuted = !loopMuted;
        } else if (loopState == LOOP_EMPTY) {
          int bars = 1 << constrain((int)params[P_LOOPLEN], 0, 3);
          while (bars > 1 && bars * 240.0f / bpm * SAMPLE_RATE > LOOP_MAX) bars >>= 1;  // must fit the memory
          loopBars = bars;
          loopState = LOOP_ARMED;  // recording starts on the next bar line
        } else if (loopState == LOOP_ARMED || loopState == LOOP_REC) {  // changed your mind
          loopState = LOOP_EMPTY;
          loopLen = 0;
        } else if (loopState == LOOP_PLAY) {
          loopState = LOOP_DUB;
          loopMuted = false;
        } else if (loopState == LOOP_DUB) {
          loopState = LOOP_PLAY;
        }
      }
      if (newBar) {
        if (loopState == LOOP_ARMED) {
          loopStartBar = bar;
          loopPos = 0;
          loopState = LOOP_REC;
        } else if (loopState == LOOP_REC && bar - loopStartBar >= loopBars) {
          loopLen = loopPos;
          loopPos = 0;
          loopStartBar = bar;
          loopState = LOOP_PLAY;
        } else if (loopState >= LOOP_PLAY && (bar - loopStartBar) % loopBars == 0) {
          loopPos = 0;
        }
      }
      if (loopState >= LOOP_REC) {
        double f = (quarterPos * 0.25 - loopStartBar) / loopBars;
        loopFrac = (float)(f - (double)fmFloor(f));
      }
    }
    int loopNow = loopState;
    float loopVol = loopMuted ? 0.0f : (float)params[P_LOOPVOL];
    float width = params[P_WIDTH];
    bool pong = params[P_DPONG] > 0.5f;

    // Pong blips (pong.ino): take a new one at the start of the block
    static uint32_t blipPhase = 0, blipInc = 0;
    static int32_t blipRemain = 0;
    static uint32_t gnRng = 0x1234567u;
    static float gnLp = 0, noiseAmp = 0;
    noiseAmp += (gameNoiseAmp - noiseAmp) * 0.1f;  // glides: no zipper noise when the speed changes
    float noiseCoef = gameNoiseCoef;
    if (pongBlipLeft > 0) {
      blipRemain = pongBlipLeft;
      blipInc = pongBlipInc;
      pongBlipLeft = 0;
    }
    // Drums: the pattern on the same transport (4/4, 16 steps per bar), and hits from the hands / the app
    {
      static int kitNow = -1;
      if ((int)params[P_DRKIT] != kitNow) drumKit.setKit(kitNow = (int)params[P_DRKIT]);
      int drMode = (int)params[P_DRMODE];
      drums::Config dc;
      dc.on = params[P_DRUMS] > 0.5f && drMode != 2;  // air drums: no pattern, only the hits
      dc.style = (int)params[P_DRSTYLE];
      dc.section = drMode == 3 ? drums::SEC_CHORUS : (int)params[P_DRSEC];  // layers: all tracks, the hand fades them in
      if (drMode == 0 && ajDrumSec >= 0) dc.section = ajDrumSec;  // auto jam varies verse / chorus per turn
      dc.density = constrain((float)params[P_DRDENS] + ajDrumDens, 0.0f, 1.0f) * tens;
      dc.swing = fmMax((float)params[P_DRSWING], drums::styleSwing(dc.style));  // jazz / blues swing by themselves
      dc.fill = params[P_DRFILL] > 0.5f;
      dc.stutter = params[P_DRSTUT] > 0.5f;
      dc.human = params[P_DRHUMAN];
      static drums::Style custom;
      custom = {"Custom", (uint16_t)params[P_DRPK], (uint16_t)params[P_DRPS], (uint16_t)params[P_DRPC], (uint16_t)params[P_DRPH],
                (uint16_t)params[P_DRPO], (uint16_t)params[P_DRPP], 0, 0, 0, (uint16_t)params[P_DRPT]};
      dc.custom = &custom;
      static long lastSixteenth = -1;
      long sixteenth = fmFloor(quarterPos * 4.0);
      bool newSixteenth = sixteenth != lastSixteenth;
      lastSixteenth = sixteenth;
      drumSeq.block(drumKit, dc, quarterPos, (int32_t)(SAMPLE_RATE * 15.0f / bpm), BLOCK);
      if (newSixteenth || params[P_DRQUANT] < 0.5f) {
        for (int d = 0; d < drums::NUM_DRUMS; d++) {
          if (!drumPending[d]) continue;
          drumKit.hit(d, drumPending[d] / 255.0f);
          drumPending[d] = 0;
        }
      }
    }
    float drVol = params[P_DRVOL] * 0.9f;
    float drTone = params[P_DRTONE];
    static float drToneWas = -1, drLpCoef = 1;  // only when the tone changes: expf + powf from flash cost ~80 us
    if (drTone != drToneWas) {
      drToneWas = drTone;
      drLpCoef = drTone > 0.98f ? 1.0f : 1.0f - expf(-2.0f * PI_F * 250.0f * powf(70.0f, drTone) / SAMPLE_RATE);
    }
    static float drLp = 0, drLpSide = 0, drumL[BLOCK], drumR[BLOCK];
    // Drum reverb send (drverb): into the reverb that runs anyway, or on its own (fixed level) for a dry sound
    float drSend = reverbReady && params[P_DRUMS] > 0.5f ? params[P_DRVERB] : 0.0f;
    // A flat EQ (all three at 0 dB) changes nothing but cost ~125 us per block in stereo: skip it, and start
    // from clean filter states when it gets something to do again
    bool eqOn = params[P_FXEQ] > 0.5f && (params[P_EQLO] != 0.0f || params[P_EQMID] != 0.0f || params[P_EQHI] != 0.0f);
    static bool eqWasOn = false;
    if (eqOn && !eqWasOn) {
      outputEq = fx::Eq3();
      outputEqR = fx::Eq3();
    }
    eqWasOn = eqOn;
    if (eqOn) {
      outputEq.setBlock(params[P_EQLO], params[P_EQMID], params[P_EQHI]);
      outputEqR.setBlock(params[P_EQLO], params[P_EQMID], params[P_EQHI]);
    }

    // Decide which note sounds now and whether an instrument note is struck
    float noteNow = base;
    bool gateOpen = present;
    bool strike = false;
    if (present && !wasPresent) {
      arpStep = 0;
      lastTrigSemi = -100;
      freeOrigin = stepPos;  // free mode: the first step starts right now
      // grid mode waits for the next step boundary instead of starting mid-step
      lastStep = params[P_RSYNC] > 0.5f ? fmFloor(stepPos) : -1;
      stepPlayed = false;
    }
    if (arpMode == 0) stepSlide = stepAccent = false;
    if (present && arpMode > 0) {
      // Step clock: on the beat grid, or counted from the hand's arrival
      bool grid = params[P_RSYNC] > 0.5f;
      long step = fmFloor(grid ? stepPos : stepPos - freeOrigin);
      gateCounter -= BLOCK;
      if (step != lastStep) {
        lastStep = step;
        int len = constrain((int)params[P_RLEN], 1, 16);
        uint32_t pattern = (uint32_t)params[P_RPAT], slides = (uint32_t)params[P_RSLIDE];
        int si = (int)(step % len), ni = (si + 1) % len;
        bool plays = (pattern >> si) & 1;
        if (plays) {
          // Slide like a 303: the note before is held up to this step, which glides in without
          // a new attack. Accent: louder, and the envelope opens the filter further.
          stepSlide = ((slides >> si) & 1) && stepPlayed;
          bool tieNext = (slides >> ni) & (pattern >> ni) & 1;
          gateCounter = tieNext ? stepSamples + 4 * BLOCK : (int32_t)(stepSamples * params[P_GATE]);
          stepAccent = ((uint32_t)params[P_RACC] >> si) & 1;
          arpCurrent = arpMode == 5 ? base  // repeat: the hand's own note
                                    : arpNote(arpStep++, roundf(base), arpMode, (int)params[P_CHORD],
                                              (int)params[P_ARPOCT]);
          strike = !stepSlide || instrument;  // struck instruments cannot slide: they play the step
        } else {
          gateCounter = 0;  // rest
        }
        stepPlayed = plays;
      }
      if (arpMode == 5 && gateCounter > 0) arpCurrent = base;  // repeat follows the hand
      noteNow = arpCurrent;
      gateOpen = gateCounter > 0;
    } else if (present && (!wasPresent || fabsf(base - lastTrigSemi) >= 0.99f)) {
      strike = true;  // only used by instruments
    }
    static uint32_t keyStrikesSeen = 0;  // MIDI in: a detached key press strikes again, also on the same note
    uint32_t strikesNow = keyStrikes + autoStrikes;
    bool keyAttack = keys && strikesNow != keyStrikesSeen;
    keyStrikesSeen = strikesNow;
    if (keyAttack && wasPresent && arpMode == 0) strike = true;
    // Organ percussion and key click: when a note starts (hand arrives, arpeggio step)
    if (wave == W_ORGAN && present && (!wasPresent || (strike && arpMode > 0))) tonewheel.strike();

    // Dive: when the hand leaves, the pitch falls to the lowest note, then the note ends.
    // Not for the struck instruments (their notes ring out on their own).
    static bool diving = false;
    static float diveFrom = 0, diveT = 0;
    bool canDive = !instrument || isStk;
    if (!present && wasPresent && params[P_DIVE] > 0.5f && canDive) {
      diving = true;
      diveFrom = semi;
      diveT = 0;
    }
    if (present || !canDive) diving = false;
    if (diving) {
      diveT += blockSec * 1000.0f / params[P_DIVETIME];
      if (diveT >= 1.0f) {
        diving = false;
      } else {
        float c = diveT * diveT;  // slow start, then falling faster
        noteNow = diveFrom + (params[P_LO] - diveFrom) * c;
        gateOpen = true;
      }
    }
    wasPresent = present;
    // Chords: up to three more notes above the played one (not on top of a running arpeggio)
    float chordIv[4];
    int harm = (int)params[P_HARM];
    // Mod target "Chord" (chordamt): the mod hand builds the chord, 0 single note, then fifth, triad, seventh,
    // seventh + ninth (from the scale; without one from the chord type). Hysteresis so it does not flicker at a step.
    static int chordLevel = 0;
    float chordAmt = params[P_CHORDAMT];
    bool chordFifth = false;
    if (chordAmt > 0.001f) {
      float x = chordAmt * 5.0f;
      if (x > chordLevel + 1.08f || x < chordLevel - 0.08f) chordLevel = x >= 4.0f ? 4 : (int)x;
      static const int8_t LEVEL_HARM[5] = {0, 0, 1, 2, 4};
      harm = LEVEL_HARM[chordLevel];
      chordFifth = chordLevel == 1;
    } else {
      chordLevel = 0;
    }
    // (and not for the bass: four filtered bass voices at once are too much for one block)
    int chordN = harm > 0 && (arpMode == 0 || arpMode == 5) && wave != I_BASS ? chordIntervals(noteNow, harm, chordIv) : 0;
    if (chordFifth && (arpMode == 0 || arpMode == 5) && wave != I_BASS) {
      chordIv[0] = 7;
      chordN = 1;
    }
    if (strike && (wave <= I_BASS || wave == I_XYLO || wave == I_KALIMBA) && instrument && voicesReady) {
      noteOn(wave, noteNow, params[P_DECAY]);
      for (int c = 0; c < chordN; c++) noteOn(wave, noteNow + chordIv[c], params[P_DECAY]);
    }
    if (strike && (instrument || wave == W_PLAITS)) lastTrigSemi = noteNow;  // Plaits: its struck engines too
    bool midiRetrigger = strike && (instrument || (present && arpMode > 0));
    bool continuous = (int)params[P_SCALE] == 0 && arpMode == 0;
    bool accents = arpMode > 0 && (uint32_t)params[P_RACC] != 0;
    midiNoteVelocity = !accents ? 100 : stepAccent ? 127 : 80;
    midiUpdateNote(noteNow, gateOpen, midiRetrigger, continuous);

    float glide = params[P_GLIDE];
    // With slide steps in the pattern only those glide (at least 60 ms), all others jump
    if (arpMode > 0 && (uint32_t)params[P_RSLIDE] != 0) glide = stepSlide ? fmMax(glide, 60.0f) : 0;
    static float glideWas = -1, glideCoef = 1;
    if (glide != glideWas) {
      glideWas = glide;
      glideCoef = glide < 1 ? 1.0f : 1.0f - expf(-blockSec * 1000.0f / glide);
    }
    semi = diving ? noteNow : semi + (noteNow - semi) * glideCoef;

    // Cycling envelope: rise -> hold -> fall, over and over, from the top of each new note (camt 0 = off)
    static float cycT = 0;
    float cycAmt = params[P_CAMT], cyc = 0;
    int cycTgt = (int)params[P_CTGT];
    if (cycAmt > 0) {
      float rise = params[P_CRISE], hold = params[P_CHOLD], fall = params[P_CFALL];
      if (strike) cycT = 0;
      cycT += blockSec * 1000.0f;
      if (cycT >= rise + hold + fall) cycT -= rise + hold + fall;
      cyc = cycT < rise ? cycT / rise : cycT < rise + hold ? 1.0f : 1.0f - (cycT - rise - hold) / fall;
      cyc = cyc * cyc * (3.0f - 2.0f * cyc);  // soft corners
    }
    float cycSemi = cycAmt > 0 && cycTgt == 1 ? cycAmt * 12.0f * cyc : 0.0f;

    lfoPhase += params[P_VIBR] * blockSec;
    if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
    float vib = params[P_FXVIB] > 0.5f ? params[P_VIBD] * sineAt(lfoPhase) : 0.0f;
    float dt = noteHz(semi + vib + cycSemi) / SAMPLE_RATE;
    float chordDt[4];
    int synthChord = wave == W_ORGAN ? 0 : chordN;  // synth waves: extra oscillators
    for (int c = 0; c < synthChord; c++) chordIvHeld[c] = chordIv[c];
    for (int c = 0; c < 4; c++) {
      chordDt[c] = dt * fmExp2(chordIvHeld[c] * (1.0f / 12.0f));
      if (c < synthChord && chordDt[c] > 0.45f) synthChord = c;  // would exceed Nyquist
    }
    // Fade targets; a fading oscillator keeps its last interval. chordOn = how many oscillators to run this block
    float chordStep[4];
    int chordOn = 0;
    float chordSum = 0;
    for (int c = 0; c < 4; c++) {
      float target = c < synthChord ? 1.0f : 0.0f;
      if (chordDt[c] > 0.45f) target = 0, chordGain[c] = 0;
      chordStep[c] = (target - chordGain[c]) * (1.0f / BLOCK) * (BLOCK / 220.0f > 1.0f ? 1.0f : BLOCK / 220.0f);
      if (chordGain[c] > 0.0001f || target > 0) chordOn = c + 1;
      chordSum += chordGain[c] > target ? chordGain[c] : target;
    }

    // STK: sustained models start once and then glide; plucked ones restrike per note
    if (isStk) {
      bool restrike = strike && (stkIsPlucked(wave) || arpMode > 0);
      if (gateOpen && (!stkIsSounding() || restrike)) stkNoteOn(noteNow);
      else if (!gateOpen && stkIsSounding()) stkNoteOff();
      stkSetNote(semi + vib + cycSemi);
    }

    // Instruments: per-block pitch incl. vibrato
    float vibMul = fmExp2((vib + cycSemi) * (1.0f / 12.0f));
    for (int v = 0; v < NUM_VOICES; v++) {
      if (!voices[v].active) continue;
      voices[v].dt = noteHz(voices[v].semi) * vibMul / SAMPLE_RATE;
    }

    // Synth waves use the ADSR; instruments have their own decay. The arpeggiator
    // restrikes every step, normal theremin playing glides without retriggering.
    ampEnv.set(params[P_ATT], params[P_DEC], params[P_SUS], params[P_REL]);
    ampEnv.gate(!instrument && gateOpen);
    if (!instrument && strike && (arpMode > 0 || keyAttack) && present) ampEnv.retrigger();
    // The filter can have its own envelope (attack, decay, sustain; it lets go with the volume's release)
    bool fenvOwn = params[P_FESEP] > 0.5f;
    if (fenvOwn) {
      filtEnv.set(params[P_FATT], params[P_FDEC], params[P_FSUS], params[P_REL]);
      filtEnv.gate(!instrument && gateOpen);
      if (!instrument && strike && (arpMode > 0 || keyAttack) && present) filtEnv.retrigger();
    }
    // Unison: two more oscillators, one above and one below (not the organ; not on top of wavetable chords)
    oscPw = params[P_PW];
    thBri = params[P_THBRI];
    thShape = params[P_THWAVE];
    // JUNO voice: saw/pulse switches, pulse width moved by its own triangle LFO, sub level, ladder + high-pass per block
    bool juno = wave == W_JUNO;
    float jSub = 0, jG = 0, jHpG = 0;
    int jHpf = 1;
    if (juno) {
      bool sawOn = params[P_JSAW] > 0.5f, pulseOn = params[P_JPULSE] > 0.5f;
      float both = sawOn && pulseOn ? 0.7f : 1.0f;  // both on: louder like the original, but not twice
      junoSaw = sawOn ? both : 0;
      junoPulse = pulseOn ? both : 0;
      static float jLfo = 0;
      jLfo += params[P_JLRATE] * blockSec;
      if (jLfo >= 1.0f) jLfo -= 1.0f;
      float tri = 1.0f - 4.0f * fabsf(jLfo - 0.5f);  // -1..1
      float pw = params[P_PW] - params[P_JPWM] * 0.42f * (0.5f + 0.5f * tri);  // PWM narrows the pulse, never past 5 %
      oscPw = pw < 0.05f ? 0.05f : pw > 0.95f ? 0.95f : pw;
      jSub = params[P_JSUB] * 0.67f;
      jHpf = (int)params[P_JHPF];
      float hpHz = jHpf == 0 ? 150.0f : jHpf == 2 ? 240.0f : 720.0f;
      float hg = fmTan(PI_F * hpHz / SAMPLE_RATE);
      jHpG = hg / (1.0f + hg);
    }
    bool formOn = params[P_FXFORM] > 0.5f;
    float formMix = params[P_FMIX];
    if (formOn) formant.setBlock(params[P_FVOWEL], (int)params[P_FVOICE]);
    float uni = wave == W_ORGAN || wave == W_PLAITS || instrument || (wave == W_WAVETABLE && synthChord > 0) ? 0 : (float)params[P_UNI];
    bool uniOn = uni > 0.01f;
    float uniUp = 1, uniDown = 1;
    if (uniOn) {
      uniUp = fmExp2(uni * (40.0f / 1200.0f));
      uniDown = 1.0f / uniUp;
      if (dt * uniUp > 0.45f) uniOn = false;
    }
    float noiseMix = instrument ? 0 : (float)params[P_NOISE];
    float oscMix = 1.0f - noiseMix;
    bool synthActive = ampEnv.stage != fx::Adsr::IDLE;  // skip the silent oscillator
    // Plaits (wave 23, plaits.ino): its engine's block (from core 0) replaces the oscillators (no octaver, unison, chords)
    static float plOut[BLOCK];
    bool plaitsOn = wave == W_PLAITS && synthActive && plaitsReady();
    if (plaitsOn) plaitsExchange(semi + vib + cycSemi, gateOpen, strike && present, plOut);  // rendered on core 0
    // KR-106 (wave 26, kr106.ino): its own envelope, filter and VCA, rendered on core 0; Turemin's envelope is not used
    static float krOut[BLOCK];
    bool krOn = wave == W_KR106 && kr106Ready();
    if (krOn) kr106Exchange(semi + vib + cycSemi, gateOpen, strike && present, krOut);
    bool octOn = params[P_FXOCT] > 0.5f;
    float sub2 = octOn ? params[P_SUB2] : 0, sub1 = octOn ? params[P_SUB1] : 0;
    float up1 = octOn ? params[P_UP1] : 0;
    accGain += ((accents && !stepAccent ? 0.6f : 1.0f) - accGain) * 0.5f;
    float accFilt = accents && stepAccent ? 0.2f : 0;  // accent: the envelope opens the filter one octave more
    float oscNorm = accGain / (1.0f + 0.5f * (sub2 + sub1 + up1 + chordSum) + (uniOn ? 0.9f : 0.0f));
    if (dt * 2.0f > 0.45f) up1 = 0;  // octave up would exceed Nyquist

    float drive = params[P_FXDRIVE] > 0.5f ? params[P_DRIVE] : 0;
    // Amp pedal: per-block coefficients (bias offsets keep silence at 0)
    bool ampOn = params[P_FXAMP] > 0.5f, ampHigh = params[P_AMPMODE] > 0.5f;
    static float ampHpLp = 0, ampLp1 = 0, ampLp2 = 0;
    float ampPre = ampHigh ? 4.0f + params[P_AMPGAIN] * 56.0f : 2.0f + params[P_AMPGAIN] * 20.0f;
    const float ampBias1 = fx::fastTanh(0.2f), ampBias2 = fx::fastTanh(0.12f);
    const float ampHpCoef = 0.01274096f;  // 1 - exp(-2 pi 90 Hz / fs)
    static float ampToneWas = -1, ampLpCoef = 0;
    if (params[P_AMPTONE] != ampToneWas) {
      ampToneWas = params[P_AMPTONE];
      ampLpCoef = 1.0f - expf(-2.0f * PI_F * (2000.0f + ampToneWas * 4500.0f) / SAMPLE_RATE);
    }
    float ampOut = ampHigh ? 0.55f : 0.7f;
    int dmode = (int)params[P_DMODE];
    float odGain = 1.0f + drive * 20.0f;    // overdrive
    float odNorm = 1.0f / fx::fastTanh(odGain);
    float distGain = 1.0f + drive * 40.0f;  // distortion
    float fuzzGain = 1.0f + drive * 80.0f;  // fuzz

    float rmix = reverbReady && params[P_FXREV] > 0.5f ? params[P_RMIX] : 0;
    float revFb = 0.7f + params[P_RSIZE] * 0.28f;
    bool usePlate = params[P_RTYPE] > 0.5f && plateReady();
    float plateSize = params[P_RSIZE], plateDamp = params[P_RDAMP];
    float damp1 = params[P_RDAMP] * 0.4f;
    float damp2 = 1.0f - damp1;

    // Filter LFO (-1..1), per block; free running or locked to the transport
    bool lfoOn = params[P_FLFO] > 0.5f;
    static float flPhase = 0, flRandom = 0;
    float flfo = 0;
    if (lfoOn) {
      static const float QUARTERS_PER_CYCLE[7] = {16, 8, 4, 2, 1, 0.5f, 0.25f};
      float prev = flPhase;
      if (params[P_FLSYNC] > 0.5f) {
        double cycles = quarterPos / QUARTERS_PER_CYCLE[constrain((int)params[P_FLDIV], 0, 6)];
        flPhase = (float)(cycles - (double)fmFloor(cycles));
      } else {
        flPhase += params[P_FLRATE] * blockSec;
        if (flPhase >= 1.0f) flPhase -= 1.0f;
      }
      if (flPhase < prev) flRandom = (float)esp_random() / 2147483648.0f - 1.0f;  // new cycle
      switch ((int)params[P_FLSHAPE]) {
        case 1: flfo = 1.0f - 4.0f * fabsf(flPhase - 0.5f); break;  // triangle
        case 2: flfo = 1.0f - 2.0f * flPhase; break;               // saw down: opens, then falls
        case 3: flfo = flPhase < 0.5f ? 1.0f : -1.0f; break;        // square
        case 4: flfo = flRandom; break;                            // random steps
        default: flfo = sineAt(flPhase);
      }
    }
    bool cycCut = cycAmt > 0 && cycTgt == 0;
    bool filtOn = params[P_FXFILT] > 0.5f || lfoOn || cycCut || tens < 0.99f;
    float cutTarget = filtOn ? params[P_CUT] : PARAM_DEFS[P_CUT].max;  // bypass = fully open
    if (tens < 0.99f) cutTarget = fmMax(80.0f, cutTarget * fmExp2(-4.5f * (1.0f - tens)));  // tension: closes the filter
    cutoff += (cutTarget - cutoff) * 0.2f;  // smooth cutoff moves
    // Filter envelope: the ADSR opens the filter by up to 5 octaves
    int ftype = filtOn ? (int)params[P_FTYPE] : 0;
    float fc = filtOn ? fmMin(cutoff * fmExp2(5.0f * (params[P_FENV] + accFilt) * (fenvOwn ? filtEnv.level : ampEnv.level) +
                                         params[P_KTRACK] * (semi - 60.0f) * (1.0f / 12.0f) +
                                         (lfoOn ? 3.0f * params[P_FLDEPTH] * flfo : 0.0f) + (cycCut ? 4.0f * cycAmt * cyc : 0.0f)),
                              16000.0f)
                      : cutoff;
    fc = fmMax(fc, 30.0f);
    float g = fmTan(PI_F * fc / SAMPLE_RATE);
    float k = 1.4142f * (1.0f - (filtOn ? params[P_RES] : 0.0f)) + 0.02f;
    float a1 = 1.0f / (1.0f + g * (g + k));
    float a2 = g * a1;
    float a3 = g * a2;
    float resGain = 1.0f - gsResComp * (filtOn ? params[P_RES] : 0.0f);  // resonance raises the level: give some back
    // JUNO: 4-pole ladder (four 1-pole TPT stages, feedback solved without delay, tanh at the input = OTA drive);
    // resonance up to self-oscillation, input boosted with resonance like the original keeps its body
    float jK = 0, jComp = 1;
    if (juno) {
      jG = g / (1.0f + g);
      float res = filtOn ? params[P_RES] : 0.0f;
      jK = res * 4.2f;
      jComp = 1.0f + res * res * 0.5f;
    }

    delaySamples += (params[P_DTIME] * SAMPLE_RATE / 1000.0f - delaySamples) * 0.05f;
    // Ping-pong reads at the echo time and at twice that: the echo time is limited to half the buffer
    int dSamples = constrain((int)delaySamples, 1, (pong ? DELAY_MAX / 2 : DELAY_MAX) - 1);
    float dfb = params[P_DFB];
    float dmix = delayBuf && params[P_FXECHO] > 0.5f ? params[P_DMIX] : 0;
    // Output gain glides (~30 ms) so volume changes (sliders, sensor 2) never step or click
    static float gainNow = 0;
    float gainTarget = params[P_LOCAL] > 0.5f && params[P_MUTE] < 0.5f && !otaActive
                           ? fmMin(params[P_VOL], params[P_VOLMAX]) * MAX_AMPLITUDE : 0;  // volmax: hard limit
    if (cycAmt > 0 && cycTgt == 2) gainTarget *= 1.0f - cycAmt * (1.0f - cyc);  // cycling envelope on the volume
    gainTarget *= 0.4f + 0.6f * tens;  // tension: quieter when calm
    float gainFrom = gainNow;
    gainNow += (gainTarget - gainNow) * 0.047f;
    float gainStep = (gainNow - gainFrom) / BLOCK;
    float gain = gainFrom;

    // New pedals (fx.h). Off pedals cost nothing.
    bool crushOn = params[P_FXCRUSH] > 0.5f;
    if (crushOn) crusher.setBlock(params[P_CRBITS], (int)params[P_CRRATE]);
    bool wahOn = params[P_FXWAH] > 0.5f;
    if (wahOn) autoWah.setBlock(params[P_WAHSENS], params[P_WAHRES]);
    // Whammy: the shift glides (~20 ms) so the mod hand sweeps it smoothly; ratio from fmExp2 (no library call)
    bool whamOn = whammyReady && params[P_FXWHAM] > 0.5f;
    static float whSemi = 0;
    float whTarget = whamOn ? params[P_WHSHIFT] * params[P_WHPOS] : 0;
    whSemi += (whTarget - whSemi) * 0.06f;
    float whRatio = fmExp2(whSemi * (1.0f / 12.0f));
    float whK = fabsf(whSemi) * 2.0f;  // near 0 semitones the two heads would comb-filter: fade to dry
    if (whK > 1) whK = 1;
    float whWet = whamOn ? params[P_WHMIX] * whK : 0;
    // Ring modulator: sine carrier, its own phase
    bool ringOn = params[P_FXRING] > 0.5f;
    static float rmPh = 0;
    float rmInc = params[P_RMFREQ] * (1.0f / SAMPLE_RATE), rmMix = params[P_RMMIX];
    // Freeze (after the stereo effects, before echo/reverb: the drone goes into the echo and reverb)
    bool frzOn = freezeReady && params[P_FXFRZ] > 0.5f;
    float frzLvl = params[P_FZLVL];
    bool phasOn = params[P_FXPHAS] > 0.5f;
    if (phasOn) phaser.setBlock(BLOCK, params[P_PHRATE], params[P_PHDEPTH], params[P_PHFB]);
    if (wave == W_SHEPARD) shepardBlock(dt, params[P_SHRATE], blockSec);
    if (wave == W_ORGAN) {
      float db[9];
      for (int d = 0; d < 9; d++) db[d] = params[P_DB1 + d];
      tonewheel.setBlock(db, (int)params[P_PERC], params[P_PERCFAST] > 0.5f, params[P_KCLICK], dt);
    }
    bool leslieOn = fxReady && params[P_FXLESLIE] > 0.5f;
    if (leslieOn) leslie.setBlock(BLOCK, params[P_LSPEED], params[P_LDEPTH]);
    bool chorOn = fxReady && params[P_FXCHOR] > 0.5f;
    if (chorOn) {
      int chType = (int)params[P_CHTYPE];
      if (chType > 0) chorus.setJuno(BLOCK, chType);  // JUNO I / II / I+II
      else chorus.setBlock(BLOCK, params[P_CHRATE], params[P_CHDEPTH], params[P_CHMIX]);
    }
    bool tremOn = params[P_FXTREM] > 0.5f;
    if (params[P_TRSYNC] > 0.5f) {
      trPhase = (float)(quarterPos * 2.0 - (double)fmFloor(quarterPos * 2.0));  // eighth notes, locked
    } else {
      trPhase += params[P_TRRATE] * blockSec;
      if (trPhase >= 1.0f) trPhase -= 1.0f;
    }
    float trTarget = tremOn ? 1.0f - params[P_TRDEPTH] * (0.5f + 0.5f * sineAt(trPhase)) : 1.0f;
    float trStep = (trTarget - trGain) / BLOCK;  // ramp, no zipper noise

    // Tape echo: delay time wobbles (wow ~0.5 Hz, flutter ~6 Hz), repeats get darker
    bool tape = params[P_DTYPE] > 0.5f;
    float wow = params[P_DWOW];
    wowPhase += 0.5f * blockSec;
    if (wowPhase >= 1.0f) wowPhase -= 1.0f;
    flutterPhase += 6.0f * blockSec;
    if (flutterPhase >= 1.0f) flutterPhase -= 1.0f;
    float tapeTarget = constrain(delaySamples * (1.0f + 0.012f * wow * sineAt(wowPhase)) +
                                     6.0f * wow * sineAt(flutterPhase), 2.0f, (pong ? DELAY_MAX / 2 : DELAY_MAX) - 3.0f);
    float shimmer = fxReady && params[P_FXREV] > 0.5f ? params[P_SHIMMER] * 0.15f : 0;  // 0.15 = max stable loop gain

    // Metronome: clicks on the tempo grid, accent on beat 1, mixed after the effects
    float metVol = params[P_LOCAL] > 0.5f ? params[P_METVOL] * 0.6f : 0;
    long beat = fmFloor(beatPos);
    transportBeat = (float)(beatPos - (double)(beat - beat % 64));  // LED rings (Beat mode)
    bool newBeat = beat != lastBeat;
    lastBeat = beat;
    int beats = max(1, (int)params[P_MBEATS]);
    int metBeat = (int)(beat % beats);
    if (params[P_MET] > 0.5f) {
      if (newBeat) {
        bool accent = metBeat == 0 && params[P_MACCENT] > 0.5f;
        int sound = (int)params[P_MSOUND];
        float hz = sound == 0 ? (accent ? 2600.0f : 1800.0f)    // click
                 : sound == 1 ? (accent ? 1500.0f : 1050.0f)    // wood block
                              : (accent ? 1760.0f : 880.0f);    // beep
        float decayMs = sound == 0 ? 6.0f : sound == 1 ? 25.0f : 70.0f;
        clickInc = hz / SAMPLE_RATE;
        clickPhase = 0;
        clickEnv = accent ? 1.0f : 0.7f;
        clickDecay = expf(-1.0f / (decayMs * 0.001f * SAMPLE_RATE));
        clickPartial = sound == 1 ? 0.45f : 0.0f;  // wood block: inharmonic overtone
        metroBeat = metBeat;
        metroBeatSeq = metroBeatSeq + 1;
      }
    }

    // Duo (duo.ino): the left hand's voice, a plain oscillator with its own short envelope, mixed in before the
    // effects (drive, filter, echo and reverb are shared). Only waves without per-voice state.
    static float duoSemi = 48, duoEnv = 0, duoPh = 0;
    bool duoMode = params[P_DUO] > 0.5f && !gameOwnsHands();
    int duoW = (int)params[P_DUOWAVE];
    if (!(duoW <= 4 || duoW == W_THEREMIN || duoW == W_QUENA || duoW == W_PANFLUTE)) duoW = 0;
    float duoGate = duoMode && duoPresent && !otaActive ? 1.0f : 0.0f;
    bool duoRun = duoGate > 0 || duoEnv > 0.0001f;
    float duoDt = 0, duoLvl = 0, duoCoef = 0;
    if (duoRun) {
      float dTarget = duoTarget;
      duoSemi = duoEnv < 0.0001f ? dTarget : duoSemi + (dTarget - duoSemi) * glideCoef;  // new hand: no slide in
      duoDt = noteHz(duoSemi + vib) / SAMPLE_RATE;
      if (duoDt > 0.45f) duoDt = 0.45f;
      duoLvl = params[P_DUOVOL] * 0.8f;
      float ms = duoGate > 0 ? 12.0f : params[P_DUOREL];               // 12 ms in, duorel out
      static float duoMsWas = -1, duoCoefWas = 0;
      if (ms != duoMsWas) { duoMsWas = ms; duoCoefWas = 1.0f - expf(-1000.0f / (ms * SAMPLE_RATE)); }
      duoCoef = duoCoefWas;
    }

    // --- per-sample rendering ---
    float blockSq = 0;  // for the level meter's dropout detection
    // Display visuals (visual.ino): copy the signal while the display shows one
    int visM = visMode;
    uint32_t visPos = visWrite;
    visDt = dt;
    FtSlot *ftIn = fxTailIn();          // echo + reverb run on core 0 (fxtail.ino)
    static float postL[BLOCK], postR[BLOCK], dryArr[BLOCK], accL[BLOCK], accR[BLOCK];  // acc: past the compressor
    ctrlCycSum = ctrlCycSum + (esp_cpu_get_cycle_count() - blockCyc);
    for (int i = 0; i < BLOCK; i++) {
      // Oscillator + octaver: extra oscillators at exact octave ratios
      float s = 0;
      if (plaitsOn) {
        s = plOut[i] * accGain * ampEnv.next();
      } else if (krOn) {
        s = krOut[i] * accGain;
        ampEnv.next();
      } else if (synthActive) {
        int w = instrument ? 0 : wave;
        s = w == W_ORGAN ? tonewheel.process() : w == W_SHEPARD ? shepardSample() : osc(w, phase, dt);
        if (jSub > 0) s += jSub * (junoSubSign + (phase < 0.5f ? junoSubSign : -junoSubSign) * polyBlep(phase, dt));
        if (sub2 > 0.001f) s += sub2 * osc(w, phSub2, dt * 0.25f);
        if (sub1 > 0.001f) s += sub1 * osc(w, phSub1, dt * 0.5f);
        if (up1 > 0.001f) s += up1 * osc(w, phUp1, dt * 2.0f);
        for (int c = 0; c < chordOn; c++) {
          chordGain[c] += chordStep[c];
          if (chordGain[c] > 0.0001f) s += chordGain[c] * osc(w, phChord[c], chordDt[c]);
        }
        if (uniOn) s += 0.8f * (osc(w, phUni[0], dt * uniUp) + osc(w, phUni[1], dt * uniDown));
        if (noiseMix > 0.001f) {
          noiseRng ^= noiseRng << 13;
          noiseRng ^= noiseRng >> 17;
          noiseRng ^= noiseRng << 5;
          s = s * oscMix + noiseMix * ((int32_t)noiseRng * (1.0f / 2147483648.0f));
        }
        s *= oscNorm * ampEnv.next();
      }
      if (duoRun) {
        duoEnv += (duoGate - duoEnv) * duoCoef;
        s += duoLvl * duoEnv * osc(duoW, duoPh, duoDt);
        advance(duoPh, duoDt);
      }
      if (phase + dt >= 1.0f) junoSubSign = -junoSubSign;  // JUNO sub: flip-flop on the main oscillator's reset
      advance(phase, dt);
      advance(phSub2, dt * 0.25f);
      advance(phSub1, dt * 0.5f);
      advance(phUp1, dt * 2.0f);
      for (int c = 0; c < chordOn; c++) advance(phChord[c], chordDt[c]);
      if (uniOn) {
        advance(phUni[0], dt * uniUp);
        advance(phUni[1], dt * uniDown);
      }
      if (fenvOwn) filtEnv.next();

      if (isStk) s += stkTick();

      float dryMix = 0;  // voices that bypass the effects
      for (int v = 0; v < NUM_VOICES; v++) {
        if (!voices[v].active) continue;
        Voice &vo = voices[v];
        float raw = renderVoice(vo);
        vo.last = raw;
        float y = 0.6f * (raw + vo.tail);
        vo.tail *= 0.994f;
        if (voices[v].dry) dryMix += y;
        else s += y;
      }

      if (drive > 0.01f) {
        if (dmode == 0) {  // overdrive: smooth tanh saturation
          s = fx::fastTanh(s * odGain) * odNorm;
        } else if (dmode == 1) {  // distortion: linear until a hard cubic knee at 1.0
          float x = constrain(s * distGain, -1.5f, 1.5f);
          s = x - x * x * x * (4.0f / 27.0f);
        } else {  // fuzz: huge gain, bias, asymmetric clipping
          float x = s * fuzzGain + 0.25f * drive;
          s = constrain(x, -0.7f, 1.0f) * 0.7f;
        }
      }
      // Amp pedal (#20): pre-gain into an asymmetric tube-like curve (high gain: a second stage), then the cabinet:
      // highpass ~90 Hz (no flub), two lowpasses (tone 2 .. 6.5 kHz) = the speaker's top end rolling off
      if (ampOn) {
        float x = fx::fastTanh(s * ampPre + 0.2f) - ampBias1;
        if (ampHigh) x = fx::fastTanh(x * 3.2f + 0.12f) - ampBias2;
        ampHpLp += (x - ampHpLp) * ampHpCoef;
        x -= ampHpLp;
        ampLp1 += (x - ampLp1) * ampLpCoef;
        ampLp2 += (ampLp1 - ampLp2) * ampLpCoef;
        s = ampLp2 * ampOut;
      }
      // DC blocker (removes the offset of asymmetric clipping)
      float dc = s - dcX + 0.995f * dcY;
      dcX = s;
      dcY = dc;
      s = dc;

      if (crushOn) s = crusher.process(s);
      if (wahOn) s = autoWah.process(s);

      if (juno) {
        // ladder: y4 = G^4 u + sum, solved for the feedback, then the four stages
        float *z = junoLadder;
        float g1 = 1.0f / (1.0f + g);
        float S = jG * jG * jG * z[0] * g1 + jG * jG * z[1] * g1 + jG * z[2] * g1 + z[3] * g1;
        float G4 = jG * jG * jG * jG;
        float y4 = (G4 * s * jComp + S) / (1.0f + jK * G4);
        float u = fx::fastTanh(s * jComp - jK * y4);
        for (int st = 0; st < 4; st++) {
          float v = (u - z[st]) * jG;
          float y = v + z[st];
          z[st] = y + v;
          u = y;
        }
        s = u;
        float hv = (s - junoHpZ) * jHpG;  // 1-pole low part for the high-pass / bass boost
        float hl = hv + junoHpZ;
        junoHpZ = hl + hv;
        s = jHpf == 0 ? s + 2.16f * hl : jHpf == 1 ? s : s - hl;  // +10 dB below 150 Hz / flat / 240 / 720 Hz
      } else {
        // TPT state-variable filter
        float v3 = s - ic2;
        float v1 = a1 * ic1 + a2 * v3;
        float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        s = (ftype == 0 ? v2 : ftype == 1 ? v1 : s - k * v1 - v2) * resGain;  // low / band / high
      }
      if (formOn) s += (formant.process(s) * 2.5f - s) * formMix;  // vowel; 2.5: the bands keep only a part of the energy
      if (visM == 1) {  // (no fminf here: a library call from flash costs ~50 us per block)
        float c = s > 2.0f ? 2.0f : s < -2.0f ? -2.0f : s;
        visRing[(visPos + i) & (VIS_N - 1)] = (int16_t)(c * 16000.0f);
      }

      if (whamOn) {
        float sh = whammy.process(s, whRatio);
        s += (sh - s) * whWet;
      }
      if (ringOn) {
        rmPh += rmInc;
        if (rmPh >= 1.0f) rmPh -= 1.0f;
        s += (s * fmSin2pi(rmPh) - s) * rmMix;
      }
      if (phasOn) s = phaser.process(s);
      // From here on in stereo
      float l, r;
      if (chorOn) chorus.processStereo(s, l, r);
      else l = r = s;
      trGain += trStep;
      l *= trGain;
      r *= trGain;
      if (leslieOn) l = r = leslie.process(0.5f * (l + r));
      if (freezeReady) {  // records all the time, plays the drone while the pedal is on
        float fz = freezer.process(0.5f * (l + r), frzOn) * frzLvl;
        l += fz;
        r += fz;
      }

      // Drums (dry, mixed in below with the click), rendered here so a part can go into the reverb on core 0
      if (drumKit.active()) {
        float dv = drumKit.process();
        drLp += (dv - drLp) * drLpCoef;
        drLpSide += (drumKit.side - drLpSide) * drLpCoef;
        drumL[i] = (drLp - drLpSide) * drVol;
        drumR[i] = (drLp + drLpSide) * drVol;
        ftIn->dr[i] = (dv - drumKit.kickOut) * drVol * drSend * 2.5f;  // 2.5: at drverb 0.3 a clear room (1.0 was barely there)
      } else {
        drumL[i] = drumR[i] = 0;
        ftIn->dr[i] = 0;
      }
      ftIn->inL[i] = l;
      ftIn->inR[i] = r;
      dryArr[i] = dryMix;
    }

    // Echo, reverb and shimmer: core 0 takes this block and returns the one from FT_DELAY (5) blocks ago (fxtail.ino)
    FxTailParams ftp;
    ftp.dSamples = dSamples;
    ftp.dfb = dfb;
    ftp.dmix = dmix;
    ftp.tape = tape;
    ftp.pong = pong;
    ftp.tapeTarget = tapeTarget;
    ftp.rmix = rmix;
    ftp.drRev = drSend > 0.001f ? 0.35f : 0.0f;
    ftp.revFb = revFb;
    ftp.damp1 = damp1;
    ftp.damp2 = damp2;
    ftp.shimmer = shimmer;
    ftp.usePlate = usePlate;
    ftp.plateSize = plateSize;
    ftp.plateDamp = plateDamp;
    ftp.reset = ftResetPending;
    ftResetPending = false;
    fxTailExchange(ftp, postL, postR, wave == W_PLAITS || wave == W_KR106);  // Plaits: effects on this core (core 0 has its voice)

    // Menu click sounds (uisnd): a short sine blip, mixed dry like the metronome click
    static float uiPh = 0, uiInc = 0, uiEnv = 0, uiDec = 0;
    if (uiTickReq) {
      int k = uiTickReq;
      uiTickReq = 0;
      static const float HZ[5] = {0, 2600, 1700, 1100, 520};  // turn, press, back, end of the list (dull)
      if (k == 5) {  // tutorial scan: its own pitch and length, at a fixed soft level (not the click volume)
        uiInc = uiCustomHz * (1.0f / SAMPLE_RATE);
        uiDec = uiCustomMs > 50 ? 0.99985f : 0.99900f;
        uiEnv = 0.06f;
      } else {
        uiInc = HZ[k > 4 ? 1 : k] * (1.0f / SAMPLE_RATE);
        uiDec = k == 2 ? 0.99930f : 0.99860f;  // ~33 ms / ~16 ms
        uiEnv = params[P_UIVOL] * 0.22f;
      }
      uiPh = 0;
    }
    // Sidechain pump (drpump): on each kick the sound ducks within ~5 ms and swells back over ~220 ms (not the drums)
    static uint32_t kicksSeen = 0;
    static float pumpPh = 1.0f;
    const float pumpInc = 1.0f / (0.22f * SAMPLE_RATE);
    float pumpDepth = params[P_DRUMS] > 0.5f ? params[P_DRPUMP] : 0.0f;
    if (drumKit.kicks != kicksSeen) {
      kicksSeen = drumKit.kicks;
      if (pumpDepth > 0.001f) pumpPh = 0;
    }
    static float bossaArr[BLOCK];  // tutorial music, dry like the click (bossa.ino)
    bool bossaOn = bossaTarget > 0 || bossaGain > 0.0005f;
    if (bossaOn) bossaBlock(bossaArr, BLOCK);
    static float bkArr[BLOCK];  // backing track: bass + chords on the transport (backing.ino)
    backingBlock(bkArr, BLOCK, quarterPos, (double)bpm / 60.0 / SAMPLE_RATE * (eighthBeats ? 0.5 : 1.0));
    float blockPeak = 0;
    for (int i = 0; i < BLOCK; i++) {
      float l = postL[i], r = postR[i];
      if (pumpPh < 1.0f) {
        float e = pumpPh < 0.025f ? pumpPh * 40.0f : (1.0f - pumpPh) * (1.0f / 0.975f);
        float g = 1.0f - pumpDepth * 0.8f * e * e * (3.0f - 2.0f * e);  // smoothstep, at most -14 dB
        l *= g;
        r *= g;
        pumpPh += pumpInc;
      }
      // Looper: what is played now goes into the loop (record, overdub); the loop is added dry
      if (loopNow == LOOP_REC) {
        if (loopPos < LOOP_MAX) {
          loopBuf[2 * loopPos] = (int16_t)constrain(l * LOOP_SCALE, -32767.0f, 32767.0f);
          loopBuf[2 * loopPos + 1] = (int16_t)constrain(r * LOOP_SCALE, -32767.0f, 32767.0f);
          loopPos++;
        }
      } else if (loopNow >= LOOP_PLAY && loopPos < loopLen) {
        int16_t *p = &loopBuf[2 * loopPos];
        float ll = p[0], lr = p[1];
        if (loopNow == LOOP_DUB) {
          p[0] = (int16_t)constrain(ll + l * LOOP_SCALE, -32767.0f, 32767.0f);
          p[1] = (int16_t)constrain(lr + r * LOOP_SCALE, -32767.0f, 32767.0f);
        }
        // short fades at both ends: the seam of a loop never clicks
        uint32_t toEnd = loopLen - loopPos;
        float fade = loopPos < 256 ? loopPos * (1.0f / 256.0f) : toEnd < 256 ? toEnd * (1.0f / 256.0f) : 1.0f;
        fade *= loopVol * (1.0f / LOOP_SCALE);
        l += ll * fade;
        r += lr * fade;
        loopPos++;
      }

      // Everything from here on is the accompaniment (chime, clicks, drums, backing, games): it goes past the
      // compressor at its own level (2026-11-24: the drums got louder/quieter with every preset, because a loud
      // preset made the compressor turn the drums down too). The limiter at the end still catches the sum.
      float al = dryArr[i], arr = dryArr[i];  // startup chime: after all effects

      // Metronome click (after the effects, so it stays dry)
      if (clickEnv > 0.0005f) {
        float c = sineAt(clickPhase);
        if (clickPartial > 0) c += clickPartial * sineAt(wrap01(clickPhase * 2.76f));
        c *= clickEnv * metVol;
        al += c;
        arr += c;
        clickPhase += clickInc;
        if (clickPhase >= 1.0f) clickPhase -= 1.0f;
        clickEnv *= clickDecay;
      }

      if (uiEnv > 0.0005f) {  // menu click
        float c = sineAt(uiPh) * uiEnv;
        al += c;
        arr += c;
        advance(uiPh, uiInc);
        uiEnv *= uiDec;
      }
      // Drums: dry like the click, with their own tone control; hats, clap, perc and toms sit off-centre
      al += drumL[i];
      arr += drumR[i];
      if (bossaOn) {
        al += bossaArr[i];
        arr += bossaArr[i];
      }
      al += bkArr[i];
      arr += bkArr[i];
      if (noiseAmp > 0.0005f) {  // games: filtered noise (the snow in Ski)
        gnRng ^= gnRng << 13;
        gnRng ^= gnRng >> 17;
        gnRng ^= gnRng << 5;
        gnLp += ((int32_t)gnRng * (1.0f / 2147483648.0f) - gnLp) * noiseCoef;
        al += gnLp * noiseAmp;
        arr += gnLp * noiseAmp;
      }
      if (blipRemain > 0) {  // Pong: plain square blip like the 1972 arcade
        blipPhase += blipInc;
        float b = (blipPhase & 0x80000000u) ? 0.12f : -0.12f;
        al += b;
        arr += b;
        blipRemain--;
      }
      accL[i] = al;
      accR[i] = arr;
      postL[i] = l;  // the whole block first: the compressor below knows its peak before a sample goes out
      postR[i] = r;
      float a = fabsf(l), ar = fabsf(r), pk = a > ar ? a : ar;
      if (pk > blockPeak) blockPeak = pk;
    }

    // Master compressor: the old soft limiter (from 0.7) flattened almost every preset all the time = the scratchy
    // sound (2026-11-10, peaks of 2-10 before it). Now the gain of a block follows its peak (look-ahead of one block,
    // reached within 16 samples, ~250 ms release), so waves keep their shape; the limiter only catches what is left.
    if (blockPeak > meterPeak) meterPeak = blockPeak;
    static float compG = 1.0f;
    float compFrom = compG, compWant = gsCompOn && blockPeak > gsCompT ? gsCompT / blockPeak : 1.0f;
    if (compWant < compG) compG = compWant;
    else compG += (compWant - compG) * gsCompRel;
    if (compG < meterCompMin) meterCompMin = compG;
    float compStep = (compG - compFrom) * (1.0f / 16);
    float lt = gsLimT, lk = lt * (3.0f / 7.0f), lkInv = 1.0f / lk;  // soft limiter, once per block (no FDIV)
    for (int i = 0; i < BLOCK; i++) {
      float cg = i < 16 ? compFrom + compStep * (i + 1) : compG;
      float l = postL[i] * cg + accL[i], r = postR[i] * cg + accR[i], s;
      if (width < 0.995f) {  // narrower, down to mono
        float mid = 0.5f * (l + r), sd = 0.5f * (l - r) * width;
        l = mid + sd;
        r = mid - sd;
      }
      if (eqOn) {
        l = outputEq.process(l);
        r = outputEqR.process(r);
      }
      // Soft limiter (safety net): peaks above 1.4 are rounded off towards 2.0 instead of clipped hard
      float a = fabsf(l), ar = fabsf(r), pk = a > ar ? a : ar;
      if (pk > lt) meterLimited = meterLimited + 1;
      if (a > lt) l = copysignf(lt + lk * fx::fastTanh((a - lt) * lkInv), l);
      a = fabsf(r);
      if (a > lt) r = copysignf(lt + lk * fx::fastTanh((a - lt) * lkInv), r);

      if (visM == 2) {  // after the limiter: within +-2, the scope clips at +-1 (int16)
        float m = (l + r) * 16000.0f;
        visRing[(visPos + i) & (VIS_N - 1)] = (int16_t)(m > 32000.0f ? 32000.0f : m < -32000.0f ? -32000.0f : m);
      } else if (visM == 3) {
        int j = ((visPos + i) & (VIS_N / 2 - 1)) * 2;
        float vl = l * 32000.0f, vr = r * 32000.0f;
        visRing[j] = (int16_t)(vl > 32000.0f ? 32000.0f : vl < -32000.0f ? -32000.0f : vl);
        visRing[j + 1] = (int16_t)(vr > 32000.0f ? 32000.0f : vr < -32000.0f ? -32000.0f : vr);
      }
      s = 0.5f * (l + r);  // level meter and dropout detection look at the sum
      meterSum += s * s;
      meterSideSum += 0.25f * (l - r) * (l - r);
      static float prevOut = 0;
      float jmp = fabsf(s - prevOut);
      prevOut = s;
      if (jmp > meterJump) meterJump = jmp;
      meterCount = meterCount + 1;
      blockSq += s * s;

      gain += gainStep;
      // gain is in 16-bit units (MAX_AMPLITUDE): x 65536 = 32-bit frames. TPDF dither of one 24-bit step (256) keeps
      // quiet tails (reverb, echo) smooth instead of grainy; cheap: two xorshift draws per sample pair
      float v = l * gain * 65536.0f, vr = r * gain * 65536.0f;
      if (!(fabsf(v) < 2.1e9f) || !(fabsf(vr) < 2.1e9f)) v = vr = 0;  // NaN/inf (math error): silence
      ditherRng ^= ditherRng << 13; ditherRng ^= ditherRng >> 17; ditherRng ^= ditherRng << 5;
      float d1 = (float)(ditherRng & 0xFF) + (float)((ditherRng >> 8) & 0xFF) - 255.0f;
      float d2 = (float)((ditherRng >> 16) & 0xFF) + (float)(ditherRng >> 24) - 255.0f;
      out[2 * i] = (int32_t)constrain(v + d1, -2147483000.0f, 2147483000.0f);
      out[2 * i + 1] = (int32_t)constrain(vr + d2, -2147483000.0f, 2147483000.0f);
    }
    if (visM) visWrite = visPos + BLOCK;
    visOutRms = sqrtf(blockSq * (1.0f / BLOCK));
    // A NaN/inf somewhere in the chain would stay in the filter, echo and reverb for good: clear them
    if (!isfinite(blockSq)) {
      ic1 = ic2 = dcX = dcY = drLp = drLpSide = 0;
      junoLadder[0] = junoLadder[1] = junoLadder[2] = junoLadder[3] = junoHpZ = 0;
      chorus.reset();
      ftResetPending = true;  // echo and reverb are cleared on core 0
      outputEq = fx::Eq3();
      outputEqR = fx::Eq3();
      formant.reset();
      for (int v = 0; v < NUM_VOICES; v++) voices[v].active = false;
      audioStateResets = audioStateResets + 1;
    }
    // Dropout detection: RMS over the last 8 blocks (~12 ms, longer than one period of
    // the lowest notes, so zero crossings do not count as dips)
    static float winSq[8] = {0};
    static int winIdx = 0;
    winSq[winIdx] = blockSq;
    winIdx = (winIdx + 1) & 7;
    if (present) {
      float w = 0;
      for (int b = 0; b < 8; b++) w += winSq[b];
      float wr = sqrtf(w / (8 * BLOCK));
      if (wr < meterMinBlock) meterMinBlock = wr;
      meterHandBlocks = meterHandBlocks + 1;
    }
    uint32_t us = micros() - blockStart;
    if (us > renderUsMax) renderUsMax = us;
    renderUsAvg = (renderUsAvg * 31 + us) / 32;
    renderUsSum += us;
    renderBlocks = renderBlocks + 1;
    static uint32_t loadAcc = 0;  // load in % of the block budget (1451 us), over 256 blocks (~0.37 s)
    static int loadN = 0;
    loadAcc += us;
    if (++loadN >= 256) {
      cpuLoadPct = (uint8_t)min(255UL, (unsigned long)(loadAcc * 100UL / (256UL * 1451UL)));
      loadAcc = 0;
      loadN = 0;
    }
    if (us > 1100) renderSlow = renderSlow + 1;  // > ~75 % of the 1451 us budget
    size_t written;
    // Speaker and line-out levels (spkon/spkvol, lineon/linevol), ramped over the block so switching never clicks.
    // The speaker gets its own copy (16 bit) before the line level is applied.
    static int16_t out16[BLOCK * 2], spk16[BLOCK * 2];
    static float spkG = 1, lineG = 1;
    float spkT = params[P_SPKON] > 0.5f ? params[P_SPKVOL] : 0.0f, lineT = params[P_LINEON] > 0.5f ? params[P_LINEVOL] : 0.0f;
    float ss = (spkT - spkG) * (1.0f / (2 * BLOCK)), ls = (lineT - lineG) * (1.0f / (2 * BLOCK));
    bool lineFull = lineG == 1.0f && lineT == 1.0f;
    for (int i = 0; i < BLOCK * 2; i++) {
      if (i2sTx2) spk16[i] = (int16_t)((float)(out[i] >> 16) * (spkG + ss * i));
      if (!lineFull) out[i] = (int32_t)((float)out[i] * (lineG + ls * i));
    }
    spkG = spkT;
    lineG = lineT;
    if (i2s16)  // 16-bit frames: the upper half of each sample
      for (int i = 0; i < BLOCK * 2; i++) out16[i] = (int16_t)(out[i] >> 16);
    if (i2s16) i2s_channel_write(i2sTx, out16, sizeof(out16), &written, portMAX_DELAY);
    else i2s_channel_write(i2sTx, out, sizeof(out), &written, portMAX_DELAY);
    // the speaker's output (16 bit): same clock, same buffer time, so it takes each block as fast as the first
    if (i2sTx2) i2s_channel_write(i2sTx2, spk16, sizeof(spk16), &written, portMAX_DELAY);
  }
}

// Processor load warning: 85 % = high (amber), 95 % = at the limit (red); back to normal below 80 %.
// "LOAD <0|1|2> <pct>" for the apps on every change and every 3 s while high.
void loadTick() {
  static uint32_t lastEmit = 0;
  static uint8_t shown = 0;
  uint8_t pct = cpuLoadPct, st = cpuLoadState;
  if (pct >= 95) st = 2;
  else if (pct >= 85) st = st == 2 && pct >= 90 ? 2 : 1;
  else if (pct < 80) st = 0;
  cpuLoadState = st;
  uint32_t now = millis();
  if (st != shown || (st && now - lastEmit > 3000)) {
    shown = st;
    lastEmit = now;
    emitf("LOAD %d %d", st, pct);
  }
}
