// Drums (header-only, no Arduino dependencies: also compiled by the host test tests/drums_test.cpp).
//
// Kit: seven synthesized voices (kick, snare, closed hat, open hat / crash, clap, perc, tom), no samples.
// Sequencer: 16 steps per 4/4 bar on the shared transport. A style has one set of tracks; the
// song sections are derived from it (intro: kick + hats, verse: + snare/clap, chorus: everything,
// ending: one bar of fill, a last hit, then silence). "Density" brings the tracks in one by one,
// fill / stutter / swing work on top.
// Air drums: a quick dip of the hand over the sensor is a hit; the height it hovers at picks the drum.
#pragma once
#include "fastmath.h"
#include <math.h>
#include <stdint.h>
// Hot paths (per sample) go into RAM like the audio task: out of flash each call can wait for the cache (#29)
#ifndef IRAM_ATTR
#define IRAM_ATTR  // host tests
#endif

namespace drums {

const float FS = 44100.0f, INV_FS = 1.0f / 44100.0f;  // multiply: the ESP32-S3 has no float divide instruction
enum { KICK, SNARE, CHH, OHH, CLAP, PERC, TOM, NUM_DRUMS };
enum { SEC_INTRO, SEC_VERSE, SEC_CHORUS, SEC_ENDING, NUM_SECTIONS };
// Every hit of every kit (pattern, air drums, MIDI pads): a counter and the velocity per drum, for the light mode
// "Drums" (lights.ino), which compares the counters each frame
inline volatile uint16_t hitCount[NUM_DRUMS] = {};
inline volatile float hitVel[NUM_DRUMS] = {};

inline float decayCoef(float seconds) {
  return expf(-1.0f / (seconds * FS));
}
// Cheap sine-like wave for phase 0..1 (parabola): good enough for drum bodies
static inline __attribute__((always_inline)) float para(float ph) {
  float p = 2.0f * ph - 1.0f;
  return 4.0f * p * (1.0f - fabsf(p));
}

struct KitDef {
  float kickHz, kickSweep, kickDecay, kickPitchDecay, kickClick;
  float snareHz, snareTone, snareDecay;
  float hatDecay, openDecay, hatColor;  // hatColor 0..1: how much low end is removed
  float clapDecay, percHz, percDecay;
  float tomHz, tomDecay;  // the tom (fills, Epic, Horror); its hits can be tuned up or down (Kit::tomPitch)
};
const int NUM_KITS = 5;
const KitDef KITS[NUM_KITS] = {
  // 0 "Analog": long round kick, snappy snare
  {48, 120, 0.32f, 0.030f, 0.5f, 185, 0.55f, 0.16f, 0.035f, 0.32f, 0.85f, 0.14f, 196, 0.16f, 110, 0.35f},
  // 1 "Tight": short punchy kick, bright snare, crisp hats
  {58, 190, 0.16f, 0.018f, 0.9f, 215, 0.40f, 0.11f, 0.022f, 0.20f, 1.00f, 0.10f, 262, 0.10f, 140, 0.22f},
  // 2 "Soft": low soft kick, muffled snare, darker hats
  {42, 70, 0.26f, 0.045f, 0.2f, 160, 0.70f, 0.20f, 0.050f, 0.40f, 0.55f, 0.18f, 147, 0.24f, 95, 0.40f},
  // 3 "Epic": taiko-like - a huge low drum that rings long, a dry high rim for the snare, deep toms
  {36, 95, 1.10f, 0.060f, 0.8f, 330, 0.85f, 0.08f, 0.030f, 0.90f, 0.70f, 0.22f, 110, 0.30f, 72, 0.70f},
  // 4 "Horror": soft heartbeat kick, a long dark snare like a door hit, long rattling hats, low thuds
  {44, 40, 0.45f, 0.080f, 0.1f, 140, 0.30f, 0.45f, 0.090f, 1.40f, 0.35f, 0.40f, 82, 0.60f, 60, 0.80f},
};

struct Kit {
  const KitDef *k = &KITS[0];
  uint32_t rng = 0x1234567u;
  // per voice: amplitude and its decay
  float amp[NUM_DRUMS] = {};
  float kickPh = 0, kickPitch = 0, kickDec = 0, kickPitchDec = 0, kickClick = 0;
  float snPh1 = 0, snPh2 = 0, snTone = 0, snDec = 0, snToneDec = 0, snLp = 0;
  float hatLp = 0, hatDec = 0, openDec = 0, hatCoef = 0.5f;
  float clapDec = 0, clapBp1 = 0, clapBp2 = 0;
  int clapT = 0;
  float percPh = 0, percPitch = 0, percDec = 0, percInc = 0, snInc = 0;
  int clapBurst = 0;
  float tomPh = 0, tomSweep = 0, tomDec = 0, tomInc = 0, tomMul = 1;
  float tomPitch = 1;  // pitch of the next tom hit (fills go down: 1.3, 1.15, 1.0, 0.85)
  uint32_t kicks = 0;  // kick hits so far (the audio task ducks the synth on each: sidechain pump)
  float kickOut = 0;   // the kick's part of the last sample (the reverb send leaves it out)
  int sounding = 0;  // samples until everything has rung out
  float side = 0;    // stereo: left = process() - side, right = process() + side (hats, clap and perc sit off-centre)

