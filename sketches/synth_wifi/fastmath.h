// Small math helpers for the audio task (#29). The library functions (powf, expf, tanf, floor, fminf …) live in flash:
// called once per block from the audio task (in RAM) each one cost 20-40 us, because its code first has to be loaded
// into the cache (measured 2026-11-11: drum tone expf + powf alone 82 us per block). These are always inlined.
#pragma once
#include <stdint.h>
#include <string.h>

#define FM_INLINE static inline __attribute__((always_inline))

FM_INLINE float fmMin(float a, float b) { return a < b ? a : b; }
FM_INLINE float fmMax(float a, float b) { return a > b ? a : b; }

// floor() of a double as a whole number (transport positions)
FM_INLINE long fmFloor(double x) {
  long i = (long)x;
  return x < (double)i ? i - 1 : i;
}

// 2^x, relative error < 2e-7 (0.0003 cent): Taylor series around the middle of [0, 1), exponent put in directly
FM_INLINE float fmExp2(float x) {
  if (x < -126.0f) return 0.0f;
  if (x > 127.0f) x = 127.0f;
  int32_t n = (int32_t)x;
  if (x < (float)n) n--;
  float g = x - (float)n - 0.5f;
  float p = 1.0f + g * (0.69314718f + g * (0.24022651f + g * (0.05550411f + g * (0.00961813f + g * (0.00133336f + g * 0.00015404f)))));
  p *= 1.41421356f;
  int32_t bits;
  memcpy(&bits, &p, 4);
  bits += n << 23;
  memcpy(&p, &bits, 4);
  return p;
}

// tan(x) for 0 <= x < 1.4 (filter coefficients up to ~19 kHz), relative error < 5e-5: tan of the half angle as a
// series, then the double-angle formula
FM_INLINE float fmTan(float x) {
  float y = 0.5f * x, y2 = y * y;
  float t = y * (1.0f + y2 * (0.33333333f + y2 * (0.13333333f + y2 * (0.05396825f + y2 * (0.02186949f + y2 * 0.00886323f)))));
  return 2.0f * t / (1.0f - t * t);
}

// sin(2 pi ph) for any ph (LFO phases, once per block), absolute error < 1e-6
FM_INLINE float fmSin2pi(float ph) {
  ph -= (float)(int32_t)ph;
  if (ph < 0) ph += 1.0f;
  float x = ph < 0.5f ? ph : ph - 1.0f;            // -0.5 .. 0.5
  if (x > 0.25f) x = 0.5f - x;                     // fold to -0.25 .. 0.25 (sin symmetric around 0.25)
  else if (x < -0.25f) x = -0.5f - x;
  float t = 6.28318531f * x, t2 = t * t;
  return t * (1.0f + t2 * (-0.16666667f + t2 * (0.00833333f + t2 * (-0.00019841f + t2 * (2.7557e-6f + t2 * -2.5052e-8f)))));
}
