// Mini games on the display (gameId): the frame around them plus Flappy Hand, the hand duel, Ski and Rocket
// (Pong: pong.ino, Space Banditos: space_banditos.ino).
// A game owns the display (drawGame, display task), the light rings (gameLights) and the menu knob (press = the
// game's button, hold = back). Pong and the duel also own both hands (gameOwnsHands: handleSensor1/2 pass the readings
// to gameSensor, the theremin voice rests, sensors take turns 1:1); Flappy Hand leaves the pitch hand playing, so the
// bird sings the note of its height.

#include <Preferences.h>
#include "bird_bitmap.h"  // the bird: the logo's face "•U•" (tools/make_bird_bitmap.py)

static uint16_t blend565(uint16_t bg, uint16_t fg, uint8_t a) {
  uint32_t r = ((fg >> 11) * a + (bg >> 11) * (255 - a)) / 255;
  uint32_t g = (((fg >> 5) & 63) * a + ((bg >> 5) & 63) * (255 - a)) / 255;
  uint32_t b = ((fg & 31) * a + (bg & 31) * (255 - a)) / 255;
  return (uint16_t)(r << 11 | g << 5 | b);
}

// The logo face "•U•" centred at (cx, cy), scale 1..4 (32 x 12 pixels each), U in ucol, dots orange; alpha 0..255
// (watermarks), dx/dy move the dots (looking aside, flapping wings)
const uint16_t LOGO_ORANGE = 0xFAC3;  // #FF5A1F, the eyes of the logo
void drawFace(int cx, int cy, int scale, uint16_t ucol, uint8_t alpha, int dx, int dy) {
  int x0 = cx - BIRD_W * scale / 2, y0 = cy - BIRD_H * scale / 2;
  for (int y = 0; y < BIRD_H; y++)
    for (int x = 0; x < BIRD_W; x++) {
      uint8_t a = BIRD_U[y * BIRD_W + x] * alpha / 255, d = BIRD_DOTS[y * BIRD_W + x] * alpha / 255;
      if (faceClosed && d) {  // asleep: the dots become a line through their middle row
        static int dotTop = -1, dotBottom = 0;
        if (dotTop < 0)
          for (int i = 0; i < BIRD_W * BIRD_H; i++)
            if (BIRD_DOTS[i] > 128) { if (dotTop < 0) dotTop = i / BIRD_W; dotBottom = i / BIRD_W; }
        d = y == (dotTop + dotBottom) / 2 ? 255 * alpha / 255 : 0;
      }
      for (int sy = 0; sy < scale; sy++)
        for (int sx = 0; sx < scale; sx++) {
          int px = x0 + x * scale + sx, py = y0 + y * scale + sy;
          if (a > 8) frame.drawPixel(px, py, blend565(frame.readPixel(px, py), ucol, a));
          if (d > 8) frame.drawPixel(px + dx, py + dy, blend565(frame.readPixel(px + dx, py + dy), LOGO_ORANGE, d));
        }
    }
}

static void drawBird(int cx, int cy, int dy, uint16_t ucol) {  // Flappy Hand's bird
  drawFace(cx, cy, 1, ucol, 255, 0, dy);
}

bool gameOwnsHands() {
  int id = gameId ? gameId : webGameId;
  return id == GAME_PONG || id == GAME_DUEL || id == GAME_SKI || id == GAME_BANDITOS || id == GAME_BEER ||
         id == GAME_TICK || id == GAME_TOUCH || id == GAME_FORM || id == GAME_RUNNER || id == GAME_POLICE || id == GAME_DISCO || id == GAME_SCANNER;
}

// ---------- signature sounds ----------
// Every game plays its own Turemin sound. Starting a game keeps the player's sound (all parameters, preset name) and
// loads the game's; leaving brings it back (the volume set meanwhile stays). Autosave rests while a game sound is on.
// Games whose hands only steer play notes on it with gameNote (a test note: no hand needed).
struct GameSound { const char *key, *name, *text; };
const GameSound GAME_SOUNDS[] = {
  {"", "", ""},
  {"pong", "Pong Marimba", "wave=8 decay=1.2 rmix=0.25 rsize=0.6 dmix=0.15 dtime=180 dfb=0.2 scale=0"},
  {"flappy", "Chip Bird", "wave=3 pw=0.25 scale=5 lo=60 oct=2 glide=15 vibd=0.12 vibr=6 att=2 rel=60 dmix=0.2 dtime=180 dfb=0.25 "
                          "rmix=0.15"},
  {"duel", "Western", "wave=5 decay=2.5 rmix=0.45 rsize=0.85 dmix=0.35 dtime=420 dfb=0.45 scale=0"},
  {"ski", "Alpine Bells", "wave=6 decay=2.5 rmix=0.5 rsize=0.9 dmix=0.2 dtime=300 scale=0"},
  {"rocket", "Rocket Engine", "wave=2 noise=0.35 uni=0.6 sub1=0.6 cut=1200 res=0.3 ktrack=0.5 glide=80 lo=36 oct=3 scale=0 "
                              "att=60 rel=300 rmix=0.3 rsize=0.7"},
  {"banditos", "Bandito Bass", "wave=9 decay=0.4 scale=0 rmix=0.1"},
  {"beer", "Saloon Keys", "wave=7 decay=1.6 rmix=0.3 rsize=0.6 dmix=0.12 dtime=240 dfb=0.2 scale=0"},
  {"tick", "Wood Tick", "wave=8 decay=0.6 scale=0 rmix=0.1"},
  {"touch", "Sulky Theremin", "wave=22 thbri=0.4 thwave=0.3 vibd=0.2 vibr=5.5 att=40 rel=200 rmix=0.35 rsize=0.7 scale=0"},
  {"form", "Office Beep", "wave=3 pw=0.3 att=5 rel=80 scale=0 rmix=0.05"},
  {"runner", "Portal Synth", "wave=2 uni=0.5 cut=4000 fxfilt=1 rmix=0.4 rsize=0.8 dmix=0.2 dtime=300 dpong=1 scale=0"},
  {"police", "Siren & Bass", "wave=9 decay=0.6 rmix=0.2 scale=0"},
  {"disco", "Disco Keys", "wave=7 fxwah=1 wahsens=0.6 decay=0.4 rmix=0.25 fxchor=1 chmix=0.4 scale=0"},
  {"diva", "Diva Voice", "wave=22 thbri=0.3 thwave=0.25 fxform=1 fvowel=0.2 fmix=0.6 vibd=0.12 vibr=5.5 rmix=0.4 rsize=0.85 scale=5 key=1"},
  {"mandala", "Om Drone", "wave=0 oct=1 fxform=1 fvowel=0.8 fmix=0.6 rmix=0.7 rsize=0.95 shimmer=0.3 att=600 rel=1500 scale=5 key=1"},
  {"scanner", "Scanner", "wave=0 rmix=0.25 rsize=0.6 scale=0"},
};
static float *gameSaved = nullptr;  // the player's parameters while a game sound is on (PSRAM)
static int gameSavedPreset = -1;
static char gameSavedName[24];
static bool gameSoundActive = false;

