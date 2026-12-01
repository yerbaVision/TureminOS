// Host test (Mac) of the key / scale / chord logic in sketches/synth_wifi/synth_wifi.ino.
// Run: tools/test_chords.sh (it cuts the "pitch mapping" section out of the sketch).
#define IRAM_ATTR
#include <cstdio>
#include <cstdint>
#include <cmath>
#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
enum { P_KEY, P_LO, P_SCALE, P_CHORD, P_TRANSP, P_COUNT };
volatile float params[P_COUNT];
const int8_t CHORDS[8][4] = {{0, 4, 7, -1}, {0, 3, 7, -1}, {0, 4, 7, 11}, {0, 3, 7, 10},
                             {0, 4, 7, 10}, {0, 5, 7, -1}, {0, 7, -1, -1}, {0, -1, -1, -1}};
int scaleRoot();
#include "pitch_section.inc"

int fails = 0;
void check(bool ok, const char *what) {
  printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) fails++;
}
bool chordIs(float note, int harm, int n, float a = 0, float b = 0, float c = 0) {
  float iv[3] = {0, 0, 0}, want[3] = {a, b, c};
  if (chordIntervals(note, harm, iv) != n) return false;
  for (int i = 0; i < n; i++) if (iv[i] != want[i]) return false;
  return true;
}

int main() {
  // Key: A minor pentatonic, although the lowest note is C2
  params[P_LO] = 36; params[P_KEY] = 10; params[P_SCALE] = 4;
  check(scaleRoot() == 9, "key A -> root 9");
  bool only = true;
  for (float x = 36; x < 72; x += 0.25f) {
    int pc = ((int)nearestScaleNote(x, 4, scaleRoot())) % 12;
    if (pc != 9 && pc != 0 && pc != 2 && pc != 4 && pc != 7) only = false;  // A C D E G
  }
  check(only, "A minor pentatonic: only A C D E G");
  params[P_KEY] = 0;
  check(scaleRoot() == 0, "key 0 -> lowest note's pitch class (C)");

  // Triads from the scale: A minor -> Am, C, Dm, Em, G; B is diminished
  params[P_KEY] = 10; params[P_SCALE] = 3;
  check(chordIs(57, 1, 2, 3, 7), "A in A minor: minor triad");
  check(chordIs(60, 1, 2, 4, 7), "C in A minor: major triad");
  check(chordIs(62, 1, 2, 3, 7), "D in A minor: minor triad");
  check(chordIs(67, 1, 2, 4, 7), "G in A minor: major triad");
  check(chordIs(59, 1, 2, 3, 6), "B in A minor: diminished triad");
  check(chordIs(57, 2, 3, 3, 7, 10), "A in A minor: minor seventh");
  check(chordIs(65, 2, 3, 4, 7, 11), "F in A minor: major seventh");
  // Pentatonic uses the chords of its 7-note scale
  params[P_SCALE] = 4;
  check(chordIs(64, 1, 2, 3, 7), "E in A minor pentatonic: minor triad");
  params[P_KEY] = 1; params[P_SCALE] = 5;
  check(chordIs(67, 2, 3, 4, 7, 10), "G in C major pentatonic: dominant seventh");
  // Without a scale, or fixed: the chord type
  params[P_SCALE] = 0; params[P_CHORD] = 1;
  check(chordIs(61.3f, 1, 2, 3, 7), "no scale: chord type minor");
  params[P_CHORD] = 4;
  check(chordIs(60, 1, 2, 4, 7), "no scale, triad: dom7 without the seventh");
  check(chordIs(60, 2, 3, 4, 7, 10), "no scale, seventh: dom7");
  params[P_SCALE] = 3; params[P_KEY] = 10; params[P_CHORD] = 6;
  check(chordIs(57, 3, 1, 7), "fixed type power chord inside a scale");
  params[P_CHORD] = 7;
  check(chordIs(57, 3, 0), "fixed type octaves: no extra notes");
  // Transpose moves notes, scale and key together: the chords stay the same kind
  params[P_SCALE] = 3; params[P_KEY] = 10; params[P_TRANSP] = 3;
  check(chordIs(57 + 3, 1, 2, 3, 7), "A minor transposed +3: the root still gets a minor triad");
  check(chordIs(60 + 3, 1, 2, 4, 7), "and its third degree a major one");
  params[P_TRANSP] = 0;
  printf(fails ? "%d FAILED\n" : "all passed\n", fails);
  return fails ? 1 : 0;
}
