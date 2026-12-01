// Pedal board (#14, 2.8" display): the effects as stomp boxes in a carousel. Effects -> Pedal board.
// Menu knob: turn = next pedal, press = on/off, hold = back. Knobs 1-4 set the pedal's four main values
// (turning one also switches the pedal on). Grey = off, coloured = on, the red LED lights when it is on.

static const Pedal PEDALS[] = {  // the order of FX_SWITCHES (encoder.ino), = the signal chain
  {"Drive", P_FXDRIVE, 0xFC00, {P_DRIVE, P_DMODE, -1, -1}, {"Drive", "Type", "", ""}},
  {"Amp", P_FXAMP, 0xC0C3, {P_AMPGAIN, P_AMPTONE, P_AMPMODE, -1}, {"Gain", "Tone", "Mode", ""}},
  {"Crusher", P_FXCRUSH, 0x2E8B, {P_CRBITS, P_CRRATE, -1, -1}, {"Bits", "Rate", "", ""}},
  {"Filter", P_FXFILT, 0x05FF, {P_FTYPE, P_CUT, P_RES, P_FENV}, {"Type", "Cutoff", "Reso", "Env"}},
  {"Filter LFO", P_FLFO, 0x901F, {P_FLSHAPE, P_FLRATE, P_FLDEPTH, P_FLSYNC}, {"Shape", "Rate", "Depth", "Sync"}},
  {"Auto-wah", P_FXWAH, 0xEF20, {P_WAHSENS, P_WAHRES, -1, -1}, {"Sens", "Reso", "", ""}},
  {"Vowel", P_FXFORM, 0xF81F, {P_FVOWEL, P_FMIX, P_FVOICE, -1}, {"Vowel", "Mix", "Voice", ""}},
  {"Whammy", P_FXWHAM, 0xF8A0, {P_WHSHIFT, P_WHPOS, P_WHMIX, -1}, {"Shift", "Pedal", "Mix", ""}},
  {"Ring mod", P_FXRING, 0x07FF, {P_RMFREQ, P_RMMIX, -1, -1}, {"Freq", "Mix", "", ""}},
  {"Chorus", P_FXCHOR, 0x5D1F, {P_CHRATE, P_CHDEPTH, P_CHMIX, P_CHTYPE}, {"Rate", "Depth", "Mix", "Type"}},
  {"Phaser", P_FXPHAS, 0xFB2C, {P_PHRATE, P_PHDEPTH, P_PHFB, -1}, {"Rate", "Depth", "Fdbk", ""}},
  {"Tremolo", P_FXTREM, 0x07F0, {P_TRRATE, P_TRDEPTH, P_TRSYNC, -1}, {"Rate", "Depth", "Sync", ""}},
  {"Vibrato", P_FXVIB, 0xB7E0, {P_VIBR, P_VIBD, -1, -1}, {"Rate", "Depth", "", ""}},
  {"Leslie", P_FXLESLIE, 0xA285, {P_LSPEED, -1, -1, -1}, {"Speed", "", "", ""}},
  {"Freeze", P_FXFRZ, 0xBDFF, {P_FZLVL, -1, -1, -1}, {"Level", "", "", ""}},
  {"Echo", P_FXECHO, 0x3A7F, {P_DTIME, P_DFB, P_DMIX, P_DTYPE}, {"Time", "Repeats", "Mix", "Type"}},
  {"Ping-pong", P_DPONG, 0x4C9F, {P_DTIME, P_DFB, P_DMIX, P_DTYPE}, {"Time", "Repeats", "Mix", "Type"}},
  {"Reverb", P_FXREV, 0x8C9F, {P_RSIZE, P_RDAMP, P_RMIX, P_SHIMMER}, {"Size", "Damp", "Mix", "Shimmer"}},
  {"Octaver", P_FXOCT, 0xFD20, {P_SUB2, P_SUB1, P_UP1, -1}, {"-2 oct", "-1 oct", "+1 oct", ""}},
};
static_assert(sizeof(PEDALS) / sizeof(PEDALS[0]) == PEDAL_COUNT, "PEDAL_COUNT in synth_wifi.ino");
static uint32_t pedalInputMs = 0, pedalKnobMs[4] = {0, 0, 0, 0};

static bool pedalIsList(int p) {
  return p == P_DMODE || p == P_AMPMODE || p == P_FTYPE || p == P_FLSHAPE || p == P_FLSYNC || p == P_FVOICE ||
         p == P_CHTYPE || p == P_TRSYNC || p == P_DTYPE || p == P_CRBITS || p == P_CRRATE || p == P_WHSHIFT;
}
static bool pedalIsRate(int p) {  // ms / Hz: ~12 % per click feels even over the range
  return p == P_DTIME || p == P_FLRATE || p == P_CHRATE || p == P_PHRATE || p == P_TRRATE || p == P_VIBR;
}

