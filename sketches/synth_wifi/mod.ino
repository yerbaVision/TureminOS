// Second sensor = freely assignable modulation hand, up to three targets at once.
// The hand position x (0..1, near = 1 unless s2inv) is mapped onto each slot's target
// parameter between its min and max (fractions of the target's own range; min > max
// inverts the slot). The position can also be sent as MIDI CC s2cc. When the hand
// leaves, s2rest decides: keep the last values or return to the values the parameters
// had before the hand came in ("base").
//
// With s2rest the targets glide back over s2fade ms (modTick, called from the sensor task).
// Without s2rest ("keep") the values stay when the hand leaves, and when it comes back they
// are picked up like on a synth with soft takeover: nothing changes until the hand passes the
// position where it left (from above or below) - no jump. The display shows the kept position
// as the bar and the hand as a dot until then.
// The modulation writes the target parameters themselves, so the UI sliders move along.
// Saving stores the base values, not the momentary modulated ones.

// s2tgt index -> parameter (-1 = no parameter, e.g. MIDI CC only)
const int MOD_TARGETS[] = {
  -1,         // 0 none
  P_VOL,      // 1 volume
  P_DRIVE,    // 2 drive amount
  P_CUT,      // 3 filter cutoff (exponential)
  P_RES,      // 4 filter resonance
  P_RMIX,     // 5 reverb mix
  P_DMIX,     // 6 echo mix
  P_VIBD,     // 7 vibrato depth
  P_SUB1,     // 8 octaver -1 octave
  P_BPM,      // 9 arpeggiator tempo
  P_HUEBRI,   // 10 Hue brightness
  P_GLIDE,    // 11 glide
  P_DECAY,    // 12 instrument decay
  P_WTPOS,    // 13 wavetable position
  P_LSPEED,   // 14 Leslie speed
  P_FLRATE,   // 15 filter LFO rate
  P_FLDEPTH,  // 16 filter LFO depth
  P_DRDENS,   // 17 drums: density
  P_DRSWING,  // 18 drums: swing
  P_DRTONE,   // 19 drums: tone
  P_DRFILL,   // 20 drums: fill while the hand is in the upper half of the range
  P_DRSTUT,   // 21 drums: stutter, same
  P_PW,       // 22 pulse width of the square wave
  P_NOISE,    // 23 noise
  P_THBRI,    // 24 theremin wave brightness
  P_FVOWEL,   // 25 formant filter vowel
  P_PLHARM,   // 26 Plaits harmonics
  P_PLTIMB,   // 27 Plaits timbre
  P_PLMORPH,  // 28 Plaits morph
  P_CHORDAMT, // 29 chord: single note, fifth, triad, seventh, seventh + ninth (audio.ino)
  P_TENSION,  // 30 tension: filter, volume, tempo and drum density together (audio.ino)
  P_SHRATE,   // 31 Shepard tone: how fast it rises (or falls)
  P_RMFREQ,   // 32 ring modulator carrier (exponential)
  P_WHPOS,    // 33 Whammy: the expression pedal
  P_SWDEP,    // 34 pitch sweep amount (#86)
  P_SWRATE,   // 35 pitch sweep speed (exponential)
};
const int MOD_TARGET_COUNT = sizeof(MOD_TARGETS) / sizeof(MOD_TARGETS[0]);

// Parameter of target idx (-1 = none); for files that come before this one (knobs.ino)
int modTargetParam(int idx) {
  return idx > 0 && idx < MOD_TARGET_COUNT ? MOD_TARGETS[idx] : -1;
}
const int MOD_SLOTS = 3;
const int SLOT_TGT[MOD_SLOTS] = {P_S2TGT, P_S2TGT2, P_S2TGT3};
const int SLOT_MIN[MOD_SLOTS] = {P_S2MIN, P_S2MIN2, P_S2MIN3};
const int SLOT_MAX[MOD_SLOTS] = {P_S2MAX, P_S2MAX2, P_S2MAX3};
const int SLOT_START[MOD_SLOTS] = {P_S2START, P_S2START2, P_S2START3};

