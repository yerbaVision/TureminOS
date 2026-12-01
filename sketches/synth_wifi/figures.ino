// Pictures in the play view (2026-11-10): every instrument has one, sounds with their own character have their own
// (by factory preset name). Our own drawings from basic shapes, no copies of products or logos. They sit in the middle
// of the play area, the note and tuner beside them (display.ino), and the background visual (particles …) is left out.
// Inputs: ring = output level 0..1 (monkOpen), the hand's note position (figPos), parameters (drawbars, Leslie, vowel …).
// The singing monk is figure 1 and keeps its own place and drawing (display.ino).

enum Figure {
  FIG_NONE, FIG_MONK, FIG_KALIMBA, FIG_THEREMIN, FIG_VOX, FIG_SCOPE, FIG_JUNO, FIG_MOOG, FIG_WAVETABLE, FIG_PLAITS,
  FIG_KEYS, FIG_GUITAR, FIG_MANDOLIN, FIG_SITAR, FIG_BELL, FIG_BARS, FIG_ORGAN, FIG_FLUTE, FIG_QUENA, FIG_PANFLUTE,
  FIG_CLARINET, FIG_SAX, FIG_VIOLIN, FIG_BASS, FIG_CHOIR, FIG_SAWBOW, FIG_TANNERIN, FIG_ACID, FIG_CHIP, FIG_SYNTHWAVE,
  FIG_CRYSTAL, FIG_WIND, FIG_DRONE, FIG_GLASSES, FIG_FART, FIG_PEDAL, FIG_SAWSTACK, FIG_BRAAM, FIG_ABYSS, FIG_RISER,
  FIG_METRONOME, FIG_COUNTDOWN, FIG_SHEPARD, FIG_EYE, FIG_HEART, FIG_MUSICBOX, FIG_GHOST, FIG_BLADE
};

static inline uint16_t c565(int r, int g, int b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
static inline float figT() { return millis() * 0.001f; }
static inline float figSw(float hz, float ph = 0) { return sineAt(wrap01(figT() * hz + ph)); }  // -1..1
float figPos() {  // where the hand's note sits in the playing range, 0 low .. 1 high
  float span = params[P_OCT] * 12.0f;
  return span < 1 ? 0.5f : constrain((targetSemi - params[P_LO]) / span, 0.0f, 1.0f);
}
int figIdx(int n) { return constrain((int)roundf(figPos() * (n - 1)), 0, n - 1); }

bool presetIs(const char *name) { return !strcmp(presetName, name); }

int figureId() {
  if (params[P_FXFORM] > 0.5f && params[P_FVOICE] > 0.5f) return FIG_MONK;
  // sounds with their own picture (factory names; a renamed copy shows its instrument)
  if (presetIs("Classic Theremin") || presetIs("Etherwave")) return FIG_THEREMIN;
  if (presetIs("Vox Theremin")) return FIG_VOX;
  if (presetIs("Singing Saw")) return FIG_SAWBOW;
  if (presetIs("Tannerin")) return FIG_TANNERIN;
  if (!strncmp(presetName, "Acid", 4)) return FIG_ACID;
  if (presetIs("Chiptune")) return FIG_CHIP;
  if (presetIs("Synthwave Arp")) return FIG_SYNTHWAVE;
  if (presetIs("Crystal")) return FIG_CRYSTAL;
  if (presetIs("Wind")) return FIG_WIND;
  if (presetIs("Sub Drone")) return FIG_DRONE;
  if (presetIs("Glass Bells")) return FIG_GLASSES;
  if (presetIs("Fart")) return FIG_FART;
  if (presetIs("Fuzz Lead")) return FIG_PEDAL;
  if (presetIs("Supersaw Lead") || presetIs("Reese Bass") || presetIs("Sync Lead")) return FIG_SAWSTACK;
  if (presetIs("PWM Strings")) return FIG_VIOLIN;
  if (presetIs("Braam")) return FIG_BRAAM;
  if (presetIs("Abyss")) return FIG_ABYSS;
  if (presetIs("Riser")) return FIG_RISER;
  if (presetIs("Ostinato") || presetIs("Accelerando")) return FIG_METRONOME;
  if (presetIs("Countdown")) return FIG_COUNTDOWN;
  if (presetIs("Stalker") || presetIs("Nightmare Acid")) return FIG_EYE;
  if (presetIs("Heartbeat")) return FIG_HEART;
  if (presetIs("Music Box")) return FIG_MUSICBOX;
  if (presetIs("Whispers")) return FIG_GHOST;
  if (presetIs("Plasma Blade")) return FIG_BLADE;
  switch ((int)params[P_WAVE]) {
    case 0: case 1: case 2: case 3: return FIG_SCOPE;
    case 4: case 17: case W_ORGAN: return FIG_ORGAN;
    case I_GUITAR: return FIG_GUITAR;
    case I_BELL: return FIG_BELL;
    case I_EPIANO: case 16: return FIG_KEYS;
    case I_MARIMBA: case I_XYLO: return FIG_BARS;
    case I_BASS: return FIG_BASS;
    case 10: return FIG_FLUTE;
    case 11: return FIG_CLARINET;
    case 12: return FIG_SAX;
    case 13: return FIG_VIOLIN;
    case 14: return FIG_SITAR;
    case 15: return FIG_MANDOLIN;
    case 18: return FIG_CHOIR;
    case 19: return FIG_MOOG;
    case W_WAVETABLE: return FIG_WAVETABLE;
    case W_THEREMIN: return FIG_THEREMIN;
    case W_PLAITS: return FIG_PLAITS;
    case W_JUNO: case W_KR106: return FIG_JUNO;
    case I_KALIMBA: return FIG_KALIMBA;
    case W_QUENA: return FIG_QUENA;
    case W_PANFLUTE: return FIG_PANFLUTE;
    case W_SHEPARD: return FIG_SHEPARD;
  }
  return FIG_NONE;
}

// Filled convex polygon (triangle fan), turned by `ang` radians around (px, py)
void figPoly(const int16_t *xy, int n, float ang, int px, int py, uint16_t col) {
  float c = cosf(ang), s = sinf(ang);
  int16_t p[24];
  for (int i = 0; i < n; i++) {
    float x = xy[2 * i] - px, y = xy[2 * i + 1] - py;
    p[2 * i] = (int16_t)(px + x * c - y * s);
    p[2 * i + 1] = (int16_t)(py + x * s + y * c);
  }
  for (int i = 1; i < n - 1; i++) frame.fillTriangle(p[0], p[1], p[2 * i], p[2 * i + 1], p[2 * i + 2], p[2 * i + 3], col);
}

// A string from (x0,y0) to (x1,y1) that swings in its first mode while it rings
void figString(int x0, int y0, int x1, int y1, float amp, uint16_t col) {
  if (amp < 0.3f) { frame.drawLine(x0, y0, x1, y1, col); return; }
  float sw = amp * figSw(9.0f);
  float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy) + 0.01f, nx = -dy / len, ny = dx / len;
  int px = x0, py = y0;
  for (int k = 1; k <= 12; k++) {
    float f = k / 12.0f, b = sineAt(f * 0.5f) * sw;
    int qx = (int)(x0 + dx * f + nx * b), qy = (int)(y0 + dy * f + ny * b);
    frame.drawLine(px, py, qx, qy, col);
    px = qx; py = qy;
  }
}

void figKnob(int x, int y, int r, float v, uint16_t body, uint16_t mark) {  // v 0..1 = 7 to 5 o'clock
  frame.fillCircle(x, y, r, body);
  float a = (0.75f + v * 1.5f) * PI_F;  // 135° .. 405°
  frame.drawLine(x, y, x + (int)(cosf(a) * (r - 1)), y + (int)(sinf(a) * (r - 1)), mark);
}

// ---------------------------------------------------------------------------------------------------------------
void figKalimba(int cx, int cy, float ring) {
  const uint16_t WOOD = 0xC46A, WOOD_DARK = 0x8AE6, HOLE = 0x3900, STEEL = 0xCE79, BAR = 0x8410;
  frame.fillRoundRect(cx - 46, cy - 50, 92, 100, 16, WOOD_DARK);  // box with a darker rim
  frame.fillRoundRect(cx - 42, cy - 46, 84, 92, 13, WOOD);
  frame.fillCircle(cx, cy + 30, 10, HOLE);                       // sound hole below the tine ends
  frame.drawCircle(cx, cy + 30, 11, WOOD_DARK);
  static const int8_t AT[9] = {4, 3, 5, 2, 6, 1, 7, 0, 8};      // low in the middle, rising left and right in turn
  int lit = AT[figIdx(9)];
  int barY = cy - 30;
  for (int i = 0; i < 9; i++) {
    int d = abs(i - 4);
    int len = 46 - d * 5 - (i < 4 ? 2 : 0);
    int x = cx + (i - 4) * 9;
    bool on = i == lit && ring > 0.02f;
    int sway = on ? (int)(2.5f * ring * figSw(12.0f)) : 0;
    frame.fillRoundRect(x - 2 + sway, barY - 6, 5, len + 6, 2, on ? C_ACCENT : STEEL);  // from the bridge down
  }
  frame.fillRoundRect(cx - 44, barY - 3, 88, 7, 3, BAR);
}