bool gameSoundOn() {
  return gameSoundActive;
}

void gameSoundApply(int id) {
  if (id <= GAME_NONE || id > GAME_LAST) return;
  if (!gameSoundActive) {  // keep the player's sound once, even when switching between games
    if (!gameSaved) gameSaved = (float *)ps_malloc(P_COUNT * sizeof(float));
    if (!gameSaved) return;
    for (int i = 0; i < P_COUNT; i++) gameSaved[i] = modBaseValue(i);
    gameSavedPreset = currentPreset;
    strlcpy(gameSavedName, presetName, sizeof(gameSavedName));
    gameSoundActive = true;
  }
  static float *v = (float *)ps_malloc(P_COUNT * sizeof(float));  // PSRAM: internal RAM is short
  if (!v) return;
  soundTextValues(GAME_SOUNDS[id].text, v);
  modRelease();
  setParam(P_HOLD, 0);
  for (int i = 0; i < P_COUNT; i++)
    if (!isGlobalParam(i) && i != P_VOL) setParam(i, v[i]);
  tidyPedals();
  currentPreset = -1;
  strlcpy(presetName, GAME_SOUNDS[id].name, sizeof(presetName));
  soundEdited = false;
  batchBegin();
  sendAllParams();
  batchEnd();
}

void gameSoundRestore() {
  if (!gameSoundActive) return;
  gameSoundActive = false;
  testNoteUntil = 0;
  modRelease();
  float vol = params[P_VOL];
  for (int i = 0; i < P_COUNT; i++) setParam(i, gameSaved[i]);
  setParam(P_VOL, vol);
  currentPreset = gameSavedPreset;
  strlcpy(presetName, gameSavedName, sizeof(presetName));
  soundEdited = false;
  batchBegin();
  sendAllParams();
  presetList();
  batchEnd();
}

void gameNote(float note, int ms) {  // a note on the game's sound, without a hand
  testNote = constrain(note, 24.0f, 108.0f);
  testNoteUntil = millis() + ms;
}

// "gamesound <game>|off": a browser game (ui/games.html) loads the sound and the board owns the hands for it;
// "gnote <midi note> <ms>": the page plays a note on it
void gameSoundCommand(const char *arg) {
  int id = GAME_NONE;
  for (int i = 1; arg && i <= GAME_LAST; i++)
    if (!strcmp(arg, GAME_SOUNDS[i].key)) id = i;
  if (id == GAME_NONE) {
    webGameId = GAME_NONE;
    webGameChanged();
    if (!gameId) gameSoundRestore();
    emit("OK gamesound off");
    return;
  }
  webGameId = id;
  webGameChanged();
  gameSoundApply(id);
  emitf("OK gamesound %s (%s)", GAME_SOUNDS[id].key, GAME_SOUNDS[id].name);
}

void gameBegin(int id) {
  modRelease();  // mod targets back to their base values
  menuOpen = false;
  presetBrowse = false;
  gameId = id;
  gameSoundApply(id);
  if (gameOwnsHands()) handPresent = false;  // the theremin voice rests
}

void gameStop() {
  gameNoiseAmp = 0;
  hsCancel();
  gameId = GAME_NONE;
  if (!webGameId) gameSoundRestore();
  emit("OK game off");
}

void gamePress() {
  if (hsActive()) {  // name entry / table (hiscore.ino)
    hsPress();
    return;
  }
  if (gameId == GAME_PONG) pongPress();
  else if (gameId == GAME_FLAPPY) flappyPress();
  else if (gameId == GAME_DUEL) duelPress();
  else if (gameId == GAME_SKI) skiPress();
  else if (gameId == GAME_ROCKET) rocketPress();
  else if (gameId == GAME_BANDITOS) banditosPress();
  else if (gameId == GAME_BEER) beerPress();
  else if (gameId == GAME_TICK) tickPress();
  else if (gameId == GAME_TOUCH) touchPress();
  else if (gameId == GAME_FORM) formPress();
  else if (gameId == GAME_RUNNER) runnerPress();
  else if (gameId == GAME_POLICE) policePress();
  else if (gameId == GAME_DISCO) discoPress();
  else if (gameId == GAME_DIVA) divaPress();
  else if (gameId == GAME_MANDALA) mandalaPress();
  else if (gameId == GAME_SCANNER) scannerPress();
}

void drawGame() {
  if (hsActive()) {
    hsDraw();
    return;
  }
  if (gameId == GAME_PONG) drawPong();
  else if (gameId == GAME_FLAPPY) drawFlappy();
  else if (gameId == GAME_DUEL) drawDuel();
  else if (gameId == GAME_SKI) drawSki();
  else if (gameId == GAME_ROCKET) drawRocket();
  else if (gameId == GAME_BANDITOS) drawBanditos();
  else if (gameId == GAME_BEER) drawBeer();
  else if (gameId == GAME_TICK) drawTick();
  else if (gameId == GAME_TOUCH) drawTouch();
  else if (gameId == GAME_FORM) drawForm();
  else if (gameId == GAME_RUNNER) drawRunner();
  else if (gameId == GAME_POLICE) drawPolice();
  else if (gameId == GAME_DISCO) drawDisco();
  else if (gameId == GAME_DIVA) drawDiva();
  else if (gameId == GAME_MANDALA) drawMandala();
  else if (gameId == GAME_SCANNER) drawScanner();
}

void gameLights(float (*px)[3]) {
  if (gameId == GAME_PONG) pongLights(px);
  else if (gameId == GAME_FLAPPY) flappyLights(px);
  else if (gameId == GAME_DUEL) duelLights(px);
  else if (gameId == GAME_SKI) skiLights(px);
  else if (gameId == GAME_ROCKET) rocketLights(px);
  else if (gameId == GAME_BANDITOS) banditosLights(px);
  else if (gameId == GAME_BEER) beerLights(px);
  else if (gameId == GAME_TICK) tickLights(px);
  else if (gameId == GAME_TOUCH) touchLights(px);
  else if (gameId == GAME_FORM) formLights(px);
  else if (gameId == GAME_RUNNER) runnerLights(px);
  else if (gameId == GAME_POLICE) policeLights(px);
  else if (gameId == GAME_DISCO) discoLights(px);
  else if (gameId == GAME_DIVA) divaLights(px);
  else if (gameId == GAME_MANDALA) mandalaLights(px);
  else if (gameId == GAME_SCANNER) scannerLights(px);
}

static bool handThere(int sensor, uint32_t now) {
  return now - pongSeen[sensor] < 300;
}

