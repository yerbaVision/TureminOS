// Host test (Mac) of sketches/synth_wifi/mod.ino: keep mode with pickup (soft takeover), zones,
// back-to-base mode. Run: tools/test_mod_pickup.sh
#include <cstdio>
#include <cstdint>
#include <cmath>
#include <cstdarg>
#include <cstring>
#include <algorithm>
using std::max;
using std::min;
#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
enum { P_VOL, P_DRIVE, P_CUT, P_RES, P_RMIX, P_DMIX, P_VIBD, P_SUB1, P_BPM, P_HUEBRI, P_GLIDE, P_DECAY, P_WTPOS,
       P_LSPEED, P_FLRATE, P_FLDEPTH, P_DRDENS, P_DRSWING, P_DRTONE, P_DRFILL, P_DRSTUT, P_PW, P_NOISE, P_THBRI, P_FVOWEL, P_S2CURVE, P_S2CURVE2, P_S2CURVE3, P_DRUMS, P_DRMODE, P_DRLEFT, P_S2ON, P_S2NEAR, P_S2FAR, P_S2INV, P_S2REST, P_S2FADE, P_S2CC,
       P_S2TGT, P_S2TGT2, P_S2TGT3, P_S2MIN, P_S2MIN2, P_S2MIN3, P_S2MAX, P_S2MAX2, P_S2MAX3,
       P_S2START, P_S2START2, P_S2START3, P_PLHARM, P_PLTIMB, P_PLMORPH, P_CHORDAMT, P_TENSION, P_SHRATE, P_RMFREQ, P_WHPOS, P_COUNT };
struct ParamDef { const char *key; float def, min, max; };
ParamDef PARAM_DEFS[P_COUNT];
volatile float params[P_COUNT];
uint32_t nowMs = 0;
uint32_t millis() { return nowMs; }
void setParam(int i, float v) { if (std::isfinite(v)) params[i] = constrain(v, PARAM_DEFS[i].min, PARAM_DEFS[i].max); }
void printParam(int) {}
bool pickupLine = false;
void emitf(const char *f, ...) { char b[200]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); if (strstr(b, "pickup")) pickupLine = true; }
void emit(const char *) {}
int ccSent = 0;
void midiUpdateCC(int, int, float) { ccSent++; }
void oscSensor2(bool, float) {}
volatile float s2Dist = 0;
const uint16_t NO_RANGE = 0xFFFF, MIN_MM = 30;
float handCurve(float x, int shape, float p) {  // as in synth_wifi.ino
  if (shape == 1) return powf(x, p);
  if (shape == 2) return 1.0f - powf(1.0f - x, p);
  return x;
}
bool gameOwnsHands() { return false; }  // games, duo: not part of this test
void gameSensor(int, uint16_t, uint8_t) {}
bool duoOn() { return false; }
void duoSensor(uint16_t, uint8_t) {}
void duoIdle() {}
#include "mod.ino"

int fails = 0;
void check(bool ok, const char *what) { printf("%s  %s\n", ok ? "PASS" : "FAIL", what); if (!ok) fails++; }
void reading(uint16_t mm) { nowMs += 50; pickupLine = false; handleSensor2(mm, 0); }
void at(uint16_t mm) { for (int i = 0; i < 6; i++) reading(mm); }  // debounce (2) + smoothing settles
void gone() { reading(NO_RANGE); reading(NO_RANGE); reading(NO_RANGE); }
float xOf(uint16_t mm) { return 1.0f - (mm - 40) / 360.0f; }  // near 40, far 400, s2inv 0