void figTheremin(int cx, int cy, float ring) {
  const uint16_t WOOD = c565(125, 72, 36), WOOD_D = c565(80, 45, 22), ROD = c565(200, 200, 205), KNOB = c565(30, 30, 30);
  // waves between the pitch antenna and the hand (to its left)
  for (int k = 0; k < 3 && ring > 0.02f; k++) {
    float f = wrap01(figT() * 1.4f + k / 3.0f);
    int r = 6 + (int)(f * 30);
    uint16_t col = f < 0.7f ? C_ACCENT : C_LINE;
    frame.drawArc(cx + 32, cy - 22, r, r + 1, 140, 220, col);
  }
  frame.drawWideLine(cx + 32, cy + 6, cx + 32, cy - 50, 1.6f, ROD);     // pitch antenna
  frame.fillCircle(cx + 32, cy - 50, 2, ROD);
  frame.drawWideLine(cx - 34, cy + 14, cx - 40, cy + 14, 1.4f, ROD);    // volume loop
  frame.drawEllipse(cx - 46, cy + 8, 6, 11, ROD);
  frame.fillRoundRect(cx - 36, cy + 4, 72, 26, 4, WOOD_D);              // cabinet
  frame.fillRoundRect(cx - 34, cy + 6, 68, 22, 3, WOOD);
  for (int i = 0; i < 3; i++) figKnob(cx - 18 + i * 18, cy + 17, 5, i == 1 ? figPos() : 0.4f, KNOB, ROD);
  frame.drawWideLine(cx - 26, cy + 30, cx - 32, cy + 50, 1.5f, WOOD_D);  // legs
  frame.drawWideLine(cx + 26, cy + 30, cx + 32, cy + 50, 1.5f, WOOD_D);
  frame.drawWideLine(cx, cy + 30, cx, cy + 50, 1.5f, WOOD_D);
}

void figVox(int cx, int cy, float ring) {
  figTheremin(cx + 6, cy + 6, ring);
  // speech bubble with the vowel it sings (alto order a e i o u)
  static const char *const V[5] = {"a", "e", "i", "o", "u"};
  int v = constrain((int)roundf(params[P_FVOWEL] * 4), 0, 4);
  frame.fillRoundRect(cx - 48, cy - 50, 38, 28, 8, C_TEXT);
  frame.fillTriangle(cx - 22, cy - 24, cx - 14, cy - 24, cx - 10, cy - 14, C_TEXT);
  frame.setFont(&fonts::FreeSansBold12pt7b);
  frame.setTextDatum(textdatum_t::middle_center);
  frame.setTextColor(C_BG);
  frame.drawString(ring > 0.05f ? V[v] : "...", cx - 29, cy - 37);
}

float figWave(int w, float ph) {  // the four basic shapes, ph 0..1
  ph = wrap01(ph);
  switch (w) {
    case 1: return 1.0f - 4.0f * fabsf(ph - 0.5f);
    case 2: return 2.0f * ph - 1.0f;
    case 3: return ph < 0.5f ? 0.8f : -0.8f;
    default: return sineAt(ph);
  }
}

void figScope(int cx, int cy, float ring) {
  const uint16_t CASE = c565(70, 74, 82), SCREEN = c565(4, 30, 14), GRID = c565(12, 70, 34), TRACE = c565(90, 255, 140);
  frame.fillRoundRect(cx - 48, cy - 44, 96, 92, 8, CASE);
  frame.fillRoundRect(cx - 42, cy - 38, 84, 58, 5, SCREEN);
  for (int i = 1; i < 4; i++) frame.drawFastVLine(cx - 42 + i * 21, cy - 37, 56, GRID);
  frame.drawFastHLine(cx - 41, cy - 9, 82, GRID);
  int w = constrain((int)params[P_WAVE], 0, 3);
  float amp = 4 + 20 * ring, sh = figT() * 0.6f;
  int px = 0, py = 0;
  for (int x = 0; x <= 80; x += 2) {
    int y = cy - 9 - (int)(amp * figWave(w, x / 40.0f + sh));
    if (x) { frame.drawLine(cx - 40 + px, py, cx - 40 + x, y, TRACE); frame.drawLine(cx - 40 + px, py + 1, cx - 40 + x, y + 1, TRACE); }
    px = x; py = y;
  }
  figKnob(cx - 26, cy + 34, 7, figPos(), c565(25, 25, 28), C_TEXT);
  figKnob(cx, cy + 34, 7, ring, c565(25, 25, 28), C_TEXT);
  figKnob(cx + 26, cy + 34, 7, w / 3.0f, c565(25, 25, 28), C_TEXT);
}

void figKeyboard(int x, int y, int w, int h, int pressed, bool down) {  // white keys of width 8, black keys between
  int n = w / 8;
  frame.fillRect(x, y, w, h, c565(235, 232, 220));
  for (int i = 0; i < n; i++) {
    if (i == pressed) frame.fillRect(x + i * 8, y + (down ? 2 : 0), 8, h, down ? C_ACCENT : c565(235, 232, 220));
    frame.drawFastVLine(x + i * 8, y, h, c565(90, 90, 90));
  }
  for (int i = 0; i < n - 1; i++) {
    int k = i % 7;
    if (k == 2 || k == 6) continue;
    frame.fillRect(x + i * 8 + 5, y, 5, h * 6 / 10, c565(20, 20, 22));
  }
}

void figJuno(int cx, int cy, float ring) {
  const uint16_t BODY = c565(40, 40, 44), PANEL = c565(22, 22, 25), STRIPE = c565(230, 90, 40), CAP = c565(230, 230, 230);
  frame.fillRoundRect(cx - 48, cy - 34, 96, 72, 4, BODY);
  frame.fillRect(cx - 46, cy - 30, 92, 34, PANEL);
  frame.fillRect(cx - 46, cy - 30, 92, 3, STRIPE);
  float vals[6] = {
    logf(params[P_CUT] / 100.0f) / logf(120.0f), params[P_RES], params[P_FENV], params[P_JSUB], params[P_JPWM], ring};
  for (int i = 0; i < 6; i++) {
    int x = cx - 38 + i * 15;
    frame.drawFastVLine(x, cy - 22, 22, c565(80, 80, 80));
    int y = cy - 3 - (int)(constrain(vals[i], 0.0f, 1.0f) * 19);
    frame.fillRect(x - 4, y - 2, 9, 5, i == 5 ? (ring > 0.05f ? C_ACCENT : CAP) : CAP);
  }
  figKeyboard(cx - 44, cy + 8, 88, 26, figIdx(11), ring > 0.02f);
}

void figMoog(int cx, int cy, float ring) {
  const uint16_t WOODC = c565(110, 64, 32), PANEL = c565(28, 28, 30), KNOB = c565(210, 210, 210);
  frame.fillRoundRect(cx - 48, cy - 46, 96, 92, 4, WOODC);
  for (int r = 0; r < 2; r++)
    for (int c = 0; c < 3; c++) {
      int x = cx - 44 + c * 30, y = cy - 42 + r * 44;
      frame.fillRect(x, y, 28, 40, PANEL);
      figKnob(x + 14, y + 12, 6, (r * 3 + c) / 6.0f + 0.1f, KNOB, PANEL);
      frame.fillCircle(x + 7, y + 31, 3, c565(150, 150, 150));
      frame.fillCircle(x + 21, y + 31, 3, c565(150, 150, 150));
      bool led = ring > 0.05f && ((int)(figT() * 6) + r * 3 + c) % 3 == 0;
      frame.fillCircle(x + 23, y + 4, 2, led ? c565(255, 60, 40) : c565(70, 20, 20));
    }
  // patch cables: sagging curves between jacks
  const uint16_t CAB[3] = {c565(230, 60, 50), c565(240, 200, 40), c565(60, 140, 240)};
  const int J[3][4] = {{-37, -11, 7, 33}, {-7, -11, 37, 33}, {23, -11, -23, 33}};
  for (int k = 0; k < 3; k++) {
    float x0 = cx + J[k][0], y0 = cy + J[k][1], x1 = cx + J[k][2], y1 = cy + J[k][3];
    float mx = (x0 + x1) / 2, my = fmaxf(y0, y1) + 14 + 3 * ring * figSw(2.0f, k * 0.3f);
    int px = (int)x0, py = (int)y0;
    for (int s = 1; s <= 10; s++) {
      float t = s / 10.0f, a = (1 - t) * (1 - t), b = 2 * (1 - t) * t, c = t * t;
      int qx = (int)(a * x0 + b * mx + c * x1), qy = (int)(a * y0 + b * my + c * y1);
      frame.drawWideLine(px, py, qx, qy, 1.3f, CAB[k]);
      px = qx; py = qy;
    }
  }
}

