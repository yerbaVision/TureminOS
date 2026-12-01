// Pitch mapping (scales, key, chords, hand curves) and the two distance sensors: bus, multiplexer, sensor task,
// the pitch hand. The mod hand is in mod.ino. Globals in synth_wifi.ino.

// ---------- pitch mapping ----------
const int8_t SCALES[][8] = {
  {0},                          // unused (off)
  {0, 1, 2, 3, 4, 5, 6, 7},     // chromatic (handled separately)
  {0, 2, 4, 5, 7, 9, 11, -1},   // major
  {0, 2, 3, 5, 7, 8, 10, -1},   // natural minor
  {0, 3, 5, 7, 10, -1},         // pentatonic minor
  {0, 2, 4, 7, 9, -1},          // pentatonic major
};

// Nearest note of the scale (relative to root) to a continuous note value
float nearestScaleNote(float x, int scale, int root) {
  if (scale == 1) return roundf(x);
  float best = x, bestDist = 1e9f;
  int octave = (int)floorf((x - root) / 12.0f);
  for (int o = octave - 1; o <= octave + 1; o++) {
    for (int d = 0; d < 8 && SCALES[scale][d] >= 0; d++) {
      float n = root + o * 12 + SCALES[scale][d];
      float dist = fabsf(n - x);
      if (dist < bestDist) {
        bestDist = dist;
        best = n;
      }
    }
  }
  return best;
}

// Response curve of a hand, x and result 0..1. shape 1: slow start (x^p), 2: fast start (mirror image).
// The mod hand uses p = 3 (e.g. volume creeps in, then opens up), the pitch hand a gentler p = 2.
float handCurve(float x, int shape, float p) {
  if (shape == 1) return powf(x, p);
  if (shape == 2) return 1.0f - powf(1.0f - x, p);
  return x;
}
float handCurveInv(float y, int shape, float p) {  // hand position that gives y (display marks)
  if (shape == 1) return powf(y, 1.0f / p);
  if (shape == 2) return 1.0f - powf(1.0f - y, 1.0f / p);
  return y;
}

// Root (pitch class 0..11) of the scale: the chosen key, or the lowest note's
int scaleRoot() {
  int key = (int)params[P_KEY];
  return key >= 1 ? key - 1 : ((int)params[P_LO]) % 12;
}

// Chord tones above `note` in semitones, ascending; returns how many (0..3).
// harm 1 triad / 2 seventh: built from the scale (a pentatonic takes its 7-note scale), so every
// note gets the chord that fits the key. Without a scale, or harm 3: the fixed type "chord".
int chordIntervals(float note, int harm, float *iv) {
  int scale = (int)params[P_SCALE];
  if (harm != 3 && scale >= 2) {
    const int8_t *parent = SCALES[scale == 4 ? 3 : scale == 5 ? 2 : scale];
    int pc = (((int)roundf(note) - (int)roundf(params[P_TRANSP]) - scaleRoot()) % 12 + 12) % 12;
    for (int d = 0; d < 7; d++) {
      if (parent[d] != pc) continue;
      int n = harm == 4 ? 4 : harm == 2 ? 3 : 2;  // 4: seventh + ninth (mod target "Chord")
      for (int c = 0; c < n; c++) {
        int k = d + 2 * (c + 1);
        iv[c] = parent[k % 7] + 12 * (k / 7) - pc;
      }
      return n;
    }
  }
  const int8_t *ch = CHORDS[constrain((int)params[P_CHORD], 0, 11)];
  int n = 0;
  for (int c = 1; c < 4 && ch[c] >= 0 && (harm != 1 || n < 2); c++) iv[n++] = ch[c];
  if (harm == 4 && n < 4) iv[n++] = 14;  // ninth on top of the fixed chord type
  return n;
}

