// Band-limited morphing wavetables (wave 20). Header-only (Arduino auto-prototypes).
//
// 4 banks x 8 frames, each frame stored as 11 mipmap levels of one 2048-sample cycle in
// PSRAM (2.9 MB). Level l keeps harmonics 1..1024>>l, so the level chosen for a pitch never
// has harmonics above ~0.45 x sample rate: no aliasing, even at the top of the range.
// Built at boot from spectra with an inverse FFT (~0.5 s).
//
// Playback: linear interpolation within a cycle, crossfade between two neighbouring frames
// (the morph position), level picked from the phase increment.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <esp_heap_caps.h>

namespace wt {

const int N = 2048;   // samples per cycle
const int LEVELS = 11;  // 1024, 512, ... 1 harmonics
const int FRAMES = 8;
const int BANKS = 4;
const float PI_F = 3.14159265f;

float *tables = nullptr;  // [bank][frame][level][N]
bool ready = false;

inline float *table(int bank, int frame, int level) {
  return tables + (((size_t)bank * FRAMES + frame) * LEVELS + level) * N;
}

// ---------- radix-2 complex FFT (in place, re/im arrays), inverse when inv ----------
inline void fft(float *re, float *im, int n, bool inv) {
  for (int i = 1, j = 0; i < n; i++) {
    int bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) {
      float t = re[i]; re[i] = re[j]; re[j] = t;
      t = im[i]; im[i] = im[j]; im[j] = t;
    }
  }
  for (int len = 2; len <= n; len <<= 1) {
    float ang = 2 * PI_F / len * (inv ? 1 : -1);
    float wr = cosf(ang), wi = sinf(ang);
    for (int i = 0; i < n; i += len) {
      float cr = 1, ci = 0;
      for (int k = 0; k < len / 2; k++) {
        int a = i + k, b = a + len / 2;
        float xr = re[b] * cr - im[b] * ci, xi = re[b] * ci + im[b] * cr;
        re[b] = re[a] - xr; im[b] = im[a] - xi;
        re[a] += xr; im[a] += xi;
        float t = cr * wr - ci * wi;
        ci = cr * wi + ci * wr;
        cr = t;
      }
    }
  }
}

// ---------- frame definitions ----------
// Sine-series amplitude of harmonic h (phase: sine), for the analytic banks
inline float pulseAmp(int h, float width) {  // pulse with duty "width"
  return 2.0f / (h * PI_F) * sinf(PI_F * h * width);
}

// Vowel formants (male voice, Hz) for the vocal bank: U O Å A Ä E I Y-ish
const float FORMANTS[FRAMES][3] = {
  {300, 870, 2240}, {450, 800, 2830}, {570, 840, 2410}, {730, 1090, 2440},
  {660, 1720, 2410}, {530, 1840, 2480}, {390, 1990, 2550}, {270, 2290, 3010}};

inline float formantGain(float f, const float *fm) {
  const float bw[3] = {80, 100, 120};
  const float level[3] = {1.0f, 0.7f, 0.35f};
  float g = 0;
  for (int i = 0; i < 3; i++) {
    float x = f / fm[i], q = fm[i] / bw[i];
    float d1 = 1 - x * x, d2 = x / q;
    g += level[i] / sqrtf(d1 * d1 + d2 * d2);
  }
  return g;
}

// Fills the spectrum (re/im, length N) of frame f of bank b
inline void frameSpectrum(int b, int f, float *re, float *im) {
  memset(re, 0, N * sizeof(float));
  memset(im, 0, N * sizeof(float));
  auto sineHarm = [&](int h, float a) {  // a * sin(2 pi h n / N)
    im[h] = -a * N / 2;
    im[N - h] = a * N / 2;
  };
  const int H = N / 2 - 1;
  if (b == 0) {  // Classic: sine, triangle, saw, square, pulse 30/20/12/6 %
    for (int h = 1; h <= H; h++) {
      float a = 0;
      switch (f) {
        case 0: a = h == 1 ? 1 : 0; break;
        case 1: a = (h & 1) ? 8 / (PI_F * PI_F) / (h * h) * (((h - 1) / 2) & 1 ? -1 : 1) : 0; break;
        case 2: a = 2 / PI_F / h * (h & 1 ? 1 : -1); break;
        case 3: a = (h & 1) ? 4 / PI_F / h : 0; break;
        case 4: a = pulseAmp(h, 0.30f); break;
        case 5: a = pulseAmp(h, 0.20f); break;
        case 6: a = pulseAmp(h, 0.12f); break;
        default: a = pulseAmp(h, 0.06f); break;
      }
      if (b == 0 && f >= 4) {  // pulse: cosine phase
        re[h] = a * N / 2;
        re[N - h] = a * N / 2;
      } else {
        sineHarm(h, a);
      }
    }
  } else if (b == 1) {  // Vocal: glottal source (-6 dB/oct) through vowel formants at 110 Hz
    for (int h = 1; h <= H; h++) {
      float fHz = 110.0f * h;
      if (fHz > 8000) break;
      sineHarm(h, formantGain(fHz, FORMANTS[f]) / h);
    }
  } else if (b == 2) {  // Harmonic: 1, 2, 3, 5, 8, 13, 24, 48 harmonics (organ -> buzz)
    const int count[FRAMES] = {1, 2, 3, 5, 8, 13, 24, 48};
    // Schroeder phases: same spectrum, far lower peaks than all-sine phases (louder at
    // the same peak, less limiter)
    for (int h = 1; h <= count[f]; h++) {
      float a = 1.0f / sqrtf((float)h), ph = PI_F * h * h / count[f];
      re[h] = re[N - h] = a * N / 2 * sinf(ph);
      im[h] = -a * N / 2 * cosf(ph);
      im[N - h] = -im[h];
    }
  } else {  // Sync: hard-synced saw, slave ratio 1 .. 4.5 (built in time, then analysed)
    float ratio = 1.0f + f * 0.5f;
    for (int n = 0; n < N; n++) {
      float t = (float)n / N * ratio;
      re[n] = 2 * (t - floorf(t)) - 1;
    }
    fft(re, im, N, false);
    re[0] = im[0] = 0;  // no DC
  }
}