void figWavetable(int cx, int cy, float ring) {
  int sel = constrain((int)roundf(params[P_WTPOS] * 7), 0, 7);
  float amp = 7 + 5 * ring;
  for (int k = 7; k >= 0; k--) {
    int x0 = cx - 46 + k * 4, y0 = cy + 34 - k * 9;
    uint16_t col = k == sel ? C_ACCENT : C_LINE;
    int px = 0, py = 0;
    for (int x = 0; x <= 64; x += 2) {
      float ph = x / 64.0f, s = sineAt(ph), sq = ph < 0.5f ? 1.0f : -1.0f;
      float m = k / 7.0f;
      int y = y0 - (int)(amp * (s * (1 - m) + sq * m * 0.8f));
      if (x) frame.drawLine(x0 + px, py, x0 + x, y, col);
      px = x; py = y;
    }
  }
}

void figPlaits(int cx, int cy, float ring) {
  const uint16_t PANEL = c565(150, 152, 158), DARK = c565(40, 40, 44), JACK = c565(25, 25, 25);
  frame.fillRoundRect(cx - 30, cy - 50, 60, 100, 3, PANEL);
  int model = constrain((int)params[P_PLMODEL], 0, 23);
  figKnob(cx, cy - 26, 15, model / 23.0f, DARK, C_TEXT);
  for (int i = 0; i < 8; i++)
    frame.fillCircle(cx - 21 + i * 6, cy - 4, 2, i == model % 8 ? (model < 8 ? c565(80, 255, 80) : model < 16 ? c565(255, 60, 40) : c565(255, 200, 40)) : c565(70, 70, 70));
  figKnob(cx - 14, cy + 12, 7, params[P_PLHARM], DARK, C_TEXT);
  figKnob(cx + 14, cy + 12, 7, params[P_PLTIMB], DARK, C_TEXT);
  for (int i = 0; i < 3; i++) frame.fillCircle(cx - 16 + i * 16, cy + 38, 4, JACK);
  if (ring > 0.05f) frame.drawCircle(cx + 16, cy + 38, 6, C_ACCENT);  // out jack lit while it plays
}

void figKeys(int cx, int cy, float ring) {
  bool rhodes = (int)params[P_WAVE] == 16;
  uint16_t lid = rhodes ? c565(30, 30, 32) : c565(200, 60, 40);
  frame.fillRoundRect(cx - 48, cy - 34, 96, 30, 8, lid);
  frame.fillRect(cx - 48, cy - 10, 96, 8, c565(60, 60, 62));
  figKeyboard(cx - 48, cy - 2, 96, 30, figIdx(12), ring > 0.02f);
  frame.fillRect(cx - 40, cy + 28, 5, 22, c565(110, 110, 115));  // legs
  frame.fillRect(cx + 35, cy + 28, 5, 22, c565(110, 110, 115));
}

// Wooden body + neck with strings; used by guitar, mandolin, bass
void figGuitar(int cx, int cy, float ring) {
  const uint16_t WOOD = c565(205, 140, 70), WOOD_D = c565(130, 80, 40), NECK = c565(70, 45, 25);
  frame.fillRect(cx - 5, cy - 46, 10, 50, NECK);
  frame.fillRoundRect(cx - 7, cy - 52, 14, 9, 2, NECK);
  frame.fillCircle(cx, cy + 26, 25, WOOD_D);
  frame.fillCircle(cx, cy + 2, 19, WOOD_D);
  frame.fillCircle(cx, cy + 26, 23, WOOD);
  frame.fillCircle(cx, cy + 2, 17, WOOD);
  frame.fillRect(cx - 14, cy + 4, 28, 14, WOOD);
  frame.fillCircle(cx, cy + 10, 7, c565(30, 20, 10));
  frame.fillRect(cx - 9, cy + 34, 18, 3, c565(40, 25, 12));  // bridge
  int act = figIdx(6);
  for (int s = 0; s < 6; s++) {
    int x = cx - 5 + s * 2;
    figString(x, cy - 46, x, cy + 35, s == act ? 3.5f * ring : 0, s == act && ring > 0.05f ? C_ACCENT : c565(220, 220, 210));
  }
}

void figMandolin(int cx, int cy, float ring) {
  const uint16_t WOOD = c565(170, 95, 40), WOOD_D = c565(110, 60, 25), NECK = c565(70, 45, 25);
  frame.fillRect(cx - 4, cy - 40, 8, 40, NECK);
  frame.fillRoundRect(cx - 6, cy - 50, 12, 12, 2, NECK);
  frame.fillEllipse(cx, cy + 20, 27, 30, WOOD_D);
  frame.fillEllipse(cx, cy + 20, 25, 28, WOOD);
  frame.fillTriangle(cx - 12, cy - 2, cx + 12, cy - 2, cx, cy - 12, WOOD);
  frame.fillCircle(cx, cy + 12, 6, c565(30, 20, 10));
  frame.fillRect(cx - 8, cy + 36, 16, 3, c565(40, 25, 12));
  int act = figIdx(4);
  for (int p = 0; p < 4; p++)
    for (int d = 0; d < 2; d++) {
      int x = cx - 6 + p * 4 + d;
      figString(x, cy - 40, x, cy + 37, p == act ? 3.0f * ring : 0, p == act && ring > 0.05f ? C_ACCENT : c565(220, 220, 210));
    }
}

void figBass(int cx, int cy, float ring) {
  const uint16_t BODY = c565(150, 30, 30), BODY_D = c565(90, 15, 15), NECK = c565(70, 45, 25), PICK = c565(20, 20, 20);
  frame.fillRect(cx - 4, cy - 50, 8, 58, NECK);
  frame.fillRoundRect(cx - 7, cy - 54, 14, 8, 2, NECK);
  frame.fillEllipse(cx - 6, cy + 28, 24, 20, BODY_D);
  frame.fillEllipse(cx + 6, cy + 16, 16, 20, BODY_D);
  frame.fillEllipse(cx - 6, cy + 28, 22, 18, BODY);
  frame.fillEllipse(cx + 6, cy + 16, 14, 18, BODY);
  frame.fillRect(cx - 9, cy + 14, 18, 5, PICK);
  frame.fillRect(cx - 9, cy + 30, 18, 4, c565(170, 170, 170));
  int act = figIdx(4);
  for (int s = 0; s < 4; s++) {
    int x = cx - 3 + s * 2;
    figString(x, cy - 50, x, cy + 32, s == act ? 4.0f * ring : 0, s == act && ring > 0.05f ? C_ACCENT : c565(200, 200, 190));
  }
}

void figSitar(int cx, int cy, float ring) {
  const uint16_t GOURD = c565(190, 110, 45), GOURD_D = c565(120, 65, 25), NECK = c565(150, 90, 40);
  frame.fillRect(cx - 6, cy - 50, 12, 70, NECK);
  frame.fillCircle(cx, cy + 30, 22, GOURD_D);
  frame.fillCircle(cx, cy + 30, 20, GOURD);
  frame.fillCircle(cx, cy - 46, 7, GOURD);
  for (int f = 0; f < 7; f++) frame.drawArc(cx, cy - 40 + f * 8 + 6, 7, 7, 200, 340, c565(220, 210, 180));  // arched frets
  for (int s = 0; s < 5; s++) {  // sympathetic strings shimmer
    uint16_t col = ring > 0.05f && ((int)(figT() * 20) + s) % 4 == 0 ? C_ACCENT : c565(110, 100, 80);
    frame.drawLine(cx - 4 + s * 2, cy - 42, cx - 6 + s * 3, cy + 44, col);
  }
  figString(cx + 2, cy - 50, cx + 2, cy + 46, 3.0f * ring, ring > 0.05f ? C_ACCENT : c565(230, 230, 220));
}

void figBell(int cx, int cy, float ring) {
  const uint16_t BRONZE = c565(200, 150, 60), DARK = c565(120, 85, 30);
  frame.fillRect(cx - 30, cy - 52, 60, 5, c565(90, 60, 30));  // beam
  float ang = 0.35f * ring * figSw(1.6f);
  int px = cx, py = cy - 47;
  int16_t shape[] = {(int16_t)(cx - 8), (int16_t)(cy - 46), (int16_t)(cx + 8), (int16_t)(cy - 46), (int16_t)(cx + 18), (int16_t)(cy - 34),
                     (int16_t)(cx + 22), (int16_t)(cy - 6), (int16_t)(cx + 34), (int16_t)(cy + 14), (int16_t)(cx - 34), (int16_t)(cy + 14),
                     (int16_t)(cx - 22), (int16_t)(cy - 6), (int16_t)(cx - 18), (int16_t)(cy - 34)};
  figPoly(shape, 8, ang, px, py, BRONZE);
  int16_t lip[] = {(int16_t)(cx - 34), (int16_t)(cy + 10), (int16_t)(cx + 34), (int16_t)(cy + 10), (int16_t)(cx + 34), (int16_t)(cy + 16),
                   (int16_t)(cx - 34), (int16_t)(cy + 16)};
  figPoly(lip, 4, ang, px, py, DARK);
  float ca = ang * 1.8f;  // the clapper swings further
  int kx = px + (int)(sinf(-ca) * 66), ky = py + (int)(cosf(ca) * 66);
  frame.drawLine(px, py, kx, ky, DARK);
  frame.fillCircle(kx, ky, 5, DARK);
  if (ring > 0.1f) for (int k = 0; k < 2; k++) frame.drawArc(cx, cy + 14, 40 + k * 6, 41 + k * 6, 30, 150, C_ACCENT);
}