// ---------- Flappy Hand ----------
// The pitch hand flies the bird (hand higher = bird up) through the gaps; it plays as usual meanwhile. No hand:
// the bird sinks. One point per gap, faster and narrower over time; the best score is kept in NVS "games".
enum FlapState { FL_WAIT, FL_PLAY, FL_DEAD };
static int flState = FL_WAIT, flScore = 0, flBest = -1;
static float flY = -1, flSpeed = 0;
static uint32_t flLast = 0, flDeadAt = 0, flHandSince = 0, flFlash = 0, flCrash = 0;
struct FlapPipe { float x, gap; bool passed; };
static FlapPipe flPipes[4];
static int flPipeCount = 0;

static void flappyReset() {
  flState = FL_WAIT;
  flScore = 0;
  flPipeCount = 0;
  flHandSince = 0;
}

void flappyStart() {
  gameBegin(GAME_FLAPPY);
  flappyReset();
  flY = -1;
  if (flBest < 0) {
    Preferences p;
    p.begin("games", true);
    flBest = p.getInt("flappy", 0);
    p.end();
  }
  emit("OK flappy hand: the pitch hand flies the bird, knob hold = back");
}

void flappyPress() {
  if (flState == FL_DEAD) flappyReset();
}

void drawFlappy() {
  const int W = frame.width(), H = frame.height(), top = 30, bot = H - 4, fieldH = bot - top;
  const int R = BIRD_H / 2, HW = BIRD_W / 2 - 3;  // bird half height / half width for the collisions (dots: a bit inside)
  const int pipeW = 26;
  uint32_t now = millis();
  float dt = flLast ? constrain((now - flLast) * 0.001f, 0.0f, 0.05f) : 0;
  flLast = now;
  float bx = W * 0.25f;
  bool hand = handPresent;
  if (hand && !flHandSince) flHandSince = now;
  if (!hand) flHandSince = 0;

  float target = top + R + (1.0f - (float)handT) * (fieldH - 2 * R);  // hand far (high) = bird up
  if (flY < 0) flY = target;
  float prevY = flY;
  if (flState == FL_PLAY && !hand) flY += 140.0f * dt;                 // no hand: it sinks
  else flY += (target - flY) * fminf(1.0f, dt * 12.0f);
  bool climbing = dt > 0 && (flY - prevY) / dt < -25.0f;

  if (flState == FL_WAIT && flHandSince && now - flHandSince > 600) {  // hand there for a moment: go
    flState = FL_PLAY;
    flSpeed = W * 0.28f;
    flPipeCount = 0;
  }
  if (flState == FL_DEAD && !hand && now - flDeadAt > 1500) flappyReset();  // take the hand away, come back: again

  if (flState == FL_PLAY) {
    float gapH = fieldH * fmaxf(0.27f, 0.42f - flScore * 0.006f);
    for (int i = 0; i < flPipeCount; i++) flPipes[i].x -= flSpeed * dt;
    if (flPipeCount && flPipes[0].x < -pipeW) {  // gone on the left
      memmove(flPipes, flPipes + 1, (flPipeCount - 1) * sizeof(FlapPipe));
      flPipeCount--;
    }
    if (!flPipeCount || (flPipeCount < 4 && flPipes[flPipeCount - 1].x < W - W * 0.55f)) {
      float margin = gapH / 2 + 6;
      flPipes[flPipeCount++] = {(float)W, top + margin + (esp_random() % 1000) / 1000.0f * (fieldH - 2 * margin), false};
    }
    for (int i = 0; i < flPipeCount; i++) {
      FlapPipe &p = flPipes[i];
      bool overlapX = bx + HW > p.x && bx - HW < p.x + pipeW;
      if (overlapX && (flY - R < p.gap - gapH / 2 || flY + R > p.gap + gapH / 2)) {  // crash
        flState = FL_DEAD;
        flDeadAt = flCrash = now;
        pongBlip(110, 400);
        hsSubmit(GAME_FLAPPY, flScore);
        if (flScore > flBest) {
          flBest = flScore;
          nvsIntLater("games", "flappy", flBest);  // when quiet (params.ino)
        }
        break;
      }
      if (!p.passed && p.x + pipeW < bx - HW) {
        p.passed = true;
        flScore++;
        flFlash = now;
        flSpeed = fminf(flSpeed * 1.03f, W * 0.6f);
        pongBlip(880, 40);
      }
    }
    if (flY > bot - R) {  // fell to the floor
      flY = bot - R;
      flState = FL_DEAD;
      flDeadAt = flCrash = now;
      pongBlip(110, 400);
      hsSubmit(GAME_FLAPPY, flScore);
    }
  }

  // drawing
  float gapH = fieldH * fmaxf(0.27f, 0.42f - flScore * 0.006f);
  frame.fillScreen(C_BG);
  frame.drawFastHLine(0, top - 2, W, C_LINE);
  for (int i = 0; i < flPipeCount; i++) {
    const FlapPipe &p = flPipes[i];
    int g0 = (int)(p.gap - gapH / 2), g1 = (int)(p.gap + gapH / 2);
    frame.fillRect((int)p.x, top, pipeW, g0 - top, C_PANEL);
    frame.fillRect((int)p.x, g1, pipeW, bot - g1, C_PANEL);
    frame.fillSmoothRoundRect((int)p.x - 3, g0 - 8, pipeW + 6, 8, 3, C_OK);
    frame.fillSmoothRoundRect((int)p.x - 3, g1, pipeW + 6, 8, 3, C_OK);
  }
  int flap = climbing ? ((now / 70) % 2 ? -2 : 1) : 0;  // the dots beat like wings while it climbs
  drawBird((int)bx, (int)flY, flap, flState == FL_DEAD ? (uint16_t)0xF206 : C_TEXT);
  frame.setFont(&fonts::Font4);
  frame.setTextDatum(textdatum_t::top_center);
  frame.setTextColor(C_TEXT);
  char b[24];
  snprintf(b, sizeof(b), "%d", flScore);
  frame.drawString(b, W / 2, 3);
  frame.setFont(&fonts::Font2);
  frame.setTextColor(C_MUTED);
  frame.setTextDatum(textdatum_t::top_right);
  snprintf(b, sizeof(b), "best %d", max(flBest, 0));
  frame.drawString(b, W - 6, 8);
  frame.setTextDatum(textdatum_t::top_center);
  if (flState == FL_WAIT) {
    drawFace(W / 2, top + fieldH / 2 - 30, 3, C_TEXT, 90, 0, 0);  // the big face waits with you
    frame.drawString("pitch hand over the sensor", W / 2, top + fieldH / 2 + 16);
  }
  if (flState == FL_DEAD) {
    frame.setTextColor(C_TEXT);
    frame.drawString(flScore >= flBest && flScore > 0 ? "NEW BEST!" : "CRASH", W / 2, top + fieldH / 2 - 20);
    frame.setTextColor(C_MUTED);
    frame.drawString("hand away and back, or press", W / 2, top + fieldH / 2 + 4);
  }
  frame.setTextDatum(textdatum_t::top_left);
}

