// Pong on the device: player against player, each hand moves the paddle on its side (hand higher = paddle up).
// Start: Device -> Pong or "pong"; knob press = serve / new game, knob hold = back. While it runs the theremin voice
// rests (handleSensor1/2 hand the readings to gameSensor, games.ino has the frame around all games), the sensors take turns 1:1, the light rings show the
// score of their side and flash on a hit. Game steps and drawing happen in the display task (drawPong).
// Also: "hands on" streams both hand heights ("H <left> <right> <left there> <right there> <pitch side L|R>", 40/s)
// for the browser games (ui/games.html, /games and /pong).

extern volatile float oscS2;   // osc.ino
extern volatile bool oscS2Hand;

const int PONG_WIN = 11;
volatile int pongScore[2] = {0, 0};          // per side (0 left, 1 right)
volatile uint32_t pongFlash[2] = {0, 0};     // millis() of the last hit per side (light rings)

static float pbX, pbY, pbVX, pbVY, padY[2];
static uint32_t pongServeAt = 0, pongLast = 0;
static int pongServeDir = 1;
static bool pongOver = false, pongForced = false;

int pongSensorOf(int side) {  // which sensor plays which side (swapsens: pitch hand right)
  bool pitchRight = params[P_SWAPSENS] > 0.5f;
  return side == 0 ? (pitchRight ? 1 : 0) : (pitchRight ? 0 : 1);
}

void pongBlip(float hz, int ms) {
  pongBlipInc = (uint32_t)(hz * (4294967296.0f / SAMPLE_RATE));
  pongBlipLeft = ms * (SAMPLE_RATE / 1000);
}

static void pongServe(int dir) {
  pongServeDir = dir;
  pongServeAt = millis() + 900;
  pbVX = pbVY = 0;
}

void pongStart() {
  modRelease();             // mod targets back to their base values
  pongScore[0] = 0; pongScore[1] = 0;
  pongOver = false;
  padY[0] = padY[1] = -1;
  pongLast = 0;
  gameBegin(GAME_PONG);
  pongServe(esp_random() & 1 ? 1 : -1);
  emit("OK pong: hands move the paddles, knob press = serve / new game, hold = back");
}

// Readings while Pong or the duel runs (from handleSensor1 / handleSensor2): hand height 0 near .. 1 far
void gameSensor(int i, uint16_t mm, uint8_t status) {
  float nearMm = i ? params[P_S2NEAR] : params[P_NEAR];
  float farMm = max(i ? (float)params[P_S2FAR] : (float)params[P_FAR], nearMm + 20.0f);
  // Ghost readings: when the games measure both sensors in turn (1:1), a sensor without a hand now and then reports a
  // random distance (seen 2026-10-26: 4..85 % of the range, several per second; the scanner started by itself). A hand
  // counts only when three readings in a row agree (within 60 mm each): two readings later, but no phantom hands.
  // Two were not enough: the left sensor still gave a pair of close readings (0..31 %) every 1-2 s without a hand
  // (scanner: rings flashed, the next guest's hand was not taken).
  static uint16_t lastMm[2] = {0, 0};
  static uint8_t streak[2] = {0, 0};  // valid readings in a row, each within 60 mm of the one before
  bool valid = !(mm == NO_RANGE || status == 4 || mm < MIN_MM || mm > farMm);
  if (!valid) streak[i] = 0;
  else if (streak[i] && abs((int)mm - (int)lastMm[i]) >= 60) streak[i] = 1;
  else if (streak[i] < 255) streak[i]++;
  lastMm[i] = mm;
  if (streak[i] < 3) return;  // no hand (or stray readings): the paddle stays
  pongHand[i] = constrain((mm - nearMm) / (farMm - nearMm), 0.0f, 1.0f);
  pongSeen[i] = millis();
}

void pongPress() {  // knob press: new game after the end, else serve now
  if (pongOver) {
    pongScore[0] = 0; pongScore[1] = 0;
    pongOver = false;
    pongServe(esp_random() & 1 ? 1 : -1);
  } else if (pbVX == 0) {
    pongServeAt = millis();
    pongForced = true;
  }
}