// Builds all tables. Needs two N-float scratch buffers in fast RAM.
inline bool init() {
  size_t bytes = (size_t)BANKS * FRAMES * LEVELS * N * sizeof(float);
  tables = (float *)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
  float *specRe = (float *)malloc(N * sizeof(float)), *specIm = (float *)malloc(N * sizeof(float));
  float *re = (float *)malloc(N * sizeof(float)), *im = (float *)malloc(N * sizeof(float));
  if (!tables || !specRe || !specIm || !re || !im) {
    free(specRe); free(specIm); free(re); free(im);
    return false;
  }
  for (int b = 0; b < BANKS; b++) {
    for (int f = 0; f < FRAMES; f++) {
      frameSpectrum(b, f, specRe, specIm);
      float scale = 1;
      for (int l = 0; l < LEVELS; l++) {
        int keep = (N / 2) >> l;  // highest harmonic of this level (1024 .. 1)
        memcpy(re, specRe, N * sizeof(float));
        memcpy(im, specIm, N * sizeof(float));
        for (int k = keep + 1; k < N - keep; k++) re[k] = im[k] = 0;
        fft(re, im, N, true);
        if (l == 0) {  // same gain for every level, from the full-band cycle:
          // similar loudness across a morph (RMS 0.55), peaks at most 1.4 (thin pulses)
          float peak = 0, sq = 0;
          for (int n = 0; n < N; n++) {
            float v = re[n] / N;
            peak = fmaxf(peak, fabsf(v));
            sq += v * v;
          }
          float rms = sqrtf(sq / N);
          scale = peak > 0 ? fminf(0.55f / rms, 1.4f / peak) / N : 0;
        }
        float *dst = table(b, f, l);
        for (int n = 0; n < N; n++) dst[n] = re[n] * scale;
      }
    }
  }
  free(specRe); free(specIm); free(re); free(im);
  ready = true;
  return true;
}

// ---------- playback ----------
// Set once per block: bank and morph position (0..1 across the 8 frames)
int curBank = 0, curFrame = 0;
float curFrac = 0;

inline void prepare(int bank, float pos) {
  float x = fminf(fmaxf(pos, 0.0f), 1.0f) * (FRAMES - 1);
  curBank = bank < 0 ? 0 : bank >= BANKS ? BANKS - 1 : bank;
  curFrame = (int)x;
  if (curFrame >= FRAMES - 1) curFrame = FRAMES - 2;
  curFrac = x - curFrame;
}

// Mipmap level for a phase increment: fewest-harmonics-first so nothing passes ~0.45 fs
inline int levelFor(float dt) {
  int l = 0;
  float h = N / 2;
  while (h * dt > 0.45f && l < LEVELS - 1) {
    h *= 0.5f;
    l++;
  }
  return l;
}

inline float sample(float ph, float dt) {
  if (!ready) return 0;
  int l = levelFor(dt);
  const float *a = table(curBank, curFrame, l), *b = table(curBank, curFrame + 1, l);
  float idx = ph * N;
  int i0 = (int)idx;
  if (i0 >= N) i0 = N - 1;
  int i1 = (i0 + 1) & (N - 1);
  float fr = idx - i0;
  float va = a[i0] + fr * (a[i1] - a[i0]);
  float vb = b[i0] + fr * (b[i1] - b[i0]);
  return va + curFrac * (vb - va);
}

}  // namespace wt