// Colour of a pitch (pos 0 = low .. 1 = high): blue -> green -> red. Board LED and display particles.
void pitchColor(float pos, float &r, float &g, float &bl) {
  float t = 1.0f - constrain(pos, 0.0f, 1.0f);
  r = t < 0.5f ? 1.0f - t * 2 : 0;
  g = t < 0.5f ? t * 2 : 1.0f - (t - 0.5f) * 2;
  bl = t < 0.5f ? 0 : (t - 0.5f) * 2;
}

// Board LED on GPIO 48 (DevKit). On the main board V2.4 the pin switches the sensors' supply ("senspwr")
void boardLed(uint8_t r, uint8_t g, uint8_t b) {
  if (params[P_SENSPWR] < 0.5f) rgbLedWrite(LED_PIN, r, g, b);
}

// Main board V2.4: a VL53L0X that hangs mid-transfer only wakes up without power. GPIO 48 drives the enable of the
// sensor regulator (pull-up on the board = on). The bus lines go low meanwhile so nothing feeds the sensors through them.
void sensorPowerCycle() {
  if (params[P_SENSPWR] < 0.5f) return;
  Wire.end();
  pinMode(SDA_PIN, OUTPUT);
  pinMode(SCL_PIN, OUTPUT);
  digitalWrite(SDA_PIN, LOW);
  digitalWrite(SCL_PIN, LOW);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  vTaskDelay(pdMS_TO_TICKS(60));
  digitalWrite(LED_PIN, HIGH);
  pinMode(SDA_PIN, INPUT);
  pinMode(SCL_PIN, INPUT);
  vTaskDelay(pdMS_TO_TICKS(10));  // VL53L0X boots in ~1.2 ms
  initBus();
  sensorOk[0] = sensorOk[1] = false;
  emit("SENSORS power cycled");
}

void showDistanceColor(float pos) {  // pos 0 = low pitch, 1 = high pitch
  pitchPos = pos;
  uint8_t b = params[P_LED];
  float r, gg, bl;
  pitchColor(pos, r, gg, bl);
  boardLed(r * b, gg * b, bl * b);
}

// A reset of the ESP32 does not reset the sensors. If that happens mid-transfer,
// a device can keep holding SDA low. Clocking SCL until it lets go, then
// sending a STOP, frees the bus (standard I2C bus recovery).
void i2cBusRecover() {
  pinMode(SDA_PIN, INPUT_PULLUP);
  pinMode(SCL_PIN, OUTPUT_OPEN_DRAIN);
  digitalWrite(SCL_PIN, HIGH);
  for (int i = 0; i < 9 && digitalRead(SDA_PIN) == LOW; i++) {
    digitalWrite(SCL_PIN, LOW);
    delayMicroseconds(5);
    digitalWrite(SCL_PIN, HIGH);
    delayMicroseconds(5);
  }
  pinMode(SDA_PIN, OUTPUT_OPEN_DRAIN);  // STOP: SDA low -> high while SCL is high
  digitalWrite(SDA_PIN, LOW);
  delayMicroseconds(5);
  digitalWrite(SDA_PIN, HIGH);
  delayMicroseconds(5);
}

void initBus() {
  Wire.end();
  i2cBusRecover();
  Wire.begin(SDA_PIN, SCL_PIN);
  // 400 kHz (VL53L0X and TCA9548A both allow it): the ST driver needs ~10 ms of register
  // traffic per reading at 100 kHz, about a third of the time between two readings
  Wire.setClock(400000);
  muxChannel = -1;
  Wire.beginTransmission(MUX_ADDR);
  muxPresent = Wire.endTransmission() == 0;
}

// ch = logical sensor (0 pitch, 1 modulation); "swapsens" swaps the mux channels
void muxSelect(int ch) {
  if (!muxPresent) return;
  if (params[P_SWAPSENS] > 0.5f) ch ^= 1;
  ch = constrain((int)params[ch ? P_MUXCH2 : P_MUXCH1], 0, 7);  // "muxch1/2": the lines on other channels (perfboard 2026-10-30: 0 and 2)
  if (ch == muxChannel) return;  // every I2C transfer costs CPU on the audio core
  Wire.beginTransmission(MUX_ADDR);
  Wire.write(1 << ch);
  muxChannel = Wire.endTransmission() == 0 ? ch : -1;
}