// One frame: move, collide, draw (display task, about 25 frames/s on the 2.8")
void drawPong() {
  const int W = frame.width(), H = frame.height();
  const int top = 34, bot = H - 6, fieldH = bot - top;
  const int padH = fieldH * 22 / 100, padW = 6, padX[2] = {10, W - 10 - padW}, ball = 6;
  uint32_t now = millis();
  float dt = pongLast ? constrain((now - pongLast) * 0.001f, 0.0f, 0.05f) : 0;
  pongLast = now;

  for (int side = 0; side < 2; side++) {  // paddles follow the hands, smoothed (sensor 2 reads ~15/s)
    int s = pongSensorOf(side);
    float target = top + (1.0f - pongHand[s]) * (fieldH - padH);  // hand far (high) = paddle up
    if (padY[side] < 0) padY[side] = target;
    padY[side] += (target - padY[side]) * fminf(1.0f, dt * 14.0f);
  }
  bool both = now - pongSeen[0] < 300 && now - pongSeen[1] < 300;
  if (!pongOver && pbVX == 0 && (int32_t)(now - pongServeAt) >= 0 && (both || pongForced)) {  // serve: both hands
    pongForced = false;
    pbX = W / 2.0f;
    pbY = top + fieldH / 2.0f;
    float sp = W * 0.55f;
    pbVX = pongServeDir * sp;
    pbVY = ((esp_random() % 1000) / 1000.0f - 0.5f) * sp * 0.8f;
  }
  if (pbVX != 0) {
    pbX += pbVX * dt;
    pbY += pbVY * dt;
    if (pbY < top) { pbY = top; pbVY = fabsf(pbVY); gameNote(55, 90); }        // walls: a low marimba note
    if (pbY > bot - ball) { pbY = bot - ball; pbVY = -fabsf(pbVY); gameNote(53, 90); }
    for (int side = 0; side < 2; side++) {
      bool coming = side == 0 ? pbVX < 0 : pbVX > 0;
      float face = side == 0 ? padX[0] + padW : padX[1] - ball;
      bool crossed = side == 0 ? pbX <= face : pbX >= face;
      if (!coming || !crossed) continue;
      float rel = (pbY + ball / 2.0f - padY[side]) / padH;  // 0 top .. 1 bottom of the paddle
      if (rel >= -0.1f && rel <= 1.1f) {                     // hit: angle from where it hit, a bit faster
        float sp = fminf(sqrtf(pbVX * pbVX + pbVY * pbVY) * 1.07f, W * 1.7f);
        float ang = (constrain(rel, 0.0f, 1.0f) - 0.5f) * 1.9f;  // up to ~54 degrees
        pbVX = (side == 0 ? 1 : -1) * sp * cosf(ang);
        pbVY = sp * sinf(ang);
        pbX = face;
        pongFlash[side] = now | 1;
        static const uint8_t PENTA[6] = {84, 81, 79, 76, 74, 72};  // where it hit: top of the paddle = high note
        gameNote(PENTA[constrain((int)(rel * 6), 0, 5)], 160);
      }
    }
    if (pbX < -ball || pbX > W) {  // point for the other side
      int winner = pbX < 0 ? 1 : 0;
      pongScore[winner] = pongScore[winner] + 1;
      gameNote(winner == 0 ? 60 : 67, 700);  // a point: a long note, its pitch tells who
      pbVX = pbVY = 0;
      if (pongScore[winner] >= PONG_WIN) pongOver = true;
      else pongServe(winner == 0 ? 1 : -1);  // serve towards the side that lost the point
    }
  }

  // drawing
  uint16_t col[2] = {pongSensorOf(0) == 0 ? C_ACCENT : C_AMBER, pongSensorOf(1) == 0 ? C_ACCENT : C_AMBER};
  frame.fillScreen(C_BG);
  drawFace(W / 2, top + fieldH / 2, 4, C_TEXT, 20, 0, 0);  // the logo as a faint watermark in the field
  for (int y = top; y < bot; y += 12) frame.fillRect(W / 2 - 1, y, 2, 6, C_LINE);
  frame.drawFastHLine(0, top - 2, W, C_LINE);
  frame.setFont(&fonts::Font4);
  frame.setTextDatum(textdatum_t::top_center);
  char b[8];
  for (int side = 0; side < 2; side++) {
    snprintf(b, sizeof(b), "%d", pongScore[side]);
    frame.setTextColor(col[side]);
    frame.drawString(b, side == 0 ? W / 4 : W * 3 / 4, 6);
    bool there = now - pongSeen[pongSensorOf(side)] < 300;
    frame.fillSmoothRoundRect(padX[side], (int)padY[side], padW, padH, 3, there ? col[side] : C_MUTED);
  }
  if (pbVX != 0) frame.fillSmoothRoundRect((int)pbX, (int)pbY, ball, ball, 3, C_TEXT);
  frame.setFont(&fonts::Font2);
  frame.setTextColor(C_MUTED);
  if (pongOver) {
    frame.setTextColor(col[pongScore[0] > pongScore[1] ? 0 : 1]);
    frame.drawString(pongScore[0] > pongScore[1] ? "LEFT WINS" : "RIGHT WINS", W / 2, top + fieldH / 2 - 20);
    frame.setTextColor(C_MUTED);
    frame.drawString("press: new game  hold: back", W / 2, top + fieldH / 2 + 6);
  } else if (pbVX == 0) {
    frame.drawString(both ? "get ready" : "both hands over the sensors", W / 2, top + fieldH / 2 + 14);
  }
  frame.setTextDatum(textdatum_t::top_left);
}

