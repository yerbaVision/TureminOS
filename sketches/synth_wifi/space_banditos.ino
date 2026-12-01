// Space Banditos (after Space Invaders, 1978): the ship is the Turemin face "•U•". The pitch hand moves it (hand higher
// = right), the mod hand fires: lower it towards its sensor, keep it low to keep firing (one shot at a time, like the
// original). Banditos in sombreros march, step down at the edges and get faster as they get fewer; the four-note bass
// march speeds up with them. Four bunkers crumble, a sombrero UFO crosses now and then for bonus points.
// Hands owned by the game (gameOwnsHands); drawn by drawGame in the display task. Best score in NVS "games"/"banditos".

// 12 x 8 sprites, two frames each (bit 11 = left pixel)
static const uint16_t BAND_SPR[3][2][8] = {
  {{0x0F0, 0x1F8, 0xFFF, 0x36C, 0x3FC, 0x108, 0x204, 0x402},   // sombrero bandito (top row, 30 points)
   {0x0F0, 0x1F8, 0xFFF, 0x36C, 0x3FC, 0x108, 0x090, 0x108}},
  {{0x204, 0x108, 0x3FC, 0x6F6, 0xFFF, 0xBFD, 0xA05, 0x198},   // crab (20 points)
   {0x204, 0xB0D, 0xBFD, 0xEF7, 0xFFF, 0x3FC, 0x204, 0x402}},
  {{0x0F0, 0x7FE, 0xFFF, 0xE67, 0xFFF, 0x198, 0x36C, 0xC03},   // octopus (10 points)
   {0x0F0, 0x7FE, 0xFFF, 0xE67, 0xFFF, 0x39C, 0x666, 0x30C}}};
static const uint16_t BAND_UFO[7] = {0x07E0, 0x1FF8, 0x3FFC, 0x6DB6, 0xFFFF, 0x399C, 0x1008};  // 16 wide

const int BAND_COLS = 8, BAND_ROWS = 5, BAND_SHIELD_W = 12, BAND_SHIELD_H = 7;  // shield cells of 2 x 2 pixels
enum BandState { BA_WAIT, BA_PLAY, BA_HIT, BA_CLEAR, BA_OVER };
static int baState = BA_WAIT, baScore = 0, baBest = -1, baLives = 3, baWave = 1, baDir = 1, baFrame = 0, baNote = 0;
static bool baAlive[BAND_ROWS][BAND_COLS];
static bool baShield[4][BAND_SHIELD_H][BAND_SHIELD_W];
static float baGX, baGY, baShipX, baShotX, baShotY, baUfoX, baBomb[3][2];
static bool baShot = false, baUfo = false;
static int baUfoDir = 1, baUfoPts = 0;
static uint32_t baLast = 0, baStepAt = 0, baAt = 0, baUfoAt = 0, baBoom = 0, baFireAt = 0, baShotFlash = 0;
static int baBombN = 0, baExpR = -1, baExpC = -1;
static uint32_t baExpAt = 0;

static int bandAliveCount() {
  int n = 0;
  for (int r = 0; r < BAND_ROWS; r++)
    for (int c = 0; c < BAND_COLS; c++) n += baAlive[r][c];
  return n;
}

static void bandWave() {
  for (int r = 0; r < BAND_ROWS; r++)
    for (int c = 0; c < BAND_COLS; c++) baAlive[r][c] = true;
  baGX = 20;
  baGY = 28 + min(baWave - 1, 4) * 6;  // later waves start lower
  baDir = 1;
  baBombN = 0;
  baShot = false;
  baUfo = false;
  baUfoAt = millis() + 12000 + esp_random() % 10000;
}

static void bandShields() {
  for (int s = 0; s < 4; s++)
    for (int y = 0; y < BAND_SHIELD_H; y++)
      for (int x = 0; x < BAND_SHIELD_W; x++) {
        bool arch = y >= 4 && x >= 4 && x < 8;          // the gap underneath
        bool corner = y == 0 && (x < 2 || x >= 10);     // round top corners
        baShield[s][y][x] = !arch && !corner;
      }
}

void banditosStart() {
  gameBegin(GAME_BANDITOS);
  baScore = 0;
  baLives = 3;
  baWave = 1;
  baState = BA_WAIT;
  baShipX = frame.width() / 2;
  bandWave();
  bandShields();
  if (baBest < 0) {
    Preferences p;
    p.begin("games", true);
    baBest = p.getInt("banditos", 0);
    p.end();
  }
  emit("OK space banditos: pitch hand moves, lower the mod hand to fire");
}

void banditosPress() {
  if (baState == BA_OVER) banditosStart();
  else if (baState == BA_WAIT) baState = BA_PLAY;
}