void figBars(int cx, int cy, float ring) {
  bool xylo = (int)params[P_WAVE] == I_XYLO;
  uint16_t BAR = xylo ? c565(215, 160, 95) : c565(140, 60, 35), TUBE = c565(150, 150, 155);
  int act = figIdx(8);
  for (int i = 0; i < 8; i++) {
    int h = 72 - i * 5, x = cx - 46 + i * 12, y = cy - h / 2 - 4;
    if (!xylo) frame.fillRect(x + 2, y + h, 6, 50 - h / 3, TUBE);  // marimba resonators
    frame.fillRoundRect(x, y, 10, h, 3, i == act && ring > 0.05f ? C_ACCENT : BAR);
    frame.fillCircle(x + 5, y + 6, 1, c565(30, 30, 30));
    frame.fillCircle(x + 5, y + h - 7, 1, c565(30, 30, 30));
  }
  int mx = cx - 41 + act * 12, my = cy - 30 - (int)(10 * (1 - ring));  // the mallet comes down with the stroke
  frame.drawWideLine(mx, my, mx + 22, my - 26, 1.2f, c565(200, 170, 120));
  frame.fillCircle(mx, my, 5, c565(200, 40, 60));
}

void figOrgan(int cx, int cy, float ring) {
  static const uint16_t HANDLE[9] = {0x7A00, 0x7A00, 0xFFDE, 0xFFDE, 0x0841, 0xFFDE, 0x0841, 0x0841, 0xFFDE};
  bool draw = (int)params[P_WAVE] == W_ORGAN;
  static const float FIXED[9] = {8, 8, 8, 0, 0, 0, 0, 0, 0};
  frame.fillRect(cx - 48, cy - 50, 96, 8, c565(60, 35, 20));
  for (int i = 0; i < 9; i++) {
    float v = draw ? params[P_DB1 + i] : FIXED[i];
    int x = cx - 44 + i * 10, len = 3 + (int)(v * 3);
    frame.fillRect(x + 2, cy - 42, 4, len, c565(180, 180, 180));
    frame.fillRoundRect(x, cy - 42 + len, 8, 7, 2, HANDLE[i]);
  }
  if (params[P_FXLESLIE] > 0.5f) {  // Leslie cabinet: the horn turns slow or fast
    static float ph = 0;
    static uint32_t last = 0;
    uint32_t now = millis();
    float hz = 0.8f + params[P_LSPEED] * 6.0f;
    ph = wrap01(ph + (now - last) * 0.001f * hz);
    last = now;
    frame.fillRoundRect(cx - 24, cy + 2, 48, 48, 4, c565(110, 64, 32));
    frame.fillRect(cx - 20, cy + 6, 40, 18, c565(30, 20, 15));
    float a = ph * 2 * PI_F;
    int hx = (int)(cosf(a) * 16);
    frame.drawWideLine(cx - hx, cy + 15, cx + hx, cy + 15, 2.0f, c565(200, 200, 200));
    frame.fillCircle(cx + hx, cy + 15, 3, ring > 0.05f ? C_ACCENT : c565(200, 200, 200));
    frame.fillCircle(cx, cy + 38, 8, c565(30, 20, 15));
  } else {
    figKeyboard(cx - 40, cy - 2, 80, 12, -1, false);
    figKeyboard(cx - 44, cy + 14, 88, 26, figIdx(11), ring > 0.02f);
  }
}

void figBreath(int x, int y, float ring) {  // air at the mouth hole
  if (ring < 0.05f) return;
  for (int k = 0; k < 3; k++) {
    float f = wrap01(figT() * 1.2f + k / 3.0f);
    frame.drawFastHLine(x - 4 - (int)(f * 14), y - 6 + k * 6, 6, C_ACCENT);
  }
}

void figFlute(int cx, int cy, float ring) {  // held across, slightly raised to the right like a player does
  const uint16_t SILVER = c565(200, 202, 210), DARK = c565(110, 112, 120);
  frame.drawWideLine(cx - 46, cy + 22, cx + 46, cy - 22, 6.0f, SILVER);
  frame.fillCircle(cx - 38, cy + 18, 6, DARK);  // lip plate
  int act = figIdx(7);
  for (int i = 0; i < 7; i++) {
    int x = cx - 14 + i * 9, y = cy + 7 - (int)(i * 4.3f);
    frame.fillCircle(x, y, 4, i < 7 - act || ring < 0.05f ? DARK : C_ACCENT);
  }
  figBreath(cx - 40, cy + 14, ring);
}

void figQuena(int cx, int cy, float ring) {
  const uint16_t CANE = c565(205, 175, 110), NODE = c565(150, 120, 70), HOLE = c565(40, 25, 15), FINGER = c565(240, 190, 150);
  frame.fillRoundRect(cx - 9, cy - 50, 18, 100, 5, CANE);
  frame.fillTriangle(cx - 4, cy - 50, cx + 4, cy - 50, cx, cy - 42, HOLE);  // the notch
  frame.fillRect(cx - 9, cy - 14, 18, 3, NODE);
  frame.fillRect(cx - 9, cy + 30, 18, 3, NODE);
  int open = figIdx(7);  // higher notes: more holes open from the bottom
  for (int i = 0; i < 6; i++) {
    int y = cy + 40 - i * 10;
    bool isOpen = i < open;
    frame.fillCircle(cx, y, 4, isOpen ? HOLE : FINGER);
    if (isOpen && ring > 0.05f) frame.drawCircle(cx, y, 5, C_ACCENT);
  }
  figBreath(cx - 4, cy - 46, ring);
}

void figPanflute(int cx, int cy, float ring) {
  const uint16_t CANE = c565(205, 175, 110), CANE_D = c565(150, 120, 70), BAND = c565(170, 40, 50);
  int act = figIdx(8);
  for (int i = 0; i < 8; i++) {
    int x = cx - 46 + i * 12, h = 92 - i * 8, top = cy - 46;
    frame.fillRoundRect(x, top, 11, h, 3, CANE_D);
    frame.fillRoundRect(x + 1, top, 9, h, 3, i == act && ring > 0.05f ? C_ACCENT : CANE);
    frame.fillEllipse(x + 5, top + 2, 3, 2, c565(40, 25, 15));
  }
  frame.fillRect(cx - 48, cy - 26, 96, 6, BAND);
  if (ring > 0.05f) {
    int x = cx - 41 + act * 12;
    for (int k = 0; k < 3; k++) {
      float f = wrap01(figT() * 1.5f + k / 3.0f);
      frame.drawFastVLine(x - 3 + k * 3, cy - 50 - (int)(f * 8), 3, C_TEXT);
    }
  }
}

void figClarinet(int cx, int cy, float ring) {
  const uint16_t BLACK = c565(30, 30, 32), KEY = c565(200, 202, 210);
  frame.fillRect(cx - 7, cy - 50, 14, 82, BLACK);
  frame.fillTriangle(cx - 7, cy + 30, cx + 7, cy + 30, cx + 18, cy + 50, BLACK);
  frame.fillTriangle(cx - 7, cy + 30, cx - 18, cy + 50, cx + 18, cy + 50, BLACK);
  frame.fillRect(cx - 4, cy - 52, 8, 6, c565(60, 60, 64));
  int act = figIdx(7);
  for (int i = 0; i < 7; i++) {
    int y = cy + 24 - i * 10;
    frame.drawFastHLine(cx - 9, y, 18, KEY);
    frame.fillCircle(cx, y, 3, i <= act && ring > 0.05f ? C_ACCENT : KEY);
  }
}