int modActive[MOD_SLOTS] = {-1, -1, -1};  // parameter driven by each slot, -1 = none
float modBase[MOD_SLOTS];                 // its value before the hand came in
uint32_t modLastEmit = 0;
// Glide back after the hand left: parameter, start value, base value, start time
int retParam[MOD_SLOTS] = {-1, -1, -1};
float retFrom[MOD_SLOTS], retTo[MOD_SLOTS];
uint32_t retStart[MOD_SLOTS];
// Keep + pickup
float heldX = -1;                  // mod position where the hand left (keep mode), -1 = none
int pickupSide = 0;                // the hand came back above (+1) or below (-1) heldX
volatile float s2HeldDist = -1;    // its hand height for the display, -1 = none
volatile bool s2Pickup = false;    // hand back, values wait for it to reach heldX
// Display: per slot the target's position in its range (0..1), -1 = no target, -2 = below its zone
volatile float modFrac[MOD_SLOTS] = {-1, -1, -1};

void modClearHeld() {
  heldX = -1;
  s2HeldDist = -1;
  s2Pickup = false;
  for (int s = 0; s < MOD_SLOTS; s++) modFrac[s] = -1;
}

// The drums' own "left hand" setting (drleft): while the drums are on, the mod hand controls them
// instead of the targets of the sound preset, whatever preset is loaded. Returns 0 (preset targets)
// or 2 density, 3 swing, 4 tone, 5 fill, 6 stutter, 7 density + fill at the top.
// Values stay when the hand leaves (with pickup), only fill and stutter let go.
int drumLeft() {
  if (params[P_DRUMS] < 0.5f) return 0;
  int v = (int)params[P_DRLEFT];
  if (v == 0) {  // auto: in the solo modes the theremin rests anyway, so the hand gets the job that fits
    static const int AUTO[4] = {0, 2, 4, 5};  // loop: preset targets, sections: density, air drums: tone, layers: fill
    return AUTO[constrain((int)params[P_DRMODE], 0, 3)];  // (in layers the pitch hand already is the density)
  }
  return v == 1 ? 0 : v;
}

// What a slot does now: target (index into MOD_TARGETS), range and zone start
int slotTargetIndex(int slot) {
  int dl = drumLeft();
  if (dl) {
    static const int IDX[8] = {0, 0, 17, 18, 19, 20, 21, 17};
    return slot == 0 ? IDX[dl] : (slot == 1 && dl == 7) ? 20 : 0;
  }
  return constrain((int)params[SLOT_TGT[slot]], 0, MOD_TARGET_COUNT - 1);
}
// The mod hand is on but drives nothing (no target in any slot, no MIDI CC, no duo): the display says so and a
// press of the menu knob opens Target 1 (encoder.ino), instead of the hand "doing nothing" without a word
bool modNothingSet() {
  if (params[P_S2ON] < 0.5f || params[P_S2CC] > 0.5f || duoOn()) return false;
  for (int i = 0; i < MOD_SLOTS; i++)
    if (slotTargetIndex(i) > 0) return false;
  return true;
}

float slotMin(int slot) {
  return drumLeft() ? 0.0f : (float)params[SLOT_MIN[slot]];
}
float slotMax(int slot) {
  return drumLeft() ? 1.0f : (float)params[SLOT_MAX[slot]];
}
float slotStart(int slot) {
  return drumLeft() ? (slot == 1 ? 0.8f : 0.0f) : (float)params[SLOT_START[slot]];
}
int slotCurve(int slot) {
  static const int CURVE[MOD_SLOTS] = {P_S2CURVE, P_S2CURVE2, P_S2CURVE3};
  return drumLeft() ? 0 : (int)params[CURVE[slot]];
}
bool modReturns() {  // hand gone: back to the base values (else keep them)
  return !drumLeft() && params[P_S2REST] > 0.5f;
}

int slotTarget(int slot) {
  if (params[P_S2ON] < 0.5f) return -1;
  return MOD_TARGETS[slotTargetIndex(slot)];
}