  void setKit(int i) {
    k = &KITS[i < 0 ? 0 : i >= NUM_KITS ? NUM_KITS - 1 : i];
    kickDec = decayCoef(k->kickDecay / 4.6f);
    kickPitchDec = decayCoef(k->kickPitchDecay);
    snDec = decayCoef(k->snareDecay / 4.6f);
    snToneDec = decayCoef(0.03f);
    hatDec = decayCoef(k->hatDecay / 4.6f);
    openDec = decayCoef(k->openDecay / 4.6f);
    hatCoef = 0.15f + 0.6f * k->hatColor;
    clapDec = decayCoef(k->clapDecay / 4.6f);
    percDec = decayCoef(k->percDecay / 4.6f);
    percInc = k->percHz * INV_FS;
    tomDec = decayCoef(k->tomDecay / 4.6f);
    tomInc = k->tomHz * INV_FS;
    snInc = k->snareHz * INV_FS;
  }
  inline __attribute__((always_inline)) float noise() {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (int32_t)rng * (1.0f / 2147483648.0f);
  }
  // vel 0..1. long = crash instead of open hat
  void hit(int drum, float vel, bool crash = false) {
    if (vel <= 0) return;
    if (vel > 1) vel = 1;
    if (drum >= 0 && drum < NUM_DRUMS) {
      hitVel[drum] = crash ? -vel : vel;  // negative: a crash (open hat track)
      hitCount[drum] = hitCount[drum] + 1;
    }
    switch (drum) {
      case KICK:
        kicks++;
        amp[KICK] = vel;
        kickPh = 0;
        kickPitch = k->kickSweep;
        kickClick = k->kickClick * vel;
        break;
      case SNARE:
        amp[SNARE] = vel;
        snTone = k->snareTone * vel;
        snPh1 = snPh2 = 0;
        break;
      case CHH:
        amp[CHH] = vel * 0.8f;
        amp[OHH] *= 0.1f;  // closed hat chokes the open one
        break;
      case OHH:
        amp[OHH] = vel * 0.8f;
        openDec = decayCoef((crash ? 1.3f : k->openDecay) / 4.6f);
        break;
      case CLAP:
        amp[CLAP] = vel;
        clapT = clapBurst = 0;
        break;
      case PERC:
        amp[PERC] = vel;
        percPh = 0;
        percPitch = 0.5f;
        break;
      case TOM:
        amp[TOM] = vel;
        tomPh = 0;
        tomSweep = 0.6f;
        tomMul = tomPitch;
        break;
      default: return;
    }
    sounding = (int)(FS * 2.0f);
  }
  bool active() const {
    return sounding > 0;
  }
  // One sample, roughly -1..1 for a single full hit
  inline __attribute__((always_inline)) float process() {
    side = 0;
    kickOut = 0;
    if (sounding <= 0) return 0;
    sounding--;
    float out = 0;
    float n = noise();
    if (amp[KICK] > 0.0005f) {
      kickPh += (k->kickHz + kickPitch) * INV_FS;
      if (kickPh >= 1.0f) kickPh -= 1.0f;
      kickOut = (para(kickPh) + kickClick * n) * amp[KICK] * 1.1f;
      out += kickOut;
      kickPitch *= kickPitchDec;
      kickClick *= 0.97f;
      amp[KICK] *= kickDec;
    }
    if (amp[SNARE] > 0.0005f) {
      snPh1 += snInc;
      if (snPh1 >= 1.0f) snPh1 -= 1.0f;
      snPh2 += snInc * 1.62f;
      if (snPh2 >= 1.0f) snPh2 -= 1.0f;
      snLp += (n - snLp) * 0.18f;  // noise without its low end
      out += (n - snLp) * amp[SNARE] * 0.75f + (para(snPh1) + 0.6f * para(snPh2)) * snTone * 0.6f;
      snTone *= snToneDec;
      amp[SNARE] *= snDec;
    }
    float hatAmp = amp[CHH] + amp[OHH];
    if (hatAmp > 0.0005f) {
      hatLp += (n - hatLp) * hatCoef;  // highpass: only the top of the noise
      float hv = (n - hatLp) * 0.5f;
      out += hv * hatAmp;
      side += hv * (amp[CHH] * 0.35f - amp[OHH] * 0.30f);
      amp[CHH] *= hatDec;
      amp[OHH] *= openDec;
    }
    if (amp[CLAP] > 0.0005f) {
      // band-passed noise, three quick bursts then the tail
      clapBp1 += (n - clapBp1) * 0.30f;
      clapBp2 += (clapBp1 - clapBp2) * 0.08f;
      float env = amp[CLAP];
      if (clapT < 1323) {  // 3 x 10 ms
        env *= 1.0f - clapBurst * (1.0f / 441.0f);
        if (++clapBurst >= 441) clapBurst = 0;
        clapT++;
      } else {
        amp[CLAP] *= clapDec;
      }
      float cv = (clapBp1 - clapBp2) * env * 1.6f;
      out += cv;
      side += cv * 0.15f;
    }
    if (amp[PERC] > 0.0005f) {
      percPh += percInc * (1.0f + percPitch);
      if (percPh >= 1.0f) percPh -= 1.0f;
      float pv = para(percPh) * amp[PERC] * 0.8f;
      out += pv;
      side -= pv * 0.4f;
      percPitch *= 0.9990f;
      amp[PERC] *= percDec;
    }
    if (amp[TOM] > 0.0005f) {  // a skin: pitch falls a little after the hit, a breath of noise on top
      tomPh += tomInc * tomMul * (1.0f + tomSweep);
      if (tomPh >= 1.0f) tomPh -= 1.0f;
      float tv = (para(tomPh) + 0.15f * n * tomSweep) * amp[TOM];
      out += tv;
      side += tv * 0.3f * (tomMul - 1.0f);  // high toms a little left, low ones right
      tomSweep *= 0.9993f;
      amp[TOM] *= tomDec;
    }
    return out;
  }
};

// ---------- patterns ----------
constexpr uint16_t pat(const char *s) {
  uint16_t m = 0;
  for (int i = 0; i < 16 && s[i]; i++)
    if (s[i] == 'x') m |= (uint16_t)(1u << i);
  return m;
}
struct Style {
  const char *name;
  uint16_t kick, snare, clap, chh, ohh, perc;  // the groove
  uint16_t xkick, ghost, xhat;                 // extras at high density: more kicks, quiet snares, more hats
  uint16_t tom;                                // toms (with the snare's density)
  float swing;                                 // the style's own swing (jazz, blues): at least this much
};
const int NUM_STYLES = 15;  // 10 = "Custom" (its own pattern, Config::custom), new styles after it keep their numbers
const Style STYLES[NUM_STYLES] = {
  {"House", pat("x...x...x...x..."), 0, pat("....x.......x..."), pat("x.x.x.x.x.x.x.x."), pat("..x...x...x...x."),
   pat(".......x......x."), pat("..............x."), 0, pat(".x.x.x.x.x.x.x.x")},
  {"Techno", pat("x...x...x...x..."), 0, pat("....x.......x..."), pat("x.xxx.xxx.xxx.xx"), pat("..x...x...x...x."),
   pat("...x..x...x..x.."), pat("...........x...."), 0, pat(".x...x...x...x..")},
  {"Hip hop", pat("x.....x...x....."), pat("....x.......x..."), 0, pat("x.x.x.x.x.x.x.x."), pat("..............x."),
   pat("...x.......x...."), pat(".......x.....x.."), pat(".........x......"), pat("...x.......x...x")},
  {"Rock", pat("x.......x.x....."), pat("....x.......x..."), 0, pat("x.x.x.x.x.x.x.x."), pat("x..............."),
   pat("..............x."), pat("......x.......x."), pat(".......x.x......"), 0},
  {"Breakbeat", pat("x.x.......xx...."), pat("....x.......x..."), 0, pat("x.x.x.x.x.x.x.x."), pat("..........x....."),
   pat("......x........."), pat(".....x.........."), pat(".......x.x.....x"), pat(".x...x.......x..")},
  {"Dembow", pat("x...x...x...x..."), pat("...x..x....x..x."), 0, pat("x.x.x.x.x.x.x.x."), pat("......x.......x."),
   pat("...x..x....x..x."), 0, 0, pat(".x.x.x.x.x.x.x.x")},
  // 6..9 (2026-11-10): for the cinematic and horror sounds
  {"Epic", pat("x.....x.x.......") , 0, 0, 0, pat("x..............."), pat("..........x....."),
   pat("..............x."), 0, 0, pat("....x.....x.x.xx")},
  {"Horror", pat("x..x............"), 0, 0, pat("...........x...."), 0, pat("......x........."),
   pat("........x..x...."), 0, 0, pat("..............x.")},
  {"Halftime", pat("x.........x....."), pat("........x......."), 0, pat("x.x.x.x.x.x.x.x."), pat("..............x."),
   0, pat("..x.......x....."), pat(".......x....x..."), pat(".x...x.......x.."), pat("...............x")},
  {"Trap", pat("x......x..x....."), pat("........x......."), 0, pat("xxxxxxxxxxxxxxxx"), pat(".......x........"),
   0, pat("...........x.x.."), 0, 0, pat("..............xx")},
  // 10: "Custom" stands here so the numbers stay; without the user's pattern it plays like Rock
  {"Custom", pat("x.......x.x....."), pat("....x.......x..."), 0, pat("x.x.x.x.x.x.x.x."), pat("x..............."),
   pat("..............x."), pat("......x.......x."), pat(".......x.x......"), 0},
  // 11..14 (2026-11-19): Cumbia (guacharaca scrape on the hats, congas on perc, low tom = tumbadora), Jazz (ride
  // "ding ding-a", feathered kick, snare comping, swung), Blues (shuffle), Punk (driving eighths, crash on 1)
  {"Cumbia", pat("x.....x.x.....x."), 0, 0, pat("x.xxx.xxx.xxx.xx"), pat("..............x."),
   pat("...x..x....x..x."), pat("..........x....."), pat("....x.......x..."), 0, pat("......x.......x.")},
  {"Jazz", pat("x.........x....."), 0, 0, pat("x...x..xx...x..x"), pat("x..............."),
   0, pat("......x........."), pat(".......x.....x.."), pat("...........x...."), 0, 0.6f},
  {"Blues", pat("x.......x......."), pat("....x.......x..."), 0, pat("x..xx..xx..xx..x"), pat("x..............."),
   0, pat("......x........."), pat("...........x...."), 0, 0, 0.6f},
  {"Punk", pat("x...x.x.x...x.x."), pat("....x.......x..."), 0, pat("x.x.x.x.x.x.x.x."), pat("x.......x......."),
   0, pat("..x.......x....."), 0, pat(".x.x.x.x.x.x.x.x"), 0},
};
const uint16_t FILL_SNARE = pat("x.x.x.x.x.xxxxxx"), FILL_PERC = pat(".x...x...x......"), FILL_KICK = pat("x...x...x...x...");
const uint16_t FILL_TOM = pat("........x.x.x.x.");  // the last half bar runs down the toms

// Density at which a track joins (also the order of the "layers" mode)
const float DENS_SNARE = 0.2f, DENS_HAT = 0.4f, DENS_OPEN = 0.6f, DENS_EXTRA = 0.8f;

const int STYLE_CUSTOM = 10;  // drstyle 10: the user's own pattern (Config::custom)
inline const char *styleName(int i) {
  return STYLES[i < 0 ? 0 : i >= NUM_STYLES ? NUM_STYLES - 1 : i].name;
}
inline float styleSwing(int i) { return STYLES[i < 0 ? 0 : i >= NUM_STYLES ? NUM_STYLES - 1 : i].swing; }

struct Config {
  bool on = false;
  int style = 0, section = SEC_VERSE;
  float density = 0.7f, swing = 0;
  bool fill = false, stutter = false;
  float human = 0;               // 0..1: every hit a little louder or softer (velocity spread up to +-30 %)
  const Style *custom = nullptr; // the pattern for STYLE_CUSTOM
};

struct Sequencer {
  long lastStep = -1;
  int section = SEC_VERSE;
  bool wasOn = false;
  int endState = 0;        // ending: 0 fill bar, 1 final hit due, 2 silent
  long stutterFrom = -1;   // step where stutter started (it repeats the two steps before)
  int32_t swingWait = -1;  // samples until the delayed off-beat step is played
  int swingStep = 0;
  uint32_t lastHits = 0;   // bit per drum: what the last step played (for displays/tests)
  volatile int beatStep = -1;  // current step 0..15 (-1 = stopped)