void figSax(int cx, int cy, float ring) {
  const uint16_t BRASS = c565(220, 170, 60), DARK = c565(150, 110, 30);
  frame.drawWideLine(cx - 6, cy - 46, cx - 2, cy - 36, 3.0f, DARK);  // neck
  frame.drawWideLine(cx - 2, cy - 36, cx + 8, cy + 22, 6.0f, BRASS);   // body
  frame.drawArc(cx + 18, cy + 22, 7, 15, 0, 180, BRASS);              // U bend
  frame.drawWideLine(cx + 30, cy + 22, cx + 32, cy - 2, 7.0f, BRASS);  // up to the bell
  frame.fillEllipse(cx + 33, cy - 8, 12, 6, BRASS);
  frame.fillEllipse(cx + 33, cy - 8, 9, 3, DARK);
  int act = figIdx(6);
  for (int i = 0; i < 6; i++) {
    int x = cx + (int)(i * 1.7f), y = cy + 14 - i * 9;
    frame.fillCircle(x, y, 3, i <= act && ring > 0.05f ? C_ACCENT : DARK);
  }
}

void figViolin(int cx, int cy, float ring) {
  const uint16_t WOOD = c565(190, 90, 35), WOOD_D = c565(120, 50, 20), NECK = c565(30, 25, 20), BOW = c565(120, 80, 40);
  frame.fillEllipse(cx, cy + 26, 22, 18, WOOD_D);
  frame.fillEllipse(cx, cy - 4, 18, 16, WOOD_D);
  frame.fillEllipse(cx, cy + 26, 20, 16, WOOD);
  frame.fillEllipse(cx, cy - 4, 16, 14, WOOD);
  frame.fillRect(cx - 12, cy + 4, 24, 12, WOOD);
  frame.fillEllipse(cx - 18, cy + 10, 5, 5, C_BG);  // waist
  frame.fillEllipse(cx + 18, cy + 10, 5, 5, C_BG);
  frame.drawArc(cx - 9, cy + 12, 5, 5, 100, 260, NECK);  // f-holes
  frame.drawArc(cx + 9, cy + 12, 5, 5, 280, 440, NECK);
  frame.fillRect(cx - 3, cy - 46, 6, 40, NECK);
  frame.fillCircle(cx, cy - 48, 4, WOOD_D);
  for (int s = 0; s < 4; s++) frame.drawLine(cx - 2 + s * 1, cy - 46, cx - 4 + s * 3, cy + 34, c565(210, 210, 200));
  int off = (int)(18 * ring * figSw(0.7f));  // the bow strokes back and forth while it sounds
  frame.drawWideLine(cx - 44 + off, cy + 30, cx + 40 + off, cy - 2, 1.2f, BOW);
  frame.drawLine(cx - 44 + off, cy + 34, cx + 40 + off, cy + 2, c565(230, 225, 210));
}

void figChoirSinger(int x, int y, uint16_t robe, float open) {
  const uint16_t SKIN = 0xF5B0, DARK = 0xC40C;
  frame.fillEllipse(x, y + 30, 16, 14, robe);
  frame.fillCircle(x, y, 12, SKIN);
  frame.fillCircle(x - 4, y - 2, 1, DARK);
  frame.fillCircle(x + 4, y - 2, 1, DARK);
  if (open > 0.05f) frame.fillEllipse(x, y + 6, 3, 1 + (int)(4 * open), 0x4000);
  else frame.drawFastHLine(x - 3, y + 6, 6, DARK);
}

void figChoir(int cx, int cy, float ring) {
  frame.fillRect(cx - 48, cy + 30, 96, 20, C_BG);
  figChoirSinger(cx - 30, cy - 10, c565(40, 80, 170), ring * (0.8f + 0.2f * figSw(1.1f)));
  figChoirSinger(cx + 30, cy - 10, c565(40, 140, 80), ring * (0.8f + 0.2f * figSw(1.3f, 0.4f)));
  figChoirSinger(cx, cy - 20, c565(200, 90, 40), ring);
}

// ---- sounds with their own picture ----
void figSawBow(int cx, int cy, float ring) {
  const uint16_t STEEL = c565(190, 195, 205), HANDLE = c565(120, 70, 35);
  float bend = 0.3f + 0.7f * figPos();  // higher note = more bend
  int px = 0, py = 0;
  for (int i = 0; i <= 20; i++) {
    int x = cx - 40 + i * 4;
    int y = cy + (int)(bend * 14 * sineAt(i / 40.0f + 0.5f) * (i / 20.0f));
    int h = 18 - i / 3;
    frame.fillRect(x, y - h / 2, 5, h, STEEL);
    frame.fillTriangle(x, y + h / 2, x + 4, y + h / 2, x + 2, y + h / 2 + 3, STEEL);  // teeth
    if (i) frame.drawLine(px, py, x, y - h / 2, c565(230, 232, 240));
    px = x; py = y - h / 2;
  }
  frame.fillRoundRect(cx - 54, cy - 12, 16, 24, 6, HANDLE);
  int off = (int)(14 * ring * figSw(0.6f));
  frame.drawWideLine(cx + 30, cy - 46 + off, cx + 46, cy + 30 + off, 1.2f, c565(120, 80, 40));
  if (ring > 0.1f) frame.drawArc(cx + 38, cy, 16, 17, 300, 420, C_ACCENT);
}

void figTannerin(int cx, int cy, float ring) {
  const uint16_t BOX = c565(60, 62, 70), TRACK = c565(20, 20, 22), KNOB = c565(230, 230, 230);
  frame.fillRoundRect(cx - 48, cy - 20, 96, 34, 5, BOX);
  frame.fillRect(cx - 40, cy - 6, 80, 6, TRACK);
  for (int i = 0; i <= 8; i++) frame.drawFastVLine(cx - 40 + i * 10, cy - 12, 4, C_LINE);
  int kx = cx - 40 + (int)(figPos() * 80);
  frame.fillRoundRect(kx - 5, cy - 12, 10, 18, 3, ring > 0.05f ? C_ACCENT : KNOB);
  frame.fillCircle(cx, cy + 34, 12, BOX);  // the horn speaker in front
  frame.fillCircle(cx, cy + 34, 6, TRACK);
  frame.drawLine(cx - 30, cy + 14, cx - 6, cy + 26, BOX);
  if (ring > 0.1f) frame.drawArc(cx, cy + 34, 16, 17, 20, 160, C_ACCENT);
}

void figAcid(int cx, int cy, float ring) {
  const uint16_t SILVER = c565(190, 192, 198), DARK = c565(40, 40, 44), LED_OFF = c565(80, 20, 20);
  frame.fillRoundRect(cx - 48, cy - 36, 96, 72, 4, SILVER);
  for (int i = 0; i < 6; i++) figKnob(cx - 38 + i * 15, cy - 20, 5, i == 0 ? logf(params[P_CUT] / 100.0f) / logf(120.0f) : i == 1 ? params[P_RES] : 0.5f, DARK, SILVER);
  frame.fillRect(cx - 44, cy - 6, 88, 2, DARK);
  int step = ((int)(transportBeat * 4)) & 15;  // the sequencer light runs on the tempo grid (16ths)
  for (int i = 0; i < 16; i++) {
    int x = cx - 44 + (i % 8) * 11, y = cy + 4 + (i / 8) * 14;
    frame.fillRoundRect(x, y, 9, 9, 2, DARK);
    frame.fillCircle(x + 4, y + 4, 2, i == step && ring > 0.02f ? c565(255, 60, 40) : LED_OFF);
  }
}

void figChip(int cx, int cy, float ring) {
  const uint16_t BODY = c565(190, 190, 185), SCREEN = c565(140, 170, 60), PIX = c565(30, 60, 30);
  frame.fillRoundRect(cx - 34, cy - 50, 68, 100, 8, BODY);
  frame.fillRect(cx - 26, cy - 42, 52, 42, c565(70, 70, 80));
  frame.fillRect(cx - 22, cy - 38, 44, 34, SCREEN);
  int jump = (int)(10 * ring * fabsf(figSw(2.0f)));  // a pixel figure hops with the sound
  int px = cx - 6, py = cy - 14 - jump;
  frame.fillRect(px + 2, py, 8, 4, PIX);
  frame.fillRect(px, py + 4, 12, 6, PIX);
  frame.fillRect(px + 2, py + 10, 3, 4, PIX);
  frame.fillRect(px + 7, py + 10, 3, 4, PIX);
  frame.fillRect(cx - 22, cy - 6, 44, 2, PIX);
  frame.fillRect(cx - 24, cy + 18, 14, 4, c565(40, 40, 44));  // d-pad
  frame.fillRect(cx - 19, cy + 13, 4, 14, c565(40, 40, 44));
  frame.fillCircle(cx + 14, cy + 22, 5, c565(170, 30, 80));
  frame.fillCircle(cx + 25, cy + 15, 5, c565(170, 30, 80));
}

