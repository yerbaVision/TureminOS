// Audio building blocks for the synth: envelope, modulated delay line, chorus,
// phaser, auto-wah, bitcrusher and an octave-up pitch shifter (shimmer).
// Header-only so the Arduino build's auto-prototypes never see these types.
// All run at 44.1 kHz inside the audio task; coefficients that need tanf/expf are
// computed once per block by the caller via the set...() functions.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "fastmath.h"
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif
// Hot paths (per sample) go into RAM like the audio task: out of flash each call can wait for the cache (#29)
#ifndef IRAM_ATTR
#define IRAM_ATTR  // host tests
#endif

namespace fx {

const float FS = 44100.0f;
const float PI_F = 3.14159265f;

// Fast tanh (Pade approximation, exact enough for saturation), ~10x cheaper than tanhf
static inline IRAM_ATTR float fastTanh(float x) {
  if (x > 3.0f) return 1.0f;
  if (x < -3.0f) return -1.0f;
  float x2 = x * x;
  return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// ---------- ADSR envelope ----------
// Linear attack, exponential decay/release (reach ~1 % of the distance in the set time).
struct Adsr {
  enum Stage : uint8_t { IDLE, ATTACK, DECAY, SUSTAIN, RELEASE };
  Stage stage = IDLE;
  float level = 0;
  float attackStep = 1, decayCoef = 1, releaseCoef = 1, sustain = 1;

  static float expCoef(float ms) {
    return 1.0f - expf(-4.6f / (fmaxf(ms, 1.0f) * 0.001f * FS));
  }
  float setWas[4] = {-1, -1, -1, -1};
  void set(float attackMs, float decayMs, float sustainLevel, float releaseMs) {  // called every block: math only on change
    if (attackMs == setWas[0] && decayMs == setWas[1] && sustainLevel == setWas[2] && releaseMs == setWas[3]) return;
    setWas[0] = attackMs, setWas[1] = decayMs, setWas[2] = sustainLevel, setWas[3] = releaseMs;
    attackStep = 1.0f / (fmaxf(attackMs, 1.0f) * 0.001f * FS);
    decayCoef = expCoef(decayMs);
    releaseCoef = expCoef(releaseMs);
    sustain = sustainLevel;
  }
  IRAM_ATTR void gate(bool on) {
    if (on && (stage == IDLE || stage == RELEASE)) stage = ATTACK;
    if (!on && stage != IDLE && stage != RELEASE) stage = RELEASE;
  }
  void retrigger() {  // new note while held: attack again from the current level
    stage = ATTACK;
  }
  inline __attribute__((always_inline)) float next() {
    switch (stage) {
      case ATTACK:
        level += attackStep;
        if (level >= 1.0f) {
          level = 1.0f;
          stage = DECAY;
        }
        break;
      case DECAY:
        level += (sustain - level) * decayCoef;
        if (fabsf(level - sustain) < 1e-4f) stage = SUSTAIN;
        break;
      case SUSTAIN:
        level = sustain;
        break;
      case RELEASE:
        level -= level * releaseCoef;
        if (level < 1e-5f) {
          level = 0;
          stage = IDLE;
        }
        break;
      default:
        break;
    }
    return level;
  }
};

// ---------- delay line with fractional (linearly interpolated) read ----------
struct DelayLine {
  float *buf = nullptr;
  int size = 0, w = 0;
  bool init(int n) {
    buf = (float *)calloc(n, sizeof(float));
    size = buf ? n : 0;
    return buf != nullptr;
  }
  IRAM_ATTR void write(float x) {
    buf[w] = x;
    if (++w >= size) w = 0;
  }
  IRAM_ATTR float read(float delay) const {  // delay in samples, 1 .. size-2
    float r = w - delay;
    if (r < 0) r += size;
    int i0 = (int)r;
    int i1 = i0 + 1 >= size ? 0 : i0 + 1;
    float fr = r - i0;
    return buf[i0] + fr * (buf[i1] - buf[i0]);
  }
};

// ---------- chorus: two taps swinging in opposite directions ----------
struct Chorus {
  DelayLine line;
  float lfo = 0, rate = 0.8f, depth = 0.5f, mix = 0.5f;
  float delayA = 0, delayB = 0, stepA = 0, stepB = 0;
  // JUNO mode: bucket-brigade chorus. Triangle LFO, short centre delay (3.5 ms), the two sides opposite;
  // I = 0.513 Hz +-0.5 ms, II = 0.863 Hz +-1.1 ms, I+II both at once. The wet signal is darkened like a BBD.
  bool juno = false;
  float lfo2 = 0, bbdA = 0, bbdB = 0;
  void reset() {
    bbdA = bbdB = 0;
    if (line.buf) memset(line.buf, 0, line.size * sizeof(float));
  }
  void setJuno(int n, int mode) {
    juno = true;
    float base = 0.0035f * FS, dev = 0;
    if (mode != 2) {
      lfo += 0.513f * n / FS;
      if (lfo >= 1) lfo -= 1;
      dev += 0.0005f * FS * (1.0f - 4.0f * fabsf(lfo - 0.5f));
    }
    if (mode != 1) {
      lfo2 += 0.863f * n / FS;
      if (lfo2 >= 1) lfo2 -= 1;
      dev += 0.0011f * FS * (1.0f - 4.0f * fabsf(lfo2 - 0.5f));
    }
    stepA = (base + dev - delayA) / n;
    stepB = (base - dev - delayB) / n;
  }
  bool init() {  // 46 ms line, taps start at the base delay
    delayA = delayB = 0.015f * FS;
    return line.init(2048);
  }
  // Per block: plan a linear ramp of both tap delays for the next n samples
  void setBlock(int n, float rateHz, float depth01, float mix01) {
    juno = false;
    rate = rateHz;
    depth = depth01;
    mix = mix01;
    lfo += rate * n / FS;
    if (lfo >= 1) lfo -= 1;
    float base = 0.015f * FS, swing = 0.006f * FS * depth;  // 15 ms +- up to 6 ms
    float a = base + swing * fmSin2pi(lfo);
    float b = base - swing * fmSin2pi(lfo);
    stepA = (a - delayA) / n;
    stepB = (b - delayB) / n;
  }
  float process(float x) {
    line.write(x);
    delayA += stepA;
    delayB += stepB;
    float wet = 0.5f * (line.read(delayA) + line.read(delayB));
    return x * (1.0f - 0.5f * mix) + wet * mix;
  }
  // Stereo: the two taps move in opposite directions, one per side
  void processStereo(float x, float &l, float &r) {
    line.write(x);
    delayA += stepA;
    delayB += stepB;
    if (juno) {  // fixed mix like the original: 1.2 * (0.4 dry + 0.6 wet), wet through a ~7 kHz low-pass
      bbdA += (line.read(delayA) - bbdA) * 0.63f;
      bbdB += (line.read(delayB) - bbdB) * 0.63f;
      l = 0.48f * x + 0.72f * bbdA;
      r = 0.48f * x + 0.72f * bbdB;
      return;
    }
    float dry = x * (1.0f - 0.5f * mix);
    l = dry + line.read(delayA) * mix;
    r = dry + line.read(delayB) * mix;
  }
};

// ---------- phaser: 4 first-order allpasses swept by an LFO, with feedback ----------
struct Phaser {
  float lfo = 0, a = 0, fb = 0, last = 0;
  float s[4] = {0, 0, 0, 0};
  void setBlock(int n, float rateHz, float depth01, float feedback) {
    lfo += rateHz * n / FS;
    if (lfo >= 1) lfo -= 1;
    // sweep the notch frequency between 200 Hz and 200 * 2^(4*depth) Hz
    float sweep = 0.5f + 0.5f * fmSin2pi(lfo);
    float fc = 200.0f * fmExp2(4.0f * depth01 * sweep);
    float t = fmTan(PI_F * fc / FS);
    a = (t - 1.0f) / (t + 1.0f);
    fb = feedback;
  }
  float process(float x) {
    float y = x + last * fb;
    for (int i = 0; i < 4; i++) {
      float o = a * y + s[i];
      s[i] = y - a * o;
      y = o;
    }
    last = y;
    return 0.5f * (x + y);  // dry + phase-shifted = moving notches
  }
};

// ---------- auto-wah: envelope follower opens a resonant lowpass ----------
struct AutoWah {
  float env = 0, ic1 = 0, ic2 = 0;
  float a1 = 0, a2 = 0, a3 = 0;
  // Per block: filter coefficients from the envelope measured so far
  void setBlock(float sensitivity, float resonance) {
    float fc = fmMin(250.0f * fmExp2(env * sensitivity * 24.0f), 5000.0f);
    float g = fmTan(PI_F * fc / FS);
    float k = 2.0f * (1.0f - resonance) + 0.05f;
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
  }
  float process(float x) {
    float r = fabsf(x);
    env += (r - env) * (r > env ? 0.01f : 0.0005f);  // fast attack, slow release
    float v3 = x - ic2;
    float v1 = a1 * ic1 + a2 * v3;
    float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2 * v1 - ic1;
    ic2 = 2 * v2 - ic2;
    return v2;
  }
};

// ---------- bitcrusher: fewer bits and a lower sample rate ----------
struct Crusher {
  float held = 0, steps = 32, inv = 1.0f / 32;
  int count = 0, rateDiv = 4;
  void setBlock(float bits, int rate) {  // powf once per block, not per sample
    steps = powf(2.0f, bits - 1.0f);
    inv = 1.0f / steps;
    rateDiv = rate;
  }
  float process(float x) {
    if (++count >= rateDiv) {
      count = 0;
      held = roundf(x * steps) * inv;
    }
    return held;
  }
};

// ---------- octave-up pitch shifter (two crossfaded read heads at double speed) ----------
struct OctaveUp {
  DelayLine line;
  float phase = 0;
  static const int WINDOW = 2048;  // 46 ms grains
  bool init() { return line.init(4096); }
  float process(float x) {
    line.write(x);
    phase += 1.0f / WINDOW;
    if (phase >= 1) phase -= 1;
    float out = 0;
    for (int h = 0; h < 2; h++) {
      float p = h ? phase + 0.5f : phase;
      if (p >= 1) p -= 1;
      float d = (1.0f - p) * WINDOW + 1;  // delay shrinks by 1 per sample = double speed
      out += line.read(d) * (1.0f - fabsf(2 * p - 1));  // triangle windows sum to 1
    }
    return out;
  }
};

// ---------- pitch shifter for the Whammy (two crossfaded read heads, any ratio) ----------
// Like OctaveUp, but the heads move at (1 - ratio) samples per sample: ratio 2 = an octave up, 0.5 = down.
struct PitchShift {
  DelayLine line;
  float phase = 0;
  static const int WINDOW = 2048;  // 46 ms grains (PSRAM, the line is 16 KB)
  bool init() { return line.init(4096); }
  __attribute__((always_inline)) float process(float x, float ratio) {
    line.write(x);
    phase += (1.0f - ratio) * (1.0f / WINDOW);
    if (phase >= 1) phase -= 1;
    else if (phase < 0) phase += 1;
    float out = 0;
    for (int h = 0; h < 2; h++) {
      float p = h ? phase + 0.5f : phase;
      if (p >= 1) p -= 1;
      out += line.read(p * WINDOW + 1) * (1.0f - fabsf(2 * p - 1));  // triangle windows sum to 1
    }
    return out;
  }
};

// ---------- Freeze: the last ~0.37 s hang as an endless drone ----------
// Records all the time (int16 in PSRAM); switched on, recording stops and two grains with Hann windows (offset by
// half a grain, they sum to 1) play random 93 ms pieces of it; fades in and out over ~120 ms.
struct Freeze {
  static const int N = 16384, G = 4096;
  int16_t *buf = nullptr;
  int w = 0, oldest = 0, start[2] = {0, 0}, pos[2] = {0, G / 2};
  bool frozen = false;
  float env = 0;
  uint32_t rng = 12345;
  bool init() {
#ifdef ESP_PLATFORM
    buf = (int16_t *)heap_caps_calloc(N, sizeof(int16_t), MALLOC_CAP_SPIRAM);
#else
    buf = (int16_t *)calloc(N, sizeof(int16_t));  // host tests
#endif
    return buf != nullptr;
  }
  __attribute__((always_inline)) int pick() {
    rng = rng * 1664525u + 1013904223u;
    return (int)((rng >> 8) % (uint32_t)(N - G));
  }
  __attribute__((always_inline)) float process(float x, bool on) {
    if (!buf) return 0;
    if (!frozen) {
      float c = x > 3.9f ? 3.9f : x < -3.9f ? -3.9f : x;
      buf[w] = (int16_t)(c * 8000.0f);
      if (++w >= N) w = 0;
      if (!on) return 0;
      frozen = true;  // switched on: what is in the buffer now is the drone
      oldest = w;
      start[0] = pick();
      start[1] = pick();
      pos[0] = 0;
      pos[1] = G / 2;
    }
    env += ((on ? 1.0f : 0.0f) - env) * 0.00019f;  // ~120 ms
    float out = 0;
    for (int g = 0; g < 2; g++) {
      if (++pos[g] >= G) {
        pos[g] = 0;
        start[g] = pick();
      }
      int i = oldest + start[g] + pos[g];
      while (i >= N) i -= N;
      float s = fmSin2pi(pos[g] * (0.5f / G));
      out += buf[i] * (1.0f / 8000.0f) * s * s;  // Hann = sin^2
    }
    if (!on && env < 0.0005f) {
      frozen = false;
      env = 0;
    }
    return out * env;
  }
};

// ---------- Leslie: rotating horn (treble) and drum (bass) ----------
// Crossover ~800 Hz. Horn: Doppler (delay swinging +-0.45 ms) plus amplitude modulation and
// a weaker reflection from the opposite side; drum: mostly amplitude modulation. Speeds
// glide with inertia: the light horn spins up in ~1 s, the heavy drum takes ~4 s, which
// is the typical "ramping" sound when switching slow <-> fast.
struct Leslie {
  DelayLine horn;
  float lp1 = 0, lp2 = 0;
  float hornHz = 0.8f, drumHz = 0.65f;
  float hornPh = 0, drumPh = 0;
  // per-sample linear ramps of sin/cos for the block
  float hs = 0, hc = 1, ds = 0, dc = 1, hsStep = 0, hcStep = 0, dsStep = 0, dcStep = 0;
  float depth = 0.7f;
  bool init() { return horn.init(256); }

  // speed01: 0 slow (chorale) .. 1 fast (tremolo), may be in between
  void setBlock(int n, float speed01, float depth01) {
    depth = depth01;
    float blockSec = n / FS;
    float hornTarget = 0.8f + speed01 * (6.8f - 0.8f);
    float drumTarget = 0.65f + speed01 * (5.9f - 0.65f);
    float hornTau = hornTarget > hornHz ? 0.35f : 0.6f;  // seconds
    float drumTau = drumTarget > drumHz ? 1.5f : 2.0f;
    hornHz += (hornTarget - hornHz) * fmMin(blockSec / hornTau, 1.0f);
    drumHz += (drumTarget - drumHz) * fmMin(blockSec / drumTau, 1.0f);
    hornPh += hornHz * blockSec;
    if (hornPh >= 1) hornPh -= 1;
    drumPh += drumHz * blockSec;
    if (drumPh >= 1) drumPh -= 1;
    float hsEnd = fmSin2pi(hornPh), hcEnd = fmSin2pi(hornPh + 0.25f);
    float dsEnd = fmSin2pi(drumPh), dcEnd = fmSin2pi(drumPh + 0.25f);
    hsStep = (hsEnd - hs) / n;
    hcStep = (hcEnd - hc) / n;
    dsStep = (dsEnd - ds) / n;
    dcStep = (dcEnd - dc) / n;
  }

  float process(float x) {
    hs += hsStep; hc += hcStep; ds += dsStep; dc += dcStep;
    // crossover: two one-pole lowpasses (~800 Hz)
    lp1 += (x - lp1) * 0.107f;
    lp2 += (lp1 - lp2) * 0.107f;
    float lo = lp2, hi = x - lp2;
    horn.write(hi);
    float swing = 20.0f * depth;  // samples, ~0.45 ms
    float front = horn.read(40.0f + swing * hs) * (1.0f + 0.45f * depth * hc);
    float back = horn.read(40.0f - swing * hs) * (1.0f - 0.45f * depth * hc);
    float drum = lo * (1.0f + 0.3f * depth * dc);
    return 0.85f * front + 0.3f * back + drum;
  }
};

// ---------- formant ("vowel") filter ----------
// Three resonant bandpasses at the formants of a sung vowel (alto), morphing a - e - i - o - u.
// Coefficients only when the vowel moved; three TPT state-variable bandpasses per sample.
struct Formant {
  float ic1[3] = {0, 0, 0}, ic2[3] = {0, 0, 0};
  float a1[3], a2[3], a3[3], kgain[3];
  float lastVowel = -1;
  int lastVoice = -1;
  // voice 0 alto: 0 = a, 0.25 = e, 0.5 = i, 0.75 = o, 1 = u. voice 1 bass (a deep male voice, "Singing Monk"), ordered
  // dark to bright: 0 = u, 0.25 = o, 0.5 = a, 0.75 = e, 1 = i, so a hand going up sings "oo-oh-ah"
  void setBlock(float vowel, int voice = 0) {
    if (fabsf(vowel - lastVowel) < 0.002f && voice == lastVoice) return;
    lastVowel = vowel;
    lastVoice = voice;
    static const float FA[5][3] = {{800, 1150, 2800}, {400, 1600, 2700}, {350, 1700, 2700}, {450, 800, 2830}, {325, 700, 2530}};
    static const float BWA[5][3] = {{80, 90, 120}, {60, 80, 120}, {50, 100, 120}, {70, 80, 100}, {50, 60, 170}};
    static const float DBA[5][3] = {{0, -4, -20}, {0, -24, -30}, {0, -20, -30}, {0, -9, -16}, {0, -12, -30}};
    static const float FB[5][3] = {{350, 600, 2400}, {400, 750, 2400}, {600, 1040, 2250}, {400, 1620, 2400}, {250, 1750, 2600}};
    static const float BWB[5][3] = {{40, 80, 100}, {40, 80, 100}, {60, 70, 110}, {40, 80, 100}, {60, 90, 100}};
    static const float DBB[5][3] = {{0, -20, -32}, {0, -11, -21}, {0, -7, -9}, {0, -12, -9}, {0, -30, -16}};
    const float (*F)[3] = voice ? FB : FA, (*BW)[3] = voice ? BWB : BWA, (*DB)[3] = voice ? DBB : DBA;
    float p = fminf(fmaxf(vowel, 0.0f), 1.0f) * 4.0f;
    int i0 = (int)p;
    if (i0 > 3) i0 = 3;
    float t = p - i0;
    for (int b = 0; b < 3; b++) {
      float f = F[i0][b] + (F[i0 + 1][b] - F[i0][b]) * t;
      float bw = BW[i0][b] + (BW[i0 + 1][b] - BW[i0][b]) * t;
      float db = DB[i0][b] + (DB[i0 + 1][b] - DB[i0][b]) * t;
      float g = tanf(PI_F * f / FS), k = bw / f;
      a1[b] = 1.0f / (1.0f + g * (g + k));
      a2[b] = g * a1[b];
      a3[b] = g * a2[b];
      kgain[b] = k * powf(10.0f, db / 20.0f);  // band output peaks at 1/k: k normalises it
    }
  }
  inline IRAM_ATTR float process(float x) {
    float y = 0;
    for (int b = 0; b < 3; b++) {
      float v3 = x - ic2[b];
      float v1 = a1[b] * ic1[b] + a2[b] * v3;
      float v2 = ic2[b] + a2[b] * ic1[b] + a3[b] * v3;
      ic1[b] = 2.0f * v1 - ic1[b];
      ic2[b] = 2.0f * v2 - ic2[b];
      y += v1 * kgain[b];
    }
    return y;
  }
  void reset() {
    for (int b = 0; b < 3; b++) ic1[b] = ic2[b] = 0;
  }
};

// Three-band equalizer on the output: low shelf 180 Hz, bell 1 kHz, high shelf 4.5 kHz (gains in dB)
struct Biquad {
  float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
  inline __attribute__((always_inline)) float process(float x) {
    float y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return y;
  }
  void set(float nb0, float nb1, float nb2, float a0, float na1, float na2) {
    b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
  }
  void shelf(bool high, float hz, float db) {
    float A = powf(10.0f, db / 40.0f), w = 2 * PI_F * hz / FS, c = cosf(w), sq = 2 * sqrtf(A) * sinf(w) * 0.7071f;
    if (high) set(A * ((A + 1) + (A - 1) * c + sq), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sq),
                  (A + 1) - (A - 1) * c + sq, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sq);
    else set(A * ((A + 1) - (A - 1) * c + sq), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sq),
             (A + 1) + (A - 1) * c + sq, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sq);
  }
  void bell(float hz, float q, float db) {
    float A = powf(10.0f, db / 40.0f), w = 2 * PI_F * hz / FS, c = cosf(w), al = sinf(w) / (2 * q);
    set(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
  }
};

struct Eq3 {
  Biquad lo, mid, hi;
  float gLo = 99, gMid = 99, gHi = 99;
  void setBlock(float dbLo, float dbMid, float dbHi) {  // coefficients only when a gain moved
    if (dbLo != gLo) lo.shelf(false, 180.0f, gLo = dbLo);
    if (dbMid != gMid) mid.bell(1000.0f, 0.8f, gMid = dbMid);
    if (dbHi != gHi) hi.shelf(true, 4500.0f, gHi = dbHi);
  }
  inline __attribute__((always_inline)) float process(float x) {
    return hi.process(mid.process(lo.process(x)));
  }
};

}  // namespace fx
