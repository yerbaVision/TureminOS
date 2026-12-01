// Host test (Mac) of sketches/synth_wifi/drums.h: patterns, sections, density, fill, stutter,
// swing, air drums, zones, and that the kit stays within range. Run: tools/test_drums.sh
#include <cstdio>
#include <cmath>
#include "drums.h"
using namespace drums;

int fails = 0;
int *H = nullptr;
void check(bool ok, const char *what) {
  printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok && H) printf("      hits K%d S%d H%d O%d C%d P%d\n", H[0], H[1], H[2], H[3], H[4], H[5]);
  if (!ok) fails++;
}

// Runs bars of the sequencer at 120 BPM; counts hits per drum per bar
struct Run {
  Kit kit;
  Sequencer seq;
  Config c;
  double pos = 0;
  int hits[NUM_DRUMS] = {0};
  float peak = 0;
  Run() { kit.setKit(0); c.on = true; H = hits; }
  long gstep = 0;  // 16th steps played so far (exact, so a bar ends exactly on its line)
  void bars(double n) {
    const int BLOCK = 64;
    const float stepLen = FS * 15.0f / 120.0f;  // samples per 16th at 120 BPM
    for (int d = 0; d < NUM_DRUMS; d++) hits[d] = 0;
    for (long end = gstep + lround(n * 16); gstep < end; gstep++) {
      for (int sub = 0; sub * BLOCK < stepLen; sub++) {
        seq.lastHits = 0;
        seq.block(kit, c, (gstep + sub * BLOCK / stepLen) / 4.0 + 1e-9, (int32_t)stepLen, BLOCK);
        for (int d = 0; d < NUM_DRUMS; d++) if (seq.lastHits & (1u << d)) hits[d]++;
        for (int i = 0; i < BLOCK; i++) { float y = fabsf(kit.process()); if (y > peak) peak = y; }
      }
    }
  }
};