void figSynthwave(int cx, int cy, float ring) {
  const uint16_t GRID = c565(190, 40, 200);
  int hy = cy + 4;
  for (int y = -26; y <= 0; y += 2) {  // sun: orange to pink, cut by stripes near the bottom
    int w = (int)sqrtf(26 * 26 - y * y);
    float f = (y + 26) / 26.0f;
    uint16_t col = c565(255, (int)(200 - 140 * f), (int)(40 + 120 * f));
    bool cut = y > -12 && ((y / 2) & 1);
    if (!cut) {
      frame.drawFastHLine(cx - w, hy + y - 2, 2 * w, col);
      frame.drawFastHLine(cx - w, hy + y - 1, 2 * w, col);
    }
  }
  frame.drawFastHLine(cx - 48, hy, 96, GRID);
  float run = wrap01(transportBeat);  // the floor rolls towards you on the beat
  for (int k = 0; k < 5; k++) {
    float d = (k + run) / 5.0f;
    int y = hy + (int)(d * d * 46);
    frame.drawFastHLine(cx - 48, y, 96, GRID);
  }
  for (int i = -4; i <= 4; i++) frame.drawLine(cx + i * 4, hy, cx + i * 22, hy + 46, GRID);
  (void)ring;
}

void figCrystal(int cx, int cy, float ring) {
  const uint16_t A = c565(150, 220, 255), B = c565(90, 160, 230), C = c565(200, 240, 255);
  frame.fillTriangle(cx, cy - 46, cx - 30, cy - 8, cx, cy - 8, B);
  frame.fillTriangle(cx, cy - 46, cx + 30, cy - 8, cx, cy - 8, C);
  frame.fillTriangle(cx - 30, cy - 8, cx, cy + 48, cx, cy - 8, A);
  frame.fillTriangle(cx + 30, cy - 8, cx, cy + 48, cx, cy - 8, B);
  frame.drawLine(cx - 30, cy - 8, cx + 30, cy - 8, C);
  int n = (int)(ring * 6);
  for (int k = 0; k < n; k++) {  // sparkles
    uint32_t h = (uint32_t)(figT() * 8) * 2654435761u + k * 40503u;
    int x = cx - 40 + (h >> 8) % 80, y = cy - 46 + (h >> 16) % 92, r = 2 + (h % 3);
    frame.drawFastHLine(x - r, y, 2 * r + 1, C_TEXT);
    frame.drawFastVLine(x, y - r, 2 * r + 1, C_TEXT);
  }
}

void figWind(int cx, int cy, float ring) {
  float s = 0.25f + ring;
  for (int k = 0; k < 4; k++) {
    float f = wrap01(figT() * (0.3f + 0.5f * s) + k * 0.25f);
    int x = cx - 50 + (int)(f * 50), y = cy - 36 + k * 22, len = 26 + (int)(24 * s);
    uint16_t col = k % 2 ? C_ACCENT : C_TEXT;
    frame.fillRect(x, y - 1, len, 3, col);
    frame.drawArc(x + len, y - 7, 6, 8, 270, 450, col);  // the curl at the end
  }
}

void figDrone(int cx, int cy, float ring) {
  const uint16_t FRAME = c565(40, 40, 44), SURROUND = c565(25, 25, 28), CONE = c565(70, 70, 76);
  frame.fillCircle(cx, cy, 48, FRAME);
  frame.fillCircle(cx, cy, 43, SURROUND);
  int pump = (int)(5 * ring * fabsf(figSw(6.0f)));
  frame.fillCircle(cx, cy, 36 + pump, CONE);
  frame.drawCircle(cx, cy, 26 + pump, SURROUND);
  frame.fillCircle(cx, cy, 13 + pump / 2, c565(30, 30, 34));
  for (int k = 0; k < 4; k++) frame.fillCircle(cx + (k % 2 ? 44 : -44) * (k < 2 ? 1 : 0), cy + (k >= 2 ? (k % 2 ? 44 : -44) : 0), 2, C_LINE);
}

void figGlass(int x, int y, int fill, float wobble) {
  const uint16_t GLASS = c565(200, 220, 230), WINE = c565(120, 20, 40);
  frame.fillArc(x, y, 13, 14, 0, 180, GLASS);  // bowl (lower half circle)
  int lvl = fill;
  frame.fillArc(x, y, 0, 12, 0, 180, WINE);
  frame.fillRect(x - 13, y - 1, 27, 1 + (12 - lvl), C_BG);
  frame.drawFastHLine(x - 13, y, 27, GLASS);
  frame.drawFastHLine(x - (int)(10 + wobble), y + 12 - lvl, (int)(20 + 2 * wobble), C_ACCENT);
  frame.drawFastVLine(x, y + 14, 16, GLASS);
  frame.drawFastHLine(x - 8, y + 30, 17, GLASS);
}

void figGlasses(int cx, int cy, float ring) {
  for (int i = 0; i < 3; i++) figGlass(cx - 32 + i * 32, cy - 12 + (i == 1 ? -6 : 0), 4 + i * 3, ring * 2 * figSw(4.0f, i * 0.3f));
}

void figFart(int cx, int cy, float ring) {
  const uint16_t PINK = c565(240, 100, 140), PINK_D = c565(180, 60, 100), GAS = c565(140, 190, 70);
  int squash = (int)(10 * ring);
  frame.fillEllipse(cx - 6, cy + 10, 36, 24 - squash, PINK_D);
  frame.fillEllipse(cx - 6, cy + 8, 33, 21 - squash, PINK);
  frame.fillRect(cx + 26, cy + 4, 12, 8, PINK_D);  // the nozzle
  for (int k = 0; k < 4 && ring > 0.05f; k++) {
    float f = wrap01(figT() * 1.5f + k * 0.25f);
    frame.fillCircle(cx + 42 + (int)(f * 14), cy + 4 - (int)(f * 30), 3 + (int)(f * 6), GAS);
  }
}

void figPedal(int cx, int cy, float ring) {
  const uint16_t BODY = c565(200, 60, 20), DARK = c565(30, 30, 32), METAL = c565(190, 190, 195);
  frame.fillRoundRect(cx - 32, cy - 46, 64, 92, 6, BODY);
  for (int i = 0; i < 3; i++) figKnob(cx - 18 + i * 18, cy - 30, 7, i == 0 ? params[P_DRIVE] : 0.6f, DARK, METAL);
  frame.fillCircle(cx, cy - 8, 4, ring > 0.02f ? c565(255, 40, 40) : c565(80, 10, 10));
  frame.fillRoundRect(cx - 14, cy + 6, 28, 28, 4, c565(160, 50, 15));
  frame.fillCircle(cx, cy + 20, 9, METAL);  // footswitch
  frame.fillRect(cx - 40, cy - 30, 8, 6, DARK);   // jacks and cables
  frame.fillRect(cx + 32, cy - 30, 8, 6, DARK);
  frame.drawWideLine(cx - 40, cy - 27, cx - 50, cy + 10, 1.5f, DARK);
  frame.drawWideLine(cx + 40, cy - 27, cx + 50, cy + 10, 1.5f, DARK);
}

void figSawStack(int cx, int cy, float ring) {
  const uint16_t COL[3] = {C_ACCENT, c565(230, 120, 40), c565(200, 80, 220)};
  for (int k = 0; k < 3; k++) {
    float ph = figT() * (0.05f + 0.04f * k) * (0.3f + ring);  // the detuned copies drift apart
    int y0 = cy - 26 + k * 26, px = 0, py = 0;
    for (int x = 0; x <= 92; x += 2) {
      float p = wrap01(x / 30.0f + ph);
      int y = y0 - (int)((2 * p - 1) * 10);
      if (x && p > 0.05f) frame.drawLine(cx - 46 + px, py, cx - 46 + x, y, COL[k]);
      px = x; py = y;
    }
  }
}

// ---- cinematic (set 14) ----
void figBraam(int cx, int cy, float ring) {  // a big brass horn pointing at you, the sound blasts out of the bell
  const uint16_t BRASS = c565(215, 165, 60), DARK = c565(140, 100, 30), INSIDE = c565(60, 40, 15);
  cx -= 12;  // leaves room on the right for the blast (the note sits there)
  frame.drawWideLine(cx - 40, cy + 30, cx - 8, cy + 10, 3.0f, BRASS);  // pipe to the mouthpiece
  frame.fillCircle(cx - 40, cy + 30, 4, DARK);
  frame.fillTriangle(cx - 12, cy + 4, cx - 12, cy + 18, cx + 22, cy - 26, BRASS);  // flaring bell
  frame.fillTriangle(cx - 12, cy + 18, cx + 22, cy - 26, cx + 36, cy + 6, BRASS);
  frame.fillEllipse(cx + 29, cy - 10, 11, 20, DARK);
  frame.fillEllipse(cx + 29, cy - 10, 7, 15, INSIDE);
  for (int k = 0; k < 3 && ring > 0.05f; k++) {  // the blast
    int r = 22 + k * 6 + (int)(4 * ring * figSw(3.0f, k * 0.2f));
    frame.drawArc(cx + 29, cy - 10, r, r + 2, 310, 410, k == 0 ? C_TEXT : C_ACCENT);
  }
}

