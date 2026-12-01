// Duo: the left (mod) hand plays a second voice instead of modulating (duo 1, setup). Same pitch mapping as the pitch
// hand (lo, oct, scale, key, transpose, curve) over the left sensor's own range (s2near/s2far), shifted by duooct
// octaves. The voice itself is in the audio task (audio.ino: plain oscillator duowave, envelope 12 ms in / duorel out).
// While it runs both sensors measure equally often (sensors.ino), like in the two-hand games.
// Not yet: MIDI for the second voice.

static bool duoWas = false;  // the last left-hand reading went to the duo voice

bool duoOn() {
  return params[P_DUO] > 0.5f && params[P_S2ON] > 0.5f && !gameOwnsHands();
}

void duoSensor(uint16_t mm, uint8_t status) {
  static float smoothMm = -1, current = -1;
  static uint8_t inRow = 0, outRow = 0;
  if (!duoWas) modSensorLost();  // switched from modulating: let the mod targets go back
  duoWas = true;
  float nearMm = params[P_S2NEAR];
  float farMm = max((float)params[P_S2FAR], nearMm + 20.0f);
  bool valid = mm != NO_RANGE && status != 4 && mm >= MIN_MM && mm <= farMm;
  if (valid) { outRow = 0; if (inRow < 255) inRow++; }
  else { inRow = 0; if (outRow < 255) outRow++; }
  if (!valid && duoPresent && outRow < 2) return;  // debounce like the pitch hand
  if (valid && !duoPresent && inRow < 2) return;
  if (!valid) {
    if (duoPresent) emitf("DUO out");
    duoPresent = false;
    smoothMm = -1;
    return;
  }
  smoothMm = smoothMm < 0 ? mm : smoothMm * 0.4f + mm * 0.6f;
  float t = constrain((smoothMm - nearMm) / (farMm - nearMm), 0.0f, 1.0f);
  float pos = params[P_INV] > 0.5f ? t : 1.0f - t;
  float note = params[P_LO] + handCurve(pos, (int)params[P_PCURVE], 2.0f) * params[P_OCT] * 12.0f;
  int scale = (int)params[P_SCALE];
  if (scale > 0) {
    float candidate = nearestScaleNote(note, scale, scaleRoot());
    if (current < 0 || fabsf(note - candidate) + 0.15f < fabsf(note - current)) current = candidate;
    note = current;
  } else {
    current = -1;
  }
  note += roundf(params[P_TRANSP]) + 12.0f * roundf(params[P_DUOOCT]);
  duoTarget = note;
  duoPresent = true;
  int n = (int)roundf(note);
  emitf("DUO %u mm %s%d", mm, NOTE_NAMES[((n % 12) + 12) % 12], n / 12 - 1);
}

// Called while duo is off (mod.ino path): forget the state, so turning it on again starts clean
void duoIdle() {
  duoPresent = false;
  duoWas = false;
}