  void playStep(Kit &kit, const Config &c, int st) {
    const Style &s = c.style == STYLE_CUSTOM && c.custom ? *c.custom
                     : STYLES[c.style < 0 ? 0 : c.style >= NUM_STYLES ? NUM_STYLES - 1 : c.style];
    uint16_t bit = (uint16_t)(1u << st);
    uint32_t hits = 0;
    auto hit = [&](int drum, float vel, bool crash = false) {
      if (c.human > 0.001f) vel *= 1.0f + 0.3f * c.human * kit.noise();  // humanize: no two hits alike
      kit.hit(drum, vel, crash);
      hits |= 1u << drum;
    };
    auto tom = [&](float vel, float pitch) {
      kit.tomPitch = pitch;
      hit(TOM, vel);
    };
    auto fillToms = [&]() {  // high to low over the last half bar
      if (FILL_TOM & bit) tom(0.85f, 1.45f - 0.15f * ((st - 8) >> 1));
    };
    bool accent = (st & 3) == 0;
    if (section == SEC_ENDING) {
      if (endState == 1) {  // the last hit
        hit(KICK, 1);
        hit(OHH, 1, true);
        endState = 2;
      } else if (endState == 0) {
        if (FILL_KICK & bit) hit(KICK, 0.9f);
        if (FILL_SNARE & bit) hit(SNARE, 0.5f + 0.5f * st / 15.0f);
        if (FILL_PERC & bit) hit(PERC, 0.8f);
        fillToms();
      }
      lastHits = hits;
      return;
    }
    if (c.fill || fillOnce) {  // roll until the bar ends
      if (FILL_KICK & bit) hit(KICK, 0.9f);
      if (FILL_SNARE & bit) hit(SNARE, 0.55f + 0.45f * st / 15.0f);
      if (FILL_PERC & bit) hit(PERC, 0.8f);
      fillToms();
      lastHits = hits;
      return;
    }
    float d = c.density;
    bool backbeat = section != SEC_INTRO && d >= DENS_SNARE;
    bool hats = d >= DENS_HAT;
    bool full = section == SEC_CHORUS && d >= DENS_OPEN;
    bool extra = section != SEC_INTRO && d >= DENS_EXTRA;
    if (s.kick & bit) hit(KICK, accent ? 1.0f : 0.85f);
    else if (extra && (s.xkick & bit)) hit(KICK, 0.7f);
    if (backbeat) {
      if (s.snare & bit) hit(SNARE, 0.95f);
      else if (extra && (s.ghost & bit)) hit(SNARE, 0.3f);
      if (s.clap & bit) hit(CLAP, 0.9f);
      if (s.tom & bit) tom(accent ? 0.9f : 0.7f, (st & 2) ? 1.25f : 1.0f);  // two tunings alternate
    }
    if (full && (s.ohh & bit)) hit(OHH, 0.8f);
    else if (hats && (s.chh & bit)) hit(CHH, accent ? 0.75f : 0.55f);
    else if (hats && extra && (s.xhat & bit)) hit(CHH, 0.35f);
    if ((full || (section == SEC_INTRO && d >= DENS_OPEN)) && (s.perc & bit)) hit(PERC, 0.7f);
    lastHits = hits;
  }

