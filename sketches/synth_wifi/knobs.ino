// Four soft knobs in the row under the display (enclosure V2: encoders 1-4, the big menu knob is encoder.ino).
// Turn = change the knob's target (k1tgt..k4tgt, an index into MOD_TARGETS like s2tgt), press = a button action
// (k1btn..k4btn, ButtonAction like btn1s). A toast on the display shows the new value.
//
// Hardware layer: knobsProbe()/knobsPoll() below, two kinds:
// - Adafruit I2C Quad Rotary Encoder (PID 5752, seesaw firmware on an ATtiny817, I2C 0x49 on the main bus next to the
//   mux; devices upstream of the TCA9548A answer whatever channel is selected). It counts the detents itself, so
//   polling every 20 ms loses nothing. The seesaw needs ~0.3 ms before each answer.
// - TCA9555 on main board V2.x (0x20, port 0 = A/B of encoder n on bits 2n/2n+1, port 1 = push switches on bits 0..3,
//   internal pull-ups, INT -> GPIO 15 on every change). The chip only shows levels: every edge raises INT, the task
//   reads both ports at once (~80 us) and decodes the quadrature itself (4 steps per EC11 detent). GPIO 15 is
//   button 1 on the DevKit, so it is only taken when the chip answers (buttonPin15Taken).
// Its own task on core 0, never in loop(). The Adafruit board is looked for first.

const uint8_t SS_ADDR = 0x49;
const uint8_t SS_STATUS = 0x00, SS_HW_ID = 0x01;
const uint8_t SS_GPIO = 0x01, SS_DIRCLR_BULK = 0x03, SS_BULK = 0x04, SS_BULK_SET = 0x05, SS_PULLENSET = 0x0B;
const uint8_t SS_ENCODER = 0x11, SS_ENC_DELTA = 0x40;  // + encoder number 0..3
const uint8_t SS_SWITCH_PIN[4] = {12, 14, 17, 9};      // push switches of encoders 0..3 (Adafruit example)
const int KNOB_DIR = 1;                                // seesaw board: -1 if clockwise turns the wrong way
const int TCA_DIR = -1;  // main board V2.5: A/B of SW4-SW7 are wired the other way round (measured 2026-11-14)
const int KNOB_PARAM_TGT[4] = {P_K1TGT, P_K2TGT, P_K3TGT, P_K4TGT};
const int KNOB_PARAM_BTN[4] = {P_K1BTN, P_K2BTN, P_K3BTN, P_K4BTN};

const uint8_t TCA_ADDR = 0x20, TCA_INT_PIN = 15;
const int KNOB_STEPS = 4;
const int KNOB_MAX_STEP = 8;
const uint32_t KNOB_LONG_MS = 500;  // hold a knob this long: next page  // detents per poll (20 ms) a hand can do; more = a broken transfer  // quadrature steps per detent (EC11, 20 detents / 20 pulses)

enum KnobHw { KNOB_HW_NONE, KNOB_HW_SEESAW, KNOB_HW_TCA };
TaskHandle_t knobTaskHandle = nullptr;
volatile int knobHw = KNOB_HW_NONE;
volatile int knobDelta[4];         // detents not yet applied (knob task adds, loop() takes)
volatile uint8_t knobPressMask;    // short presses not yet handled (on release)
volatile uint8_t knobLongMask;     // held 0.5 s: next knob page
volatile uint8_t knobDown;         // switches held right now (for the "knobs" status)
volatile uint32_t knobPolls, knobErrors;
portMUX_TYPE knobMux = portMUX_INITIALIZER_UNLOCKED;

bool ssWrite(uint8_t base, uint8_t reg, uint32_t value) {
  I2cLock lock;
  Wire.beginTransmission(SS_ADDR);
  Wire.write(base);
  Wire.write(reg);
  for (int s = 24; s >= 0; s -= 8) Wire.write((uint8_t)(value >> s));
  return Wire.endTransmission() == 0;
}