// Light rings while Pong runs: score as lit LEDs in the player's colour, white flash on a hit (lights.ino calls it)
void pongLights(float (*px)[3]) {
  uint32_t now = millis();
  for (int side = 0; side < 2; side++) {
    float c[3];
    if (pongSensorOf(side) == 0) { c[0] = 0.0f; c[1] = 0.7f; c[2] = 1.0f; }  // pitch hand: cyan
    else { c[0] = 1.0f; c[1] = 0.55f; c[2] = 0.1f; }                         // mod hand: amber
    float flash = pongFlash[side] && now - pongFlash[side] < 180 ? 1.0f - (now - pongFlash[side]) / 180.0f : 0;
    for (int i = 0; i < RING_LEDS; i++) {
      float on = i < pongScore[side] ? 0.7f : 0.06f;
      for (int k = 0; k < 3; k++) px[side * RING_LEDS + i][k] = c[k] * on + flash;
    }
  }
}

// ---------- hands stream for ui/pong.html ----------
volatile uint32_t handsStreamUntil = 0;  // "hands on" keeps it running for 12 s (the page repeats it)

void handsCommand(const char *arg) {
  handsStreamUntil = arg && !strcmp(arg, "off") ? 0 : millis() + 12000;
  emitf("OK hands %s", handsStreamUntil ? "on" : "off");
  alles1Announce();  // the page shows the party's games and colours in Alles1 mode
}

bool handsStreaming() {  // a browser game runs: the sensors measure both hands equally often
  return handsStreamUntil && (int32_t)(millis() - handsStreamUntil) < 0;
}

void handsTick() {  // loop(): both hands, left and right as seen by the player, 0 = low .. 1 = high
  static uint32_t last = 0;
  uint32_t now = millis();
  if (!handsStreamUntil || (int32_t)(now - handsStreamUntil) > 0 || now - last < 25) return;
  last = now;
  float h[2];
  bool there[2];
  if (gameOwnsHands()) {
    for (int i = 0; i < 2; i++) { h[i] = pongHand[i]; there[i] = now - pongSeen[i] < 300; }
  } else {
    h[0] = handT; there[0] = handPresent;
    h[1] = s2Dist; there[1] = oscS2Hand;
  }
  int l = pongSensorOf(0), r = pongSensorOf(1);
  // + the note the theremin plays (Diva Mode), -1 without a hand
  emitf("H %.3f %.3f %d %d %c %.2f", h[l], h[r], there[l] ? 1 : 0, there[r] ? 1 : 0, l == 0 ? 'L' : 'R',
        handPresent ? (float)targetSemi : -1.0f);
}