static void bandSprite(const uint16_t *rows, int w, int h, int x, int y, uint16_t col) {
  for (int r = 0; r < h; r++)
    for (int b = 0; b < w; b++)
      if (rows[r] & (1 << (w - 1 - b))) frame.drawPixel(x + b, y + r, col);
}

// a hit on a bunker: true if the point (x, y) hits an intact cell; clears it and its neighbours
static bool bandShieldHit(int W, int H, float x, float y) {
  int sy0 = H - 50;
  for (int s = 0; s < 4; s++) {
    int sx0 = (s + 1) * W / 5 - BAND_SHIELD_W;
    int cx = ((int)x - sx0) / 2, cy = ((int)y - sy0) / 2;
    if (cx < 0 || cx >= BAND_SHIELD_W || cy < 0 || cy >= BAND_SHIELD_H || !baShield[s][cy][cx]) continue;
    for (int dy = -1; dy <= 1; dy++)
      for (int dx = -1; dx <= 1; dx++) {
        int yy = cy + dy, xx = cx + dx;
        if (yy >= 0 && yy < BAND_SHIELD_H && xx >= 0 && xx < BAND_SHIELD_W && (esp_random() & 3)) baShield[s][yy][xx] = false;
      }
    baShield[s][cy][cx] = false;
    return true;
  }
  return false;
}

