// Cold Beer (after the arcade game Ice Cold Beer, 1983): a bar lies across the playfield, each hand lifts one end
// (hand higher = that end higher, sides follow swapsens like Pong). The ball, the Turemin face "•U•", rolls along the
// bar with its slope; carry it up past the holes and drop it into the lit one. Any other hole eats the ball. Then
// lower the bar to the bottom: the next ball waits there. Ten targets, each higher; three balls; the bonus counts down.
// Hands owned by the game; drawn by drawGame in the display task. Best score in NVS "games"/"beer".
// The file name keeps it behind games.ino (drawFace, LOGO_ORANGE) and display.ino (frame) in the build.

enum BeerState { BE_LOAD, BE_PLAY, BE_SINK, BE_SCORE, BE_OVER, BE_WIN };
const int BEER_HOLES = 30, BEER_TARGETS = 10;
static float beHole[BEER_HOLES][2];
static int beTarget[BEER_TARGETS];
static int beState = BE_LOAD, beLevel = 0, beBalls = 3, beScore = 0, beBest = -1, beSinkHole = -1;
static float beL, beR, beX, beV, beSpin, beBonus;
static uint32_t beLast = 0, beAt = 0;
static bool beLoaded = false;

static const int BE_TOP = 26, BE_R = 7, BE_HOLE_R = 9;

static int beBottom() { return frame.height() - 12; }

// Holes in rows from just above the bottom to the top; one target per row band, every one higher than the last
static void beerLayout() {
  const int W = frame.width(), bot = beBottom() - 34, top = BE_TOP + 14, rows = BEER_TARGETS;
  int n = 0;
  for (int r = 0; r < rows && n < BEER_HOLES; r++) {
    float y = bot - (bot - top) * r / (float)(rows - 1);
    int per = 3, first = n;
    for (int k = 0; k < per && n < BEER_HOLES; k++, n++) {
      float slot = (W - 40) / (float)per;
      beHole[n][0] = 20 + slot * k + slot * (0.2f + 0.6f * (esp_random() % 1000) / 1000.0f);
      beHole[n][1] = y + (int)(esp_random() % 9) - 4;
    }
    beTarget[r] = first + esp_random() % per;
  }
}

static void beerNewBall() {
  beState = BE_LOAD;
  beLoaded = false;
  beX = frame.width() / 2.0f;
  beV = 0;
  beBonus = 1000 + beLevel * 200;
}

void beerStart() {
  gameBegin(GAME_BEER);
  beLevel = 0;
  beBalls = 3;
  beScore = 0;
  beL = beR = beBottom();
  beerLayout();
  beerNewBall();
  if (beBest < 0) {
    Preferences p;
    p.begin("games", true);
    beBest = p.getInt("beer", 0);
    p.end();
  }
  emit("OK cold beer: each hand lifts one end of the bar; roll the ball into the lit hole");
}

void beerPress() {
  if (beState == BE_OVER || beState == BE_WIN) beerStart();
}

static void beerBest() {
  hsSubmit(GAME_BEER, beScore);
  if (beScore <= beBest) return;
  beBest = beScore;
  nvsIntLater("games", "beer", beBest);  // when quiet (params.ino)
}

// the ball: dark disc, white "U" and two orange eyes, turned by how far it rolled
static void beerBall(float cx, float cy, float r, float spin, uint8_t alpha) {
  if (alpha < 255 && alpha < 20) return;
  uint16_t disc = alpha < 255 ? blend565(C_BG, 0x2104, alpha) : 0x2104;
  uint16_t white = alpha < 255 ? blend565(C_BG, 0xFFFF, alpha) : 0xFFFF;
  uint16_t eye = alpha < 255 ? blend565(C_BG, LOGO_ORANGE, alpha) : LOGO_ORANGE;
  frame.fillSmoothCircle((int)cx, (int)cy, (int)r, disc);
  frame.drawCircle((int)cx, (int)cy, (int)r, white);
  float c = cosf(spin), s = sinf(spin), k = r / 7.0f;
  auto at = [&](float x, float y, float rad, uint16_t col) {
    frame.fillSmoothCircle((int)(cx + (x * c - y * s) * k), (int)(cy + (x * s + y * c) * k), (int)max(1.0f, rad * k), col);
  };
  at(-3.6f, -1.6f, 1.3f, eye);
  at(3.6f, -1.6f, 1.3f, eye);
  for (int a = 0; a <= 180; a += 20) {  // the U: half a ring under the eyes
    float ra = a * (PI_F / 180.0f);
    at(cosf(ra) * 2.4f, 0.6f + sinf(ra) * 2.4f, 0.8f, white);
  }
}

