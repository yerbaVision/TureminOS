// Dice: a random sound or a random pattern, within limits that keep it playable.
//   dice sound    new synth sound: wave, unison, filter, envelopes, a few effects. Left alone: volume,
//                 range, scale, key, chords, rhythm, mod hand targets, drums and all setup.
//   dice pattern  new 16-step pattern with accents and slides (switches Repeat on if no arpeggio runs)
// Nothing is stored in a preset: load the preset again to get the old sound back.

extern int currentPreset;  // presets.ino

float diceRand() {  // 0..1
  return (esp_random() >> 8) * (1.0f / 16777216.0f);
}
float diceRange(float lo, float hi) {
  return lo + (hi - lo) * diceRand();
}
float diceLog(float lo, float hi) {  // evenly over the octaves (times, frequencies)
  return lo * powf(hi / lo, diceRand());
}
bool diceChance(float p) {
  return diceRand() < p;
}

void diceSound() {
  modRelease();
  // Clean slate for everything the dice may touch
  static const int RESET[] = {P_UNI, P_PW, P_NOISE, P_FTYPE, P_KTRACK, P_FESEP, P_FATT, P_FDEC, P_FSUS, P_FENV, P_CUT, P_RES,
                              P_DRIVE, P_DMODE, P_SUB1, P_SUB2, P_UP1, P_VIBD, P_DMIX, P_RMIX, P_SHIMMER, P_FLFO,
                              P_FXDRIVE, P_FXOCT, P_FXVIB, P_FXFILT, P_FXECHO, P_FXREV, P_FXCHOR, P_FXTREM, P_FXPHAS,
                              P_FXWAH, P_FXCRUSH, P_FXLESLIE};
  for (int p : RESET) setParam(p, PARAM_DEFS[p].def);

  // Source: mostly the synth waves, sometimes the wavetable
  static const int WAVES[] = {2, 2, 3, 3, 1, 0, 4, W_WAVETABLE, W_WAVETABLE};
  int wave = WAVES[esp_random() % (sizeof(WAVES) / sizeof(WAVES[0]))];
  setParam(P_WAVE, wave);
  if (wave == W_WAVETABLE) {
    setParam(P_WTBANK, esp_random() % 4);
    setParam(P_WTPOS, diceRand());
  }
  if (wave == 3) setParam(P_PW, diceRange(0.15f, 0.5f));
  if (wave != 0 && diceChance(0.5f)) setParam(P_UNI, diceRange(0.2f, 0.8f));
  if (diceChance(0.12f)) setParam(P_NOISE, diceRange(0.08f, 0.3f));

  // Volume envelope: mostly quick, sometimes a slow pad
  bool pad = diceChance(0.25f);
  setParam(P_ATT, pad ? diceLog(80, 600) : diceLog(1, 25));
  setParam(P_DEC, diceLog(80, 1500));
  setParam(P_SUS, pad ? diceRange(0.7f, 1.0f) : diceRange(0.3f, 1.0f));
  setParam(P_REL, pad ? diceLog(300, 1500) : diceLog(40, 500));
  setParam(P_GLIDE, diceChance(0.5f) ? diceRange(0, 40) : diceRange(40, 160));

  // Filter
  if (wave != 0 && diceChance(0.85f)) {
    setParam(P_FXFILT, 1);
    float r = diceRand();
    int type = r < 0.75f ? 0 : r < 0.88f ? 1 : 2;
    setParam(P_FTYPE, type);
    setParam(P_CUT, type == 2 ? diceLog(150, 900) : diceLog(350, 5000));
    setParam(P_RES, diceRange(0, 0.8f));
    setParam(P_KTRACK, diceRange(0.3f, 1.0f));
    if (type != 2 && diceChance(0.6f)) {
      setParam(P_FENV, diceRange(0.15f, 0.7f));
      if (diceChance(0.6f)) {
        setParam(P_FESEP, 1);
        setParam(P_FATT, diceLog(1, 40));
        setParam(P_FDEC, diceLog(60, 900));
        setParam(P_FSUS, diceRange(0, 0.5f));
      }
    }
    if (diceChance(0.15f)) {
      setParam(P_FLFO, 1);
      setParam(P_FLSYNC, 1);
      setParam(P_FLDIV, 1 + esp_random() % 4);
      setParam(P_FLSHAPE, esp_random() % 3);
      setParam(P_FLDEPTH, diceRange(0.2f, 0.6f));
    }
  }

  // Effects: a few, never all
  if (diceChance(0.3f)) {
    setParam(P_FXDRIVE, 1);
    setParam(P_DMODE, esp_random() % 3);
    setParam(P_DRIVE, diceRange(0.1f, 0.55f));
  }
  if (diceChance(0.3f)) {
    setParam(P_FXOCT, 1);
    setParam(P_SUB1, diceRange(0.2f, 0.7f));
    if (diceChance(0.25f)) setParam(P_UP1, diceRange(0.1f, 0.4f));
  }
  if (diceChance(0.3f)) {
    setParam(P_FXVIB, 1);
    setParam(P_VIBD, diceRange(0.1f, 0.4f));
    setParam(P_VIBR, diceRange(4, 6.5f));
  }
  if (diceChance(0.3f)) {
    setParam(P_FXCHOR, 1);
    setParam(P_CHMIX, diceRange(0.3f, 0.6f));
    setParam(P_CHDEPTH, diceRange(0.3f, 0.8f));
  }
  if (diceChance(0.12f)) setParam(P_FXPHAS, 1);
  if (diceChance(0.06f)) {
    setParam(P_FXCRUSH, 1);
    setParam(P_CRBITS, 4 + esp_random() % 5);
    setParam(P_CRRATE, 1 + esp_random() % 5);
  }
  if (diceChance(0.45f)) {  // echo on a note value of the tempo
    static const float BEATS[] = {0.5f, 0.75f, 0.25f, 1.0f};
    float ms = 60000.0f / params[P_BPM] * BEATS[esp_random() % 4];
    setParam(P_FXECHO, 1);
    setParam(P_DTIME, constrain(ms, 60.0f, 1000.0f));
    setParam(P_DMIX, diceRange(0.15f, 0.4f));
    setParam(P_DFB, diceRange(0.2f, 0.55f));
    setParam(P_DTYPE, diceChance(0.4f) ? 1 : 0);
  }
  if (diceChance(0.65f)) {
    setParam(P_FXREV, 1);
    setParam(P_RMIX, diceRange(0.15f, pad ? 0.6f : 0.4f));
    setParam(P_RSIZE, diceRange(0.5f, 0.92f));
    if (pad && diceChance(0.3f)) setParam(P_SHIMMER, diceRange(0.2f, 0.6f));
  }
  setParam(P_PICON, 19);  // spark
  currentPreset = -1;
  strlcpy(presetName, "Dice", sizeof(presetName));
  soundEdited = false;
  markDirty();
}

