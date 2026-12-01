// Host test (Mac) of fx::Formant (fx.h): its resonances sit at the vowel formants, the vowel morph moves
// them, and it stays stable. Run: tools/test_formant.sh
#include <cstdio>
#include <cmath>
#include "fx.h"

int fails = 0;
void check(bool ok, const char *what) {
  printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) fails++;
}
// gain of the filter for a sine of f Hz (after it settled)
float gainAt(float vowel, float f) {
  fx::Formant fm;
  fm.setBlock(vowel);
  double ph = 0, in = 0, out = 0;
  for (int i = 0; i < 44100 / 2; i++) {
    float x = sinf(2 * 3.14159265f * (float)ph);
    ph += f / 44100.0;
    if (ph >= 1) ph -= 1;
    float y = fm.process(x);
    if (i > 4410) { in += x * x; out += y * y; }
  }
  return sqrtf(out / in);
}
float peakBetween(float vowel, float lo, float hi) {
  float best = 0, bf = 0;
  for (float f = lo; f <= hi; f *= 1.01f) {
    float g = gainAt(vowel, f);
    if (g > best) { best = g; bf = f; }
  }
  return bf;
}
int main() {
  float a1 = peakBetween(0.0f, 500, 1000), a2 = peakBetween(0.0f, 1000, 1400);
  printf("      a: F1 %.0f Hz, F2 %.0f Hz\n", a1, a2);
  check(fabsf(a1 - 800) < 40 && fabsf(a2 - 1150) < 60, "vowel a: peaks at ~800 and ~1150 Hz");
  float i2 = peakBetween(0.5f, 1400, 2200);
  printf("      i: F2 %.0f Hz\n", i2);
  check(fabsf(i2 - 1700) < 80, "vowel i: second formant at ~1700 Hz");
  float u1 = peakBetween(1.0f, 200, 500);
  check(fabsf(u1 - 325) < 25, "vowel u: first formant at ~325 Hz");
  check(gainAt(0.0f, 800) > 4 * gainAt(0.0f, 2000), "a: much more at a formant than between them");
  check(gainAt(0.0f, 800) < 1.3f && gainAt(0.0f, 800) > 0.7f, "a: about unity gain at the first formant");
  float mid = peakBetween(0.125f, 400, 1000);  // between a (800) and e (400)
  check(mid > 450 && mid < 750, "half way a-e: first formant in between");
  fx::Formant fm;
  fm.setBlock(0.3f);
  bool finite = true;
  for (int i = 0; i < 44100; i++) {
    float y = fm.process(i % 100 < 50 ? 1.0f : -1.0f);
    if (!std::isfinite(y) || fabsf(y) > 20) finite = false;
  }
  check(finite, "square wave in: stays finite and bounded");
  printf(fails ? "%d FAILED\n" : "all passed\n", fails);
  return fails ? 1 : 0;
}
