#pragma once
#include <cmath>
#include <cstdint>

// Turemin: fast exp2/log2 instead of powf/logf/expf in the per-sample voice loop (each libm call ~1-2 us on the S3).
// Polynomials on the mantissa, relative error ~1e-6 (pitch: < 0.01 cent).
namespace krfast {
inline float exp2(float x) {
  x = x < -126.f ? -126.f : x > 126.f ? 126.f : x;
  float fi = floorf(x), f = x - fi;
  float p = 1.f + f * (0.69314718f + f * (0.24022650f + f * (0.05550411f + f * (0.00961813f + f * (0.00133336f + f * 0.00015404f)))));
  union { float v; int32_t i; } u = {p};
  u.i += (int32_t)fi << 23;
  return u.v;
}
inline float log2(float x) {
  union { float v; int32_t i; } u = {x};
  float e = (float)(((u.i >> 23) & 0xff) - 128);
  u.i = (u.i & 0x007fffff) | 0x3f800000;  // mantissa m in [1, 2), log2(x) = e + 1 + log2(m) - 1
  float m = u.v, t = (m - 1.f) / (m + 1.f), t2 = t * t;
  return e + 1.f + 2.88539008f * t * (1.f + t2 * (0.33333333f + t2 * (0.2f + t2 * (0.14285714f + t2 * 0.11111111f))));
}
inline float exp(float x) { return exp2(x * 1.44269504f); }
inline float tan(float x) {  // 0 <= x < pi/2 (filter warping): odd series on [0, pi/4], tan(x) = 1 / tan(pi/2 - x) above
  bool flip = x > 0.78539816f;
  if (flip) x = 1.57079633f - x;
  float x2 = x * x;
  float t = x * (1.f + x2 * (0.33333333f + x2 * (0.13333334f + x2 * (0.05396825f + x2 * (0.02186949f + x2 * 0.00886323f)))));
  return flip ? 1.f / t : t;
}
inline float log(float x) { return log2(x) * 0.69314718f; }
}  // namespace krfast
