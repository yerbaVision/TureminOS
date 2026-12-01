// Host test of the TCA9555 quadrature decoder (knobs.ino): detents both ways, missed steps, bounce, switches.
#include <cstdio>
#include <cstdlib>
#include <cstdint>
const int TCA_DIR = 1, KNOB_STEPS = 4;
#include "quad_section.inc"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL %s\n", msg); fails++; } } while (0)

// AB sequence of one clockwise detent starting and ending at 11 (both open): 11 -> 01 -> 00 -> 10 -> 11
static const uint8_t CW[4] = {1, 0, 2, 3}, CCW[4] = {2, 0, 1, 3};

int run(int enc, const uint8_t *seq, int n, uint8_t p1 = 0x0F) {
  int total = 0;
  for (int i = 0; i < n; i++) {
    uint8_t p0 = (tcaLastAB & ~(3 << (2 * enc))) | (seq[i] << (2 * enc));
    int d[4];
    uint8_t down;
    tcaDecode(p0, p1, d, down);
    total += d[enc];
  }
  return total;
}

int main() {
  tcaLastAB = 0xFF;  // all at rest (11)
  CHECK(run(0, CW, 4) == 1, "one detent clockwise = +1");
  CHECK(run(0, CCW, 4) == -1, "one detent back = -1");
  uint8_t three[12];
  for (int i = 0; i < 12; i++) three[i] = CW[i % 4];
  CHECK(run(2, three, 12) == 3, "three detents on encoder 3");
  const uint8_t missed[3] = {1, 2, 3};  // 00 never seen (read too late): 3 of 4 steps still count
  CHECK(run(1, missed, 3) == 1, "missed step still one detent");
  const uint8_t bounce[6] = {1, 3, 1, 3, 1, 3};  // contact bounce at the start: no detent
  CHECK(run(3, bounce, 6) == 0, "bounce counts nothing");
  int d[4];
  uint8_t down;
  tcaDecode(tcaLastAB, 0x0F & ~0x04, d, down);  // switch 3 pressed (low)
  CHECK(down == 0x04, "switch 3 held");
  int other = run(0, CW, 4) + run(1, CW, 4);
  CHECK(other == 2, "encoders independent");
  printf(fails ? "%d FAILED\n" : "knob quadrature: all ok\n", fails);
  return fails ? 1 : 0;
}