bool ssRead(uint8_t base, uint8_t reg, uint8_t *buf, int n) {
  I2cLock lock;  // request, wait, read-out and the copy out of Wire's buffer in one piece
  Wire.beginTransmission(SS_ADDR);
  Wire.write(base);
  Wire.write(reg);
  if (Wire.endTransmission() != 0) return false;
  delayMicroseconds(300);  // the seesaw needs time to prepare the answer (the Adafruit library waits 250 us)
  if (Wire.requestFrom(SS_ADDR, (uint8_t)n) != n) return false;
  for (int i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

uint32_t ssSwitchMask() {
  uint32_t m = 0;
  for (int i = 0; i < 4; i++) m |= 1UL << SS_SWITCH_PIN[i];
  return m;
}

// TCA9555: both input ports in one read (reading also clears INT)
bool tcaRead(uint8_t &p0, uint8_t &p1) {
  I2cLock lock;
  Wire.beginTransmission(TCA_ADDR);
  Wire.write(0x00);  // input port 0, then port 1
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(TCA_ADDR, (uint8_t)2) != 2) return false;
  p0 = Wire.read();
  p1 = Wire.read();
  return true;
}

void knobIsr() {  // IRAM_ATTR on its declaration in synth_wifi.ino
  BaseType_t woken = pdFALSE;
  if (knobTaskHandle) vTaskNotifyGiveFromISR(knobTaskHandle, &woken);
  if (woken) portYIELD_FROM_ISR();
}

// ---------- TCA9555 quadrature (host test: tools/test_knob_quad.sh) ----------
// Quadrature of the TCA9555 inputs: steps since the last call per encoder (+ = one direction), switches held
uint8_t tcaLastAB = 0;
int tcaAcc[4];

void tcaDecode(uint8_t p0, uint8_t p1, int delta[4], uint8_t &down) {
  // index = old AB << 2 | new AB; invalid jumps (a step missed) count 0
  static const int8_t QUAD[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
  down = 0;
  for (int e = 0; e < 4; e++) {
    uint8_t was = (tcaLastAB >> (2 * e)) & 3, now = (p0 >> (2 * e)) & 3;
    tcaAcc[e] += QUAD[was << 2 | now];
    delta[e] = 0;
    if (now == 3 && abs(tcaAcc[e]) >= KNOB_STEPS / 2) {  // back at a detent (both high): a missed state still counts
      delta[e] = TCA_DIR * (tcaAcc[e] > 0 ? 1 : -1);
      tcaAcc[e] = 0;
    } else if (now == 3) tcaAcc[e] = 0;
    if (!(p1 & (1 << e))) down |= 1 << e;
  }
  tcaLastAB = p0;
}
// ---------- end quadrature ----------

// Finds the knob hardware; true if found (switch inputs set up, counters emptied)
bool knobsProbe() {
  uint8_t id = 0;
  if (ssRead(SS_STATUS, SS_HW_ID, &id, 1) && (id == 0x55 || (id >= 0x84 && id <= 0x89))) {
    uint32_t m = ssSwitchMask();
    bool ok = ssWrite(SS_GPIO, SS_DIRCLR_BULK, m) && ssWrite(SS_GPIO, SS_PULLENSET, m) && ssWrite(SS_GPIO, SS_BULK_SET, m);
    uint8_t b[4];
    for (int e = 0; e < 4; e++) ok = ok && ssRead(SS_ENCODER, SS_ENC_DELTA + e, b, 4);  // forget turns before start
    if (ok) {
      knobHw = KNOB_HW_SEESAW;
      emitf("KNOBS seesaw 0x%02X (hw id 0x%02X)", SS_ADDR, id);
      return true;
    }
  }
  uint8_t p0, p1;
  if (tcaRead(p0, p1)) {  // TCA9555 (board V2): power-on default is all inputs, nothing to set up
    tcaLastAB = p0;
    for (int e = 0; e < 4; e++) tcaAcc[e] = 0;
    if (!buttonPin15Taken) {
      buttonPin15Taken = true;
      pinMode(TCA_INT_PIN, INPUT_PULLUP);  // 10k pull-up on the board too
      attachInterrupt(digitalPinToInterrupt(TCA_INT_PIN), knobIsr, FALLING);
    }
    knobHw = KNOB_HW_TCA;
    vTaskPrioritySet(nullptr, 18);  // just under the sensor task: read each edge before the next one comes
    emitf("KNOBS tca9555 0x%02X (INT GPIO %d, button 1 off)", TCA_ADDR, TCA_INT_PIN);
    return true;
  }
  knobHw = KNOB_HW_NONE;
  return false;
}

// One poll: detents since the last poll (+ = clockwise) and the switches held now (bit n = knob n)
bool knobsPoll(int delta[4], uint8_t &down) {
  if (knobHw == KNOB_HW_TCA) {
    uint8_t p0, p1;
    if (!tcaRead(p0, p1)) return false;
    tcaDecode(p0, p1, delta, down);
    return true;
  }
  if (knobHw != KNOB_HW_SEESAW) return false;
  // Each delta read also clears that counter: keep the ones that came through even if a later read fails.
  // More than KNOB_MAX_STEP detents in 20 ms is not a hand but a broken transfer: dropped.
  uint8_t b[4];
  bool ok = true;
  for (int e = 0; e < 4; e++) {
    delta[e] = 0;
    if (!ssRead(SS_ENCODER, SS_ENC_DELTA + e, b, 4)) {
      ok = false;
      continue;
    }
    int32_t v = (int32_t)((uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3]);
    if (abs(v) > KNOB_MAX_STEP) ok = false;
    else delta[e] = KNOB_DIR * v;
  }
  down = knobDown;  // unchanged if the switch read fails
  if (!ssRead(SS_GPIO, SS_BULK, b, 4)) return false;
  uint32_t pins = (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
  down = 0;
  for (int i = 0; i < 4; i++)
    if (!(pins & (1UL << SS_SWITCH_PIN[i]))) down |= 1 << i;  // pull-up: low = pressed
  return ok;
}

void knobTask(void *) {
  vTaskDelay(pdMS_TO_TICKS(1500));  // the sensor task re-initialises the bus first (initBus)
  uint8_t last = 0;
  uint32_t nextProbe = 0;
  int fails = 0;
  for (;;) {
    if (knobHw == KNOB_HW_TCA) ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(20));  // wake on every edge (INT), else 50/s
    else vTaskDelay(pdMS_TO_TICKS(20));
    if (knobHw == KNOB_HW_NONE) {
      if (millis() < nextProbe) continue;
      nextProbe = millis() + 5000;  // plugged in later: found within 5 s
      if (!knobsProbe()) continue;
      last = 0;
      fails = 0;
    }
    int d[4];
    uint8_t down;
    bool polled = knobsPoll(d, down);
    if (!polled && knobHw == KNOB_HW_SEESAW) {  // part of the poll may have come through: keep those turns
      portENTER_CRITICAL(&knobMux);
      for (int i = 0; i < 4; i++) knobDelta[i] += d[i];
      portEXIT_CRITICAL(&knobMux);
    }
    if (!polled) {
      knobErrors = knobErrors + 1;
      if (++fails >= 10) {  // unplugged: look for it again
        knobHw = KNOB_HW_NONE;
        emit("KNOBS lost");
      }
      continue;
    }
    fails = 0;
    knobPolls = knobPolls + 1;
    // short press = released before 0.5 s, long press = still held after 0.5 s (fires once, no short press then)
    static uint32_t downSince[4];
    static uint8_t longDone = 0;
    uint8_t shortP = 0, longP = 0;
    uint32_t now = millis();
    for (int i = 0; i < 4; i++) {
      uint8_t bit = 1 << i;
      if ((down & bit) && !(last & bit)) downSince[i] = now;
      if ((down & bit) && !(longDone & bit) && now - downSince[i] >= KNOB_LONG_MS) {
        longP |= bit;
        longDone |= bit;
      }
      if (!(down & bit) && (last & bit)) {
        if (!(longDone & bit)) shortP |= bit;
        longDone &= ~bit;
      }
    }
    portENTER_CRITICAL(&knobMux);
    for (int i = 0; i < 4; i++) knobDelta[i] += d[i];
    knobPressMask |= shortP;
    knobLongMask |= longP;
    knobDown = down;
    portEXIT_CRITICAL(&knobMux);
    last = down;
  }
}

void knobsSetup() {
  xTaskCreatePinnedToCore(knobTask, "knobs", 2560, nullptr, 2, &knobTaskHandle, 0);
}

// Turns target p by n detents (sign = direction), like the display menu but faster when turned quickly
// Knob turns glide: a detent moves the target, the value follows in ~50 ms (knobGlideTick, from loop). A jump of 2 %
// per detent was audible as a step (zipper noise) on drive, cutoff, echo, reverb ...
struct KnobGlide { int p; float target; };
KnobGlide knobGlides[6] = {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}};

float knobValue(int p) {  // where the value is heading (the target while it glides)
  for (auto &g : knobGlides) if (g.p == p) return g.target;
  return params[p];
}

void knobTurn(int p, int n) {
  const ParamDef &d = PARAM_DEFS[p];
  float fast = abs(n) >= 3 ? 3.0f : 1.0f;  // >= 3 detents in 20 ms: big steps
  float base = knobValue(p), v;
  if (p == P_CUT || p == P_RMFREQ) v = base * powf(2.0f, n * fast / 24.0f);  // 1/24 octave per detent
  else if (p == P_BPM) v = base + n * fast;
  else v = base + n * fast * (d.max - d.min) / 100.0f;     // 1 % of the range per detent (2 % was audible as a step)
  v = constrain(v, d.min, d.max);
  if (p == P_BPM) {  // a tempo does not glide
    changeParam(p, v);
    return;
  }
  KnobGlide *slot = nullptr;
  for (auto &g : knobGlides) if (g.p == p) slot = &g;
  for (auto &g : knobGlides) if (!slot && g.p < 0) slot = &g;
  if (!slot) {  // all busy (six parameters at once): finish the first one now
    changeParam(knobGlides[0].p, knobGlides[0].target);
    slot = &knobGlides[0];
  }
  slot->p = p;
  slot->target = v;
}

void knobGlideTick() {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (now - last < 4) return;
  last = now;
  for (auto &g : knobGlides) {
    if (g.p < 0) continue;
    const ParamDef &d = PARAM_DEFS[g.p];
    float cur = params[g.p];
    if (fabsf(g.target - cur) <= (d.max - d.min) * 0.001f + fabsf(g.target) * 0.002f) {
      changeParam(g.p, g.target);  // there: once with everything that goes with a change (apps, autosave, "Name*")
      g.p = -1;
      continue;
    }
    float next = (g.p == P_CUT || g.p == P_RMFREQ) && cur > 0 ? cur * powf(g.target / cur, 0.15f) : cur + (g.target - cur) * 0.15f;
    setParam(g.p, next);  // ~95 % after ~90 ms
  }
}

void knobToast(int knob, int tgt, int p) {
  char t[32];
  const ParamDef &d = PARAM_DEFS[p];
  if (p == P_CUT) {
    if (knobValue(p) >= 1000) snprintf(t, sizeof(t), "%s %.1f kHz", TARGET_NAMES[tgt], knobValue(p) / 1000.0f);
    else snprintf(t, sizeof(t), "%s %d Hz", TARGET_NAMES[tgt], (int)knobValue(p));
  } else if (p == P_BPM) snprintf(t, sizeof(t), "%s %d", TARGET_NAMES[tgt], (int)params[p]);
  else snprintf(t, sizeof(t), "%s %d%%", TARGET_NAMES[tgt], (int)roundf((knobValue(p) - d.min) / (d.max - d.min) * 100));
  menuToast(t);
}

// From loop(): applies the turns and presses the knob task collected
void knobsTick() {
  knobGlideTick();
  if (tutActive()) {  // the tour's knobs step counts the detents (the knobs still work as usual)
    int n = 0;
    portENTER_CRITICAL(&knobMux);
    for (int i = 0; i < 4; i++) n += abs(knobDelta[i]);
    portEXIT_CRITICAL(&knobMux);
    if (n) tutKnobTurned(n);
  }
  int d[4];
  uint8_t press;
  portENTER_CRITICAL(&knobMux);
  for (int i = 0; i < 4; i++) {
    d[i] = knobDelta[i];
    knobDelta[i] = 0;
  }
  press = knobPressMask;
  knobPressMask = 0;
  uint8_t held = knobLongMask;
  knobLongMask = 0;
  portEXIT_CRITICAL(&knobMux);
  if (standbyOn) {  // asleep: the right knob cleans up the poops, any other knob wakes the Turemin (standby.ino)
    if (d[3]) standbyTurn(d[3], "knob");
    if (d[0] || d[1] || d[2] || press || held) standbyWake("knob");
    return;
  }
  if (tutBackKnob()) {  // the tour: knob 1 press = back, the other presses and holds do nothing (one meaning per knob)
    if (press & 1) tutorialBack();
    press = 0;
    held = 0;
  }
  if (tutActive() && tutStep < TUT_KNOBS) {  // the tour: turning does nothing before the knobs lesson (2026-11-27)
    for (int i = 0; i < 4; i++) d[i] = 0;
  }
  if (pedalView) {  // the pedal board: knobs = the chosen pedal's values, a press switches it
    for (int i = 0; i < 4; i++) {
      if (d[i]) pedalKnob(i, d[i]);
      if (press & (1 << i)) pedalToggle();
    }
    return;
  }
  if (gameWantsKnobs()) {  // the sarcastic games use the knobs as their buttons (games_sass.ino)
    for (int i = 0; i < 4; i++) {
      if (d[i]) gameKnobTurn(i, d[i]);
      if (press & (1 << i)) gameKnob(i);
    }
    return;
  }
  if (held) {  // any knob held: next page
    char t[32];
    changeParam(P_KPAGE, ((int)params[P_KPAGE] + 1) % KNOB_PAGE_COUNT);
    snprintf(t, sizeof(t), "Knobs: %s", KNOB_PAGES[(int)params[P_KPAGE]]);
    menuToast(t);
    menuLastInput = millis();
  }
  int page = (int)params[P_KPAGE];
  for (int i = 0; i < 4; i++) {
    if (d[i] && page > 0) {  // pages: a fixed parameter per knob
      int p = knobPageParam(page, i);
      if (p >= 0) {
        knobPageTurn(page, p, d[i]);
        knobPageToast(p, "");
      }
      menuLastInput = millis();
      knobTurnedAt[i] = millis() | 1;
    } else if (d[i]) {
      int tgt = (int)params[KNOB_PARAM_TGT[i]];
      int p = modTargetParam(tgt);
      if (p >= 0) {
        knobTurn(p, d[i]);
        knobToast(i, tgt, p);
      }
      menuLastInput = millis();
      knobTurnedAt[i] = millis() | 1;
    }
    if ((press & (1 << i)) && page > 0) {  // pages: back to the preset's value
      int p = knobPageParam(page, i);
      if (p >= 0) {
        knobResetToPreset(p);
        knobPageToast(p, " (preset)");
      }
      knobTurnedAt[i] = millis() | 1;
    } else if (press & (1 << i)) {
      int action = (int)params[KNOB_PARAM_BTN[i]], p = actionParam(action);
      runButtonAction(action, millis());
      if (p >= 0) {  // switches: say what it is now (other actions show their own message or none)
        char t[32];
        snprintf(t, sizeof(t), "%s %s", ACTION_NAMES[action], params[p] > 0.5f ? "ON" : "OFF");
        char *slash = strstr(t, " on/off");  // "Reverb on/off ON" -> "Reverb ON"
        if (slash) memmove(slash, slash + 7, strlen(slash + 7) + 1);
        menuToast(t);
      }
      knobTurnedAt[i] = millis() | 1;
    }
  }
}

// "knobs": hardware, polls, errors, switches held; "knobs turn <1-4> <n>" / "knobs press <1-4>" simulate (USB only)
void knobsStatus() {
  emitf("KNOBS hw %s polls %u errors %u down %d%d%d%d",
        knobHw == KNOB_HW_SEESAW ? "seesaw" : knobHw == KNOB_HW_TCA ? "tca9555" : "none",
        (unsigned)knobPolls, (unsigned)knobErrors, knobDown & 1, (knobDown >> 1) & 1, (knobDown >> 2) & 1,
        (knobDown >> 3) & 1);
  if (knobHw == KNOB_HW_NONE) {  // why it is not found: the steps of the seesaw probe, one by one
    I2cLock lock;
    Wire.beginTransmission(SS_ADDR);
    Wire.write(SS_STATUS);
    Wire.write(SS_HW_ID);
    uint8_t w = Wire.endTransmission();
    delayMicroseconds(300);
    int got = w == 0 ? Wire.requestFrom(SS_ADDR, (uint8_t)1) : -1;
    int id = got == 1 ? Wire.read() : -1;
    emitf("KNOBS probe 0x%02X: write %u (0 ok, 2 no answer), read %d byte(s), hw id %d (expected 85 or 132-137)", SS_ADDR,
          w, got, id);
  }
}

void knobsSimulate(int knob, int turn, bool press) {
  if (knob < 1 || knob > 4) return;
  portENTER_CRITICAL(&knobMux);
  knobDelta[knob - 1] += turn;
  if (press) knobPressMask |= 1 << (knob - 1);
  portEXIT_CRITICAL(&knobMux);
}

// ---------- knob pages (kpage): FX = free (k1tgt.. / k1btn..), the others a fixed parameter per knob ----------
// Turn = change it, short press = back to the loaded preset's value, hold any knob = next page.
// (KNOB_PAGES / KNOB_PAGE_COUNT are in synth_wifi.ino: the display needs them too)

// OSC depends on the instrument: synth waves, wavetable, theremin, drawbar organ, struck instruments, STK models
int knobPageParam(int page, int knob) {
  static const int16_t PAGES[6][4] = {{-1, -1, -1, -1},
                                      {P_WAVE, P_PW, P_NOISE, P_UNI},
                                      {P_FTYPE, P_CUT, P_RES, P_FENV},
                                      {P_ATT, P_DEC, P_SUS, P_REL},
                                      {P_FLSHAPE, P_FLRATE, P_FLDEPTH, P_FLSYNC},
                                      {P_CRISE, P_CFALL, P_CHOLD, P_CAMT}};
  if (page < 1 || page >= KNOB_PAGE_COUNT || knob < 0 || knob > 3) return -1;
  if (page == 1) {
    int w = (int)params[P_WAVE];
    static const int16_t WT[4] = {P_WAVE, P_WTBANK, P_UNI, P_WTPOS}, TH[4] = {P_WAVE, P_THWAVE, P_THBRI, P_UNI},
                         ORG[4] = {P_WAVE, P_PERC, P_KCLICK, P_GLIDE}, INS[4] = {P_WAVE, P_DECAY, P_GLIDE, -1},
                         STK[4] = {P_WAVE, P_GLIDE, -1, -1}, PL[4] = {P_PLMODEL, P_PLHARM, P_PLTIMB, P_PLMORPH};
    if (w == 20) return WT[knob];
    if (w == 22) return TH[knob];
    if (w == W_PLAITS) return PL[knob];
    if (w == 21) return ORG[knob];
    if ((w >= 5 && w <= 9) || w == I_XYLO || w == I_KALIMBA) return INS[knob];
    if (w >= 10 && w <= 19) return STK[knob];
  }
  return PAGES[page][knob];
}

// Short name for the knob row (<= 8 characters)
const char *knobParamShort(int p) {
  switch (p) {
    case P_WAVE: return "Type";
    case P_PLMODEL: return "Engine";
    case P_PLHARM: return "Harmon.";
    case P_PLTIMB: return "Timbre";
    case P_PLMORPH: return "Morph";
    case P_PW: return "Shape";
    case P_NOISE: return "Noise";
    case P_UNI: return "Unison";
    case P_WTBANK: return "Bank";
    case P_WTPOS: return "Position";
    case P_THWAVE: return "Wave";
    case P_THBRI: return "Timbre";
    case P_PERC: return "Perc";
    case P_KCLICK: return "Click";
    case P_GLIDE: return "Glide";
    case P_DECAY: return "Decay";
    case P_FTYPE: return "Type";
    case P_CUT: return "Cutoff";
    case P_RES: return "Reso";
    case P_FENV: return "Env amt";
    case P_ATT: return "Attack";
    case P_DEC: return "Decay";
    case P_SUS: return "Sustain";
    case P_REL: return "Release";
    case P_FLSHAPE: return "Shape";
    case P_FLRATE: return "Rate";
    case P_FLDEPTH: return "Depth";
    case P_FLSYNC: return "Sync";
    case P_CRISE: return "Rise";
    case P_CFALL: return "Fall";
    case P_CHOLD: return "Hold";
    case P_CAMT: return "Amount";
  }
  return "-";
}

static bool knobIsList(int p) {
  return p == P_WAVE || p == P_FTYPE || p == P_FLSHAPE || p == P_FLSYNC || p == P_WTBANK || p == P_PERC || p == P_PLMODEL;
}
static bool knobIsTime(int p) {  // ms / Hz: steps of ~12 % feel even over the whole range
  return p == P_ATT || p == P_DEC || p == P_REL || p == P_CRISE || p == P_CFALL || p == P_CHOLD || p == P_FLRATE ||
         p == P_GLIDE || p == P_DECAY;
}

void knobPageTurn(int page, int p, int n) {
  const ParamDef &d = PARAM_DEFS[p];
  float v = params[p];
  if (knobIsList(p)) v = params[p] + (n > 0 ? 1 : -1);  // one entry per detent, however fast
  else if (knobIsTime(p)) {
    float fast = abs(n) >= 3 ? 3.0f : 1.0f, floorV = p == P_FLRATE ? 0.05f : 5.0f;
    v = fmaxf(params[p], floorV) * powf(1.12f, n * fast);
    if (v <= floorV && d.min <= 0) v = n < 0 ? 0 : floorV;
  }
  if (knobIsList(p) || knobIsTime(p)) changeParam(p, constrain(v, d.min, d.max));
  else knobTurn(p, n);  // percent steps, cutoff in 1/12 octaves
  // turning a section's knob switches it on: filter, LFO (the cycling envelope is on while its amount is > 0)
  if (page == 2 && params[P_FXFILT] < 0.5f) changeParam(P_FXFILT, 1);
  if (page == 4 && params[P_FLFO] < 0.5f) changeParam(P_FLFO, 1);
}

void knobPageToast(int p, const char *suffix) {
  static const char *const FTYPES[3] = {"lowpass", "bandpass", "highpass"};
  static const char *const SHAPES[5] = {"sine", "triangle", "saw", "square", "random"};
  char v[24], t[40];
  float x = knobValue(p);
  if (p == P_WAVE) snprintf(v, sizeof(v), "%s", WAVE_NAMES[constrain((int)x, 0, WAVE_COUNT - 1)]);
  else if (p == P_PLMODEL) snprintf(v, sizeof(v), "%s", PLAITS_NAMES[constrain((int)x, 0, 23)]);
  else if (p == P_FTYPE) snprintf(v, sizeof(v), "%s", FTYPES[constrain((int)x, 0, 2)]);
  else if (p == P_FLSHAPE) snprintf(v, sizeof(v), "%s", SHAPES[constrain((int)x, 0, 4)]);
  else if (p == P_FLSYNC) snprintf(v, sizeof(v), "%s", x > 0.5f ? "to tempo" : "free");
  else if (p == P_WTBANK || p == P_PERC) snprintf(v, sizeof(v), "%d", (int)x + (p == P_WTBANK));
  else if (p == P_CUT) snprintf(v, sizeof(v), x >= 1000 ? "%.1f kHz" : "%.0f Hz", x >= 1000 ? x / 1000 : x);
  else if (p == P_FLRATE) snprintf(v, sizeof(v), "%.2f Hz", x);
  else if (knobIsTime(p)) snprintf(v, sizeof(v), x >= 1000 ? "%.2f s" : "%.0f ms", x >= 1000 ? x / 1000 : x);
  else {
    const ParamDef &d = PARAM_DEFS[p];
    snprintf(v, sizeof(v), "%d%%", (int)roundf((x - d.min) / (d.max - d.min) * 100));
  }
  snprintf(t, sizeof(t), "%s %s%s", knobParamShort(p), v, suffix);
  menuToast(t);
}

// Short press on a page: the value of the loaded preset (no preset: the default)
void knobResetToPreset(int p) {
  float v = PARAM_DEFS[p].def;
  if (currentPreset >= 0 && !isGlobalParam(p)) {
    static float *values = (float *)ps_malloc(P_COUNT * sizeof(float));  // PSRAM: internal RAM is short
    char name[24];
    int n = values ? presetReadRaw(currentPreset, values, name, sizeof(name)) : 0;
    if (n > p) v = values[p];
  }
  changeParam(p, v);
}