void figAbyss(int cx, int cy, float ring) {  // under water: dark layers going down, bubbles rising
  const uint16_t L[4] = {c565(20, 70, 110), c565(14, 50, 85), c565(8, 32, 60), c565(4, 18, 36)};
  for (int i = 0; i < 4; i++) {
    int y = cy - 40 + i * 22, px = 0, py = 0;
    frame.fillRect(cx - 48, y + 4, 96, 22, L[i]);
    for (int x = 0; x <= 96; x += 4) {
      int yy = y + 4 + (int)(3 * sineAt(wrap01(x / 48.0f + figT() * 0.1f * (i + 1))));
      if (x) frame.drawLine(cx - 48 + px, py, cx - 48 + x, yy, L[max(0, i - 1)]);
      px = x; py = yy;
    }
  }
  for (int k = 0; k < 6; k++) {
    float f = wrap01(figT() * (0.15f + 0.05f * k) + k * 0.17f);
    int x = cx - 36 + k * 14 + (int)(3 * figSw(1.0f, k * 0.3f)), y = cy + 46 - (int)(f * 92);
    frame.drawCircle(x, y, 1 + k % 3, ring > 0.05f ? C_ACCENT : c565(90, 140, 170));
  }
}

void figRiser(int cx, int cy, float ring) {  // bars climbing to an arrow; how far they climb follows the hand
  float p = figPos();
  int n = 1 + (int)(p * 8);
  for (int i = 0; i < 8; i++) {
    int h = 8 + i * 9, x = cx - 46 + i * 11;
    frame.fillRect(x, cy + 44 - h, 8, h, i < n ? (i == n - 1 && ring > 0.05f ? C_ACCENT : C_TEXT) : C_LINE);
  }
  int ty = cy - 40 - (int)(4 * ring * fabsf(figSw(2.0f)));
  frame.fillTriangle(cx + 28, ty, cx + 48, ty + 16, cx + 36, ty + 16, C_ACCENT);
  frame.fillTriangle(cx + 28, ty, cx + 20, ty + 16, cx + 36, ty + 16, C_ACCENT);
}

void figMetronome(int cx, int cy, float ring) {  // the pendulum swings with the tempo (one side per beat)
  const uint16_t WOOD = c565(120, 70, 35), FACE = c565(225, 215, 190), ARM = c565(60, 60, 64);
  frame.fillTriangle(cx, cy - 50, cx - 34, cy + 46, cx + 34, cy + 46, WOOD);
  frame.fillTriangle(cx, cy - 40, cx - 22, cy + 32, cx + 22, cy + 32, FACE);
  for (int i = 0; i < 6; i++) frame.drawFastHLine(cx - 4, cy - 20 + i * 8, 8, c565(150, 140, 120));
  float b = transportBeat;
  float swing = sineAt(wrap01(b * 0.5f + 0.25f));  // -1..1, one swing per beat
  float a = 0.45f * swing;
  int px = cx, py = cy + 34;
  int tx = px + (int)(sinf(a) * 70), ty = py - (int)(cosf(a) * 70);
  frame.drawWideLine(px, py, tx, ty, 1.5f, ARM);
  int wy = (int)(py - 36 - 20 * (params[P_BPM] - 40) / 200.0f);  // the weight sits lower for faster tempi
  float wf = (py - wy) / 70.0f;
  frame.fillRect(px + (int)(sinf(a) * 70 * wf) - 5, py - (int)(cosf(a) * 70 * wf) - 4, 10, 8,
                 ring > 0.05f && fabsf(swing) > 0.9f ? C_ACCENT : ARM);
  frame.fillRect(cx - 34, cy + 40, 68, 8, WOOD);
}

void figCountdown(int cx, int cy, float ring) {  // a stopwatch: the hand jumps on every beat, the ring fills
  const uint16_t CASE = c565(200, 202, 210), FACE = c565(20, 22, 26);
  frame.fillRect(cx - 5, cy - 52, 10, 8, CASE);
  frame.fillCircle(cx, cy + 4, 46, CASE);
  frame.fillCircle(cx, cy + 4, 40, FACE);
  int beat = (int)transportBeat;
  int filled = beat % 16;
  frame.fillArc(cx, cy + 4, 34, 39, 270, 270 + filled * 22.5f, params[P_TENSION] > 0.7f ? c565(240, 60, 40) : C_ACCENT);
  for (int i = 0; i < 12; i++) {
    float a = i * PI_F / 6;
    frame.drawLine(cx + (int)(cosf(a) * 28), cy + 4 + (int)(sinf(a) * 28), cx + (int)(cosf(a) * 32), cy + 4 + (int)(sinf(a) * 32), C_MUTED);
  }
  float a = (transportBeat - beat < 0.12f ? beat : beat) * PI_F / 8 - PI_F / 2;
  frame.drawWideLine(cx, cy + 4, cx + (int)(cosf(a) * 26), cy + 4 + (int)(sinf(a) * 26), 1.5f, C_TEXT);
  frame.fillCircle(cx, cy + 4, 3, ring > 0.05f ? C_ACCENT : C_TEXT);
}

void figShepard(int cx, int cy, float ring) {  // an endless staircase: the steps keep climbing, the top meets the bottom
  float sh = params[P_SHRATE] >= 0 ? wrap01(figT() * fabsf(params[P_SHRATE])) : 1 - wrap01(figT() * fabsf(params[P_SHRATE]));
  const int N = 7;
  for (int i = 0; i < N; i++) {
    float x = (i + sh) / N;  // 0..1 along the climb
    int sx = cx - 46 + (int)(x * 84), sy = cy + 40 - (int)(x * 80);
    float g = expf(-0.5f * ((x - 0.5f) * 3.2f) * ((x - 0.5f) * 3.2f));  // fade at both ends, like the partials
    int v = (int)(60 + 195 * g);
    frame.fillRect(sx, sy, 14, 10, c565(v / 2, v * 4 / 5, v));
  }
  frame.fillCircle(cx - 46 + (int)(0.5f * 84) + 7, cy + 40 - (int)(0.5f * 80) - 6, 4, ring > 0.05f ? C_ACCENT : C_TEXT);
}

// ---- horror (set 15) ----
void figEye(int cx, int cy, float ring) {  // an eye in the dark that follows your hand and widens with the sound
  const uint16_t WHITE_E = c565(225, 220, 205), VEIN = c565(170, 40, 40), IRIS = c565(170, 20, 20);
  int open = 14 + (int)(10 * ring);
  frame.fillEllipse(cx, cy, 46, open, WHITE_E);
  for (int k = 0; k < 5; k++) {  // red veins from the corners
    int sx = k % 2 ? cx - 44 : cx + 44, sy = cy + (k - 2) * 3;
    frame.drawLine(sx, sy, sx + (k % 2 ? 14 : -14), sy + (k - 2) * 2, VEIN);
  }
  int look = (int)((figPos() - 0.5f) * 40);  // the pupil follows the pitch hand
  frame.fillCircle(cx + look, cy, min(open, 16), IRIS);
  frame.fillCircle(cx + look, cy, 6 + (int)(3 * ring), C_BG);
  frame.fillCircle(cx + look - 4, cy - 4, 2, WHITE_E);
  frame.drawEllipse(cx, cy, 46, open, c565(80, 20, 20));
  // lids: the dark comes back over it
  frame.fillRect(cx - 48, cy - open - 12, 96, 12, C_BG);
  frame.fillRect(cx - 48, cy + open + 1, 96, 12, C_BG);
}

void figHeart(int cx, int cy, float ring) {  // beats on the arpeggio (lub-dub), bigger with each stroke
  const uint16_t RED = c565(200, 20, 40), DARK = c565(120, 10, 25);
  float beat = transportBeat - floorf(transportBeat);
  float pump = beat < 0.12f ? 1.0f : beat < 0.25f ? 0.3f : beat < 0.37f ? 0.8f : 0.0f;  // lub - dub - rest
  int r = 20 + (int)(5 * pump * (ring > 0.02f ? 1 : 0.3f));
  frame.fillCircle(cx - r * 7 / 10, cy - r / 2, r, DARK);
  frame.fillCircle(cx + r * 7 / 10, cy - r / 2, r, DARK);
  frame.fillTriangle(cx - r * 17 / 10, cy - r / 4, cx + r * 17 / 10, cy - r / 4, cx, cy + r * 2, DARK);
  frame.fillCircle(cx - r * 7 / 10, cy - r / 2, r - 3, RED);
  frame.fillCircle(cx + r * 7 / 10, cy - r / 2, r - 3, RED);
  frame.fillTriangle(cx - r * 17 / 10 + 4, cy - r / 4, cx + r * 17 / 10 - 4, cy - r / 4, cx, cy + r * 2 - 5, RED);
  frame.fillCircle(cx - r, cy - r, 4, c565(255, 120, 130));  // shine
}

