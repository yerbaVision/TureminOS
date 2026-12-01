// Host test (Mac) for the MIDI clock code in sketches/synth_wifi/midi.ino: the "MIDI clock"
// section is included verbatim, ESP32 functions are stubbed, the transport is the audio task's.
// Run: tools/test_midi_clock.sh
#define IRAM_ATTR
#include <cstdio>
#include <cstdint>
#include <cmath>
#include <cstdarg>
#include <vector>
#include <random>
#include <algorithm>
using std::max;
enum { P_MIDI, P_MCLKOUT, P_MCLKIN, P_MBEATS, P_BPM, P_MIDITRS, P_MDIV, P_COUNT };
volatile float params[P_COUNT];
enum { MIDI_CLOCK = 0xF8, MIDI_START = 0xFA, MIDI_CONTINUE = 0xFB, MIDI_STOP = 0xFC };
struct Ev { double t; uint8_t type; };
std::vector<Ev> sent;
int64_t nowUs = 0;
void midiQueueEvent(uint8_t t, uint8_t, uint8_t) { sent.push_back({nowUs / 1e6, t}); }
typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(x)
#define portEXIT_CRITICAL(x)
int64_t esp_timer_get_time() { return nowUs; }
uint32_t millis() { return (uint32_t)(nowUs / 1000); }
void setParam(int i, float v) { params[i] = v; }
void printParam(int) {}
void emitf(const char *f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); printf("\n"); }
bool midiOutOn() { return params[P_MIDI] > 0.5f || params[P_MIDITRS] > 0.5f; }  // as in midi.ino (outside the section)
#include "clock_section.inc"

// --- the audio task's transport, as in synth_wifi.ino ---
const int BLOCK = 64; const float SAMPLE_RATE = 44100;
double beatPos = 0; double minStep = 1e9; int backJumps = 0;
void audioBlock() {
  float bpm = params[P_BPM];
  bool eighthBeats = params[P_MDIV] > 0.5f;
  double extQuarter;
  float extBpm = midiClockFollow(extQuarter);
  if (extBpm > 0) bpm = extBpm;
  double before = beatPos;
  if (extQuarter >= 0) {
    double pos = eighthBeats ? extQuarter * 2 : extQuarter;
    if (pos > beatPos || beatPos - pos > 0.5) beatPos = pos;
  } else {
    beatPos += (double)BLOCK * bpm / 60.0 / SAMPLE_RATE;
  }
  if (beatPos < before) backJumps++;
  double quarterPos = eighthBeats ? beatPos * 0.5 : beatPos;
  midiClockTick(quarterPos, eighthBeats);
}
const int64_t BLOCK_US = (int64_t)(1e6 * BLOCK / SAMPLE_RATE + 0.5);  // ~1451 us

int fails = 0;
void check(bool ok, const char *what) { printf("%s  %s\n", ok ? "PASS" : "FAIL", what); if (!ok) fails++; }