int main() {
  for (int i = 0; i < P_COUNT; i++) PARAM_DEFS[i] = {"", 0, 0, 1};
  PARAM_DEFS[P_CUT] = {"cut", 12000, 100, 12000};
  PARAM_DEFS[P_S2NEAR] = {"", 40, 20, 300}; PARAM_DEFS[P_S2FAR] = {"", 400, 100, 1200};
  PARAM_DEFS[P_S2FADE] = {"", 0, 0, 3000}; PARAM_DEFS[P_S2TGT] = {"", 0, 0, 16};
  PARAM_DEFS[P_S2TGT2] = {"", 0, 0, 16}; PARAM_DEFS[P_S2TGT3] = {"", 0, 0, 16}; PARAM_DEFS[P_S2CC] = {"", 0, 0, 127};
  params[P_S2ON] = 1; params[P_S2NEAR] = 40; params[P_S2FAR] = 400; params[P_S2REST] = 0;  // keep
  params[P_S2TGT] = 5; params[P_S2MIN] = 0; params[P_S2MAX] = 1;  // slot 1: reverb mix 0..1
  params[P_S2CC] = 1; params[P_RMIX] = 0.2f;

  at(220);  // x = 0.5
  check(fabsf(params[P_RMIX] - 0.5f) < 0.02f, "hand in the middle: reverb follows (0.5)");
  gone();
  check(fabsf(params[P_RMIX] - 0.5f) < 0.02f && s2HeldDist >= 0, "keep: hand gone, value and bar position stay");
  int cc0 = ccSent;
  at(380);  // far end, x ~ 0.06: below the kept 0.5
  check(fabsf(params[P_RMIX] - 0.5f) < 0.02f && s2Pickup && pickupLine, "hand back elsewhere: no jump, pickup shown");
  at(300); at(250);
  check(fabsf(params[P_RMIX] - 0.5f) < 0.02f && s2Pickup, "moving towards it: still waiting");
  check(ccSent == cc0, "no MIDI CC while waiting");
  at(222);  // reaches x ~ 0.5
  check(!s2Pickup && fabsf(params[P_RMIX] - xOf(222)) < 0.02f, "reaches the kept position: picked up, follows");
  at(150);
  check(fabsf(params[P_RMIX] - xOf(150)) < 0.02f, "then follows normally");
  float kept = params[P_RMIX];
  gone();
  at(60);  // comes back above (x ~ 0.94 > kept)
  check(s2Pickup && fabsf(params[P_RMIX] - kept) < 0.02f, "back from the other side: waiting again");
  at(200);  // passes the kept position (x 0.56 < kept 0.69) without hitting it exactly
  check(!s2Pickup && fabsf(params[P_RMIX] - xOf(200)) < 0.02f, "passing the position also picks up");
  gone(); at(380); gone();  // left again during pickup
  at(60);
  check(s2Pickup && pickupSide == 1, "left during pickup: next visit starts a new pickup (from the other side)");
  at(120);  // x 0.78 > kept 0.56 still above
  check(s2Pickup, "still above: waiting");

  // zone: slot 2 (echo mix) only from 60 %
  modRelease(); params[P_S2TGT2] = 6; params[P_S2MIN2] = 0; params[P_S2MAX2] = 1; params[P_S2START2] = 0.6f; params[P_DMIX] = 0;
  at(250);  // x 0.42 < 0.6
  check(modFrac[1] == -2 && params[P_DMIX] == 0, "zone: below 60 % the second target waits (shown 'from 60%')");
  at(60);   // x 0.94
  check(modFrac[1] > 0.5f && params[P_DMIX] > 0.5f, "zone: above 60 % it moves");

  // back to base: no pickup
  gone(); params[P_S2REST] = 1; modRelease(); params[P_RMIX] = 0.2f;
  at(220); gone();
  check(fabsf(params[P_RMIX] - 0.2f) < 0.02f && s2HeldDist < 0, "back-to-base mode: value returns, nothing kept");
  at(380);
  check(!s2Pickup && fabsf(params[P_RMIX] - xOf(380)) < 0.02f, "back-to-base mode: follows at once");

  // Response curves per target
  gone(); modRelease(); params[P_S2REST] = 1; params[P_S2TGT] = 1; params[P_S2TGT2] = 5; params[P_S2START2] = 0;
  params[P_S2MIN2] = 0; params[P_S2MAX2] = 1; params[P_VOL] = 0; params[P_RMIX] = 0;
  params[P_S2CURVE] = 1; params[P_S2CURVE2] = 0;  // volume: slow start, reverb: linear
  at(220);  // x = 0.5
  check(fabsf(params[P_VOL] - 0.125f) < 0.02f && fabsf(params[P_RMIX] - 0.5f) < 0.02f, "slow start: half way up is only 12 % (linear target next to it: 50 %)");
  at(112);  // x = 0.8
  check(fabsf(params[P_VOL] - 0.512f) < 0.03f, "slow start: at 80 % it is half");
  at(40);
  check(params[P_VOL] > 0.97f, "slow start: the top is still the full value");
  params[P_S2CURVE] = 2;
  at(220);
  check(fabsf(params[P_VOL] - 0.875f) < 0.02f, "fast start: half way up is already 88 %");
  params[P_S2CURVE] = 1; params[P_S2MIN] = 1; params[P_S2MAX] = 0;  // inverted range
  at(220);
  check(fabsf(params[P_VOL] - 0.875f) < 0.02f, "curve also works on an inverted range");
  gone(); modRelease(); params[P_S2CURVE] = 0; params[P_S2MIN] = 0; params[P_S2MAX] = 1; params[P_S2TGT2] = 0;

  // Drums' own left-hand setting: holds for any preset while the drums are on
  gone(); modRelease();
  params[P_S2REST] = 1; params[P_S2TGT] = 5; params[P_S2TGT2] = 0; params[P_RMIX] = 0.2f;  // preset: reverb, back to base
  params[P_DRUMS] = 1; params[P_DRMODE] = 0; params[P_DRLEFT] = 0; params[P_DRDENS] = 0.7f;
  at(220);
  check(fabsf(params[P_RMIX] - 0.5f) < 0.02f && fabsf(params[P_DRDENS] - 0.7f) < 0.01f, "auto + loop mode: the preset's target, drums untouched");
  gone();
  params[P_DRMODE] = 1;  // a solo mode
  at(220);
  check(fabsf(params[P_DRDENS] - 0.5f) < 0.02f && fabsf(params[P_RMIX] - 0.2f) < 0.02f, "auto + solo mode: density, the preset's target rests");
  check(slotTargetIndex(0) == 17 && slotTargetIndex(1) == 0, "display sees 'Drum density' as the only target");
  gone();
  check(fabsf(params[P_DRDENS] - 0.5f) < 0.02f && s2HeldDist >= 0, "density stays when the hand leaves (although the preset says back to base)");
  at(60);
  check(s2Pickup && fabsf(params[P_DRDENS] - 0.5f) < 0.02f, "and is picked up without a jump");
  gone(); modRelease(); params[P_DRMODE] = 3; params[P_DRDENS] = 0.3f;
  at(100);
  check(params[P_DRFILL] > 0.5f && fabsf(params[P_DRDENS] - 0.3f) < 0.01f, "auto + layers: fill (the pitch hand is the density there)");
  gone(); modRelease(); params[P_DRMODE] = 2; params[P_DRTONE] = 1;
  at(220);
  check(fabsf(params[P_DRTONE] - 0.5f) < 0.02f, "auto + air drums: tone");
  gone(); modRelease();
  params[P_DRMODE] = 0; params[P_DRLEFT] = 7;  // density + fill at the top, also in loop mode
  at(220);
  check(fabsf(params[P_DRDENS] - 0.5f) < 0.02f && params[P_DRFILL] < 0.5f, "density + fill: middle = density only");
  at(45);  // x ~ 0.99
  check(params[P_DRFILL] > 0.5f && params[P_DRDENS] > 0.9f, "at the very top the fill plays");
  gone();
  check(params[P_DRFILL] < 0.5f && params[P_DRDENS] > 0.9f, "hand gone: fill stops, density stays");
  modRelease(); params[P_DRLEFT] = 6;
  at(100);
  check(params[P_DRSTUT] > 0.5f, "stutter while the hand is in the upper half");
  at(300);
  check(params[P_DRSTUT] < 0.5f, "and off below");
  gone(); modRelease(); params[P_DRLEFT] = 1; params[P_DRMODE] = 1; params[P_RMIX] = 0.2f;
  at(220);
  check(fabsf(params[P_RMIX] - 0.5f) < 0.02f, "'preset targets': never taken over, even in a solo mode");
  gone(); modRelease(); params[P_DRUMS] = 0; params[P_DRLEFT] = 2; params[P_RMIX] = 0.2f; params[P_DRDENS] = 0.7f;
  at(220);
  check(fabsf(params[P_RMIX] - 0.5f) < 0.02f && fabsf(params[P_DRDENS] - 0.7f) < 0.01f, "drums off: the preset's targets as always");
  printf(fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
  return fails != 0;
}
