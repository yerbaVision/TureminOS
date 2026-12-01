// Drums: how the hands play them (the sound and the patterns are in drums.h, the audio task in
// synth_wifi.ino runs them).
//
// drmode 0 "loop": the pattern runs, both hands play the theremin as always. The mod hand can take
//   drum targets (density, swing, tone, fill, stutter) like any other target.
// Solo modes: the pitch hand plays the drums and the theremin voice rests.
//   1 "sections": hand height picks intro / verse / chorus / ending (low to high), changed on the bar line
//   2 "air drums": no pattern; a quick dip of the hand is a hit, the height picks kick / snare / hat
//   3 "layers": hand height is the density, from the kick alone to the full groove
// When the hand leaves, the last section / density stays.
// The other (mod) hand: "drleft" gives it a drum job that holds for every sound preset (mod.ino drumLeft).

drums::AirDrum airDrum;
drums::ZonePicker sectionZone;
const char *const DRUM_NAMES[drums::NUM_DRUMS] = {"Kick", "Snare", "Hat", "Open hat", "Clap", "Perc", "Tom"};
const char *const DRUM_SECTIONS[drums::NUM_SECTIONS] = {"Intro", "Verse", "Chorus", "Ending"};
const char *const DRUM_MODES[4] = {"Loop + theremin", "Sections", "Air drums", "Layers"};
const char *const DRUM_LEFT[8] = {"Auto", "Preset targets", "Density", "Swing", "Tone", "Fill", "Stutter", "Density + fill"};
const char *const DRUM_KITS[drums::NUM_KITS] = {"Analog", "Tight", "Soft", "Epic", "Horror"};

bool drumSolo() {
  return params[P_DRUMS] > 0.5f && params[P_DRMODE] > 0.5f;
}

// A hit from outside the audio task: played at once or on the next 16th ("drquant")
void drumHit(int drum, float vel) {
  if (drum < 0 || drum >= drums::NUM_DRUMS) return;
  drumPending[drum] = (uint8_t)constrain((int)(vel * 255), 1, 255);
  drumLastHit = drum;
  drumLastHitMs = millis();
  emitf("DRUM %d", drum);
}

void drumFillOnce() {
  drumSeq.fillOnce = true;
  emit("DRUM fill");
}

// Every reading of the pitch sensor while a solo mode is on
void drumsHand(uint16_t mm, uint8_t status) {
  static uint8_t inRow = 0, outRow = 0;
  static bool present = false;
  static uint32_t lastEmit = 0;
  uint32_t now = millis();
  float nearMm = params[P_NEAR];
  float farMm = max((float)params[P_FAR], nearMm + 20.0f);
  bool valid = mm != NO_RANGE && status != 4 && mm >= MIN_MM && mm <= farMm;
  if (valid) {
    outRow = 0;
    if (inRow < 255) inRow++;
  } else {
    inRow = 0;
    if (outRow < 255) outRow++;
  }
  if (valid && inRow >= 2) present = true;  // same debounce as the theremin hand
  if (!valid && outRow >= 2) present = false;
  handPresent = false;  // the theremin voice rests
  drumHandPresent = present;
  int mode = (int)params[P_DRMODE];
  if (!present || !valid) {
    if (!present) {
      sectionZone.zone = -1;
      float vel;
      airDrum.feed(false, 0, 0, vel);
      drumZone = -1;
      boardLed(0, 0, 0);
      emitf("%7lu ms  Out of range", now);
    }
    return;
  }
  float t = constrain((mm - nearMm) / (farMm - nearMm), 0.0f, 1.0f);  // 0 near (low) .. 1 far (high)
  handT = t;
  if (mode == 2) {
    float vel = 0;
    int drum = airDrum.feed(true, mm, t, vel);
    drumZone = airDrum.zone;
    if (drum >= 0) drumHit(drum, vel);
  } else if (mode == 1) {
    int z = sectionZone.pick(t, drums::NUM_SECTIONS);
    if (z != (int)params[P_DRSEC]) {
      setParam(P_DRSEC, z);
      printParam(P_DRSEC);
    }
  } else if (mode == 3) {
    static float smooth = -1;  // sensor noise would make tracks flicker at their thresholds
    smooth = smooth < 0 ? t : smooth + (t - smooth) * 0.35f;
    setParam(P_DRDENS, smooth);
    if (now - lastEmit > 100) printParam(P_DRDENS);
  }
  if (now - lastEmit > 100) lastEmit = now;
  emitf("%7lu ms  %4u mm  (status %u)  0.0 Hz  DRUMS", now, mm, status);
}

void handleDrumCommand(char *args) {
  char *sub = strtok(args, " \t");
  if (sub && !strcmp(sub, "hit")) {
    char *d = strtok(nullptr, " \t");
    char *v = strtok(nullptr, " \t");
    if (d && atoi(d) >= 0 && atoi(d) < drums::NUM_DRUMS) {
      drumHit(atoi(d), v ? constrain(atof(v), 0.05f, 1.0f) : 0.9f);
      return;
    }
  } else if (sub && !strcmp(sub, "fill")) {
    drumFillOnce();
    return;
  } else if (sub && !strcmp(sub, "copy")) {  // the current style into "Custom" (a start for your own pattern)
    int st = constrain((int)params[P_DRSTYLE], 0, drums::NUM_STYLES - 1);
    const drums::Style &s = drums::STYLES[st];
    const int P[7] = {P_DRPK, P_DRPS, P_DRPC, P_DRPH, P_DRPO, P_DRPP, P_DRPT};
    const uint16_t V[7] = {s.kick, s.snare, s.clap, s.chh, s.ohh, s.perc, s.tom};
    for (int i = 0; i < 7; i++) {
      setParam(P[i], V[i]);
      printParam(P[i]);
    }
    setParam(P_DRSTYLE, drums::STYLE_CUSTOM);
    printParam(P_DRSTYLE);
    markDirty();
    emitf("OK drum pattern copied from %s", s.name);
    return;
  }
  emit("ERR usage: drum hit <0-6> [velocity 0..1] | drum fill | drum copy   (0 kick, 1 snare, 2 hat, 3 open hat, 4 clap, 5 perc, 6 tom)");
}