void flappyLights(float (*px)[3]) {  // both rings: the score (one LED per point, round and round), green flash, red crash
  uint32_t now = millis();
  float flash = flFlash && now - flFlash < 200 ? 1.0f - (now - flFlash) / 200.0f : 0;
  float crash = flCrash && now - flCrash < 600 ? 1.0f - (now - flCrash) / 600.0f : 0;
  int lit = flScore % (RING_LEDS + 1);
  for (int i = 0; i < 2 * RING_LEDS; i++) {
    float on = i % RING_LEDS < lit ? 0.6f : 0.05f;
    px[i][0] = 0.1f * on + crash;
    px[i][1] = on + flash * 0.8f;
    px[i][2] = 0.3f * on;
  }
}

// ---------- hand duel ----------
// Both hold their hand high over their sensor. After a random wait the rings turn green and a tone sounds: whoever
// pulls the hand down first (close to the sensor) wins the round, moving before green loses it. First to 5.
// The sensors read ~15 times a second each during the duel: reaction times are accurate to about 70 ms.
enum DuelState { DU_READY, DU_WAIT, DU_GO, DU_RESULT, DU_OVER };
static int duState = DU_READY, duScore[2] = {0, 0}, duWinner = -1;
static bool duFalse = false;
static uint32_t duSince = 0, duGoAt = 0, duReact = 0, duBestReact = 0;
const int DUEL_WIN = 5;
const float DUEL_UP = 0.55f, DUEL_DOWN = 0.3f;  // hand height (0 near .. 1 far): ready above, "down" below

void duelStart() {
  duBestReact = 0;
  gameBegin(GAME_DUEL);
  duScore[0] = duScore[1] = 0;
  duState = DU_READY;
  duSince = 0;
  emit("OK hand duel: both hands high, pull down on green; knob press = new game, hold = back");
}

void duelPress() {
  if (duState == DU_OVER) duelStart();
}

static void duelPoint(int winner, bool falseStart, uint32_t now) {
  duWinner = winner;
  duFalse = falseStart;
  duReact = falseStart ? 0 : now - duGoAt;
  if (duReact > 0 && (duBestReact == 0 || duReact < duBestReact)) duBestReact = duReact;
  duScore[winner]++;
  duState = duScore[winner] >= DUEL_WIN ? DU_OVER : DU_RESULT;
  if (duState == DU_OVER) hsSubmit(GAME_DUEL, duBestReact);  // the fastest reaction of the match
  duSince = now;
  if (falseStart) pongBlip(160, 300);
  else gameNote(winner == 0 ? 64 : 71, 900);
}

void drawDuel() {
  const int W = frame.width(), H = frame.height();
  uint32_t now = millis();
  bool there[2], up[2], down[2];
  for (int side = 0; side < 2; side++) {
    int s = pongSensorOf(side);
    there[side] = handThere(s, now);
    up[side] = there[side] && pongHand[s] > DUEL_UP;
    down[side] = there[side] && pongHand[s] < DUEL_DOWN;
  }
  switch (duState) {
    case DU_READY:  // both up for 0.8 s: the wait starts
      if (up[0] && up[1]) {
        if (!duSince) duSince = now;
        if (now - duSince > 800) {
          duState = DU_WAIT;
          duSince = now;
          duGoAt = now + 1500 + esp_random() % 3000;
        }
      } else duSince = 0;
      break;
    case DU_WAIT:
      for (int side = 0; side < 2; side++)
        if (down[side]) duelPoint(1 - side, true, now);  // moved too early: the other one scores
      if (duState == DU_WAIT && !(there[0] && there[1])) { duState = DU_READY; duSince = 0; }  // a hand left
      if (duState == DU_WAIT && (int32_t)(now - duGoAt) >= 0) {
        duState = DU_GO;
        gameNote(52, 1200);  // the western twang
      }
      break;
    case DU_GO:
      if (down[0] != down[1]) duelPoint(down[0] ? 0 : 1, false, now);
      else if (down[0] && down[1]) duelPoint(pongHand[pongSensorOf(0)] < pongHand[pongSensorOf(1)] ? 0 : 1, false, now);
      break;
    case DU_RESULT:
      if (now - duSince > 2200) { duState = DU_READY; duSince = 0; }
      break;
  }

  // drawing
  uint16_t col[2] = {pongSensorOf(0) == 0 ? C_ACCENT : C_AMBER, pongSensorOf(1) == 0 ? C_ACCENT : C_AMBER};
  frame.fillScreen(duState == DU_GO ? (uint16_t)0x0320 : C_BG);  // dark green on GO
  frame.setTextDatum(textdatum_t::middle_center);
  char b[32];
  frame.setFont(&fonts::Font4);
  for (int side = 0; side < 2; side++) {
    snprintf(b, sizeof(b), "%d", duScore[side]);
    frame.setTextColor(col[side]);
    frame.drawString(b, side == 0 ? W / 6 : W * 5 / 6, 22);
    // hand height bar at each side
    int x = side == 0 ? 8 : W - 16, t = 50, h = H - 70;
    frame.fillSmoothRoundRect(x, t, 8, h, 4, C_PANEL);
    if (there[side]) {
      float y = pongHand[pongSensorOf(side)];
      frame.fillSmoothRoundRect(x, t + (int)((1 - y) * (h - 8)), 8, 8, 4, col[side]);
    }
    frame.drawFastHLine(x - 3, t + (int)((1 - DUEL_UP) * (h - 8)) + 4, 14, C_LINE);
  }
  // the logo face above the text: blinks while waiting, green on GO, looks at the winner
  {
    int look = duState >= DU_RESULT ? (duWinner == 0 ? -4 : 4) : 0;
    bool blink = duState == DU_WAIT && (now / 400) % 3 == 0;
    uint16_t uc = duState == DU_GO ? (uint16_t)0x07E0 : duState >= DU_RESULT ? col[duWinner] : C_TEXT;
    if (!blink) drawFace(W / 2, H / 2 - 62, 2, uc, 255, look, 0);
  }
  const char *big = "", *small = "";
  switch (duState) {
    case DU_READY: big = "READY?"; small = "both hands high over the sensors"; break;
    case DU_WAIT: big = "WAIT ..."; small = "pull down on green"; break;
    case DU_GO: big = "GO!"; break;
    case DU_RESULT:
    case DU_OVER:
      snprintf(b, sizeof(b), "%s %s", duWinner == 0 ? "LEFT" : "RIGHT", duState == DU_OVER ? "WINS!" : "+1");
      big = b;
      break;
  }
  frame.setFont(&fonts::Font4);
  frame.setTextSize(duState == DU_GO ? 2 : 1);
  frame.setTextColor(duState >= DU_RESULT ? col[duWinner] : C_TEXT);
  frame.drawString(big, W / 2, H / 2 - 10);
  frame.setTextSize(1);
  frame.setFont(&fonts::Font2);
  frame.setTextColor(C_MUTED);
  char r[40];
  if (duState == DU_RESULT || duState == DU_OVER) {
    if (duFalse) snprintf(r, sizeof(r), "%s moved too early", duWinner == 0 ? "right" : "left");
    else snprintf(r, sizeof(r), "%u ms", (unsigned)duReact);
    small = r;
  }
  if (duState == DU_OVER) frame.drawString("press: new game  hold: back", W / 2, H / 2 + 44);
  frame.drawString(small, W / 2, H / 2 + 22);
  frame.setTextDatum(textdatum_t::top_left);
}