void drawBanditos() {
  const int W = frame.width(), H = frame.height(), shipY = H - 14, cellW = 18, cellH = 14;
  uint32_t now = millis();
  float dt = baLast ? constrain((now - baLast) * 0.001f, 0.0f, 0.05f) : 0;
  baLast = now;
  bool moveHand = now - pongSeen[0] < 300, fireHand = now - pongSeen[1] < 300;
  if (baState == BA_WAIT && moveHand) baState = BA_PLAY;

  if (baState == BA_PLAY) {
    // ship: hand higher = further right
    if (moveHand) baShipX += (14 + pongHand[0] * (W - 28) - baShipX) * fminf(1.0f, dt * 12.0f);
    // fire: mod hand low (close to its sensor); held low = fires again as soon as the shot is gone
    bool low = fireHand && pongHand[1] < 0.35f;
    if (low && !baShot && now - baFireAt > 250) {
      baShot = true;
      baShotX = baShipX;
      baShotY = shipY - 8;
      baFireAt = baShotFlash = now;
      pongBlip(1200, 25);
    }
    if (baShot) {
      baShotY -= 260 * dt;
      if (baShotY < 14) baShot = false;
      else if (bandShieldHit(W, H, baShotX, baShotY)) baShot = false;
    }
    // formation: one step per tick, faster with fewer banditos; the march note with every step
    int alive = bandAliveCount();
    uint32_t stepMs = 40 + alive * 16 - min(baWave - 1, 5) * 6;
    if (now >= baStepAt) {
      baStepAt = now + stepMs;
      baFrame ^= 1;
      static const uint8_t MARCH[4] = {43, 41, 39, 38};  // G2 F2 Eb2 D2 on the Bandito Bass
      gameNote(MARCH[baNote], 150);
      baNote = (baNote + 1) % 4;
      int minC = BAND_COLS, maxC = -1;
      for (int c = 0; c < BAND_COLS; c++)
        for (int r = 0; r < BAND_ROWS; r++)
          if (baAlive[r][c]) { minC = min(minC, c); maxC = max(maxC, c); }
      float left = baGX + minC * cellW, right = baGX + maxC * cellW + 12;
      if ((baDir > 0 && right + 4 > W - 4) || (baDir < 0 && left - 4 < 4)) {
        baGY += 6;  // down and turn round at the edge
        baDir = -baDir;
      } else baGX += baDir * 4;
    }
    // shots hit banditos
    for (int r = 0; r < BAND_ROWS && baShot; r++)
      for (int c = 0; c < BAND_COLS && baShot; c++) {
        if (!baAlive[r][c]) continue;
        float x = baGX + c * cellW, y = baGY + r * cellH;
        if (baShotX >= x && baShotX < x + 12 && baShotY >= y && baShotY < y + 8) {
          baAlive[r][c] = false;
          baShot = false;
          baScore += r == 0 ? 30 : r < 3 ? 20 : 10;
          baExpR = r;
          baExpC = c;
          baExpAt = now;
          pongBlip(160, 90);
        }
      }
    // banditos drop bombs from the lowest one of a random column
    if (baBombN < 3 && (esp_random() % 1000) < 20 + baWave * 4) {
      int c = esp_random() % BAND_COLS;
      for (int r = BAND_ROWS - 1; r >= 0; r--)
        if (baAlive[r][c]) {
          baBomb[baBombN][0] = baGX + c * cellW + 6;
          baBomb[baBombN][1] = baGY + r * cellH + 8;
          baBombN++;
          break;
        }
    }
    for (int i = 0; i < baBombN; i++) {
      baBomb[i][1] += (80 + baWave * 6) * dt;
      bool gone = baBomb[i][1] > H || bandShieldHit(W, H, baBomb[i][0], baBomb[i][1]);
      if (!gone && baBomb[i][1] > shipY - 6 && fabsf(baBomb[i][0] - baShipX) < 14) {  // the ship is hit
        gone = true;
        baLives--;
        baState = BA_HIT;
        baAt = baBoom = now;
        gameNoiseAmp = 0.25f;
        gameNoiseCoef = 0.15f;
        pongBlip(70, 500);
      }
      if (gone) {
        baBomb[i][0] = baBomb[baBombN - 1][0];
        baBomb[i][1] = baBomb[baBombN - 1][1];
        baBombN--;
        i--;
      }
    }
    // banditos crush the bunkers they reach, and it is over when they reach the ship
    for (int r = 0; r < BAND_ROWS; r++)
      for (int c = 0; c < BAND_COLS; c++) {
        if (!baAlive[r][c]) continue;
        float y = baGY + r * cellH + 8;
        if (y > H - 50) for (int x = 0; x < 12; x += 2) bandShieldHit(W, H, baGX + c * cellW + x, y - 1);
        if (y > shipY - 6) { baLives = 0; baState = BA_HIT; baAt = baBoom = now; pongBlip(55, 900); }
      }
    // sombrero UFO
    if (!baUfo && now >= baUfoAt) {
      baUfo = true;
      baUfoDir = esp_random() & 1 ? 1 : -1;
      baUfoX = baUfoDir > 0 ? -16 : W;
      static const int PTS[4] = {50, 100, 150, 300};
      baUfoPts = PTS[esp_random() % 4];
    }
    if (baUfo) {
      baUfoX += baUfoDir * 60 * dt;
      if ((now / 120) % 2) pongBlip(baUfoDir > 0 ? 600 : 700, 40);
      if (baShot && baShotX >= baUfoX && baShotX < baUfoX + 16 && baShotY < 22) {
        baScore += baUfoPts;
        baShot = false;
        baUfo = false;
        baExpAt = now;
        baExpR = -2;  // show the points
        baUfoAt = now + 15000 + esp_random() % 10000;
        pongBlip(1500, 200);
      } else if (baUfoX < -20 || baUfoX > W + 4) {
        baUfo = false;
        baUfoAt = now + 15000 + esp_random() % 10000;
      }
    }
    if (!bandAliveCount()) {
      baState = BA_CLEAR;
      baAt = now;
      pongBlip(880, 300);
    }
  }
  if (baState == BA_HIT) {
    gameNoiseAmp = now - baAt < 400 ? 0.2f : 0;
    if (now - baAt > 1300) {
      gameNoiseAmp = 0;
      baBombN = 0;
      if (baLives > 0) baState = BA_PLAY;
      else {
        baState = BA_OVER;
        hsSubmit(GAME_BANDITOS, baScore);
        if (baScore > baBest) {
          baBest = baScore;
          nvsIntLater("games", "banditos", baBest);  // when quiet (params.ino)
        }
      }
    }
  }
  if (baState == BA_CLEAR && now - baAt > 1800) {
    baWave++;
    bandWave();
    bandShields();
    baState = BA_PLAY;
  }

  // drawing
  frame.fillScreen(C_BG);
  frame.setFont(&fonts::Font2);
  frame.setTextDatum(textdatum_t::top_left);
  frame.setTextColor(C_TEXT);
  char b[32];
  snprintf(b, sizeof(b), "%d", baScore);
  frame.drawString(b, 6, 2);
  frame.setTextDatum(textdatum_t::top_right);
  frame.setTextColor(C_MUTED);
  snprintf(b, sizeof(b), "wave %d  best %d", baWave, max(baBest, baScore));
  frame.drawString(b, W - 6, 2);
  const uint16_t ROWCOL[BAND_ROWS] = {0xFAC3, C_ACCENT, C_ACCENT, C_OK, C_OK};  // sombreros orange
  for (int r = 0; r < BAND_ROWS; r++)
    for (int c = 0; c < BAND_COLS; c++) {
      int x = baGX + c * cellW, y = baGY + r * cellH;
      if (baAlive[r][c]) bandSprite(BAND_SPR[r == 0 ? 0 : r < 3 ? 1 : 2][baFrame], 12, 8, x, y, ROWCOL[r]);
      else if (r == baExpR && c == baExpC && now - baExpAt < 200) {  // little burst
        for (int i = 0; i < 6; i++) frame.drawLine(x + 6, y + 4, x + 6 + (i - 3) * 2, y + ((i & 1) ? -1 : 9), C_TEXT);
      }
    }
  if (baUfo) bandSprite(BAND_UFO, 16, 7, (int)baUfoX, 14, 0xF206);
  if (baExpR == -2 && now - baExpAt < 900) {
    snprintf(b, sizeof(b), "%d", baUfoPts);
    frame.setTextDatum(textdatum_t::top_center);
    frame.setTextColor(0xF206);
    frame.drawString(b, (int)baUfoX + 8, 14);
  }
  for (int s = 0; s < 4; s++) {
    int sx0 = (s + 1) * W / 5 - BAND_SHIELD_W, sy0 = H - 50;
    for (int y = 0; y < BAND_SHIELD_H; y++)
      for (int x = 0; x < BAND_SHIELD_W; x++)
        if (baShield[s][y][x]) frame.fillRect(sx0 + x * 2, sy0 + y * 2, 2, 2, 0x4E89);
  }
  if (baShot) frame.fillRect((int)baShotX, (int)baShotY, 1, 5, C_TEXT);
  for (int i = 0; i < baBombN; i++) {  // zigzag bombs
    int x = baBomb[i][0], y = baBomb[i][1];
    frame.drawLine(x, y, x + ((now / 80) % 2 ? 2 : -2), y + 3, C_AMBER);
    frame.drawLine(x + ((now / 80) % 2 ? 2 : -2), y + 3, x, y + 6, C_AMBER);
  }
  if (baState == BA_HIT && (now / 100) % 2) drawFace((int)baShipX, shipY, 1, 0xF206, 255, 0, 0);  // blinking red
  else if (baState != BA_HIT && baState != BA_OVER) drawFace((int)baShipX, shipY, 1, C_TEXT, 255, 0, baShot ? -1 : 0);
  for (int i = 0; i < baLives - (baState == BA_HIT ? 0 : 1); i++) frame.fillRect(6 + i * 8, H - 3, 5, 2, C_MUTED);
  frame.setTextDatum(textdatum_t::top_center);
  if (baState == BA_WAIT) {
    frame.setFont(&fonts::Font4);
    frame.setTextColor(0xFAC3);
    frame.drawString("SPACE BANDITOS", W / 2, H / 2 - 18);
    frame.setFont(&fonts::Font2);
    frame.setTextColor(C_TEXT);
    frame.drawString("pitch hand moves, mod hand low = fire", W / 2, H / 2 + 10);
  }
  if (baState == BA_CLEAR) {
    frame.setFont(&fonts::Font4);
    frame.setTextColor(C_OK);
    frame.drawString("ADIOS, BANDITOS!", W / 2, H / 2 - 10);
  }
  if (baState == BA_OVER) {
    frame.setFont(&fonts::Font4);
    frame.setTextColor(0xF206);
    frame.drawString("GAME OVER", W / 2, H / 2 - 22);
    frame.setFont(&fonts::Font2);
    frame.setTextColor(C_MUTED);
    snprintf(b, sizeof(b), "%d points   press: again", baScore);
    frame.drawString(b, W / 2, H / 2 + 6);
  }
  frame.setTextDatum(textdatum_t::top_left);
}