void figMusicBox(int cx, int cy, float ring) {  // an open music box: the lid up, a small dancer turning on top
  const uint16_t WOOD = c565(130, 70, 40), WOOD_D = c565(90, 45, 25), VELVET = c565(120, 20, 40), GOLD = c565(220, 180, 80);
  frame.fillRect(cx - 40, cy - 46, 80, 34, WOOD_D);  // lid, open, seen from the front
  frame.fillRect(cx - 36, cy - 42, 72, 28, c565(160, 150, 140));  // its mirror
  frame.fillRect(cx - 44, cy - 10, 88, 46, WOOD);
  frame.fillRect(cx - 40, cy - 10, 80, 12, VELVET);
  frame.fillRect(cx - 44, cy + 34, 88, 4, WOOD_D);
  // the dancer turns: her arms swing round (a cosine of the turn) and slow when the sound fades
  static float turn = 0;
  turn = wrap01(turn + 0.01f + 0.03f * ring);
  float a = cosf(turn * 2 * PI_F);
  frame.drawLine(cx, cy - 12, cx, cy - 32, GOLD);              // pin and body
  frame.fillCircle(cx, cy - 34, 3, c565(240, 220, 200));       // head
  frame.fillTriangle(cx - 6, cy - 14, cx + 6, cy - 14, cx, cy - 26, c565(240, 200, 220));  // tutu
  frame.drawLine(cx, cy - 28, cx + (int)(10 * a), cy - 32, c565(240, 220, 200));
  frame.drawLine(cx, cy - 28, cx - (int)(10 * a), cy - 32, c565(240, 220, 200));
  frame.fillCircle(cx + 36, cy + 12, 4, GOLD);  // the key
  frame.drawLine(cx + 36, cy + 12, cx + 46, cy + 12 + (int)(6 * sinf(turn * 2 * PI_F)), GOLD);
}

void figGhost(int cx, int cy, float ring) {  // a sheet ghost drifting, its mouth whispers with the level
  const uint16_t SHEET = c565(225, 228, 235), SHADE = c565(170, 175, 190);
  int dy = (int)(4 * figSw(0.4f)), dx = (int)(6 * figSw(0.23f));
  int x = cx + dx, y = cy + dy;
  frame.fillCircle(x, y - 14, 28, SHEET);
  frame.fillRect(x - 28, y - 14, 57, 44, SHEET);
  for (int k = 0; k < 4; k++) {  // the ragged hem waves
    int hx = x - 21 + k * 14, hy = y + 30 + (int)(3 * figSw(1.5f, k * 0.25f));
    frame.fillCircle(hx, hy, 7, SHEET);
  }
  frame.fillEllipse(x - 10, y - 18, 5, 7, C_BG);
  frame.fillEllipse(x + 10, y - 18, 5, 7, C_BG);
  frame.fillEllipse(x, y + 2, 4 + (int)(3 * ring), 2 + (int)(9 * ring), c565(40, 40, 50));
  frame.drawFastVLine(x + 24, y - 20, 40, SHADE);
}

void figBlade(int cx, int cy, float ring) {  // a hilt; the glowing blade grows with the sound and tilts with the hand
  static float len = 0;
  len += ((ring > 0.04f ? 1.0f : 0.0f) - len) * (ring > 0.04f ? 0.35f : 0.18f);  // ignite fast, retract a bit slower
  float a = (-0.5f - 0.35f * (figPos() - 0.5f)) * PI_F + 0.03f * figSw(7.0f);    // up and a little to the side
  float ca = cosf(a), sa = sinf(a);
  int hx = cx - (int)(ca * 46), hy = cy + 36;  // the hilt's top (the hilt stays above the knob row)
  int bx = hx + (int)(ca * 92 * len), by = hy + (int)(sa * 92 * len);
  if (len > 0.03f) {  // glow from wide and dim to a white core
    const uint16_t COL[4] = {c565(10, 40, 70), c565(20, 90, 160), c565(80, 190, 255), c565(235, 250, 255)};
    const float W[4] = {16, 10, 6, 3};
    for (int k = 0; k < 4; k++) frame.drawWideLine(hx, hy, bx, by, W[k] * (0.85f + 0.15f * ring), COL[k]);
  }
  int ex = hx - (int)(ca * 30), ey = hy - (int)(sa * 30);  // the hilt, along the blade's line
  frame.drawWideLine(hx, hy, ex, ey, 9, c565(150, 155, 165));
  for (int k = 1; k < 5; k++) {  // grip rings
    int gx = hx - (int)(ca * (8 + k * 5)), gy = hy - (int)(sa * (8 + k * 5));
    frame.drawWideLine(gx - (int)(sa * 5), gy + (int)(ca * 5), gx + (int)(sa * 5), gy - (int)(ca * 5), 2, c565(40, 40, 45));
  }
  frame.drawWideLine(hx - (int)(sa * 7), hy + (int)(ca * 7), hx + (int)(sa * 7), hy - (int)(ca * 7), 3, c565(200, 205, 215));
  frame.fillCircle(hx - (int)(ca * 12) + (int)(sa * 5), hy - (int)(sa * 12) - (int)(ca * 5), 2, c565(220, 40, 40));  // button
}

void drawFigure(int id, int cx, int cy, float ring) {
  switch (id) {
    case FIG_KALIMBA: figKalimba(cx, cy, ring); break;
    case FIG_THEREMIN: figTheremin(cx, cy, ring); break;
    case FIG_VOX: figVox(cx, cy, ring); break;
    case FIG_SCOPE: figScope(cx, cy, ring); break;
    case FIG_JUNO: figJuno(cx, cy, ring); break;
    case FIG_MOOG: figMoog(cx, cy, ring); break;
    case FIG_WAVETABLE: figWavetable(cx, cy, ring); break;
    case FIG_PLAITS: figPlaits(cx, cy, ring); break;
    case FIG_KEYS: figKeys(cx, cy, ring); break;
    case FIG_GUITAR: figGuitar(cx, cy, ring); break;
    case FIG_MANDOLIN: figMandolin(cx, cy, ring); break;
    case FIG_SITAR: figSitar(cx, cy, ring); break;
    case FIG_BELL: figBell(cx, cy, ring); break;
    case FIG_BARS: figBars(cx, cy, ring); break;
    case FIG_ORGAN: figOrgan(cx, cy, ring); break;
    case FIG_FLUTE: figFlute(cx, cy, ring); break;
    case FIG_QUENA: figQuena(cx, cy, ring); break;
    case FIG_PANFLUTE: figPanflute(cx, cy, ring); break;
    case FIG_CLARINET: figClarinet(cx, cy, ring); break;
    case FIG_SAX: figSax(cx, cy, ring); break;
    case FIG_VIOLIN: figViolin(cx, cy, ring); break;
    case FIG_BASS: figBass(cx, cy, ring); break;
    case FIG_CHOIR: figChoir(cx, cy, ring); break;
    case FIG_SAWBOW: figSawBow(cx, cy, ring); break;
    case FIG_TANNERIN: figTannerin(cx, cy, ring); break;
    case FIG_ACID: figAcid(cx, cy, ring); break;
    case FIG_CHIP: figChip(cx, cy, ring); break;
    case FIG_SYNTHWAVE: figSynthwave(cx, cy, ring); break;
    case FIG_CRYSTAL: figCrystal(cx, cy, ring); break;
    case FIG_WIND: figWind(cx, cy, ring); break;
    case FIG_DRONE: figDrone(cx, cy, ring); break;
    case FIG_GLASSES: figGlasses(cx, cy, ring); break;
    case FIG_FART: figFart(cx, cy, ring); break;
    case FIG_PEDAL: figPedal(cx, cy, ring); break;
    case FIG_SAWSTACK: figSawStack(cx, cy, ring); break;
    case FIG_BRAAM: figBraam(cx, cy, ring); break;
    case FIG_ABYSS: figAbyss(cx, cy, ring); break;
    case FIG_RISER: figRiser(cx, cy, ring); break;
    case FIG_METRONOME: figMetronome(cx, cy, ring); break;
    case FIG_COUNTDOWN: figCountdown(cx, cy, ring); break;
    case FIG_SHEPARD: figShepard(cx, cy, ring); break;
    case FIG_EYE: figEye(cx, cy, ring); break;
    case FIG_HEART: figHeart(cx, cy, ring); break;
    case FIG_MUSICBOX: figMusicBox(cx, cy, ring); break;
    case FIG_GHOST: figGhost(cx, cy, ring); break;
    case FIG_BLADE: figBlade(cx, cy, ring); break;
    default: break;
  }
}

// Pictures that move on their own (redraw on a clock even when nothing else changed)
bool figureMoves(int id) {
  return id == FIG_SYNTHWAVE || id == FIG_WIND || (id == FIG_ORGAN && params[P_FXLESLIE] > 0.5f) || id == FIG_ACID ||
         id == FIG_ABYSS || id == FIG_METRONOME || id == FIG_COUNTDOWN || id == FIG_SHEPARD || id == FIG_HEART ||
         id == FIG_MUSICBOX || id == FIG_GHOST || id == FIG_BLADE;
}