// A reset of the ESP32 does not reset the sensors. One that was mid-measurement can
// stay in a state where begin() fails. A soft reset (register 0xBF: 0 then 1) puts it
// back to its power-up state; it needs ~1.2 ms to boot afterwards.
void sensorSoftReset() {
  const uint8_t SOFT_RESET = 0xBF;
  for (uint8_t v = 0; v <= 1; v++) {
    Wire.beginTransmission(VL53L0X_I2C_ADDR);
    Wire.write(SOFT_RESET);
    Wire.write(v);
    Wire.endTransmission();
    delay(5);
  }
}

bool initSensor(int i) {
  if (i > 0 && !muxPresent) return false;  // second sensor needs the mux
  // The bus is locked per attempt only: a missing sensor must not hold it for ~100 ms (the knob chip on the same
  // bus lost detents while a sensor was unplugged, board V2 2026-11-14)
  for (int attempt = 0; attempt < 3; attempt++) {
    {
      I2cLock lock;
      muxSelect(i);
      sensorSoftReset();
      // Sensitivity (sensrange): high = the long-range preset (signal limit 0.1 MCPS, longer laser pulses): reaches
      // further, a little more noise and more sensitive to daylight; low = the default with a stricter signal limit
      // (0.4 instead of 0.25 MCPS): weak echoes count as "no hand", steadier but a shorter reach. Fast mode wins.
      int range = (int)params[P_SENSRANGE];
      auto mode = params[P_SENSFAST] > 0.5f ? Adafruit_VL53L0X::VL53L0X_SENSE_HIGH_SPEED
                  : range >= 2              ? Adafruit_VL53L0X::VL53L0X_SENSE_LONG_RANGE
                                            : Adafruit_VL53L0X::VL53L0X_SENSE_DEFAULT;
      if (lox[i].begin(VL53L0X_I2C_ADDR, false, &Wire, mode)) {
        // the library's high-speed preset left the budget at ~30 ms; set it explicitly
        if (params[P_SENSFAST] > 0.5f) lox[i].setMeasurementTimingBudgetMicroSeconds(20000);
        else if (range <= 0)
          lox[i].setLimitCheckValue(VL53L0X_CHECKENABLE_SIGNAL_RATE_FINAL_RANGE, (FixPoint1616_t)(0.4 * 65536));
        return true;
      }
    }
    Serial.printf("Sensor %d init attempt %d failed (status %d)\n", i + 1, attempt + 1,
                  (int)lox[i].Status);
    delay(20);
  }
  return false;
}

// "sensdiag": n single measurements per sensor with signal and ambient light (MCPS), the way to tell a weak/broken
// module from a good one (healthy: hand at ~15 cm > ~5 MCPS signal, status 0; broken: ~0.3 MCPS, status 2). Both are
// re-initialised afterwards (the scheduler's measurement in flight is lost).
void sensorDiag(int n) {
  n = constrain(n, 1, 20);
  for (int i = 0; i < 2; i++) {
    int ch = constrain((int)params[(i ^ (params[P_SWAPSENS] > 0.5f ? 1 : 0)) ? P_MUXCH2 : P_MUXCH1], 0, 7);
    const char *where = ch == 0 ? "J7 left" : ch == 1 ? "J8 right" : "?";
    if (!sensorOk[i]) { emitf("SENSDIAG %d (%s, mux %d) not ready", i + 1, where, ch); continue; }
    float sig = 0, amb = 0, mm = 0, mmMin = 9999, mmMax = 0;
    int ok = 0, st[6] = {0, 0, 0, 0, 0, 0};
    for (int k = 0; k < n; k++) {
      VL53L0X_RangingMeasurementData_t m;
      {
        I2cLock lock;
        muxSelect(i);
        lox[i].rangingTest(&m, false);
      }
      st[m.RangeStatus < 5 ? m.RangeStatus : 5]++;
      sig += m.SignalRateRtnMegaCps / 65536.0f;
      amb += m.AmbientRateRtnMegaCps / 65536.0f;
      if (m.RangeStatus != 4) {
        ok++;
        mm += m.RangeMilliMeter;
        mmMin = fminf(mmMin, m.RangeMilliMeter);
        mmMax = fmaxf(mmMax, m.RangeMilliMeter);
      }
      vTaskDelay(pdMS_TO_TICKS(5));
    }
    emitf("SENSDIAG %d (%s, mux %d): signal %.2f MCPS, ambient %.2f MCPS, %d/%d ranged, %.0f mm (%.0f-%.0f), status 0:%d 2:%d 4:%d",
          i + 1, where, ch, sig / n, amb / n, ok, n, ok ? mm / ok : 0, ok ? mmMin : 0, ok ? mmMax : 0, st[0], st[2], st[4]);
  }
  sensorOk[0] = sensorOk[1] = false;  // the scheduler starts clean
}