  // Once per audio block. quarterPos = transport position in quarter notes, stepSamples = one 16th.
  void block(Kit &kit, const Config &c, double quarterPos, int32_t stepSamples, int blockFrames) {
    if (!c.on) {
      wasOn = false;
      beatStep = -1;
      swingWait = -1;
      lastStep = fmFloor(quarterPos * 4.0);
      return;
    }
    long step = fmFloor(quarterPos * 4.0);
    if (!wasOn) {  // just switched on: take the wanted section right away
      wasOn = true;
      section = c.section;
      endState = 0;
      stutterFrom = -1;
      wasBar = false;
    }
    if (swingWait >= 0) {  // a delayed off-beat step is due
      swingWait -= blockFrames;
      if (swingWait < 0) playStep(kit, c, swingStep);
    }
    if (step == lastStep) return;
    lastStep = step;
    int st = (int)(((step % 16) + 16) % 16);
    if (st == 0) {  // bar line: sections change here, a one-shot fill ends
      fillOnce = false;
      if (c.section != section) {
        section = c.section;
        endState = 0;
      } else if (section == SEC_ENDING && endState == 0 && wasBar) {
        endState = 1;
      }
      wasBar = true;
    }
    // Stutter: keep repeating the eighth note that was playing when it was switched on
    if (c.stutter) {
      if (stutterFrom < 0) stutterFrom = step;
      int base = (int)((((stutterFrom - 2) % 16) + 16) % 16);
      st = (base + (int)((step - stutterFrom) & 1)) & 15;
    } else {
      stutterFrom = -1;
    }
    beatStep = st;
    if ((st & 1) && c.swing > 0.01f && !c.stutter) {  // swing: off-beat 16ths come late
      swingStep = st;
      swingWait = (int32_t)(c.swing * 0.66f * stepSamples);
    } else {
      playStep(kit, c, st);
    }
  }
  bool wasBar = false;  // an ending needs one whole bar of fill before the last hit
  volatile bool fillOnce = false;  // fill until the next bar line (button, app)
};

// ---------- air drums ----------
// Fed with every reading of the pitch sensor (about 30 per second). The hand hovers in one of
// three height zones (low kick, middle snare, high hat); a quick dip of at least DIP_MM within
// one reading is a hit, harder the faster it is. It re-arms when the hand stops or rises.
struct AirDrum {
  static constexpr float DIP_MM = 22.0f, REARM_MM = 8.0f;
  float prev = -1, hover = -1;
  bool armed = false;
  int zone = -1;  // drum of the zone the hand hovers in (for the display), -1 = no hand

