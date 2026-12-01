// Personality everywhere (#18): the Turemin says something now and then, in a speech bubble at the top of the play
// view, in the tutorial's language, with the nickname. `persona` (setup): 0 off, 1 mild (greeting, first hand,
// waking up), 2 on (also: long sessions, preset hopping, full volume, drums on). At most one line per 45 s (mild 90 s).
//   persona say <text>    show a line (test)

static uint32_t sassLastMs = 0;
static int sassPick = 0;

static void sassSay(const L3 *pool, int n, bool mild) {
  int level = (int)params[P_PERSONA];
  uint32_t now = millis();
  if (!level || (level == 1 && !mild) || tutStep >= 0 || gameId || standbyOn) return;
  if (sassLastMs && now - sassLastMs < (level == 1 ? 90000u : 45000u)) return;
  sassLastMs = now;
  sassPick = (sassPick + 1 + esp_random() % n) % n;
  snprintf(sassText, sizeof(sassText), tx(pool[sassPick]), userName());
  sassUntil = now + 4500;
  emitf("SAY %s", sassText);
}

void personaWake() { sassLastMs = 0; sassSay(TX_P_WAKE, 3, true); }  // standby.ino

// loop(): watch for the moments
void personaTick() {
  static bool greeted = false, firstHand = false, wasDrums = false, wasLoud = false;
  static int lastPreset = -2, hops = 0;
  static uint32_t hopStart = 0, handMs = 0, lastTick = 0, nextLong = 600000;
  uint32_t now = millis();
  uint32_t dt = lastTick ? now - lastTick : 0;
  lastTick = now;
  if (!greeted && bootLogoShown && now > 9000 && tutStep < 0) {
    greeted = true;
    sassSay(TX_P_HELLO, 3, true);
  }
  if (handPresent) {
    if (!firstHand && greeted && now - sassLastMs > 6000) { firstHand = true; sassLastMs = 0; sassSay(TX_P_FIRST, 2, true); }
    handMs += min(dt, (uint32_t)100);
    if (handMs > nextLong) { nextLong += 1200000; sassSay(TX_P_LONG, 3, false); }  // 10 min, then every 20 min
  }
  if (currentPreset != lastPreset) {  // five sounds within 20 s
    if (lastPreset != -2) {
      if (now - hopStart > 20000) { hopStart = now; hops = 0; }
      if (++hops >= 5) { hops = 0; sassSay(TX_P_HOP, 3, false); }
    }
    lastPreset = currentPreset;
  }
  bool drums = params[P_DRUMS] > 0.5f, loud = params[P_VOL] > 0.97f;
  if (drums && !wasDrums) sassSay(TX_P_DRUMS, 2, false);
  if (loud && !wasLoud) sassSay(TX_P_LOUD, 2, false);
  wasDrums = drums;
  wasLoud = loud;
}

bool sassOn() { return sassUntil && (int32_t)(sassUntil - millis()) > 0; }

// display.ino, over the play view: the small face and the line in a bubble
void drawSass() {
  if (!sassOn() || menuOpen) return;
  int w = frame.width(), x = 30, bw = w - 60, y = 54;
  frame.setFont(&fonts::Font2);
  int lines = txWidth(sassText) > bw - 50 ? 2 : 1, bh = lines * 16 + 12;
  frame.fillRoundRect(x, y, bw, bh, 8, C_PANEL);
  frame.drawRoundRect(x, y, bw, bh, 8, C_ACCENT);
  frame.fillTriangle(x + 20, y + bh - 1, x + 32, y + bh - 1, x + 18, y + bh + 8, C_PANEL);  // the bubble's tail
  drawFace(x + 22, y + bh / 2, 1, C_TEXT, 255, 0, 0);
  drawWrapTx(sassText, x + 44, y + 6, bw - 50, false, C_TEXT, 16);
}

void personaCommand(char *rest) {
  if (rest && !strncmp(rest, "say ", 4)) {
    strlcpy(sassText, rest + 4, sizeof(sassText));
    sassUntil = millis() + 4500;
  }
  emitf("PERSONA %d (0 off, 1 mild, 2 on), last line \"%s\"", (int)params[P_PERSONA], sassText);
}