void duelLights(float (*px)[3]) {
  uint32_t now = millis();
  for (int side = 0; side < 2; side++) {
    int s = pongSensorOf(side);
    float c[3] = {0, 0, 0};
    float pc[3];
    if (s == 0) { pc[0] = 0.0f; pc[1] = 0.7f; pc[2] = 1.0f; } else { pc[0] = 1.0f; pc[1] = 0.55f; pc[2] = 0.1f; }
    float lvl = 0.05f;
    if (duState == DU_READY) { memcpy(c, pc, sizeof(c)); lvl = handThere(s, now) && pongHand[s] > DUEL_UP ? 0.5f : 0.08f; }
    else if (duState == DU_WAIT) { c[0] = 1.0f; c[1] = 0.3f; c[2] = 0.0f; lvl = 0.12f; }
    else if (duState == DU_GO) { c[1] = 1.0f; lvl = 1.0f; }
    else { memcpy(c, pc, sizeof(c)); lvl = duWinner == side ? 0.9f : 0.03f; }
    for (int i = 0; i < RING_LEDS; i++) {
      bool scoreLed = duState != DU_GO && duState != DU_WAIT && i < duScore[side] * 2;  // 2 LEDs per point
      for (int k = 0; k < 3; k++) px[side * RING_LEDS + i][k] = c[k] * (scoreLed ? fmaxf(lvl, 0.35f) : lvl);
    }
  }
}

// ---------- Ski (after SkiFree, Windows 1991) ----------
// The pitch hand steers (hand higher = right, middle = straight), the mod hand is the speed (closer = crouch = faster,
// no mod hand = slow). Trees and rocks throw you over, gates give 20 m, ramps make you jump (nothing hits you in the
// air). From 2000 m the yeti comes down the slope behind you ... and it always gets you in the end. Hands owned by the
// game (the theremin rests); the snow is filtered noise from the audio task, louder and brighter with the speed.
enum SkiState { SK_WAIT, SK_RUN, SK_CRASH, SK_EATEN };
enum SkiKind { SKI_TREE, SKI_ROCK, SKI_GATE, SKI_JUMP, SKI_SIGN };
struct SkiObj { float x, y; uint8_t kind; bool done; };
static SkiObj skObj[28];
static int skN = 0, skState = SK_WAIT, skBest = -1, skGates = 0;
static float skX, skSpeed, skDist, skSpawn, skYX, skYY;
static bool skYeti = false;
static uint32_t skLast = 0, skCrashAt = 0, skJumpUntil = 0, skPulseAt = 0, skFlash = 0;
const float SKI_YETI_AT = 2000, SKI_YETI_SPEED = 272;  // m, px/s (just faster than the fastest skier)

static void skiReset() {
  skN = 0;
  skState = SK_WAIT;
  skGates = 0;
  skDist = skSpawn = 0;
  skSpeed = 0;
  skX = frame.width() / 2;
  skYeti = false;
}

void skiStart() {
  gameBegin(GAME_SKI);
  skiReset();
  if (skBest < 0) {
    Preferences p;
    p.begin("games", true);
    skBest = p.getInt("ski", 0);
    p.end();
  }
  emit("OK ski: pitch hand steers, mod hand = speed; watch out after 2000 m");
}

void skiPress() {
  if (skState == SK_EATEN) skiReset();
  else if (skState == SK_WAIT) skState = SK_RUN;
}

static void skiDrawTree(int x, int y) {
  frame.fillTriangle(x, y - 14, x - 7, y, x + 7, y, 0x2C47);
  frame.fillTriangle(x, y - 19, x - 5, y - 8, x + 5, y - 8, 0x3D08);
  frame.fillRect(x - 1, y, 3, 4, 0x8A22);
}

static void skiDrawSkier(int x, int y, float steer, bool air, bool down) {
  if (air) frame.fillEllipse(x + 3, y + 10, 6, 2, 0xC618);           // shadow on the snow
  int lift = air ? -6 : 0, dx = (int)(steer * 4);
  if (down) {                                                         // crashed: lying in the snow
    frame.drawLine(x - 7, y + 4, x + 7, y + 2, 0x18E3);
    frame.fillCircle(x + 6, y, 2, 0xF206);
    frame.fillRect(x - 5, y - 1, 10, 3, 0x1AFE);
    return;
  }
  frame.drawLine(x - 4 + dx, y + 6 + lift, x + 4 + dx, y + 6 + lift - (int)(steer * 2), 0x18E3);  // skis
  frame.drawLine(x - 3 + dx, y + 7 + lift, x + 5 + dx, y + 7 + lift - (int)(steer * 2), 0x18E3);
  frame.fillRect(x - 2, y - 2 + lift, 5, 7, 0x1AFE);                  // jacket
  frame.fillCircle(x, y - 5 + lift, 2, 0xF206);                       // head with a red cap
}

static void skiDrawYeti(int x, int y, bool eating) {
  frame.fillEllipse(x, y, 9, 11, 0xDEFB);
  frame.drawEllipse(x, y, 9, 11, 0x7BEF);
  frame.fillCircle(x - 3, y - 4, 2, LOGO_ORANGE);  // the logo's eyes
  frame.fillCircle(x + 3, y - 4, 2, LOGO_ORANGE);
  frame.fillRect(x - 3, y, 7, eating ? 4 : 2, 0xA000);               // mouth
  int arm = (millis() / 150) % 2 ? -4 : 0;                           // waving arms
  frame.drawLine(x - 9, y - 2, x - 15, y - 9 + arm, 0x7BEF);
  frame.drawLine(x + 9, y - 2, x + 15, y - 9 - arm, 0x7BEF);
}

