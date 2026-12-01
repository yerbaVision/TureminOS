// Tonewheel organ (wave 21): 9 drawbars, percussion, key click. Header-only.
//
// Drawbars 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1' = harmonics 0.5 1.5 1 2 3 4 5 6 8.
// Each drawbar step is ~3 dB (8 = full, 0 = off). Like a real tonewheel generator, partials
// above ~5.9 kHz fold back an octave (the top wheels repeat), so nothing aliases.
// Percussion (B3 style): 2nd or 3rd harmonic with a fast or slow decay, struck when a note
// starts. Key click: a few ms of filtered noise at the start.
#pragma once
#include <math.h>
#include <stdint.h>

namespace organ {

const float FS = 44100.0f;
const float RATIOS[9] = {0.5f, 1.5f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 8.0f};
const int TABLE = 1024;
float sine[TABLE + 1];  // one cycle + guard point for interpolation

inline void initTable() {
  for (int i = 0; i <= TABLE; i++) sine[i] = sinf(2.0f * 3.14159265f * i / TABLE);
}

#ifndef IRAM_ATTR
#define IRAM_ATTR
#endif
static inline IRAM_ATTR float sinLerp(float ph) {  // ph in [0, 1)
  float x = ph * TABLE;
  int i = (int)x;
  float f = x - i;
  return sine[i] + f * (sine[i + 1] - sine[i]);
}

struct Organ {
  float ph[9] = {0};
  float inc[9] = {0}, amp[9] = {0};
  float gain = 0;
  int percIdx = 3;  // drawbar index whose phase the percussion uses (3 = 4' = 2nd harmonic)
  float percEnv = 0, percCoef = 0.999f, percLevel = 0;
  float clickEnv = 0, clickLp = 0, clickLevel = 0;
  uint32_t rng = 22222;

  // Per block: drawbars 0..8, perc 0 off / 1 second / 2 third, fast decay, click 0..1
  void setBlock(const float *db, int perc, bool fast, float click, float dt) {
    float sumA = 0, sumSq = 0;
    for (int i = 0; i < 9; i++) {
      float d = RATIOS[i] * dt;
      while (d * FS > 5900.0f) d *= 0.5f;  // foldback like the top tonewheels
      inc[i] = d;
      float lvl = db[i] < 0.5f ? 0.0f : powf(10.0f, (db[i] - 8.0f) * 3.0f / 20.0f);
      amp[i] = lvl;
      sumA += lvl;
      sumSq += lvl * lvl;
    }
    // Similar loudness for any registration (RMS ~0.45), peaks limited
    float rms = sqrtf(sumSq * 0.5f);
    gain = sumA > 0 ? fminf(0.45f / rms, 1.5f / sumA) : 0;
    percIdx = perc == 2 ? 4 : 3;
    // like a B3: percussion is prominent and the drawbars drop ~3 dB while it is on
    percLevel = perc ? 0.9f : 0.0f;
    if (perc) gain *= 0.7f;
    percCoef = expf(-1.0f / ((fast ? 0.2f : 1.0f) * FS / 4.6f));  // to -40 dB in 0.2 / 1 s
    clickLevel = click * 0.35f;
  }

  void strike() {  // a new note starts
    percEnv = 1.0f;
    clickEnv = 1.0f;
  }

  float process() {
    float s = 0;
    for (int i = 0; i < 9; i++) {
      if (amp[i] > 0) s += amp[i] * sinLerp(ph[i]);
      ph[i] += inc[i];
      if (ph[i] >= 1.0f) ph[i] -= 1.0f;
    }
    s *= gain;
    if (percLevel > 0 && percEnv > 0.0005f) {
      s += percLevel * percEnv * sinLerp(ph[percIdx]);
      percEnv *= percCoef;
    }
    if (clickLevel > 0 && clickEnv > 0.001f) {
      rng = rng * 1664525u + 1013904223u;
      float noise = (int32_t)rng * (1.0f / 2147483648.0f);
      clickLp += (noise - clickLp) * 0.45f;  // ~4 kHz
      s += clickLp * clickEnv * clickLevel;
      clickEnv *= 0.987f;  // -20 dB after ~4 ms: a tick, not a burst
    }
    return s;
  }
};

}  // namespace organ
