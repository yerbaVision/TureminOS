// Standby (#13): after `standby` minutes without a hand, sound or input the Turemin falls asleep. The display dims
// to 10 %, the rings fade out, the logo face sleeps with closed eyes and breathes, Zzz rise. Now and then it leaves a
// poop on the screen; the right knob (knob 4) wipes one away per click. A hand, the menu knob or any other knob wakes it.

const int POOP_MAX = 8;
struct Poop { int16_t x, y; };
static Poop poops[POOP_MAX];
static int poopCount = 0;
static uint32_t standbyStartMs = 0, nextPoopMs = 0, poopGoneMs = 0, thanksUntil = 0;
static int16_t poopGoneX = 0, poopGoneY = 0;

static bool standbyBusy() {
  return gameId || webGameId || tutStep >= 0 || otaActive || handsStreaming() || calSensor >= 0 || qrPage >= 0 ||
         (menuOpen && menuEdit);
}

void standbyEnter() {
  if (standbyOn) return;
  menuOpen = false;
  presetBrowse = false;
  pedalView = false;
  standbyStartMs = millis();
  nextPoopMs = standbyStartMs + 20000;  // the first one after 20 s, then every 45-75 s
  standbyOn = true;
  emit("STANDBY on");
}

void standbyWake(const char *why) {
  if (!standbyOn) return;
  standbyOn = false;
  menuLastInput = millis();
  emitf("STANDBY off (%s)", why);
  personaWake();
}

void standbyTick() {
  flashQuiet();  // keeps quietSince current (hand, test note, output level); first: it may set it to a later millis()
  uint32_t now = millis();
  int minutes = (int)params[P_STANDBY];
  if (standbyOn) {
    static uint32_t handSince = 0;  // a hand for 0.3 s wakes it (single ghost readings did)
    if (!(handPresent || oscS2Hand)) handSince = 0;
    else if (!handSince) handSince = now | 1;
    if (handSince && now - handSince > 300) { handSince = 0; standbyWake("hand"); }
    else if (minutes <= 0 || standbyBusy()) standbyWake("busy");
    else if ((int32_t)(now - nextPoopMs) >= 0) {
      nextPoopMs = now + 45000 + esp_random() % 30000;
      if (poopCount < POOP_MAX) {
        int w = frame.width(), h = frame.height();
        for (int tries = 0; tries < 30; tries++) {  // free spot: not on the face, not on the hint line, not on another
          int x = 22 + esp_random() % (w - 44), y = 50 + esp_random() % (h - 90);
          bool ok = abs(x - w / 2) > 80 || abs(y - (h / 2 - 10)) > 45;
          for (int i = 0; i < poopCount && ok; i++) ok = abs(poops[i].x - x) > 34 || abs(poops[i].y - y) > 30;
          if (ok) { poops[poopCount++] = {(int16_t)x, (int16_t)y}; break; }
        }
      }
    }
    return;
  }
  if (minutes <= 0 || standbyBusy() || handPresent || oscS2Hand) return;
  uint32_t last = (int32_t)(menuLastInput - quietSince) > 0 ? menuLastInput : quietSince;
  if ((int32_t)(now - last) > (int32_t)(minutes * 60000L)) standbyEnter();  // signed: a "last" just after now is not 49 days ago
}

// Turning (menu knob or the right knob): half a turn (10 clicks) wipes one poop, the newest first; the one being
// wiped shrinks as you turn. When all are gone, the next turn wakes the Turemin.
const int WIPE_CLICKS = 10;
static int wipeClicks = 0;
void standbyTurn(int clicks, const char *who) {
  if (!poopCount) {
    if (millis() > thanksUntil) standbyWake(who);  // let "thank you" be read first
    return;
  }
  wipeClicks += abs(clicks);
  if (wipeClicks < WIPE_CLICKS) return;
  wipeClicks = 0;
  poopCount--;
  poopGoneX = poops[poopCount].x;
  poopGoneY = poops[poopCount].y;
  poopGoneMs = millis() | 1;
  uiTick(1);
  if (!poopCount) thanksUntil = millis() + 2500;
}