void drawSki() {
  const int W = frame.width(), H = frame.height(), sy = H * 32 / 100;  // the skier stays at this height
  uint32_t now = millis();
  float dt = skLast ? constrain((now - skLast) * 0.001f, 0.0f, 0.05f) : 0;
  skLast = now;
  bool steerHand = handThere(0, now), speedHand = handThere(1, now);
  float steer = steerHand ? constrain((pongHand[0] - 0.5f) * 2.4f, -1.0f, 1.0f) : 0;  // hand higher = right
  bool air = now < skJumpUntil;

  if (skState == SK_WAIT && steerHand) skState = SK_RUN;
  if (skState == SK_CRASH && now - skCrashAt > 900) skState = SK_RUN;
  if (skState == SK_RUN || (skState == SK_CRASH && skYeti)) {
    float target = skState == SK_CRASH ? 0 : speedHand ? 70 + 190 * (1.0f - pongHand[1]) : 25;
    skSpeed += (target - skSpeed) * fminf(1.0f, dt * 1.5f);
    if (skState == SK_RUN) skX = constrain(skX + steer * skSpeed * 0.8f * dt, 8.0f, W - 8.0f);
    float move = skSpeed * dt;
    skDist += move * 0.1f;  // 10 px = 1 m
    for (int i = 0; i < skN; i++) skObj[i].y -= move;
    while (skN && skObj[0].y < -24) memmove(skObj, skObj + 1, --skN * sizeof(SkiObj));
    skSpawn += move;
    float gap = fmaxf(16.0f, 42.0f - skDist * 0.008f);  // denser further down
    if (skSpawn > gap && skN < 28) {
      skSpawn = 0;
      uint32_t r = esp_random() % 100;
      uint8_t k = r < 58 ? SKI_TREE : r < 78 ? SKI_ROCK : r < 92 ? SKI_GATE : SKI_JUMP;
      skObj[skN++] = {(float)(12 + esp_random() % (W - 24)), (float)H + 20, k, false};
    }
    for (int i = 0; i < skN && skState == SK_RUN; i++) {
      SkiObj &o = skObj[i];
      float dx = o.x - skX, dy = o.y - sy;
      if (fabsf(dy) > 7) continue;
      if (o.kind == SKI_GATE && !o.done && fabsf(dx) < 13) {  // between the flags
        o.done = true;
        skGates++;
        skDist += 20;
        skFlash = now;
        static const uint8_t ARP[5] = {72, 76, 79, 84, 88};  // gates: a rising bell arpeggio
        gameNote(ARP[skGates % 5], 600);
      } else if (o.kind == SKI_JUMP && !o.done && fabsf(dx) < 9) {
        o.done = true;
        skJumpUntil = now + 900;
        pongBlip(660, 120);
      } else if (!air && (o.kind == SKI_TREE || o.kind == SKI_ROCK) && fabsf(dx) < (o.kind == SKI_TREE ? 6 : 5)) {
        skState = SK_CRASH;
        skCrashAt = now;
        pongBlip(120, 250);
      }
    }
    static int lastSign = 0;  // every 500 m a Turemin sign at the side of the slope
    if (skDist < 1) lastSign = 0;
    if ((int)skDist / 500 > lastSign && skN < 28) {
      lastSign = (int)skDist / 500;
      skObj[skN++] = {(float)(skX < W / 2 ? W - 30 : 30), (float)H + 24, SKI_SIGN, false};
      gameNote(96, 1500);  // every 500 m a bright bell
    }
    if (!skYeti && skDist >= SKI_YETI_AT) {  // here it comes
      skYeti = true;
      skYX = skX;
      skYY = -30;
    }
  }
  if (skYeti && skState != SK_EATEN) {
    skYY += (SKI_YETI_SPEED - skSpeed) * dt;
    skYX += constrain(skX - skYX, -120 * dt, 120 * dt);
    float d = sqrtf((skYX - skX) * (skYX - skX) + (skYY - sy) * (skYY - sy));
    if (now >= skPulseAt) {  // heartbeat, faster as it gets closer
      pongBlip(70, 60);
      skPulseAt = now + 150 + (uint32_t)constrain(d * 4, 0.0f, 900.0f);
    }
    if (d < 10) {
      skState = SK_EATEN;
      skSpeed = 0;
      pongBlip(55, 900);
      hsSubmit(GAME_SKI, (int)skDist);
      if ((int)skDist > skBest) {
        skBest = (int)skDist;
        nvsIntLater("games", "ski", skBest);  // when quiet (params.ino)
      }
    }
  }
  gameNoiseAmp = skState == SK_RUN ? 0.03f + skSpeed * (0.12f / 260) : 0;
  gameNoiseCoef = 0.02f + skSpeed * (0.25f / 260);

  // drawing: white snow
  frame.fillScreen(0xFFFF);
  for (int i = 0; i < skN; i++) {
    const SkiObj &o = skObj[i];
    int x = o.x, y = o.y;
    if (o.kind == SKI_TREE) skiDrawTree(x, y);
    else if (o.kind == SKI_ROCK) frame.fillSmoothRoundRect(x - 5, y - 3, 10, 6, 3, 0x8410);
    else if (o.kind == SKI_GATE) {
      uint16_t c = o.done ? 0x07E0 : 0xF800;
      frame.drawFastVLine(x - 12, y - 10, 12, 0x4208);
      frame.fillTriangle(x - 12, y - 10, x - 5, y - 8, x - 12, y - 6, c);
      frame.drawFastVLine(x + 12, y - 10, 12, 0x4208);
      frame.fillTriangle(x + 12, y - 10, x + 19, y - 8, x + 12, y - 6, o.done ? 0x07E0 : 0x001F);
    } else if (o.kind == SKI_SIGN) {  // post with a board: the logo face
      frame.fillRect(x - 1, y - 6, 3, 10, 0x8A22);
      frame.fillSmoothRoundRect(x - 21, y - 22, 42, 18, 3, 0x18E3);
      drawFace(x, y - 13, 1, 0xFFFF, 255, 0, 0);
    } else frame.fillSmoothRoundRect(x - 8, y - 2, 16, 5, 2, 0xA514);  // ramp
  }
  skiDrawSkier((int)skX, sy, steer, air, skState == SK_CRASH || skState == SK_EATEN);
  if (skYeti) skiDrawYeti((int)skYX, (int)skYY, skState == SK_EATEN);
  frame.setFont(&fonts::Font4);
  frame.setTextDatum(textdatum_t::top_left);
  frame.setTextColor(0x18E3);
  char b[32];
  snprintf(b, sizeof(b), "%d m", (int)skDist);
  frame.drawString(b, 6, 4);
  frame.setFont(&fonts::Font2);
  frame.setTextDatum(textdatum_t::top_right);
  frame.setTextColor(0x8410);
  snprintf(b, sizeof(b), "best %d m", max(skBest, 0));
  frame.drawString(b, W - 6, 6);
  frame.setTextDatum(textdatum_t::top_center);
  if (skState == SK_WAIT) {
    frame.setTextColor(0x18E3);
    frame.drawString("pitch hand: steer (higher = right)", W / 2, H / 2 + 10);
    frame.drawString("mod hand: speed (closer = faster)", W / 2, H / 2 + 28);
  }
  if (skYeti && skState != SK_EATEN && skYY < 0) {
    frame.setTextColor(0xF800);
    frame.drawString("something is coming ...", W / 2, 30);
  }
  if (skState == SK_EATEN) {
    frame.setFont(&fonts::Font4);
    frame.setTextColor(0xF800);
    frame.drawString("THE YETI GOT YOU", W / 2, H / 2 + 20);
    frame.setFont(&fonts::Font2);
    frame.setTextColor(0x18E3);
    snprintf(b, sizeof(b), "%d m, %d gates   press: again", (int)skDist, skGates);
    frame.drawString(b, W / 2, H / 2 + 48);
  }
  frame.setTextDatum(textdatum_t::top_left);
}