int main() {
  // ---------- 1) clock out, 120 bpm, 4/4 ----------
  params[P_MIDI] = 1; params[P_MBEATS] = 4; params[P_BPM] = 120; params[P_MDIV] = 0;
  for (int i = 0; i < 1000; i++) { nowUs += BLOCK_US; audioBlock(); }   // ~1.45 s running, clock off
  params[P_MCLKOUT] = 1;
  double onAt = nowUs / 1e6;
  while (nowUs / 1e6 < onAt + 10) { nowUs += BLOCK_US; audioBlock(); }
  int clocks = 0, starts = 0; double firstStart = -1; std::vector<double> ct;
  for (auto &e : sent) {
    if (e.type == MIDI_CLOCK) { clocks++; ct.push_back(e.t); }
    if (e.type == MIDI_START) { starts++; if (firstStart < 0) firstStart = e.t; }
  }
  double maxDev = 0;
  for (size_t i = 1; i < ct.size(); i++) maxDev = std::max(maxDev, fabs((ct[i] - ct[i - 1]) - 60.0 / 120 / 24));
  printf("   clocks in 10 s: %d (expected 480), starts %d, first start %.3f s after switching on, max tick jitter %.2f ms\n",
         clocks, starts, firstStart - onAt, maxDev * 1000);
  check(abs(clocks - 480) <= 1, "120 bpm -> 24 clocks per quarter (480 in 10 s)");
  check(starts == 1, "exactly one Start");
  // Start must sit on a bar line: beat position at the Start (4 beats per bar)
  double barPhase = fmod((firstStart) * 2.0, 4.0);  // 2 beats per second at 120 bpm; transport began at t=0
  printf("   Start at beat %.3f within the bar (0 or 4 = bar line)\n", barPhase);
  check(barPhase < 0.02 || barPhase > 3.98, "Start on a bar line");
  check(maxDev < 0.0015, "tick timing within one audio block (1.45 ms)");
  // the clock directly after Start
  bool clockAfterStart = false;
  for (size_t i = 0; i + 1 < sent.size(); i++) if (sent[i].type == MIDI_START) clockAfterStart = sent[i + 1].type == MIDI_CLOCK;
  check(clockAfterStart, "Start is followed by the clock of beat 1");
  // switching off sends Stop
  params[P_MCLKOUT] = 0; nowUs += BLOCK_US; audioBlock();
  check(sent.back().type == MIDI_STOP, "switching off sends Stop");

  // ---------- 2) clock in: 100 bpm from "Ableton" with +-1 ms USB jitter ----------
  sent.clear(); params[P_MCLKIN] = 1; params[P_MCLKOUT] = 1; params[P_BPM] = 120;
  std::mt19937 rng(1); std::uniform_real_distribution<double> jit(-1000, 1000);
  const double TICK = 60e6 / 100 / 24;  // 25 ms
  int64_t t0 = nowUs + 5000; long sentTicks = 0; bool startSent = false;
  double worstPhase = 0; float bpmAfter5 = 0; backJumps = 0;
  int64_t end = t0 + 8000000;
  while (nowUs < end) {
    nowUs += BLOCK_US;
    // deliver all clocks due (as midiTask would, ~1 ms late at most)
    while (true) {
      int64_t due = t0 + (int64_t)(sentTicks * TICK);
      if (!startSent && nowUs >= t0 - 1000) { midiClockIn(MIDI_START); startSent = true; }
      if (nowUs < due + 1000) break;  // not yet arrived
      int64_t keep = nowUs; nowUs = due + (int64_t)jit(rng) + 1000; midiClockIn(MIDI_CLOCK); nowUs = keep;
      sentTicks++;
    }
    audioBlock();
    double truePos = (nowUs - t0) / (TICK * 24);  // quarters since Start (first clock = beat 1 = 0)
    if (nowUs - t0 > 2000000) worstPhase = std::max(worstPhase, fabs(beatPos - truePos));
    if (!bpmAfter5 && nowUs - t0 > 5000000) bpmAfter5 = clkBpmNow;
    midiClockShowTempo();
  }
  int outWhileFollowing = 0;
  for (auto &e : sent)  // before the first external clock Turemin still clocks itself (correct)
    if (e.type == MIDI_CLOCK && e.t * 1e6 >= t0) outWhileFollowing++;
  printf("   followed tempo after 5 s: %.2f bpm (sent 100), shown bpm %.0f, worst position error %.3f beats, backward jumps %d\n",
         bpmAfter5, (float)params[P_BPM], worstPhase, backJumps);
  check(fabs(bpmAfter5 - 100) < 1.0, "tempo follows the external clock (+-1 bpm)");
  check(worstPhase < 0.06, "beat position locked to the external clock (< 0.06 beat)");
  check(params[P_BPM] == 100, "UI tempo shows the external tempo");
  check(outWhileFollowing == 0, "no clock echoed back while following");
  midiClockStatus();

  // ---------- 3) the external clock stops arriving ----------
  double posAtLoss = beatPos;
  for (int i = 0; i < 1400; i++) { nowUs += BLOCK_US; audioBlock(); }  // ~2 s without clocks
  double beatsIn2s = beatPos - posAtLoss;
  printf("   2 s after the clock stopped: %.2f beats advanced (100 bpm -> ~3.3)\n", beatsIn2s);
  check(clkBpmNow == 0 && fabs(beatsIn2s - 2 * 100 / 60.0) < 0.6, "falls back to the own transport at the last tempo");
  midiClockStatus();
  printf(fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
  return fails != 0;
}
