// Highscores: the ten best of every game (not Pong), kept in NVS "hiscore" (one blob per game key), shared by the
// device and the browser games. A good enough score asks for three letters, arcade style: the menu knob turns the
// letter, press = next letter (after the third: saved); knobs 1-3 turn their letter directly, knob 4 = done. Then the
// table shows until the next press. Duel (ms), Do Not Touch and Form 27b (seconds) count lower as better.
// Browser: "hs <key>" lists, "hs check <key> <score>" answers the rank, "hs save <key> <score> <ABC>" stores;
// "hs try <key> <score>" starts the name entry on the device (tests).

const int HS_N = 10;
static const char HS_ABC[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-*";
const int HS_ABC_N = sizeof(HS_ABC) - 1;
static HsEntry (*hsTable)[HS_N] = nullptr;  // [game][rank], in PSRAM (internal RAM is short)
static bool hsLoaded[GAME_LAST + 1];
static int hsState = 0, hsGame = 0, hsRank = -1, hsPos = 0, hsLet[3] = {0, 0, 0};
static int32_t hsScore = 0;
static uint32_t hsAt = 0;

static bool hsLower(int g) { return g == GAME_DUEL || g == GAME_TOUCH || g == GAME_FORM; }
static bool hsHas(int g) { return g > GAME_PONG && g <= GAME_LAST && g != GAME_POLICE && g != GAME_SCANNER; }  // not two-player / scanner
static const char *hsUnit(int g) {
  return g == GAME_DUEL ? " ms" : g == GAME_SKI ? " m" : g == GAME_TOUCH || g == GAME_FORM ? " s" : g == GAME_MANDALA ? " %" : "";
}

static void hsLoad(int g) {
  if (!hsTable) hsTable = (HsEntry(*)[HS_N])ps_calloc(GAME_LAST + 1, sizeof(HsEntry) * HS_N);
  if (hsLoaded[g]) return;
  hsLoaded[g] = true;
  memset(hsTable[g], 0, sizeof(HsEntry) * HS_N);
  Preferences p;
  p.begin("hiscore", true);
  size_t n = p.getBytes(GAME_SOUNDS[g].key, hsTable[g], sizeof(hsTable[g]));
  p.end();
  if (n == sizeof(hsTable[g])) return;
  // first time: the old single best becomes entry one
  static const char *const OLD[GAME_LAST + 1] = {nullptr, nullptr, "flappy", nullptr, "ski", "rocket", "banditos", "beer"};
  if (g < (int)(sizeof(OLD) / sizeof(OLD[0])) && OLD[g]) {
    p.begin("games", true);
    int best = p.getInt(OLD[g], 0);
    p.end();
    if (best > 0) {
      strcpy(hsTable[g][0].name, "???");
      hsTable[g][0].score = best;
    }
  }
}

static uint32_t hsDirty = 0, hsDirtyAt = 0;  // tables to write, when quiet (flashQuiet, params.ino)
static void hsStore(int g) {
  if (!hsDirty) hsDirtyAt = millis();
  hsDirty |= 1u << g;
}

void hsFlush(bool quiet) {
  if (!hsDirty || (!quiet && millis() - hsDirtyAt < 60000)) return;
  Preferences p;
  p.begin("hiscore", false);
  for (int g = 0; g <= GAME_LAST; g++)
    if (hsDirty & (1u << g)) p.putBytes(GAME_SOUNDS[g].key, hsTable[g], sizeof(hsTable[g]));
  p.end();
  hsDirty = 0;
}

static bool hsBetter(int g, int32_t a, int32_t b) { return hsLower(g) ? a < b : a > b; }

// rank this score would get (0..9), -1 = not in the table
int hsRankOf(int g, int32_t score) {
  if (!hsHas(g) || score <= 0) return -1;
  hsLoad(g);
  for (int i = 0; i < HS_N; i++)
    if (!hsTable[g][i].name[0] || hsBetter(g, score, hsTable[g][i].score)) return i;
  return -1;
}

int hsInsert(int g, int32_t score, const char *name) {
  int r = hsRankOf(g, score);
  if (r < 0) return -1;
  memmove(&hsTable[g][r + 1], &hsTable[g][r], (HS_N - 1 - r) * sizeof(HsEntry));
  for (int i = 0; i < 3; i++) hsTable[g][r].name[i] = name[i] ? toupper(name[i]) : '-';
  hsTable[g][r].name[3] = 0;
  hsTable[g][r].score = score;
  hsStore(g);
  return r;
}

// A game ends: asks for the letters when the score is good enough
void hsSubmit(int g, int32_t score) {
  hsRank = hsRankOf(g, score);
  if (hsRank < 0) return;
  hsGame = g;
  hsScore = score;
  hsPos = 0;
  hsState = 1;
  hsAt = millis();
  gameNote(72, 200);
}

bool hsActive() { return hsState != 0; }
void hsCancel() { hsState = 0; }

static void hsSave() {
  char n[4] = {HS_ABC[hsLet[0]], HS_ABC[hsLet[1]], HS_ABC[hsLet[2]], 0};
  hsRank = hsInsert(hsGame, hsScore, n);
  hsState = 2;
  hsAt = millis();
  gameNote(84, 500);
  emitf("HS saved %s %ld %s", GAME_SOUNDS[hsGame].key, (long)hsScore, n);
}

void hsPress() {
  if (hsState == 1) {
    pongBlip(900, 30);
    if (++hsPos >= 3) hsSave();
  } else if (hsState == 2) hsState = 0;
}

void hsTurn(int dir) {
  if (hsState != 1) return;
  hsLet[hsPos] = (hsLet[hsPos] + (dir > 0 ? 1 : HS_ABC_N - 1)) % HS_ABC_N;
  pongBlip(1400, 8);
}

void hsKnobTurn(int k, int d) {  // knobs 1-3: their letter
  if (hsState != 1 || k > 2) return;
  hsPos = k;
  hsLet[k] = ((hsLet[k] + d) % HS_ABC_N + HS_ABC_N) % HS_ABC_N;
  pongBlip(1400, 8);
}

void hsKnobPress(int k) {
  if (hsState == 2) hsState = 0;
  else if (hsState == 1) {
    if (k == 3) hsSave();
    else hsPos = k;
  }
}

static void hsDrawTable(int g, int x0, int y0, int w, int highlight) {
  frame.setFont(&fonts::Font2);
  for (int i = 0; i < HS_N; i++) {
    const HsEntry &e = hsTable[g][i];
    int y = y0 + i * 16;
    bool me = i == highlight;
    frame.setTextColor(me ? C_AMBER : i == 0 ? C_TEXT : C_MUTED);
    char b[32];
    frame.setTextDatum(textdatum_t::top_left);
    snprintf(b, sizeof(b), "%2d  %s", i + 1, e.name[0] ? e.name : "---");
    frame.drawString(b, x0, y);
    frame.setTextDatum(textdatum_t::top_right);
    if (e.name[0]) snprintf(b, sizeof(b), "%ld%s", (long)e.score, hsUnit(g));
    else b[0] = 0;
    frame.drawString(b, x0 + w, y);
  }
  frame.setTextDatum(textdatum_t::top_left);
}

void hsDraw() {
  const int W = frame.width(), H = frame.height();
  uint32_t now = millis();
  frame.fillScreen(C_BG);
  frame.setTextDatum(textdatum_t::top_center);
  frame.setFont(&fonts::Font2);
  frame.setTextColor(C_MUTED);
  frame.drawString(WEB_GAMES[constrain(hsGame - 1, 0, WEB_GAME_N - 1)], W / 2, 4);
  if (hsState == 1) {
    frame.setFont(&fonts::Font4);
    frame.setTextColor((now / 300) % 2 ? C_AMBER : C_TEXT);
    frame.drawString("NEW HIGH SCORE!", W / 2, 26);
    char b[32];
    snprintf(b, sizeof(b), "#%d   %ld%s", hsRank + 1, (long)hsScore, hsUnit(hsGame));
    frame.setTextColor(C_TEXT);
    frame.drawString(b, W / 2, 60);
    for (int i = 0; i < 3; i++) {  // three letters, the current one blinks
      int x = W / 2 - 66 + i * 46, y = 104;
      bool cur = i == hsPos;
      frame.drawRoundRect(x, y, 40, 50, 6, cur ? C_AMBER : C_LINE);
      if (!cur || (now / 250) % 3) {
        char c[2] = {HS_ABC[hsLet[i]], 0};
        frame.setTextColor(cur ? C_AMBER : C_TEXT);
        frame.drawString(c, x + 20, y + 13);
      }
    }
    frame.setFont(&fonts::Font2);
    frame.setTextColor(C_MUTED);
    frame.drawString("turn: letter   press: next", W / 2, 170);
    frame.drawString("or knobs 1-3: letters, knob 4: done", W / 2, 188);
  } else {
    frame.setTextColor(C_AMBER);
    frame.drawString("HALL OF FAME", W / 2, 22);
    hsDrawTable(hsGame, W / 2 - 100, 44, 200, hsRank);
    frame.setTextDatum(textdatum_t::bottom_center);
    frame.setTextColor(C_MUTED);
    frame.drawString("press: go on", W / 2, H - 4);
    if (now - hsAt > 15000) hsState = 0;
  }
  frame.setTextDatum(textdatum_t::top_left);
}

// "hs <game>" | "hs check <game> <score>" | "hs save <game> <score> <ABC>" (browser games)
void hsCommand(char *args) {
  char *a = strtok(args, " \t"), *b = strtok(nullptr, " \t"), *c = strtok(nullptr, " \t"), *d = strtok(nullptr, " \t");
  auto gameOf = [](const char *k) {
    for (int i = GAME_PONG + 1; k && i <= GAME_LAST; i++)
      if (!strcmp(k, GAME_SOUNDS[i].key)) return i;
    return 0;
  };
  if (a && !strcmp(a, "clear")) {  // "hs clear <game>|all": empty tables (before an event)
    for (int i = GAME_PONG + 1; i <= GAME_LAST; i++)
      if (b && (!strcmp(b, "all") || !strcmp(b, GAME_SOUNDS[i].key))) {
        hsLoad(i);
        memset(hsTable[i], 0, sizeof(hsTable[i]));
        hsStore(i);
      }
    emitf("OK hs cleared %s", b ? b : "-");
    return;
  }
  bool check = a && !strcmp(a, "check"), save = a && !strcmp(a, "save"), test = a && !strcmp(a, "try");
  int g = gameOf(check || save || test ? b : a);
  if (!g) {
    emit("ERR usage: hs <game> | hs check <game> <score> | hs save <game> <score> <ABC>");
    return;
  }
  if (test) {  // "hs try <game> <score>": as if the game on the device just ended (testing the name entry)
    hsSubmit(g, c ? atol(c) : 0);
    emitf("OK hs try %s rank %d", GAME_SOUNDS[g].key, hsRank);
    return;
  }
  if (check) {
    emitf("HS rank %s %d", GAME_SOUNDS[g].key, hsRankOf(g, c ? atol(c) : 0));
    return;
  }
  if (save && c && d) hsInsert(g, atol(c), d);
  hsLoad(g);
  batchBegin();
  for (int i = 0; i < HS_N; i++)
    if (hsTable[g][i].name[0]) emitf("HS %s %d %s %ld", GAME_SOUNDS[g].key, i + 1, hsTable[g][i].name, (long)hsTable[g][i].score);
  emitf("HS %s end", GAME_SOUNDS[g].key);
  batchEnd();
}