// Hand left / target changed / sensor lost: optionally restore the base value,
// at once or gliding over s2fade ms
void modReleaseSlotFade(int slot, bool fade) {
  int p = modActive[slot];
  if (p < 0) return;
  modActive[slot] = -1;
  // Another slot still driving the same parameter keeps it
  for (int o = 0; o < MOD_SLOTS; o++) {
    if (modActive[o] == p) return;
  }
  if (p == P_DRFILL || p == P_DRSTUT) {  // momentary: never stay on without the hand
    params[p] = 0;
    printParam(p);
  } else if (modReturns()) {
    if (fade && params[P_S2FADE] >= 1.0f) {
      retParam[slot] = p;
      retFrom[slot] = params[p];
      retTo[slot] = modBase[slot];
      retStart[slot] = millis();
    } else {
      params[p] = modBase[slot];
      printParam(p);
    }
  }
}

void modReleaseSlot(int slot) {
  modReleaseSlotFade(slot, false);
}

// Immediate: presets, init and sensor errors must not be overwritten by a running glide
void modRelease() {
  modClearHeld();
  for (int i = 0; i < MOD_SLOTS; i++) retParam[i] = -1;
  for (int i = MOD_SLOTS - 1; i >= 0; i--) modReleaseSlot(i);
}

void modSensorLost() {
  modRelease();
}

// Base value a returning parameter is heading to (it counts as the base while gliding)
int modReturning(int p) {
  for (int s = 0; s < MOD_SLOTS; s++) {
    if (retParam[s] == p) return s;
  }
  return -1;
}

void modTick() {
  uint32_t now = millis();
  for (int s = 0; s < MOD_SLOTS; s++) {
    int p = retParam[s];
    if (p < 0) continue;
    float t = (now - retStart[s]) / fmaxf((float)params[P_S2FADE], 1.0f);
    if (t >= 1.0f) {
      retParam[s] = -1;
      params[p] = retTo[s];
      printParam(p);
      continue;
    }
    // Cutoff glides in octaves, everything else linearly
    float v = (p == P_CUT || p == P_RMFREQ || p == P_SWRATE) && retFrom[s] > 0 && retTo[s] > 0
                  ? retFrom[s] * powf(retTo[s] / retFrom[s], t)
                  : retFrom[s] + (retTo[s] - retFrom[s]) * t;
    setParam(p, v);
    if (now - modLastEmit > 100) {
      modLastEmit = now;
      printParam(p);
    }
  }
}

// Value to save for parameter i (the base while it is being modulated)
float modBaseValue(int i) {
  int r = modReturning(i);
  if (r >= 0) return retTo[r];
  if (modReturns()) {
    for (int s = 0; s < MOD_SLOTS; s++) {
      if (modActive[s] == i) return modBase[s];
    }
  }
  return params[i];
}

