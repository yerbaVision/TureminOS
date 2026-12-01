// Second screen: while ui/games.html runs on a big screen ("hands on" streams), the display shows the games instead of
// the sound: the list (menu knob turns = choose, press = play on the big screen, hold = hide) or the game that runs
// (its name, both hands; press = the game's button, hold = back to the list). The page follows "WEBGAME ..." lines:
// sel <i>, start <i>, menu, press, knob <1-4>. Order = GameId - 1 = the page's GAMES list.
// Behind games.ino / display.ino in the build (frame, drawFace).

extern volatile bool oscS2Hand;  // osc.ino: the mod hand is there

static const char *const WEB_GAMES[] = {"Pong", "Flappy Hand", "Hand duel", "Ski", "Rocket landing", "Space Banditos",
                                        "Cold Beer", "Tick", "Do Not Touch", "Form 27b", "Portal Runner",
                                        "Police vs Banditos", "Disco Floor", "Diva Mode", "Mandala", "Portal Scanner"};  // GameId - 1
const int WEB_GAME_N = 16;

// The games the list offers: the normal ten, or in Alles1 mode the party's (same order as the page's lists)
static int webList(int *ids) {
  static const int A1[] = {GAME_SCANNER, GAME_RUNNER, GAME_FORM, GAME_POLICE, GAME_DISCO, GAME_DIVA, GAME_MANDALA,
                           GAME_BANDITOS, GAME_BEER, GAME_TICK, GAME_TOUCH};
  const int A1_N = sizeof(A1) / sizeof(A1[0]);
  if (alles1On()) {
    for (int i = 0; i < A1_N; i++) ids[i] = A1[i];
    return A1_N;
  }
  for (int i = 0; i < 10; i++) ids[i] = i + 1;
  return 10;
}
static bool webHidden = false;
static int webSel = 0;

bool webCompanionOn() {
  if (!handsStreaming()) {
    webHidden = false;
    return false;
  }
  return !gameId && !menuOpen && !webHidden && tutStep < 0 && qrPage < 0;
}

void webGameChanged() {  // gamesound from the page: show the companion again, follow its choice
  webHidden = false;
  int ids[16], n = webList(ids);
  for (int i = 0; i < n; i++)
    if (ids[i] == webGameId) webSel = i;
}

void webCompanionTurn(int dir) {
  if (webGameId) {  // during a game the page uses it (highscore letters)
    emitf("WEBGAME turn %d", dir > 0 ? 1 : -1);
    return;
  }
  int ids[16], n = webList(ids);
  webSel = (webSel + (dir > 0 ? 1 : n - 1)) % n;
  emitf("WEBGAME sel %s", GAME_SOUNDS[ids[webSel]].key);
}

void webCompanionPress() {
  if (webGameId) emit("WEBGAME press");
  else {
    int ids[16], n = webList(ids);
    emitf("WEBGAME start %s", GAME_SOUNDS[ids[webSel % n]].key);
  }
}

void webCompanionHold() {
  if (webGameId) emit("WEBGAME menu");
  else webHidden = true;  // back to the sound until the page starts a game
}

void drawWebCompanion() {
  const int W = frame.width(), H = frame.height();
  uint32_t now = millis();
  frame.fillScreen(C_BG);
  frame.setTextDatum(textdatum_t::top_center);
  frame.setFont(&fonts::Font2);
  frame.setTextColor(C_MUTED);
  if (!webGameId) {
    frame.drawString(alles1On() ? "ALLES1 GAMES  -  on the big screen" : "TUREMIN GAMES  -  on the big screen", W / 2, 6);
    int ids[16], n = webList(ids);
    int rowH = min(20, (H - 50) / n), y0 = 28;
    for (int i = 0; i < n; i++) {
      bool sel = i == webSel;
      int y = y0 + i * rowH;
      if (sel) frame.fillRoundRect(20, y - 1, W - 40, rowH, 4, C_PANEL);
      frame.setTextDatum(textdatum_t::top_left);
      frame.setTextColor(sel ? C_AMBER : C_TEXT);
      char b[32];
      if (i < 10) snprintf(b, sizeof(b), "%d  %s", (i + 1) % 10, WEB_GAMES[ids[i] - 1]);
      else snprintf(b, sizeof(b), "-  %s", WEB_GAMES[ids[i] - 1]);
      frame.drawString(b, 30, y + 2);
    }
    frame.setTextDatum(textdatum_t::bottom_center);
    frame.setTextColor(C_MUTED);
    frame.drawString("turn: choose   press: play   hold: hide", W / 2, H - 4);
  } else {
    frame.drawString("now playing on the big screen", W / 2, 8);
    frame.setFont(&fonts::Font4);
    frame.setTextColor(C_AMBER);
    frame.drawString(WEB_GAMES[constrain(webGameId - 1, 0, WEB_GAME_N - 1)], W / 2, 30);
    drawFace(W / 2, 92, 3, C_TEXT, 255, 0, (now / 400) % 2 ? -3 : 0);
    // both hands as bars, left and right as the player sees them
    for (int side = 0; side < 2; side++) {
      int s = pongSensorOf(side);
      bool there = gameOwnsHands() ? now - pongSeen[s] < 300 : s == 0 ? handPresent : oscS2Hand;
      float h = gameOwnsHands() ? pongHand[s] : (s == 0 ? handT : s2Dist);
      int x = side == 0 ? 24 : W - 40, top = 60, hgt = H - 110;
      frame.drawRect(x, top, 16, hgt, C_LINE);
      if (there) frame.fillRect(x + 2, top + hgt - 2 - (int)(h * (hgt - 4)), 12, (int)(h * (hgt - 4)), s == 0 ? C_ACCENT : C_AMBER);
    }
    frame.setFont(&fonts::Font2);
    frame.setTextDatum(textdatum_t::bottom_center);
    frame.setTextColor(C_MUTED);
    frame.drawString("press: the game's button   hold: back to the list", W / 2, H - 4);
  }
  frame.setTextDatum(textdatum_t::top_left);
}