void dicePattern() {
  uint32_t pat = 1, acc = 0, slide = 0;  // step 1 always plays
  float density = diceRange(0.5f, 0.85f);
  for (int i = 1; i < 16; i++)
    if (diceChance(density)) pat |= 1u << i;
  for (int i = 0; i < 16; i++) {
    if (!(pat >> i & 1)) continue;
    if (diceChance(i % 4 == 0 ? 0.45f : 0.2f)) acc |= 1u << i;
    if (i > 0 && (pat >> (i - 1) & 1) && diceChance(0.2f)) slide |= 1u << i;
  }
  setParam(P_RLEN, 16);
  setParam(P_RPAT, pat);
  setParam(P_RACC, acc);
  setParam(P_RSLIDE, slide);
  if (params[P_ARP] < 0.5f) {  // nothing would use the pattern: repeat the hand's note in sixteenths
    setParam(P_ARP, 5);
    setParam(P_ARPDIV, 3);
  }
  markDirty();
}

void handleDiceCommand(const char *what) {
  bool pattern = what && !strcmp(what, "pattern");
  if (!what || (!pattern && strcmp(what, "sound"))) {  // no argument: show how, do not change the sound
    emit("ERR usage: dice sound | dice pattern");
    return;
  }
  batchBegin();
  if (pattern) dicePattern();
  else diceSound();
  sendAllParams();
  if (!pattern) presetList();
  emit(pattern ? "OK dice pattern" : "OK dice sound");
  batchEnd();
}