  // t = hand height 0 near .. 1 far. Returns the drum hit (-1 = none), vel gets 0..1.
  int feed(bool present, float mm, float t, float &vel) {
    if (!present) {
      prev = hover = -1;
      armed = false;
      zone = -1;
      return -1;
    }
    int hitDrum = -1;
    if (prev >= 0) {
      float down = prev - mm;  // mm moved towards the sensor since the last reading
      if (armed && down >= DIP_MM) {
        hitDrum = zone;
        float v = down / 90.0f;
        vel = v < 0.45f ? 0.45f : v > 1.0f ? 1.0f : v;
        armed = false;
      } else if (down < REARM_MM) {
        armed = true;
        hover = hover < 0 ? t : hover + (t - hover) * 0.5f;  // the height it rests at
      }
    } else {
      hover = t;
    }
    if (armed || zone < 0) zone = hover < 0.34f ? KICK : hover < 0.67f ? SNARE : CHH;
    prev = mm;
    return hitDrum;
  }
};

// Height zone 0..zones-1 with hysteresis (sections mode: intro / verse / chorus / ending)
struct ZonePicker {
  int zone = -1;
  int pick(float t, int zones) {
    float x = t * zones;
    int z = (int)x;
    if (z >= zones) z = zones - 1;
    if (zone < 0 || z > zone + 1 || z < zone - 1) zone = z;
    else if (z != zone && fabsf(x - (z > zone ? z : zone)) > 0.12f) zone = z;  // clearly inside the next zone
    return zone;
  }
};

}  // namespace drums