void pedalValueText(int p, char *buf, int len) {
  float v = knobValue(p);
  int i = (int)roundf(v);
  switch (p) {
    case P_DMODE: { static const char *const T[] = {"Overdrive", "Distort", "Fuzz"}; snprintf(buf, len, "%s", T[constrain(i, 0, 2)]); return; }
    case P_AMPMODE: snprintf(buf, len, "%s", i ? "High gain" : "Crunch"); return;
    case P_FTYPE: { static const char *const T[] = {"Lowpass", "Bandpass", "Highpass"}; snprintf(buf, len, "%s", T[constrain(i, 0, 2)]); return; }
    case P_FLSHAPE: { static const char *const T[] = {"Sine", "Triangle", "Saw", "Square", "Random"}; snprintf(buf, len, "%s", T[constrain(i, 0, 4)]); return; }
    case P_FLSYNC: case P_TRSYNC: snprintf(buf, len, "%s", i ? "Tempo" : "Free"); return;
    case P_FVOICE: snprintf(buf, len, "%s", i ? "Bass" : "Alto"); return;
    case P_CHTYPE: { static const char *const T[] = {"Normal", "IUNO I", "IUNO II", "I+II"}; snprintf(buf, len, "%s", T[constrain(i, 0, 3)]); return; }
    case P_DTYPE: snprintf(buf, len, "%s", i ? "Tape" : "Digital"); return;
    case P_CRBITS: snprintf(buf, len, "%d bit", i); return;
    case P_CRRATE: snprintf(buf, len, "1/%d", i); return;
    case P_FVOWEL: { static const char *const T[] = {"a", "e", "i", "o", "u"}; snprintf(buf, len, "%s", T[constrain((int)roundf(v * 4), 0, 4)]); return; }
    case P_DTIME: snprintf(buf, len, "%d ms", i); return;
    case P_CUT: if (v >= 1000) snprintf(buf, len, "%.1f kHz", v / 1000); else snprintf(buf, len, "%d Hz", i); return;
    case P_FLRATE: case P_CHRATE: case P_PHRATE: case P_TRRATE: case P_VIBR: snprintf(buf, len, v < 10 ? "%.2f Hz" : "%.1f Hz", v); return;
    case P_VIBD: snprintf(buf, len, "%.2f st", v); return;
    case P_RMFREQ: if (v >= 1000) snprintf(buf, len, "%.2f kHz", v / 1000); else snprintf(buf, len, "%d Hz", i); return;
    case P_WHSHIFT: snprintf(buf, len, "%+d st", i); return;
  }
  const ParamDef &d = PARAM_DEFS[p];
  snprintf(buf, len, "%d%%", (int)roundf((v - d.min) / (d.max - d.min) * 100));
}

void pedalsOpen() {
  menuOpen = false;
  pedalFromPlay = false;  // the menu-knob hold action sets it after this
  pedalView = true;
  pedalInputMs = millis();
}

void pedalToggle() {
  const Pedal &pd = PEDALS[pedalSel];
  bool on = params[pd.sw] < 0.5f;
  changeParam(pd.sw, on ? 1 : 0);
  if (pd.sw == P_DPONG && on && params[P_FXECHO] < 0.5f) changeParam(P_FXECHO, 1);  // ping-pong is a kind of echo
  uiTick(2);
}

void pedalTurn(int dir) {  // the menu knob
  pedalSel = (pedalSel + (dir > 0 ? 1 : -1) + PEDAL_COUNT) % PEDAL_COUNT;
  pedalInputMs = millis();
  uiTick(1);
}

void pedalKnob(int k, int n) {  // knobs 1-4: the pedal's values
  int p = PEDALS[pedalSel].p[k];
  pedalInputMs = millis();
  if (p < 0 || !n) return;
  const ParamDef &d = PARAM_DEFS[p];
  if (pedalIsList(p)) changeParam(p, constrain(params[p] + (n > 0 ? 1 : -1), d.min, d.max));
  else if (pedalIsRate(p)) {
    float fast = abs(n) >= 3 ? 3.0f : 1.0f;
    changeParam(p, constrain(fmaxf(params[p], d.min) * powf(1.12f, n * fast), d.min, d.max));
  } else knobTurn(p, n);  // 1 % per click, cutoff in 1/24 octaves, gliding (knobs.ino)
  if (params[PEDALS[pedalSel].sw] < 0.5f) pedalToggle();  // touching a pedal switches it on
  pedalKnobMs[k] = millis() | 1;
}

void pedalsTick() {
  if (pedalView && millis() - pedalInputMs > 60000) pedalView = false;  // like the menu, but longer
}