// True when a new reading was collected; mm = NO_RANGE when there is no target
bool readSensor(int i, uint16_t &mm, uint8_t &status) {
  I2cLock lock;
  muxSelect(i);
  if (!lox[i].isRangeComplete()) return false;
  mm = lox[i].readRangeResult();
  status = lox[i].readRangeStatus();
  return true;
}

// One step of the sensor scheduler: retries missing sensors and runs one single-shot
// measurement at a time (pattern S1, S1, S2).
void sensorStep() {
  static uint32_t lastTry[2] = {0, 0};
  if (demoUntil && (int32_t)(demoUntil - millis()) > 0) return;  // "demo" sets the hands
  if (fakeUntil) {  // "fake": distances from the USB cable, one reading per sensor every 30 ms
    static uint32_t lastFake = 0;
    if ((int32_t)(fakeUntil - millis()) <= 0) {
      fakeUntil = 0;
      handleSensor1(NO_RANGE, 4); handleSensor1(NO_RANGE, 4);  // hands leave (two readings: debounce)
      handleSensor2(NO_RANGE, 4); handleSensor2(NO_RANGE, 4);
      return;
    }
    modTick();
    if (millis() - lastFake < 30) return;
    lastFake = millis();
    handleSensor1(fakeMm[0], fakeMm[0] == NO_RANGE ? 4 : 0);
    if (params[P_S2ON] > 0.5f) handleSensor2(fakeMm[1], fakeMm[1] == NO_RANGE ? 4 : 0);
    return;
  }
  modTick();  // sensor 2 targets gliding back after the hand left
  {  // MIDI in: the mod wheel plays the mod hand (its targets, zones, curves), the sensor rests meanwhile
    static uint32_t lastWheel = 0;
    static bool wheelWas = false;
    bool wheel = midiWheel > 0.005f && params[P_MIDIIN] > 0.5f && params[P_S2ON] > 0.5f;
    if (wheel && millis() - lastWheel >= 30) {
      lastWheel = millis();
      float nearMm = params[P_S2NEAR], farMm = max((float)params[P_S2FAR], nearMm + 20.0f);
      float x = midiWheel, t = params[P_S2INV] > 0.5f ? x : 1.0f - x;  // inverse of handleSensor2
      handleSensor2((uint16_t)(nearMm + t * (farMm - nearMm)), 0);
    } else if (!wheel && wheelWas) {
      handleSensor2(NO_RANGE, 4);
      handleSensor2(NO_RANGE, 4);
    }
    wheelWas = wheel;
  }
  bool s2On = muxPresent && params[P_S2ON] > 0.5f;
  static bool s2WasOn = false;
  if (s2WasOn && !s2On) handleSensor2(NO_RANGE, 4);  // switched off: release its target
  s2WasOn = s2On;

  // Retry missing sensors every 2 s without blocking WiFi/UI; after 10 failed rounds only every 10 s
  static uint8_t fails[2] = {0, 0}, cycles = 0, rounds[2] = {0, 0};
  for (int i = 0; i < 2; i++) {
    bool wanted = i == 0 || s2On;
    uint32_t every = rounds[i] >= 10 ? 10000 : 2000;
    if (!wanted || sensorOk[i] || millis() - lastTry[i] < every) continue;
    lastTry[i] = millis();
    if (i == 0) {
      I2cLock lock;
      handPresent = false;
      initBus();
    } else {
      modSensorLost();
    }
    sensorOk[i] = initSensor(i);
    rounds[i] = sensorOk[i] ? 0 : (rounds[i] < 255 ? rounds[i] + 1 : 255);
    fails[i] = sensorOk[i] ? 0 : fails[i] + 1;
    if (sensorOk[i]) cycles = 0;
    if (fails[i] >= 3 && cycles < 2) {  // ~6 s without an answer: power both sensors off and on (main board only);
      fails[0] = fails[1] = 0;          // twice at most, a sensor that is not plugged in must not keep the other one down
      cycles++;
      I2cLock lock;
      sensorPowerCycle();
    }
    if (sensorOk[i]) emitf("Sensor %d ready (timing budget %lu us)", i + 1, (unsigned long)lox[i].getMeasurementTimingBudgetMicroSeconds());
    else emitf("ERR sensor %d not responding - check wiring or replug USB", i + 1);
  }

  // One single-shot measurement at a time, pattern S1, S1, S2
  static int active = -1;  // sensor currently measuring
  static uint32_t started = 0;
  // Shortest measurement seen per sensor (ms, 0 = none yet). Asking "done?" is an I2C transfer;
  // every millisecond that took a third of the audio core. So the first question comes just
  // before a measurement can be done. If one is done by then, the value moves down by itself.
  static uint16_t quickest[2] = {0, 0};
  static uint8_t slot = 0;

  // Sensors swapped or speed mode changed: both are re-initialised
  static bool swapped = params[P_SWAPSENS] > 0.5f, fast = params[P_SENSFAST] > 0.5f;
  static int rangeSet = (int)params[P_SENSRANGE];
  if ((params[P_SENSFAST] > 0.5f) != fast || (int)params[P_SENSRANGE] != rangeSet) {
    fast = params[P_SENSFAST] > 0.5f;
    rangeSet = (int)params[P_SENSRANGE];
    quickest[0] = quickest[1] = 0;
    active = -1;
    handPresent = false;
    modSensorLost();
    sensorOk[0] = sensorOk[1] = false;
    lastTry[0] = lastTry[1] = millis() - 2000;
    emitf("OK sensors %s, sensitivity %s", fast ? "fast (20 ms)" : "normal speed (33 ms)",
          rangeSet <= 0 ? "low" : rangeSet == 1 ? "mid" : "high");
    return;
  }
  if ((params[P_SWAPSENS] > 0.5f) != swapped) {
    swapped = !swapped;
    active = -1;
    handPresent = false;
    modSensorLost();
    sensorOk[0] = sensorOk[1] = false;
    lastTry[0] = lastTry[1] = millis() - 2000;  // retry right away
    emit(swapped ? "OK sensors swapped" : "OK sensors normal");
    return;
  }
  if (active < 0) {
    bool s1 = sensorOk[0] && !s1Paused;
    bool s2 = s2On && sensorOk[1];
    int next = -1;
    if (s2 && ((gameOwnsHands() || handsStreaming() || duoOn() ? slot % 2 == 1 : slot % 3 == 2) || !s1)) next = 1;  // Pong, duo: both hands equally often
    else if (s1) next = 0;
    slot++;
    if (next >= 0) {
      I2cLock lock;
      muxSelect(next);
      uint32_t t0 = micros();
      bool startedOk = lox[next].startRange();
      senStartUs += micros() - t0;
      if (startedOk) {
        active = next;
        started = millis();
      } else {
        sensorOk[next] = false;
      }
    }
  } else {
    uint16_t mm;
    uint8_t status;
    if (millis() - started + 2 < quickest[active]) return;
    uint16_t took = millis() - started;  // before the read-out, which takes ~2 ms itself
    uint32_t t0 = micros();
    if (readSensor(active, mm, status)) {
      if (!quickest[active] || took < quickest[active]) quickest[active] = took;
      senReadUs += micros() - t0;
      senWaitUs += (millis() - started) * 1000;
      senTimed = senTimed + 1;
      int i = active;
      active = -1;
      sensorReads[i] = sensorReads[i] + 1;
      calibFeed(i, mm, status);
      if (i == 0) handleSensor1(mm, status);
      else if (!(midiWheel > 0.005f && params[P_MIDIIN] > 0.5f)) handleSensor2(mm, status);  // the mod wheel has it
    } else if (millis() - started > 200) {  // a measurement takes ~33 ms
      emitf("ERR sensor %d stopped - restarting it", active + 1);
      sensorOk[active] = false;
      if (active == 0) handPresent = false;
      else modSensorLost();
      active = -1;
    }
  }
}