void skiLights(float (*px)[3]) {  // speed as lit LEDs in ice blue; the yeti: red blinking
  uint32_t now = millis();
  float sp = constrain(skSpeed / 260.0f, 0.0f, 1.0f);
  bool red = skYeti && skState != SK_EATEN ? (now / 200) % 2 : skState == SK_EATEN;
  float flash = skFlash && now - skFlash < 200 ? 1.0f - (now - skFlash) / 200.0f : 0;
  for (int i = 0; i < 2 * RING_LEDS; i++) {
    float on = (i % RING_LEDS) < sp * RING_LEDS ? 0.6f : 0.05f;
    px[i][0] = red ? 0.9f : 0.3f * on;
    px[i][1] = red ? 0.0f : 0.7f * on + flash * 0.6f;
    px[i][2] = red ? 0.0f : on;
  }
}

// ---------- Rocket (moon landing) ----------
// The pitch hand is the thrust (closer = more) and keeps playing: you hear how much you give. The mod hand turns the
// rocket (higher = to the right). Land on the pad gently and upright; every level the pad is smaller, the wind
// stronger. Three rockets; score = 100 per level x level + fuel left. Hands not owned: the theremin is the engine.
enum RkState { RK_WAIT, RK_FLY, RK_LANDED, RK_CRASHED, RK_OVER };
static int rkState = RK_WAIT, rkLevel = 1, rkLives = 3, rkScore = 0, rkBest = -1, rkPadL = 0, rkPadR = 0;
static float rkX, rkY, rkVX, rkVY, rkA, rkFuel, rkWind, rkThrust;
static int16_t rkGround[33];
static uint32_t rkLast = 0, rkAt = 0;
const int RK_SEGS = 32;
const float RK_SAFE_VY = 22, RK_SAFE_VX = 14, RK_SAFE_A = 0.26f;

static void rocketTerrain() {
  const int W = frame.width(), H = frame.height();
  float y = H * 0.75f;
  for (int i = 0; i <= RK_SEGS; i++) {
    y = constrain(y + (int)(esp_random() % 41) - 20, H * 0.55f, H - 10.0f);
    rkGround[i] = (int16_t)y;
  }
  int padW = max(2, 6 - rkLevel / 2);  // segments
  rkPadL = 2 + esp_random() % (RK_SEGS - padW - 4);
  rkPadR = rkPadL + padW;
  for (int i = rkPadL + 1; i <= rkPadR; i++) rkGround[i] = rkGround[rkPadL];
  (void)W;
}

static void rocketLaunch() {
  rkX = frame.width() / 2 + (int)(esp_random() % 60) - 30;
  rkY = 40;
  rkVX = (int)(esp_random() % 21) - 10;
  rkVY = 0;
  rkA = 0;
  rkFuel = 100;
  rkWind = ((esp_random() % 1000) / 1000.0f - 0.5f) * (rkLevel - 1) * 3.0f;
  rkState = RK_FLY;
}

void rocketStart() {
  gameBegin(GAME_ROCKET);
  rkLevel = 1;
  rkLives = 3;
  rkScore = 0;
  rocketTerrain();
  rkState = RK_WAIT;
  rkX = frame.width() / 2;
  rkY = 40;
  rkA = 0;
  rkFuel = 100;
  if (rkBest < 0) {
    Preferences p;
    p.begin("games", true);
    rkBest = p.getInt("rocket", 0);
    p.end();
  }
  emit("OK rocket: pitch hand = thrust (closer = more), mod hand turns; land softly on the pad");
}

void rocketPress() {
  if (rkState == RK_OVER) rocketStart();
  else if (rkState == RK_WAIT) rocketLaunch();
}

static float rocketGroundAt(float x) {
  const int W = frame.width();
  float f = constrain(x / W * RK_SEGS, 0.0f, (float)RK_SEGS - 0.001f);
  int i = (int)f;
  return rkGround[i] + (rkGround[i + 1] - rkGround[i]) * (f - i);
}