void handleSensor2(uint16_t mm, uint8_t status) {
  if (gameOwnsHands()) {  // Pong, duel: the hand plays the game, no modulation
    gameSensor(1, mm, status);
    return;
  }
  if (duoOn()) {  // duo.ino: the left hand plays the second voice
    duoSensor(mm, status);
    return;
  }
  duoIdle();
  static float smoothMm = -1;
  static float lastX = -1, lastDist = -1;  // where the hand was (keep mode remembers it)
  uint32_t now = millis();
  for (int s = 0; s < MOD_SLOTS; s++) {
    if (modActive[s] >= 0 && modActive[s] != slotTarget(s)) modReleaseSlot(s);  // target switched
  }

  float nearMm = params[P_S2NEAR];
  float farMm = max((float)params[P_S2FAR], nearMm + 20.0f);
  bool present = params[P_S2ON] > 0.5f && mm != NO_RANGE && status != 4 && mm >= MIN_MM &&
                 mm <= farMm;
  // Debounce like sensor 1: two readings in a row decide arrive/leave
  static uint8_t inRow = 0, outRow = 0;
  if (present) {
    outRow = 0;
    if (inRow < 255) inRow++;
  } else {
    inRow = 0;
    if (outRow < 255) outRow++;
  }
  bool wasPresent = smoothMm >= 0;
  if (!present && wasPresent && outRow < 2 && params[P_S2ON] > 0.5f) return;
  if (present && !wasPresent && inRow < 2) return;
  if (!present) {
    oscSensor2(false, 0);
    bool keep = !modReturns() && params[P_S2ON] > 0.5f;
    if (keep && wasPresent && lastX >= 0 && !s2Pickup) {  // values stay: remember where
      heldX = lastX;
      s2HeldDist = lastDist;
    } else if (!keep) {
      modClearHeld();
    }
    s2Pickup = false;  // left again before reaching it: the next visit starts a new pickup
    static uint32_t lastOut = 0;
    for (int i = MOD_SLOTS - 1; i >= 0; i--) modReleaseSlotFade(i, params[P_S2ON] > 0.5f);
    if (smoothMm >= 0 || now - lastOut > 1000) {  // on change, then once per second
      lastOut = now;
      emit(params[P_S2ON] > 0.5f ? "S2 out" : "S2 off");
    }
    smoothMm = -1;
    return;
  }

  smoothMm = smoothMm < 0 ? mm : smoothMm * 0.4f + mm * 0.6f;
  float t = constrain((smoothMm - nearMm) / (farMm - nearMm), 0.0f, 1.0f);
  float x = params[P_S2INV] > 0.5f ? t : 1.0f - t;  // 1 = "max" end
  s2Dist = t;  // display gauge: hand height (0 near .. 1 far), like the pitch hand
  oscSensor2(true, x);

  // Keep mode, hand back: pick the values up where the hand left
  if (modReturns()) modClearHeld();
  if (heldX >= 0) {
    if (!wasPresent) {
      s2Pickup = true;
      pickupSide = x > heldX ? 1 : -1;
    }
    if (s2Pickup) {
      bool reached = fabsf(x - heldX) < 0.02f || (x - heldX) * pickupSide <= 0;
      if (!reached) {
        emitf("S2 %u mm %.2f pickup", mm, x);
        return;
      }
      heldX = -1;
      s2HeldDist = -1;
      s2Pickup = false;
    }
  }
  lastX = x;
  lastDist = t;
  midiUpdateCC(1, (int)params[P_S2CC], x);

  bool emitNow = now - modLastEmit > 100;  // let UI sliders follow at 10/s
  if (emitNow) modLastEmit = now;
  for (int s = 0; s < MOD_SLOTS; s++) {
    int target = slotTarget(s);
    if (target < 0) {
      modFrac[s] = -1;
      continue;
    }
    // Zone: below its start position the slot lets go of its target (back to the base)
    float start = slotStart(s);
    if (x < start) {
      if (modActive[s] >= 0) modReleaseSlotFade(s, true);
      modFrac[s] = -2;
      continue;
    }
    float xs = start > 0 ? (x - start) / (1.0f - start) : x;
    if (modActive[s] != target) {  // hand just arrived (or entered the zone): remember the base value
      bool shared = false;
      for (int o = 0; o < MOD_SLOTS; o++) {
        if (o != s && modActive[o] == target) {  // same target in another slot: share its base
          modBase[s] = modBase[o];
          shared = true;
        }
      }
      int r = modReturning(target);
      if (!shared) modBase[s] = r >= 0 ? retTo[r] : params[target];
      if (r >= 0) retParam[r] = -1;  // hand is back: stop the glide
      modActive[s] = target;
    }
    xs = handCurve(xs, slotCurve(s), 3.0f);  // linear, slow start or fast start
    float frac = slotMin(s) + (slotMax(s) - slotMin(s)) * xs;
    modFrac[s] = constrain(frac, 0.0f, 1.0f);
    const ParamDef &d = PARAM_DEFS[target];
    float v = target == P_CUT || target == P_RMFREQ || target == P_SWRATE ? d.min * powf(d.max / d.min, frac)  // cutoff feels linear in octaves
                              : d.min + frac * (d.max - d.min);
    setParam(target, v);
    if (emitNow) printParam(target);
  }
  emitf("S2 %u mm %.2f", mm, x);
}