static void drawPoop(int x, int y, float size) {
  const uint16_t BROWN = 0x8A22, LIGHT = 0xB325;
  auto e = [&](int dx, int dy, int rx, int ry, uint16_t c) {
    frame.fillEllipse(x + dx * size, y + dy * size, rx * size, ry * size, c);
  };
  e(0, 0, 14, 5, BROWN);
  e(0, -6, 10, 4, BROWN);
  e(0, -11, 6, 3, BROWN);
  frame.fillTriangle(x - 2 * size, y - 12 * size, x + 2 * size, y - 12 * size, x + 4 * size, y - 18 * size, BROWN);
  e(-5, -1, 4, 1, LIGHT);
  e(-3, -7, 3, 1, LIGHT);
}

void drawStandby() {
  uint32_t now = millis();
  int w = frame.width(), h = frame.height(), cx = w / 2, cy = h / 2 - 10;
  frame.fillScreen(C_BG);
  float t = (now - standbyStartMs) * 0.001f;
  // breathing: slow, like a sleeping animal (5 s)
  float breath = 0.5f + 0.5f * sinf(t * 2 * PI_F / 5.0f);
  faceClosed = true;
  drawFace(cx, cy + (int)(breath * 3), 4, C_TEXT, 110 + (int)(breath * 110), 0, 0);
  faceClosed = false;
  // Zzz: three letters rise from the right of the face and fade
  frame.setTextDatum(textdatum_t::middle_center);
  for (int i = 0; i < 3; i++) {
    float p = fmodf(t / 3.6f + i / 3.0f, 1.0f);
    int a = (int)(255 * (p < 0.2f ? p / 0.2f : 1 - (p - 0.2f) / 0.8f));
    frame.setFont(i == 1 ? &fonts::FreeSansBold12pt7b : &fonts::FreeSansBold9pt7b);
    frame.setTextColor(blend565(C_BG, C_MUTED, a));
    frame.drawString("z", cx + 70 + (int)(p * 34) + (int)(6 * sinf(p * 9)), cy - 30 - (int)(p * 60));
  }
  for (int i = 0; i < poopCount; i++) {
    drawPoop(poops[i].x, poops[i].y, i == poopCount - 1 ? 1.0f - 0.6f * wipeClicks / WIPE_CLICKS : 1.0f);  // being wiped
    for (int k = 0; k < 2; k++) {  // smell: two little waves above it
      int sx = poops[i].x - 6 + k * 12;
      for (int yy = 0; yy < 14; yy++) {
        int xx = sx + (int)(2.5f * sinf(yy * 0.6f + t * 3 + k * 2));
        frame.drawPixel(xx, poops[i].y - 22 - yy, blend565(C_BG, 0x8EAB, 150 - yy * 8));
      }
    }
  }
  if (poopGoneMs && now - poopGoneMs < 500) {  // the wiped one shrinks with a sparkle
    float k = 1 - (now - poopGoneMs) / 500.0f;
    drawPoop(poopGoneX, poopGoneY, k);
    int r = (int)(18 * (1 - k)) + 4;
    for (int i = 0; i < 4; i++) {
      float ang = i * PI_F / 2 + (1 - k) * 2;
      frame.drawLine(poopGoneX, poopGoneY - 8, poopGoneX + (int)(r * cosf(ang)), poopGoneY - 8 + (int)(r * sinf(ang)), C_ACCENT);
    }
  }
  frame.setFont(&fonts::Font2);
  frame.setTextColor(C_MUTED);
  const char *hint = now < thanksUntil ? "Thank you. So clean!" : poopCount ? "Turn a knob to clean up"
                                                                            : "Zzz... wave a hand to wake me";
  frame.drawString(hint, cx, h - 16);
  frame.setTextDatum(textdatum_t::top_left);
}

// "standby": state | "standby on|off|poop" (test)
void standbyCommand(const char *a) {
  if (a && !strcmp(a, "on")) standbyEnter();
  else if (a && !strcmp(a, "off")) standbyWake("command");
  else if (a && !strcmp(a, "poop")) nextPoopMs = millis();  // the next one now
  emitf("STANDBY %s after %d min, poops %d", standbyOn ? "on" : "off", (int)params[P_STANDBY], poopCount);
}