void drawRocket() {
  const int W = frame.width(), H = frame.height();
  uint32_t now = millis();
  float dt = rkLast ? constrain((now - rkLast) * 0.001f, 0.0f, 0.05f) : 0;
  rkLast = now;
  rkThrust = rkState == RK_FLY && handPresent && rkFuel > 0 ? constrain(1.0f - (float)handT, 0.0f, 1.0f) : 0;
  if (rkState == RK_WAIT && handPresent) rocketLaunch();
  if (rkState == RK_FLY) {
    if (oscS2Hand) {  // mod hand: the angle, hand higher = to the right
      float target = constrain(((float)s2Dist - 0.5f) * 2.4f, -1.2f, 1.2f);
      rkA += (target - rkA) * fminf(1.0f, dt * 6.0f);
    }
    float acc = rkThrust * 70.0f;
    rkVX += (sinf(rkA) * acc + rkWind) * dt;
    rkVY += (24.0f - cosf(rkA) * acc) * dt;
    rkFuel = fmaxf(0, rkFuel - rkThrust * 8.0f * dt);
    rkX += rkVX * dt;
    rkY += rkVY * dt;
    if (rkX < 6 || rkX > W - 6) { rkX = constrain(rkX, 6.0f, W - 6.0f); rkVX = -rkVX * 0.5f; }
    if (rkY < 8) { rkY = 8; rkVY = fmaxf(rkVY, 0); }
    if (rkY + 7 >= rocketGroundAt(rkX)) {  // touchdown
      int seg = (int)(rkX / W * RK_SEGS);
      bool onPad = seg >= rkPadL && seg < rkPadR;
      rkY = rocketGroundAt(rkX) - 7;
      if (onPad && rkVY < RK_SAFE_VY && fabsf(rkVX) < RK_SAFE_VX && fabsf(rkA) < RK_SAFE_A) {
        rkState = RK_LANDED;
        rkScore += 100 * rkLevel + (int)rkFuel;
        pongBlip(1320, 200);
      } else {
        rkState = RK_CRASHED;
        rkLives--;
        pongBlip(90, 600);
      }
      rkAt = now;
    }
  }
  if (rkState == RK_LANDED && now - rkAt > 2200) {
    rkLevel++;
    rocketTerrain();
    rocketLaunch();
  }
  if (rkState == RK_CRASHED && now - rkAt > 1800) {
    if (rkLives > 0) rocketLaunch();
    else {
      rkState = RK_OVER;
      hsSubmit(GAME_ROCKET, rkScore);
      if (rkScore > rkBest) {
        rkBest = rkScore;
        nvsIntLater("games", "rocket", rkBest);  // when quiet (params.ino)
      }
    }
  }

  // drawing: stars, ground, pad, rocket, flame
  frame.fillScreen(C_BG);
  for (int i = 0; i < 40; i++) frame.drawPixel((i * 97) % W, (i * 53) % (H / 2), C_MUTED);
  for (int i = 0; i < RK_SEGS; i++) {
    int x0 = i * W / RK_SEGS, x1 = (i + 1) * W / RK_SEGS;
    frame.fillTriangle(x0, rkGround[i], x1, rkGround[i + 1], x0, H, C_PANEL);
    frame.fillTriangle(x1, rkGround[i + 1], x1, H, x0, H, C_PANEL);
    frame.drawLine(x0, rkGround[i], x1, rkGround[i + 1], C_MUTED);
  }
  int px0 = rkPadL * W / RK_SEGS, px1 = rkPadR * W / RK_SEGS;
  frame.fillRect(px0, rkGround[rkPadL] - 1, px1 - px0, 3, C_OK);
  frame.drawFastVLine(px0 + 2, rkGround[rkPadL] - 24, 23, C_MUTED);  // flag with the logo at the pad
  frame.fillRect(px0 + 3, rkGround[rkPadL] - 24, 36, 14, C_TEXT);
  drawFace(px0 + 21, rkGround[rkPadL] - 17, 1, C_BG, 255, 0, 0);
  float s = sinf(rkA), c = cosf(rkA);
  auto rot = [&](float x, float y, int &ox, int &oy) { ox = (int)(rkX + x * c - y * s); oy = (int)(rkY + x * s + y * c); };
  int ax, ay, bx2, by2, cx2, cy2;
  if (rkState != RK_CRASHED && rkState != RK_OVER) {
    if (rkThrust > 0.02f) {  // flame, longer with more thrust, flickering
      float len = 6 + rkThrust * 14 + (esp_random() % 4);
      rot(-3, 6, ax, ay); rot(3, 6, bx2, by2); rot(0, 6 + len, cx2, cy2);
      frame.fillTriangle(ax, ay, bx2, by2, cx2, cy2, 0xFC60);
    }
    rot(0, -9, ax, ay); rot(-5, 6, bx2, by2); rot(5, 6, cx2, cy2);
    frame.fillTriangle(ax, ay, bx2, by2, cx2, cy2, C_TEXT);
    rot(-2, 2, ax, ay); rot(2, 2, bx2, by2);               // the logo's orange dots as windows
    frame.fillCircle(ax, ay, 1, LOGO_ORANGE);
    frame.fillCircle(bx2, by2, 1, LOGO_ORANGE);
    rot(-5, 6, ax, ay); rot(-7, 9, bx2, by2);
    frame.drawLine(ax, ay, bx2, by2, C_TEXT);
    rot(5, 6, ax, ay); rot(7, 9, bx2, by2);
    frame.drawLine(ax, ay, bx2, by2, C_TEXT);
  } else if (now - rkAt < 1200) {  // explosion
    float r = (now - rkAt) * 0.03f;
    for (int i = 0; i < 10; i++) {
      float a = i * 0.628f;
      frame.drawLine((int)(rkX + cosf(a) * r * 0.4f), (int)(rkY + sinf(a) * r * 0.4f), (int)(rkX + cosf(a) * r),
                     (int)(rkY + sinf(a) * r), i % 2 ? 0xFC60 : 0xF206);
    }
  }
  // HUD: fuel, speed (green when safe), level, rockets left
  frame.fillSmoothRoundRect(6, 6, 60, 6, 3, C_PANEL);
  frame.fillSmoothRoundRect(6, 6, max(6, (int)(60 * rkFuel / 100)), 6, 3, rkFuel > 25 ? C_ACCENT : 0xF206);
  frame.setFont(&fonts::Font2);
  frame.setTextDatum(textdatum_t::top_left);
  char b[48];
  bool safe = rkVY < RK_SAFE_VY && fabsf(rkVX) < RK_SAFE_VX && fabsf(rkA) < RK_SAFE_A;
  frame.setTextColor(safe ? C_OK : C_AMBER);
  snprintf(b, sizeof(b), "v %d / %d", (int)rkVX, (int)rkVY);
  frame.drawString(b, 6, 16);
  frame.setTextColor(C_MUTED);
  frame.setTextDatum(textdatum_t::top_right);
  snprintf(b, sizeof(b), "L%d  %d  ships %d", rkLevel, rkScore, max(rkLives, 0));
  frame.drawString(b, W - 6, 6);
  frame.setTextDatum(textdatum_t::top_center);
  if (rkState == RK_OVER || rkState == RK_LANDED)  // (not while waiting: the rocket hovers there)
    drawFace(W / 2, H / 3 - 28, 2, rkState == RK_LANDED ? C_OK : C_TEXT, 255, 0, 0);
  if (rkState == RK_WAIT) {
    frame.setTextColor(C_TEXT);
    frame.drawString("pitch hand = thrust (closer = more)", W / 2, H / 3);
    frame.drawString("mod hand = turn", W / 2, H / 3 + 18);
  }
  if (rkState == RK_LANDED) {
    frame.setTextColor(C_OK);
    frame.drawString("THE EAGLE HAS LANDED", W / 2, H / 3);
  }
  if (rkState == RK_OVER) {
    frame.setFont(&fonts::Font4);
    frame.setTextColor(0xF206);
    frame.drawString("GAME OVER", W / 2, H / 3 - 10);
    frame.setFont(&fonts::Font2);
    frame.setTextColor(C_MUTED);
    snprintf(b, sizeof(b), "%d points, best %d   press: again", (int)min(rkScore, 99999), (int)min(max(rkBest, 0), 99999));
    frame.drawString(b, W / 2, H / 3 + 18);
  }
  frame.setTextDatum(textdatum_t::top_left);
}

void rocketLights(float (*px)[3]) {  // pitch ring: the flame (orange to yellow); mod ring: fuel; red on a crash
  uint32_t now = millis();
  bool crash = rkState == RK_CRASHED && now - rkAt < 800, landed = rkState == RK_LANDED;
  int pitchRing = params[P_SWAPSENS] > 0.5f ? 1 : 0;
  for (int i = 0; i < RING_LEDS; i++) {
    float *f = px[pitchRing * RING_LEDS + i], *u = px[(1 - pitchRing) * RING_LEDS + i];
    float flick = rkThrust * (0.7f + 0.3f * ((esp_random() % 100) / 100.0f));
    f[0] = crash ? 1.0f : landed ? 0.0f : flick;
    f[1] = crash ? 0.0f : landed ? 0.8f : flick * (0.3f + 0.4f * rkThrust);
    f[2] = 0;
    float on = i < rkFuel / 100.0f * RING_LEDS ? 0.5f : 0.04f;
    u[0] = crash ? 1.0f : 0;
    u[1] = crash ? 0 : landed ? 0.8f : on * 0.6f;
    u[2] = crash ? 0 : on;
  }
}