// Sensors run in their own task on core 0, away from the audio task (core 1). Each measurement
// is a series of short I2C transfers, and those are CPU work: in loop() they waited for the audio
// task (rate fell from ~21 to ~11/s with heavy patches), on core 1 above the audio task they took
// up to a third of its core (heavy patches were no longer rendered in real time).
void sensorTask(void *) {
  { I2cLock lock; initBus(); sensorPowerCycle(); }  // again, from this task: the I2C driver's interrupt then lives on this core (0)
  // Soft start (2026-11-04): no readings until 2 s after the network came up, so a hand over a sensor plays no tone
  // while WiFi starts (that load browned out the breadboard Turemin at power-up)
  while (!netUpMs || millis() - netUpMs < 2000) vTaskDelay(pdMS_TO_TICKS(50));
  while (true) {
    sensorStep();
    vTaskDelay(1);  // 1 ms between polls; a measurement takes ~33 ms
  }
}

// Sensor 1: hand distance -> pitch (plus hold, LED, MIDI CC, Hue position)
void handleSensor1(uint16_t mm, uint8_t status) {
  static float smoothMm = -1;
  static float currentNote = -1;
  // Last played state, latched by hold
  static float lastNote = -1, lastT = 0, lastPos = 0;
  static uint16_t lastMm = 0;
  uint32_t now = millis();

  if (gameOwnsHands()) {  // Pong, duel: the hand plays the game, the theremin voice rests
    handPresent = false;
    gameSensor(0, mm, status);
    return;
  }
  // Drums as a solo instrument: this hand plays them, the theremin voice rests
  if (drumSolo()) {
    smoothMm = -1;
    currentNote = -1;
    drumsHand(mm, status);
    return;
  }
  drumHandPresent = false;

  // Hold: keep sounding the last played note, ignore the sensor
  if (params[P_HOLD] > 0.5f) {
    smoothMm = -1;
    if (lastNote < 0) {  // nothing played yet: hold silence
      handPresent = false;
      emitf("%7lu ms  Out of range  HOLD", now);
      return;
    }
    targetSemi = lastNote;
    handT = lastT;
    handPresent = true;
    showDistanceColor(lastPos);
    int n = (int)roundf(lastNote);
    emitf("%7lu ms  %4u mm  (status 0)  %7.1f Hz  %s%d  HOLD", now, lastMm, noteHz(lastNote),
          NOTE_NAMES[n % 12], n / 12 - 1);
    return;
  }

  float nearMm = params[P_NEAR];
  float farMm = max((float)params[P_FAR], nearMm + 20.0f);

  // Debounce: two readings in a row decide "hand came" / "hand left", so a single
  // ghost reading or a single dropout does not start or cut the sound
  static uint8_t inRow = 0, outRow = 0;
  bool valid = mm != NO_RANGE && status != 4 && mm >= MIN_MM && mm <= farMm;
  if (valid) {
    outRow = 0;
    if (inRow < 255) inRow++;
  } else {
    inRow = 0;
    if (outRow < 255) outRow++;
  }
  if (!valid && handPresent && outRow < 2) return;
  if (valid && !handPresent && inRow < 2) return;

  static bool pitchKept = false;  // #85: the hand left, the last note keeps sounding ("Pitch hand leaves" = keep note)
  if (!valid) {
    smoothMm = -1;
    if (params[P_PKEEP] > 0.5f && handPresent && lastNote >= 0) {
      if (!pitchKept) emitf("%7lu ms  Out of range  KEEP", now);
      pitchKept = true;
      return;
    }
    pitchKept = false;
    handPresent = false;
    boardLed(0, 0, 0);
    emitf("%7lu ms  Out of range", now);
    return;
  }
  pitchKept = false;

  // Light smoothing against the ~±8 mm sensor noise
  smoothMm = smoothMm < 0 ? mm : smoothMm * 0.4f + mm * 0.6f;

  float t = constrain((smoothMm - nearMm) / (farMm - nearMm), 0.0f, 1.0f);
  handT = t;
  midiUpdateCC(0, (int)params[P_MIDICC], 1.0f - t);
  float pos = params[P_INV] > 0.5f ? t : 1.0f - t;  // 1 = highest pitch
  handPosNow = pos;  // the pitch sweep blends with it (audio.ino)
  float lo = params[P_LO];
  float note = lo + handCurve(pos, (int)params[P_PCURVE], 2.0f) * params[P_OCT] * 12.0f;

  int scale = (int)params[P_SCALE];
  if (scale > 0) {
    int root = scaleRoot();
    float candidate = nearestScaleNote(note, scale, root);
    // Hysteresis: only switch when clearly closer to the new note
    if (currentNote < 0 || fabsf(note - candidate) + 0.15f < fabsf(note - currentNote)) {
      currentNote = candidate;
    }
    note = currentNote;
  } else {
    currentNote = -1;
  }

  if (params[P_BKFOLLOW] > 0.5f) {  // backing track "Follow chords": the nearest note of the chord that plays
    int pcs[4], pn = backingTones(pcs);
    if (pn > 0) {
      int base = (int)roundf(note), best = base, bestD = 99;
      for (int d = -6; d <= 6; d++)
        for (int k = 0; k < pn; k++)
          if ((((base + d) % 12) + 12) % 12 == pcs[k] && abs(d) < bestD) { bestD = abs(d); best = base + d; }
      note = (float)best;
    }
  }
  note += roundf(params[P_TRANSP]);  // transpose: after the scale, so scale and key move along
  targetSemi = note;
  handPresent = true;
  showDistanceColor(pos);
  lastNote = note;
  lastT = t;
  lastPos = pos;
  lastMm = mm;

  int n = (int)roundf(note);
  emitf("%7lu ms  %4u mm  (status %u)  %7.1f Hz  %s%d", now, mm, status, noteHz(note),
        NOTE_NAMES[n % 12], n / 12 - 1);
}

// Pitch sweep (#86): the notes it steps through with "Snap to scale" = the scale notes from lo to lo + oct (chromatic
// without a scale), transpose included; rebuilt from loop() when one of them changes, read by the audio task
void sweepTableTick() {
  static float sig = -1;
  float now = params[P_LO] + params[P_OCT] * 100 + params[P_SCALE] * 1e4f + params[P_KEY] * 1e5f + params[P_TRANSP] * 1e6f;
  if (now == sig) return;
  sig = now;
  float lo = params[P_LO], hi = lo + params[P_OCT] * 12.0f, tr = roundf(params[P_TRANSP]);
  int scale = (int)params[P_SCALE], root = scaleRoot(), n = 0;
  float last = -1000;
  for (int st = (int)ceilf(lo); st <= (int)floorf(hi) && n < 96; st++) {
    float note = scale > 0 ? nearestScaleNote((float)st, scale, root) : (float)st;
    if (note < lo - 0.01f || note > hi + 0.01f || note == last) continue;
    swNotes[n++] = note + tr;
    last = note;
  }
  swNoteCount = n;
}