int main() {
  { // House verse at default density 0.7: 4 kicks, 2 claps, 8 hats, no open hat
    Run r; r.c.style = 0; r.c.section = SEC_VERSE; r.bars(1);
    check(r.hits[KICK] == 4 && r.hits[CLAP] == 2 && r.hits[CHH] == 8 && r.hits[OHH] == 0, "house verse: 4 kicks, 2 claps, 8 hats");
    check(r.peak < 2.5f && r.peak > 0.5f, "kit level in range");
  }
  { // Density brings tracks in
    Run r; r.c.style = 3; r.c.section = SEC_CHORUS;
    r.c.density = 0.1f; r.bars(1);
    check(r.hits[KICK] == 3 && r.hits[SNARE] == 0 && r.hits[CHH] == 0, "density 0.1: kick only");
    r.c.density = 0.3f; r.bars(1);
    check(r.hits[SNARE] == 2 && r.hits[CHH] == 0, "density 0.3: + snare");
    r.c.density = 0.5f; r.bars(1);
    check(r.hits[CHH] == 8 && r.hits[OHH] == 0, "density 0.5: + hats");
    r.c.density = 0.7f; r.bars(1);
    check(r.hits[OHH] == 1 && r.hits[PERC] == 1, "density 0.7 chorus: + open hat and perc");
    r.c.density = 1.0f; r.bars(1);
    check(r.hits[KICK] == 5 && r.hits[SNARE] == 4, "density 1: extra kicks and ghost snares");
  }
  { // Intro has no backbeat; section changes only on the bar line
    Run r; r.c.style = 2; r.c.section = SEC_INTRO; r.c.density = 1; r.bars(1);
    check(r.hits[SNARE] == 0 && r.hits[KICK] == 3 && r.hits[CHH] > 0, "intro: kick and hats, no snare");
    r.bars(0.5); r.c.section = SEC_VERSE; r.bars(0.5);
    check(r.hits[SNARE] == 0 && r.seq.section == SEC_INTRO, "section waits for the bar line");
    r.bars(1);
    check(r.hits[SNARE] >= 2 && r.seq.section == SEC_VERSE, "then the verse plays");
  }
  { // Ending: a bar of fill, one last hit, silence
    Run r; r.c.section = SEC_VERSE; r.bars(1); r.c.section = SEC_ENDING; r.bars(1);
    check(r.hits[SNARE] == 11 && r.hits[CHH] == 0, "ending: a bar of fill");
    r.bars(1);
    check(r.hits[KICK] == 1 && r.hits[OHH] == 1 && r.hits[SNARE] == 0, "ending: one last hit");
    r.bars(1);
    check(r.hits[KICK] + r.hits[SNARE] + r.hits[CHH] + r.hits[OHH] == 0, "ending: then silence");
    r.c.section = SEC_VERSE; r.bars(1);
    check(r.hits[KICK] == 4, "and back in with the next section");
  }
  { // Fill, one-shot fill, stutter
    Run r; r.bars(1); r.c.fill = true; r.bars(1);
    check(r.hits[SNARE] == 11 && r.hits[CLAP] == 0, "fill replaces the groove");
    r.c.fill = false; r.bars(0.5); r.seq.fillOnce = true; r.bars(0.5);
    check(r.hits[SNARE] == 7, "one-shot fill plays to the bar line");
    r.bars(1);
    check(r.hits[SNARE] == 0 && !r.seq.fillOnce, "and ends there");
    r.c.stutter = true; r.bars(1);   // started at step 0: repeats steps 14, 15
    check(r.hits[KICK] == 0 && r.hits[CHH] == 8, "stutter repeats one eighth note");
    r.c.stutter = false; r.bars(1);
    check(r.hits[KICK] == 4, "groove returns after the stutter");
  }
  { // Swing only moves the off-beat steps, nothing is lost
    Run a, b; a.c.style = b.c.style = 1; b.c.swing = 1; a.bars(2); b.bars(2);
    bool same = true;
    for (int d = 0; d < NUM_DRUMS; d++) if (a.hits[d] != b.hits[d]) same = false;
    check(same, "swing: same hits as straight");
  }
  { // Off: nothing plays; on again: starts with the wanted section
    Run r; r.c.on = false; r.bars(1);
    check(r.hits[KICK] == 0 && r.seq.beatStep == -1, "off: silent");
    r.c.on = true; r.c.section = SEC_CHORUS; r.bars(1);
    check(r.seq.section == SEC_CHORUS && r.hits[KICK] >= 3, "on: plays the chosen section at once");
  }
  { // Air drums: a hover does nothing, a quick dip is one hit, harder when faster
    AirDrum a; float v = 0; int n = 0;
    float hoverMm[] = {300, 304, 297, 302, 299, 305, 298};
    for (float mm : hoverMm) if (a.feed(true, mm, 0.8f, v) >= 0) n++;
    check(n == 0 && a.zone == CHH, "hover high: no hit, hat zone");
    int d = a.feed(true, 262, 0.7f, v);
    float soft = v;
    check(d == CHH, "quick dip: hat");
    check(a.feed(true, 230, 0.6f, v) < 0, "still moving down: no second hit");
    a.feed(true, 232, 0.6f, v); a.feed(true, 300, 0.8f, v); a.feed(true, 301, 0.8f, v);
    d = a.feed(true, 215, 0.55f, v);
    check(d == CHH && v > soft, "faster dip: harder hit, drum of the zone it started in");
    AirDrum k;
    k.feed(true, 100, 0.1f, v); k.feed(true, 101, 0.1f, v);
    check(k.feed(true, 70, 0.05f, v) == KICK, "low zone: kick");
    AirDrum s;
    s.feed(true, 200, 0.5f, v); s.feed(true, 201, 0.5f, v);
    check(s.feed(true, 170, 0.42f, v) == SNARE, "middle zone: snare");
    check(s.feed(false, 0, 0, v) < 0 && s.zone == -1, "hand gone: no hit");
    s.feed(true, 120, 0.2f, v);
    check(s.feed(true, 60, 0.05f, v) < 0, "arriving hand does not hit");
  }
  { // Zones with hysteresis
    ZonePicker z;
    check(z.pick(0.05f, 4) == 0 && z.pick(0.40f, 4) == 1 && z.pick(0.9f, 4) == 3, "four height zones");
    ZonePicker h; h.pick(0.20f, 4);
    check(h.pick(0.26f, 4) == 0, "just over the border: stays");
    check(h.pick(0.30f, 4) == 1, "clearly inside the next zone: switches");
    check(h.pick(0.24f, 4) == 1 && h.pick(0.20f, 4) == 0, "same on the way back");
  }
  { // Every kit and every drum: finite, limited level, rings out
    bool ok = true;
    for (int kit = 0; kit < NUM_KITS; kit++) {
      Kit k; k.setKit(kit);
      for (int d = 0; d < NUM_DRUMS; d++) k.hit(d, 1, d == OHH);
      float peak = 0, last = 0;
      for (int i = 0; i < (int)FS * 3; i++) { float y = k.process(); if (!std::isfinite(y)) ok = false; if (fabsf(y) > peak) peak = fabsf(y); last = y; }
      if (peak > 5.2f || peak < 0.8f || fabsf(last) > 0.001f || k.active()) ok = false;  // all seven voices at once (+ tom: 4.6)
    }
    check(ok, "all kits: finite, bounded, ring out");
  }
  printf(fails ? "%d FAILED\n" : "all passed\n", fails);
  return fails ? 1 : 0;
}