void drawBeer() {
  const int W = frame.width(), bot = beBottom(), barX0 = 4, barX1 = W - 4;
  uint32_t now = millis();
  float dt = beLast ? constrain((now - beLast) * 0.001f, 0.0f, 0.05f) : 0;
  beLast = now;

  // the bar ends follow the hands, smoothed; one end can be at most 70 px above the other
  int sl = pongSensorOf(0), sr = pongSensorOf(1);
  bool hl = now - pongSeen[sl] < 300, hr = now - pongSeen[sr] < 300;
  float tl = bot - pongHand[sl] * (bot - BE_TOP - 6), tr = bot - pongHand[sr] * (bot - BE_TOP - 6);
  if (hl) beL += (tl - beL) * fminf(1.0f, dt * 6.0f);
  if (hr) beR += (tr - beR) * fminf(1.0f, dt * 6.0f);
  if (beL - beR > 70) beL = beR + 70;
  if (beR - beL > 70) beR = beL + 70;
  float slope = (beR - beL) / (barX1 - barX0);
  auto barY = [&](float x) { return beL + (x - barX0) * slope; };

  if (beState == BE_LOAD) {  // lower the bar to the bottom to pick up the next ball
    if (barY(beX) > bot - 8) {
      beLoaded = true;
      beState = BE_PLAY;
      gameNote(60, 120);
    }
  } else if (beState == BE_PLAY) {
    beV += 900.0f * slope * dt;      // rolls down the slope
    beV *= 1.0f - 0.9f * dt;          // and slowly loses speed
    beX += beV * dt;
    beSpin += beV * dt / BE_R;
    if (beX < barX0 + BE_R) { beX = barX0 + BE_R; beV = -beV * 0.3f; }
    if (beX > barX1 - BE_R) { beX = barX1 - BE_R; beV = -beV * 0.3f; }
    beBonus = fmaxf(0, beBonus - 40 * dt);
    float by = barY(beX) - BE_R;
    for (int i = 0; i < BEER_HOLES; i++) {  // over a hole: it drops in
      float dx = beX - beHole[i][0], dy = by - beHole[i][1];
      if (dx * dx + dy * dy < 5.0f * 5.0f) {
        beSinkHole = i;
        beAt = now;
        if (i == beTarget[beLevel]) {
          beState = BE_SCORE;
          beScore += 100 * (beLevel + 1) + (int)beBonus;
          static const uint8_t UP[4] = {72, 76, 79, 84};
          gameNote(UP[beLevel % 4], 400);
        } else {
          beState = BE_SINK;
          gameNote(40, 700);
        }
        break;
      }
    }
    gameNoiseAmp = fminf(0.12f, fabsf(beV) * 0.0006f);  // the rolling
    gameNoiseCoef = 0.05f;
  }
  if (beState == BE_SINK || beState == BE_SCORE) {
    gameNoiseAmp = 0;
    if (now - beAt > 1300) {
      if (beState == BE_SCORE) {
        beLevel++;
        if (beLevel >= BEER_TARGETS) { beState = BE_WIN; beerBest(); }
        else beerNewBall();
      } else if (--beBalls <= 0) {
        beState = BE_OVER;
        beerBest();
      } else beerNewBall();
    }
  }

  // drawing
  frame.fillScreen(C_BG);
  drawFace(W / 2, (BE_TOP + bot) / 2, 4, C_TEXT, 14, 0, 0);
  bool blink = (now / 250) & 1;
  for (int i = 0; i < BEER_HOLES; i++) {
    int x = beHole[i][0], y = beHole[i][1];
    bool target = beState != BE_OVER && beState != BE_WIN && beLevel < BEER_TARGETS && i == beTarget[beLevel];
    frame.fillSmoothCircle(x, y, BE_HOLE_R, target ? (blink ? C_AMBER : blend565(C_BG, C_AMBER, 120)) : C_PANEL);
    frame.fillSmoothCircle(x, y, BE_HOLE_R - 3, 0x0000);
    if (target) {
      frame.setFont(&fonts::Font0);
      frame.setTextDatum(textdatum_t::middle_center);
      frame.setTextColor(C_AMBER);
      char n[12];
      snprintf(n, sizeof(n), "%d", beLevel + 1);
      frame.drawString(n, x, y - BE_HOLE_R - 6);
    }
  }
  // the bar: two rails, the ends lit while their hand is there
  frame.drawWideLine(barX0, beL, barX1, beR, 4, C_TEXT);
  frame.fillSmoothCircle(barX0, (int)beL, 5, hl ? C_ACCENT : C_MUTED);
  frame.fillSmoothCircle(barX1, (int)beR, 5, hr ? C_AMBER : C_MUTED);
  if (beState == BE_PLAY || beState == BE_LOAD) {
    float by = beState == BE_LOAD ? bot - BE_R - 2 : barY(beX) - BE_R - 2;
    beerBall(beX, by, BE_R, beSpin, 255);
  } else if ((beState == BE_SINK || beState == BE_SCORE) && beSinkHole >= 0) {  // shrinks into the hole
    float t = constrain((now - beAt) / 500.0f, 0.0f, 1.0f);
    beerBall(beHole[beSinkHole][0], beHole[beSinkHole][1], BE_R * (1.0f - 0.7f * t), beSpin, (uint8_t)(255 * (1 - t)));
  }

  frame.setFont(&fonts::Font2);
  frame.setTextDatum(textdatum_t::top_left);
  frame.setTextColor(C_TEXT);
  char b[48];
  snprintf(b, sizeof(b), "%d", beScore);
  frame.drawString(b, 6, 4);
  frame.setTextDatum(textdatum_t::top_right);
  frame.setTextColor(C_MUTED);
  snprintf(b, sizeof(b), "bonus %d  balls %d", (int)beBonus, beBalls);
  frame.drawString(b, W - 6, 4);
  frame.setTextDatum(textdatum_t::middle_center);
  const char *msg = nullptr;
  if (beState == BE_LOAD) msg = beLevel == 0 && beBalls == 3 ? "lower both hands to pick up the ball" : "bar down: next ball";
  else if (beState == BE_SINK) msg = "wrong hole!";
  else if (beState == BE_SCORE) msg = "cheers!";
  else if (beState == BE_OVER) msg = "no balls left  -  press: again";
  else if (beState == BE_WIN) msg = "all ten! you win  -  press: again";
  if (msg) {
    frame.setTextColor(beState == BE_SCORE || beState == BE_WIN ? C_AMBER : C_TEXT);
    frame.drawString(msg, W / 2, BE_TOP + 4);
    if (beState == BE_OVER || beState == BE_WIN) {
      snprintf(b, sizeof(b), "best %d", max(beBest, beScore));
      frame.setTextColor(C_MUTED);
      frame.drawString(b, W / 2, BE_TOP + 22);
    }
  }
  frame.setTextDatum(textdatum_t::top_left);
}

// Light rings: each ring shows how high its end of the bar is; amber flash on a hit, red on a miss
void beerLights(float (*px)[3]) {
  uint32_t now = millis();
  int bot = beBottom();
  float flash = (beState == BE_SCORE || beState == BE_SINK) && now - beAt < 600 ? 1.0f - (now - beAt) / 600.0f : 0;
  for (int side = 0; side < 2; side++) {
    float h = constrain((bot - (side ? beR : beL)) / (float)(bot - BE_TOP), 0.0f, 1.0f) * RING_LEDS;
    int ring = side;  // ring 1 is the left one
    for (int i = 0; i < RING_LEDS; i++) {
      float on = i < h ? 0.5f : 0.03f, *p = px[ring * RING_LEDS + i];
      p[0] = 0.05f + on * 0.2f + flash;
      p[1] = on * 0.6f + (beState == BE_SCORE ? flash * 0.6f : 0);
      p[2] = on * 0.9f;
    }
  }
}