static void drawPedalBox(const Pedal &pd, int cx, int top, int w, int h, bool big, uint8_t fade) {
  bool on = params[pd.sw] > 0.5f;
  uint16_t body = on ? pd.col : 0x4A49, edge = on ? blend565(pd.col, 0xFFFF, 90) : 0x6B4D;
  if (fade) { body = blend565(body, C_BG, fade); edge = blend565(edge, C_BG, fade); }
  int x = cx - w / 2;
  frame.fillRoundRect(x, top, w, h, big ? 10 : 7, body);
  frame.drawRoundRect(x, top, w, h, big ? 10 : 7, edge);
  uint16_t ink = on ? 0x0000 : 0xBDF7;
  if (fade) ink = blend565(ink, C_BG, fade);
  frame.fillCircle(cx, top + (big ? 9 : 7), big ? 4 : 3, on ? 0xF800 : 0x3000);  // LED
  if (on && big) frame.drawCircle(cx, top + 9, 6, blend565(body, 0xF800, 140));
  frame.setTextDatum(textdatum_t::middle_center);
  frame.setTextColor(ink);
  if (!big) {
    frame.setFont(&fonts::Font0);
    frame.drawString(pd.name, cx, top + h / 2);
    frame.fillCircle(cx, top + h - 13, 7, blend565(0xC618, C_BG, fade));  // footswitch
    return;
  }
  for (int k = 0; k < 4; k++) {  // knobs 2 x 2 with a pointer for the value
    int p = pd.p[k];
    if (p < 0) continue;
    int kx = cx + (k % 2 ? 26 : -26), ky = top + 36 + (k / 2) * 44;
    const ParamDef &d = PARAM_DEFS[p];
    float f = (params[p] - d.min) / (d.max - d.min);
    if (p == P_CUT) f = logf(params[p] / d.min) / logf(d.max / d.min);
    float a = (0.75f + 1.5f * constrain(f, 0.0f, 1.0f)) * PI_F;  // 7:30 .. 4:30 o'clock
    frame.fillCircle(kx, ky, 13, 0x18E3);
    frame.drawCircle(kx, ky, 13, millis() - pedalKnobMs[k] < 1200 && pedalKnobMs[k] ? 0xFFFF : 0x4228);
    frame.drawWideLine(kx + 4 * cosf(a), ky + 4 * sinf(a), kx + 11 * cosf(a), ky + 11 * sinf(a), 2.2f, 0xFFFF);
    frame.setFont(&fonts::Font0);
    frame.drawString(pd.lab[k], kx, ky + 20);
  }
  frame.setFont(&fonts::FreeSansBold9pt7b);
  frame.drawString(pd.name, cx, top + h - 42);
  frame.fillCircle(cx, top + h - 18, 11, 0xC618);  // footswitch
  frame.drawCircle(cx, top + h - 18, 11, 0x8410);
  frame.fillCircle(cx, top + h - 18, 6, 0xA514);
}

void drawPedals() {
  frame.fillScreen(C_BG);
  char crumb[32];
  snprintf(crumb, sizeof(crumb), "PEDAL BOARD  %d / %d", pedalSel + 1, PEDAL_COUNT);
  drawHeaderL(crumb);
  int w = frame.width(), cx = w / 2;
  for (int s = -2; s <= 2; s++) {  // neighbours first, the chosen one on top
    if (!s) continue;
    const Pedal &pd = PEDALS[(pedalSel + s + PEDAL_COUNT) % PEDAL_COUNT];
    drawPedalBox(pd, cx + s * (abs(s) == 1 ? 98 : 150), 52, 58, 96, false, abs(s) == 1 ? 110 : 190);
  }
  const Pedal &pd = PEDALS[pedalSel];
  drawPedalBox(pd, cx, 30, 120, 160, true, 0);
  // the four knobs' row: name + value, the one just turned bright
  frame.setTextDatum(textdatum_t::middle_center);
  for (int k = 0; k < 4; k++) {
    int bx = 4 + k * 79;
    bool hot = pedalKnobMs[k] && millis() - pedalKnobMs[k] < 1200;
    frame.drawRoundRect(bx, 194, 75, 26, 4, pd.p[k] < 0 ? C_LINE : hot ? C_ACCENT : C_MUTED);
    if (pd.p[k] < 0) continue;
    char v[16];
    pedalValueText(pd.p[k], v, sizeof(v));
    frame.setFont(&fonts::Font0);
    frame.setTextColor(C_MUTED);
    frame.drawString(pd.lab[k], bx + 37, 201);
    frame.setTextColor(hot ? C_ACCENT : C_TEXT);
    frame.drawString(v, bx + 37, 212);
  }
  frame.setTextDatum(textdatum_t::top_left);
  drawWheelHints("pedal", params[pd.sw] > 0.5f ? "off" : "on", "back");
}