void banditosLights(float (*px)[3]) {  // pitch ring: the ship's position as a dot; mod ring: lives; red when hit
  uint32_t now = millis();
  bool hit = baState == BA_HIT, clear = baState == BA_CLEAR;
  int pitchRing = params[P_SWAPSENS] > 0.5f ? 1 : 0, W = frame.width();
  float pos = constrain((baShipX - 14) / (W - 28), 0.0f, 1.0f) * RING_LEDS;
  float shot = baShotFlash && now - baShotFlash < 120 ? 1.0f : 0;
  for (int i = 0; i < RING_LEDS; i++) {
    float *p = px[pitchRing * RING_LEDS + i], *m = px[(1 - pitchRing) * RING_LEDS + i];
    float d = fabsf(i + 0.5f - pos), dot = d < 1.5f ? 1.0f - d / 1.5f : 0;
    p[0] = hit ? 1.0f : clear ? 0 : 1.0f * dot;
    p[1] = hit ? 0 : clear ? 0.8f : 0.35f * dot + 0.03f;
    p[2] = hit ? 0 : clear ? 0 : 0.12f * dot + 0.03f;
    bool life = i < baLives * 4;
    m[0] = hit ? 1.0f : shot;
    m[1] = hit ? 0 : clear ? 0.8f : (life ? 0.45f : 0.03f) + shot;
    m[2] = hit ? 0 : life ? 0.6f : 0.03f;
  }
}
