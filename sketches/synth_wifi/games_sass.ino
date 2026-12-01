// Three sarcastic games in the spirit of Undertale: talking characters, a dialogue box that types itself (with a blip
// per letter), and rules that are not quite fair.
// - Tick: a metronome that is easily offended. Mod hand down = a beat; the pitch hand moves your heart in the box to
//   dodge the notes Tick throws. Win by keeping time (Tick breaks) or by doing nothing at all when it asks (spared).
// - Do Not Touch: the Turemin itself does not want to be played. Calm it with the four knobs (Compliment, Apologise,
//   Bribe, Ignore) until it plays a song on its own.
// - Form 27b: a clerk. Queue, name by hand height (letters in the order the clerk likes them), age, stamp (hold both
//   hands still). Approved in the end, eventually.
// All own both hands (gameOwnsHands); knobs and the menu knob come here via gameKnob / gameTurn.
// The file name keeps it behind games.ino (drawFace, blend565) and display.ino (frame).

// ---------- shared: the dialogue box ----------
static const char *sayWho = "", *sayText = "";
static uint32_t saySince = 0;
static int sayShown = 0, sayVoice = 600;

static void say(const char *who, const char *text, int voiceHz) {
  sayWho = who;
  sayText = text;
  saySince = millis();
  sayShown = 0;
  sayVoice = voiceHz;
}

static bool sayDone() {
  return (int)((millis() - saySince) / 28) >= (int)strlen(sayText);
}

// typed and read: the line stays at least 1.5 s + 40 ms per letter (max 5 s) after the last letter before the next event
static bool sayRead() {
  int len = strlen(sayText);
  return (int32_t)(millis() - saySince) >= len * 28 + min(5000, 1500 + len * 40);
}

// Box at the bottom, the text types itself (one letter per 28 ms, a short blip every second letter)
static void drawSay() {
  const int W = frame.width(), H = frame.height(), bx = 6, by = H - 74, bw = W - 12, bh = 70;
  if (!sayText[0]) return;
  frame.fillRect(bx, by, bw, bh, 0x0000);
  frame.drawRect(bx, by, bw, bh, 0xFFFF);
  frame.drawRect(bx + 1, by + 1, bw - 2, bh - 2, 0xFFFF);
  int n = min((int)strlen(sayText), (int)((millis() - saySince) / 28));
  if (n > sayShown) {
    if (sayText[n - 1] != ' ' && (n & 1)) pongBlip(sayVoice + (esp_random() % 60), 14);
    sayShown = n;
  }
  frame.setFont(&fonts::Font2);
  frame.setTextDatum(textdatum_t::top_left);
  frame.setTextColor(0xFFFF);
  int x = bx + 10, y = by + 6;
  if (sayWho[0]) {
    frame.setTextColor(LOGO_ORANGE);
    frame.drawString(sayWho, x, y);
    frame.setTextColor(0xFFFF);
    y += 16;
  }
  // word wrap inside the box, only the letters typed so far
  char buf[200], line[100] = "", trial[100];
  int m = min(n, 199);
  memcpy(buf, sayText, m);
  buf[m] = 0;
  const char *p = buf;
  while (*p) {
    const char *sp = strchr(p, ' ');
    int wl = sp ? sp - p : strlen(p);
    bool full = snprintf(trial, sizeof(trial), "%s%s%.*s", line, line[0] ? " " : "", wl, p) >= (int)sizeof(trial);  // too long = new line
    if (line[0] && (full || frame.textWidth(trial) > bw - 20)) {
      frame.drawString(line, x, y);
      y += 16;
      snprintf(line, sizeof(line), "%.*s", wl, p);
    } else strlcpy(line, trial, sizeof(line));
    p += wl;
    while (*p == ' ') p++;
  }
  if (line[0]) frame.drawString(line, x, y);
}

static bool newReading(int sensor, uint32_t &seenLast) {
  if (pongSeen[sensor] == seenLast) return false;
  seenLast = pongSeen[sensor];
  return true;
}

// ================= Tick, the offended metronome =================
enum TickState { TK_INTRO, TK_PRACTICE, TK_PLAY, TK_ASK, TK_DEAD, TK_BROKEN, TK_SPARED };
static int tkState, tkPhase, tkHp, tkTickHp, tkCombo, tkLastBeat, tkIntro, tkSilentBeats, tkGood, tkNoModBeats, tkScore;
static float tkBpm, tkHeart;
static uint32_t tkBeat0, tkHurtAt, tkJudgeAt, tkSeen1, tkLieMs;
static bool tkArmed;
static char tkJudge[24], tkLine[96];
struct TkNote { float x, y, vy; bool on; };
static TkNote tkNotes[10];

static const char *TK_INTRO_LINES[] = {
  "I am Tick. I keep time. You... will try.",
  "Hold your MOD hand high. On every click: bring it DOWN to the sensor, then up again. Like hitting a drum.",
  "Your PITCH hand moves the red heart in the box. Later I throw notes. Dodge them. Practice first. Eight clicks.",
};
static const char *TK_PHASE_LINES[] = {
  "Let's begin. 90 BPM. Even you can do 90.",
  "Faster. Because I can.",
  "Watch my pendulum. Trust me.",
  "I have feelings too. They are called 140 BPM.",
  "...or you could just... stop. Put your hands away. I won't tell.",
};
static const char *TK_OFF_LINES[] = {
  "Impressively consistent. Consistently wrong.",
  "Was that a beat or a sneeze?",
  "I'm a metronome. You had ONE job.",
  "Bold choice. Wrong, but bold.",
};

void tickStart() {
  gameBegin(GAME_TICK);
  tkState = TK_INTRO;
  tkIntro = 0;
  tkPhase = 0;
  tkHp = 5;
  tkTickHp = 100;
  tkCombo = 0;
  tkScore = 0;
  tkBpm = 90;
  tkLastBeat = -1;
  tkHeart = 0.5f;
  tkArmed = true;
  tkJudge[0] = 0;
  tkLieMs = 0;
  for (auto &n : tkNotes) n.on = false;
  say("TICK", TK_INTRO_LINES[0], 520);
  emit("OK tick: lower the mod hand on every click, the pitch hand dodges");
}

static void tickPhase(int ph, uint32_t now) {
  tkPhase = ph;
  tkBpm = ph == 0 ? 90 : ph == 1 ? 110 : ph == 2 ? 110 : ph == 3 ? 140 : 100;
  tkLieMs = ph == 2 ? 60000 / (int)tkBpm / 2 : 0;  // the pendulum lies by half a beat; the click does not
  tkBeat0 = now;
  tkLastBeat = -1;
  tkSilentBeats = 0;
  say("TICK", TK_PHASE_LINES[min(ph, 4)], 520);
  if (ph == 4) tkState = TK_ASK;
}

void tickPress() {
  if (tkState == TK_INTRO) {
    if (!sayDone()) { saySince = 0; return; }  // show the whole line first
    if (++tkIntro < 3) say("TICK", TK_INTRO_LINES[tkIntro], 520);
    else {  // practice round: eight clicks, no notes
      tkState = TK_PRACTICE;
      tkBpm = 80;
      tkBeat0 = millis();
      tkLastBeat = -1;
      tkGood = 0;
      say("TICK", "Practice. Watch the arrow. DOWN on the click.", 520);
    }
  } else if (tkState == TK_DEAD || tkState == TK_BROKEN || tkState == TK_SPARED) tickStart();
}

void drawTick() {
  const int W = frame.width();
  uint32_t now = millis();
  static uint32_t last = 0;
  float dt = last ? constrain((now - last) * 0.001f, 0.0f, 0.05f) : 0;
  last = now;
  const int boxX = W / 2 - 70, boxY = 80, boxW = 140, boxH = 66;
  bool practice = tkState == TK_PRACTICE;
  bool playing = tkState == TK_PLAY || tkState == TK_ASK || practice;
  // the intro goes on by itself: 2.5 s after a line is fully typed
  if (tkState == TK_INTRO && sayDone() && now - saySince > strlen(sayText) * 28 + 2500) tickPress();
  float beatMs = 60000.0f / tkBpm;

  if (now - pongSeen[0] < 300) tkHeart += (pongHand[0] - tkHeart) * fminf(1.0f, dt * 10);
  if (playing) {
    int beat = (int)((now - tkBeat0) / beatMs);
    if (beat != tkLastBeat) {  // the click, and new notes from the top of the box
      tkLastBeat = beat;
      pongBlip(beat % 4 == 0 ? 2000 : 1400, 12);
      int spawn = practice ? 0 : tkPhase >= 3 ? 2 : 1;
      for (auto &n : tkNotes)
        if (!n.on && spawn-- > 0) n = {boxX + 8 + (float)(esp_random() % (boxW - 16)), (float)boxY + 4, 38 + tkPhase * 14.0f, true};
      bool handsAway = now - pongSeen[0] > 600 && now - pongSeen[1] > 600;
      tkSilentBeats = handsAway ? tkSilentBeats + 1 : 0;
      if (tkState == TK_ASK && tkSilentBeats >= 6) {  // spared: no hands for six beats
        tkState = TK_SPARED;
        tkScore += 1500;  // mercy pays
        hsSubmit(GAME_TICK, tkScore);
        say("TICK", "...silence. My greatest enemy. And yet... it's nice. Thank you. Go. Before I start counting again.", 520);
      }
      if (beat > 0 && beat % 16 == 0 && tkState == TK_PLAY) tickPhase(tkPhase + 1, now);
      tkNoModBeats = now - pongSeen[1] > 1500 ? tkNoModBeats + 1 : 0;
      if (tkNoModBeats == 6 && sayDone())
        say("TICK", "Your OTHER hand. The one over the other sensor. Hello? Down on the click!", 520);
      if (practice && beat >= 8) {  // practice over
        tkState = TK_PLAY;
        tickPhase(0, now);
        static char line[96];
        snprintf(line, sizeof(line), "%d of 8. %s Now for real: 90 BPM. Dodge my notes.", tkGood,
                 tkGood >= 6 ? "Suspiciously good." : tkGood >= 3 ? "Adequate. Barely." : "Did you even try?");
        say("TICK", line, 520);
      }
    }
    // a beat: the mod hand comes down (high -> low); judged against the nearest click, minus ~40 ms sensor delay
    if (newReading(1, tkSeen1)) {
      float h = pongHand[1];
      if (h > 0.45f) tkArmed = true;
      else if (h < 0.3f && tkArmed) {
        tkArmed = false;
        float t = (float)(pongSeen[1] - tkBeat0) - 40.0f;
        float err = t - roundf(t / beatMs) * beatMs;
        int e = (int)fabsf(err);
        if (e < 90) { strcpy(tkJudge, "PERFECT"); if (!practice) { tkTickHp -= 4; tkScore += 100 + 10 * tkCombo; } tkCombo++; tkGood++; }
        else if (e < 170) { strcpy(tkJudge, "OK"); if (!practice) { tkTickHp -= 2; tkScore += 50 + 5 * tkCombo; } tkCombo++; tkGood++; }
        else {
          snprintf(tkJudge, sizeof(tkJudge), "%d ms %s", e, err > 0 ? "LATE" : "EARLY");
          tkCombo = 0;
          if (!practice && sayDone() && (esp_random() % 3) == 0) {
            snprintf(tkLine, sizeof(tkLine), "%d ms %s. %s", e, err > 0 ? "late" : "early", TK_OFF_LINES[esp_random() % 4]);
            say("TICK", tkLine, 520);
          }
        }
        if (tkCombo == 8 && sayDone()) say("TICK", "Okay, show-off. Eight in a row. I'm not impressed. I'm a little impressed.", 520);
        tkJudgeAt = now;
        if (tkTickHp <= 0) {
          tkState = TK_BROKEN;
          tkScore += 1000;
          hsSubmit(GAME_TICK, tkScore);
          say("TICK", "You... kept time. Without me. I'm... unnecessary now. *tick*... *tick*......", 420);
        }
      }
    }
    // notes fall; a hit costs one heart
    float hx = boxX + 6 + tkHeart * (boxW - 12), hy = boxY + boxH - 10;
    for (auto &n : tkNotes) {
      if (!n.on) continue;
      n.y += n.vy * dt;
      if (n.y > boxY + boxH) { n.on = false; continue; }
      if (fabsf(n.x - hx) < 7 && fabsf(n.y - hy) < 7 && now - tkHurtAt > 1000) {
        n.on = false;
        tkHurtAt = now;
        pongBlip(160, 160);
        if (--tkHp <= 0) {
          tkState = TK_DEAD;
          hsSubmit(GAME_TICK, tkScore);
          say("TICK", "You died. Out of rhythm. As usual. Press to try again. I'll wait. I always wait. It's literally all I do.", 520);
        }
      }
    }
  }

  // drawing: Tick (a metronome with the logo eyes), the pendulum, the box with the heart
  frame.fillScreen(0x0000);
  int tx = W / 2, ty = 10;
  frame.fillTriangle(tx, ty, tx - 26, ty + 66, tx + 26, ty + 66, 0x4208);
  frame.drawTriangle(tx, ty, tx - 26, ty + 66, tx + 26, ty + 66, 0xFFFF);
  bool broken = tkState == TK_BROKEN, mad = tkCombo == 0 && now - tkJudgeAt < 600 && tkJudge[0] && tkJudge[0] != 'P' && tkJudge[0] != 'O';
  float sw = 0;
  if (playing && !broken) {
    float ph = fmodf((now - tkBeat0 + tkLieMs) / beatMs, 2.0f);
    sw = sinf(ph * PI_F) * 0.6f;
  }
  if (broken) sw = 1.2f;
  frame.drawWideLine(tx, ty + 62, tx + sinf(sw) * 54, ty + 62 - cosf(sw) * 54, 2, 0xC618);
  // the face on a plate in front of the pendulum
  frame.fillRoundRect(tx - 17, ty + 32, 34, 24, 4, 0x2104);
  frame.fillSmoothCircle(tx - 8, ty + 39, 3, LOGO_ORANGE);
  frame.fillSmoothCircle(tx + 8, ty + 39, 3, LOGO_ORANGE);
  if (mad) frame.drawArc(tx, ty + 56, 7, 5, 200, 340, 0xFFFF);     // frown
  else frame.drawArc(tx, ty + 44, 7, 5, 20, 160, 0xFFFF);          // the U
  frame.drawRect(boxX, boxY, boxW, boxH, 0xFFFF);
  frame.drawRect(boxX - 1, boxY - 1, boxW + 2, boxH + 2, 0xFFFF);
  if (playing) {
    for (auto &n : tkNotes)
      if (n.on) {
        frame.fillSmoothCircle((int)n.x, (int)n.y, 3, 0xFFFF);
        frame.drawFastVLine((int)n.x + 3, (int)n.y - 9, 9, 0xFFFF);
      }
    float hx = boxX + 6 + tkHeart * (boxW - 12), hy = boxY + boxH - 10;
    bool blinkHurt = now - tkHurtAt < 1000 && (now / 100) % 2;
    if (!blinkHurt) {  // the heart
      frame.fillSmoothCircle((int)hx - 3, (int)hy - 2, 4, 0xF800);
      frame.fillSmoothCircle((int)hx + 3, (int)hy - 2, 4, 0xF800);
      frame.fillTriangle((int)hx - 7, (int)hy, (int)hx + 7, (int)hy, (int)hx, (int)hy + 7, 0xF800);
    }
  }
  if (playing) {  // the cue: an arrow on the mod hand's side that flashes on every click
    float ph = fmodf((now - tkBeat0) / beatMs, 1.0f);
    bool modRight = pongSensorOf(1) == 1;
    int ax = modRight ? W - 34 : 34, ay = boxY + 20;
    uint16_t c = ph < 0.2f ? 0x07E0 : 0x4208;
    frame.fillTriangle(ax - 14, ay, ax + 14, ay, ax, ay + 22, c);
    frame.fillRect(ax - 5, ay - 18, 10, 18, c);
    frame.setFont(&fonts::Font0);
    frame.setTextDatum(textdatum_t::top_center);
    frame.setTextColor(0xC618);
    frame.drawString("MOD HAND", ax, ay + 28);
    frame.drawString("DOWN", ax, ay + 38);
    frame.drawString("ON CLICK", ax, ay + 48);
    frame.drawString("pitch hand moves the heart", boxX + boxW / 2, boxY + boxH + 3);
  }
  frame.setFont(&fonts::Font2);
  frame.setTextDatum(textdatum_t::top_left);
  frame.setTextColor(0xFFFF);
  char b[40];
  snprintf(b, sizeof(b), "HP %d/5", max(0, tkHp));
  frame.drawString(b, 8, 6);
  snprintf(b, sizeof(b), practice ? "PRACTICE %d/8" : "%d BPM", practice ? max(0, tkLastBeat) : (int)tkBpm);
  frame.drawString(b, 8, 24);
  frame.setTextDatum(textdatum_t::top_right);
  snprintf(b, sizeof(b), "TICK %d%%", max(0, tkTickHp));
  frame.drawString(b, W - 8, 6);
  if (tkJudge[0] && now - tkJudgeAt < 700) {
    frame.setTextColor(tkJudge[0] == 'P' ? 0x07E0 : tkJudge[0] == 'O' ? 0xFFE0 : 0xF800);
    frame.drawString(tkJudge, W - 8, 24);
  }
  frame.setTextDatum(textdatum_t::top_left);
  drawSay();
}

void tickLights(float (*px)[3]) {
  uint32_t now = millis();
  float beatMs = 60000.0f / tkBpm, ph = fmodf((now - tkBeat0) / beatMs, 1.0f);
  float flash = (tkState == TK_PLAY || tkState == TK_ASK || tkState == TK_PRACTICE) ? fmaxf(0, 1.0f - ph * 4) : 0;
  bool hurt = now - tkHurtAt < 300;
  for (int i = 0; i < 2 * RING_LEDS; i++) {
    px[i][0] = hurt ? 1.0f : 0.6f * flash + 0.02f;
    px[i][1] = hurt ? 0 : 0.35f * flash;
    px[i][2] = hurt ? 0 : 0.05f * flash;
  }
}

// ================= Do Not Touch =================
enum TouchState { TO_PLAY, TO_SULK, TO_ERROR, TO_SONG, TO_DONE };
static int toState, toCompliments, toBribes;
static float toAnnoy, toTrust;
static uint32_t toAt, toIgnoreAt, toNextError, toNoteAt, toSeen0, toStart;
static int toSongIdx;
static const char *TO_ACTS[4] = {"COMPLIMENT", "APOLOGISE", "BRIBE", "IGNORE"};
static int toSel = 0;

void touchStart() {
  gameBegin(GAME_TOUCH);
  toState = TO_PLAY;
  toAnnoy = 20;
  toTrust = 0;
  toCompliments = toBribes = 0;
  toIgnoreAt = 0;
  toStart = millis();
  toNextError = millis() + 20000 + esp_random() % 15000;
  say("TUREMIN", "Oh. You again. Please don't touch me. I'm an instrument, not a petting zoo.", 760);
  emit("OK do not touch: knobs 1-4 = compliment, apologise, bribe, ignore");
}

static void touchAct(int a) {
  if (toState != TO_PLAY) return;
  uint32_t now = millis();
  toSel = a;
  if (a == 0) {
    toCompliments++;
    if (toCompliments <= 2) { toTrust += 15; say("TUREMIN", toCompliments == 1 ? "...thanks. I guess. Nobody ever compliments the instrument." : "Twice? Stop it. (don't stop)", 760); }
    else { toTrust -= 10; say("TUREMIN", "You said that already. Suspicious. Very suspicious.", 760); }
  } else if (a == 1) {
    if (toAnnoy > 50) { toAnnoy -= 40; toTrust += 10; say("TUREMIN", "Apology accepted. Provisionally. Pending review.", 760); }
    else { toTrust -= 5; say("TUREMIN", "Apologise? For what? What did you do? Now I'm worried.", 760); }
  } else if (a == 2) {
    toBribes++;
    if (toBribes == 1) { toTrust += 20; say("TUREMIN", "With what? You have no money. ...is that a pizza? Fine. I'm listening.", 760); }
    else { toTrust -= 10; say("TUREMIN", "The pizza was a lie. I know that now. I trusted you.", 760); }
  } else {
    toIgnoreAt = now;
    say("TUREMIN", "...", 760);
  }
  toTrust = constrain(toTrust, 0.0f, 100.0f);
  toAnnoy = constrain(toAnnoy, 0.0f, 100.0f);
}

void touchPress() {
  if (toState == TO_DONE) touchStart();
  else touchAct(toSel);
}

static const uint8_t TOUCH_MELODY[] = {64, 64, 65, 67, 67, 65, 64, 62, 60, 60, 62, 64, 64, 62, 62};

void drawTouch() {
  const int W = frame.width();
  uint32_t now = millis();
  static uint32_t last = 0;
  float dt = last ? constrain((now - last) * 0.001f, 0.0f, 0.05f) : 0;
  last = now;
  bool hand = now - pongSeen[0] < 300 || now - pongSeen[1] < 300;
  float near = hand ? 1.0f - fminf(pongHand[0], pongHand[1]) : 0;  // 1 = very close

  if (toState == TO_PLAY) {
    if (hand) toAnnoy += (near > 0.6f ? 22.0f : 6.0f) * dt;  // closeness annoys
    else toAnnoy -= 5.0f * dt;
    toAnnoy = constrain(toAnnoy, 0.0f, 100.0f);
    // playing while it is annoyed: it plays, but on purpose a little wrong
    if (hand && now - toNoteAt > 260 && newReading(0, toSeen0)) {
      toNoteAt = now;
      int note = 48 + (int)(pongHand[0] * 24);
      if (toAnnoy > 50) note += (esp_random() & 1) ? 6 : -1;  // a tritone or a sour half step
      gameNote(note, 240);
      if (near > 0.7f && sayDone() && (esp_random() % 4) == 0)
        say("TUREMIN", (esp_random() & 1) ? "Personal space. Ever heard of it?" : "Your hand is so close I can read your palm. Bad news.", 760);
    }
    if (toIgnoreAt) {  // ignoring: no hands for six seconds
      if (hand) { toIgnoreAt = 0; toTrust = fmaxf(0, toTrust - 5); say("TUREMIN", "You can't even ignore me properly.", 760); }
      else if (now - toIgnoreAt > 6000) { toIgnoreAt = 0; toTrust += 25; say("TUREMIN", "...hello? I was kidding. Come back. Not too close.", 760); }
    }
    if (toAnnoy >= 100) {
      toState = TO_SULK;
      toAt = now;
      toTrust = fmaxf(0, toTrust - 20);
      say("TUREMIN", "That's it. I'm going to sleep. Wake me when you've learned manners.", 760);
    }
    if (now > toNextError && sayDone()) { toState = TO_ERROR; toAt = now; }
    if (toTrust >= 100) {
      toState = TO_SONG;
      toAt = now;
      hsSubmit(GAME_TOUCH, (now - toStart) / 1000);  // seconds until it played
      toSongIdx = 0;
      say("TUREMIN", "Fine. ONE song. Hands off. Don't tell anyone I did this.", 760);
    }
  } else if (toState == TO_SULK && now - toAt > 6000) {
    toState = TO_PLAY;
    toAnnoy = 60;
  } else if (toState == TO_ERROR && now - toAt > 4500) {
    toState = TO_PLAY;
    toNextError = now + 25000 + esp_random() % 20000;
    say("TUREMIN", "Update failed. I'm exactly as patient as before. Which is: not.", 760);
  } else if (toState == TO_SONG && now - toAt > 2500) {
    int idx = (now - toAt - 2500) / 420;
    if (idx != toSongIdx && idx < (int)sizeof(TOUCH_MELODY)) { toSongIdx = idx; gameNote(TOUCH_MELODY[idx], 380); }
    if (idx >= (int)sizeof(TOUCH_MELODY) + 2) { toState = TO_DONE; say("TUREMIN", "There. Happy? ...that was nice. Go away now. (Press to start over.)", 760); }
  }

  // drawing: the face, big; eyes look away when you come close, the U turns into a frown when annoyed
  frame.fillScreen(0x0000);
  if (toState == TO_ERROR) {
    frame.setFont(&fonts::Font2);
    frame.setTextDatum(textdatum_t::middle_center);
    frame.setTextColor(0xFFFF);
    frame.drawString("INSTALLING PATIENCE...", W / 2, 70);
    float t = (now - toAt) / 4500.0f, p = t < 0.5f ? t * 0.06f : 0.03f - (t - 0.5f) * 0.05f;  // 3 %, then backwards
    frame.drawRect(40, 90, W - 80, 14, 0xFFFF);
    frame.fillRect(42, 92, (int)((W - 84) * fmaxf(0.0f, p)), 10, 0x07E0);
    char b[16];
    snprintf(b, sizeof(b), "%d %%", (int)roundf(fmaxf(0.0f, p) * 100));
    frame.drawString(b, W / 2, 120);
    return;
  }
  int cx = W / 2, cy = 70;
  bool sleep = toState == TO_SULK;
  int look = hand ? (int)(near * 14) * ((now / 1500) % 2 ? 1 : -1) : 0;
  uint16_t eye = sleep ? 0x4208 : LOGO_ORANGE;
  if (sleep) {
    frame.drawFastHLine(cx - 52, cy - 10, 20, eye);
    frame.drawFastHLine(cx + 32, cy - 10, 20, eye);
    frame.setFont(&fonts::Font2);
    frame.setTextColor(0x8410);
    frame.drawString("z z z", cx + 50, cy - 40);
  } else {
    frame.fillSmoothCircle(cx - 42 + look, cy - 10, 9, eye);
    frame.fillSmoothCircle(cx + 42 + look, cy - 10, 9, eye);
  }
  if (toAnnoy > 60 && !sleep) frame.drawArc(cx, cy + 34, 26, 18, 200, 340, 0xFFFF);  // frown
  else frame.drawArc(cx, cy, 26, 18, 20, 160, 0xFFFF);                              // the U
  // meters
  frame.setFont(&fonts::Font0);
  frame.setTextDatum(textdatum_t::top_left);
  frame.setTextColor(0xFFFF);
  frame.drawString("ANNOYED", 8, 6);
  frame.drawRect(60, 6, 80, 8, 0xFFFF);
  frame.fillRect(61, 7, (int)(78 * toAnnoy / 100), 6, 0xF800);
  frame.drawString("TRUST", W - 142, 6);
  frame.drawRect(W - 88, 6, 80, 8, 0xFFFF);
  frame.fillRect(W - 87, 7, (int)(78 * toTrust / 100), 6, 0x07E0);
  // the four acts (knobs 1-4)
  for (int i = 0; i < 4; i++) {
    int x = 6 + i * (W - 12) / 4, w = (W - 12) / 4 - 4, y = 128;
    bool sel = i == toSel;
    frame.drawRect(x, y, w, 16, sel ? 0xFFE0 : LOGO_ORANGE);
    frame.setTextDatum(textdatum_t::middle_center);
    frame.setTextColor(sel ? 0xFFE0 : LOGO_ORANGE);
    char b[16];
    snprintf(b, sizeof(b), "%d %s", i + 1, TO_ACTS[i]);
    frame.drawString(b, x + w / 2, y + 8);
  }
  frame.setTextDatum(textdatum_t::top_left);
  drawSay();
}

void touchLights(float (*px)[3]) {  // rings: red the more it is annoyed, green the more it trusts you
  float a = toAnnoy / 100, t = toTrust / 100;
  bool sleep = toState == TO_SULK;
  for (int i = 0; i < 2 * RING_LEDS; i++) {
    px[i][0] = sleep ? 0.01f : 0.6f * a;
    px[i][1] = sleep ? 0.01f : 0.5f * t;
    px[i][2] = sleep ? 0.03f : 0.05f;
  }
}

// ================= Form 27b/Hand =================
enum FormState { FO_QUEUE, FO_NAME, FO_AGE, FO_STAMP, FO_DONE };
static int foState, foNumber, foServing, foLetters, foAgeTry, foStampTry, foVisits = 0;
static char foName[4];
static uint32_t foAt, foStart, foConfirmAt, foSeen0;
static bool foInQueue;  // the hand has joined the queue (leaving costs only then, and only once)
static float foHist[2][24];
static int foHistN;
static const char *FO_ABC = "QXZJKVBPYGFWMUCLDRHSNIOATE";  // in the order the clerk likes them

void formStart() {
  gameBegin(GAME_FORM);
  foState = FO_QUEUE;
  foNumber = 47 + foVisits * 65;
  foServing = foNumber - 8;
  foLetters = 0;
  foName[0] = 0;
  foAgeTry = foStampTry = 0;
  foStart = foAt = millis();
  foConfirmAt = 0;
  foInQueue = false;
  say("CLERK", foVisits ? "Welcome back. Take a number. Keep your hand over the sensor: that is the queue." :
                          "Form 27b/Hand. Take a number. Keep your hand over the sensor: that is the queue. Do not leave the queue.", 300);
  emit("OK form 27b: hand over the sensor = queue; other hand low or knob = confirm");
}

static void formConfirm();

void formPress() {
  if (foState == FO_DONE) { foVisits++; formStart(); }
  else formConfirm();
}

static int formLetterIdx() { return constrain((int)(pongHand[0] * 26), 0, 25); }
static int formAge() { return (int)roundf(pongHand[0] * 120); }

static void formConfirm() {
  uint32_t now = millis();
  if (!sayRead()) return;
  if (foState == FO_NAME) {
    foName[foLetters++] = FO_ABC[formLetterIdx()];
    foName[foLetters] = 0;
    pongBlip(900, 30);
    if (foLetters == 3) {
      static char line[96];
      snprintf(line, sizeof(line), "\"%s\". That's not a name. That's a sound. Accepted. Next field: AGE.", foName);
      say("CLERK", line, 300);
      foState = FO_AGE;
    }
  } else if (foState == FO_AGE) {
    foAgeTry++;
    int age = formAge();
    if (foAgeTry == 1) say("CLERK", "Rejected. Age must be between 18 and 17. Try again.", 300);
    else if (foAgeTry == 2) {
      static char line[96];
      snprintf(line, sizeof(line), "%d? Nobody is %d. I checked. Again.", age, age);
      say("CLERK", line, 300);
    } else {
      say("CLERK", "Fine. Exception granted. That requires form 27c, which I have filled in for you. Now the STAMP: both hands, perfectly still.", 300);
      foState = FO_STAMP;
      foHistN = 0;
    }
  }
  foAt = now;
}

void drawForm() {
  const int W = frame.width();
  uint32_t now = millis();
  bool h0 = now - pongSeen[0] < 300, h1 = now - pongSeen[1] < 300;

  if (foState == FO_QUEUE && sayRead()) {  // nothing happens while the clerk still talks (or you still read)
    if (!foInQueue) {  // wait for the hand: the queue starts when it is there
      if (h0) { foInQueue = true; foAt = now; }
    } else if (now - pongSeen[0] > 1000) {  // left the queue (gone for 1 s, not a missed reading)
      foNumber += 10;
      foInQueue = false;
      foAt = now;
      say("CLERK", "You left the queue. New number. Behind everyone. Again. Hand back over the sensor.", 300);
    } else if (h0 && now - foAt > 1500) {
      foAt = now;
      foServing++;
      pongBlip(1200, 40);
      if (foServing >= foNumber) {
        foState = FO_NAME;
        say("CLERK", "Next! ...Name. Three letters. Move your hand to pick, lower the other hand or press to confirm.", 300);
      }
    }
  }
  // the other hand low for 0.8 s also confirms
  if ((foState == FO_NAME || foState == FO_AGE) && h1 && pongHand[1] < 0.25f) {
    if (!foConfirmAt) foConfirmAt = now;
    else if (now - foConfirmAt > 800) { formConfirm(); foConfirmAt = 0; }
  } else foConfirmAt = 0;
  if (foState == FO_STAMP && newReading(0, foSeen0)) {  // both hands still for ~1.5 s
    if (h0 && h1) {
      memmove(&foHist[0][0], &foHist[0][1], 23 * sizeof(float));
      memmove(&foHist[1][0], &foHist[1][1], 23 * sizeof(float));
      foHist[0][23] = pongHand[0];
      foHist[1][23] = pongHand[1];
      if (++foHistN >= 24) {
        float spread = 0;
        for (int s = 0; s < 2; s++) {
          float lo = 1, hi = 0;
          for (float v : foHist[s]) { lo = fminf(lo, v); hi = fmaxf(hi, v); }
          spread = fmaxf(spread, hi - lo);
        }
        float allowed = 0.02f + foStampTry * 0.02f;  // gets kinder every try (don't tell anyone)
        if (spread < allowed) {
          foState = FO_DONE;
          hsSubmit(GAME_FORM, (now - foStart) / 1000);
          static char line[120];
          snprintf(line, sizeof(line), "APPROVED. Your request will be processed in 3-5 working days. Time spent: %lu s. Next!",
                   (unsigned long)((now - foStart) / 1000));
          say("CLERK", line, 300);
          gameNote(55, 600);
        } else if (sayRead()) {
          foStampTry++;
          static char line[96];
          snprintf(line, sizeof(line), "You moved. %.1f mm. I saw that. Again.", spread * 360);
          say("CLERK", line, 300);
        }
        foHistN = 0;
      }
    } else foHistN = 0;
  }

  // drawing: the clerk (the face with glasses) and the form
  frame.fillScreen(0x0000);
  int cx = 64, cy = 44;
  frame.fillSmoothCircle(cx - 18, cy, 4, LOGO_ORANGE);
  frame.fillSmoothCircle(cx + 18, cy, 4, LOGO_ORANGE);
  frame.drawRect(cx - 28, cy - 9, 20, 18, 0xFFFF);
  frame.drawRect(cx + 8, cy - 9, 20, 18, 0xFFFF);
  frame.drawFastHLine(cx - 8, cy - 2, 16, 0xFFFF);
  frame.drawFastHLine(cx - 10, cy + 22, 20, 0xFFFF);  // flat mouth: not a U, a clerk
  frame.setFont(&fonts::Font2);
  frame.setTextDatum(textdatum_t::top_left);
  frame.setTextColor(0xFFFF);
  char b[48];
  int fx = 130;
  frame.drawRect(fx - 6, 6, W - fx, 140, 0x8410);
  frame.drawString("FORM 27b/HAND", fx, 10);
  snprintf(b, sizeof(b), "Your number: %d", foNumber);
  frame.setTextColor(foState == FO_QUEUE ? 0xFFE0 : 0x8410);
  frame.drawString(b, fx, 30);
  snprintf(b, sizeof(b), "Now serving: %d", foServing);
  frame.drawString(b, fx, 46);
  frame.setTextColor(foState == FO_NAME ? 0xFFE0 : 0x8410);
  snprintf(b, sizeof(b), "Name: %s%c", foName, foState == FO_NAME ? FO_ABC[formLetterIdx()] : ' ');
  frame.drawString(b, fx, 66);
  frame.setTextColor(foState == FO_AGE ? 0xFFE0 : 0x8410);
  if (foState == FO_AGE) snprintf(b, sizeof(b), "Age: %d", formAge());  // no String per frame (heap)
  else snprintf(b, sizeof(b), "Age: %s", foState > FO_AGE ? "(27c)" : "");
  frame.drawString(b, fx, 86);
  frame.setTextColor(foState == FO_STAMP ? 0xFFE0 : 0x8410);
  frame.drawString(foState == FO_STAMP ? "Stamp: hold both hands still" : "Stamp:", fx, 106);
  if (foConfirmAt) {
    frame.fillRect(fx, 126, (int)((W - fx - 12) * fminf(1.0f, (now - foConfirmAt) / 800.0f)), 4, 0x07E0);
  }
  if (foState == FO_DONE) {  // the stamp
    frame.drawRoundRect(fx + 10, 60, 130, 40, 6, 0xF800);
    frame.drawRoundRect(fx + 11, 61, 128, 38, 6, 0xF800);
    frame.setTextColor(0xF800);
    frame.setTextDatum(textdatum_t::middle_center);
    frame.drawString("APPROVED", fx + 75, 80);
  }
  frame.setTextDatum(textdatum_t::top_left);
  drawSay();
}

void formLights(float (*px)[3]) {  // rings: a dull office yellow, green when approved
  bool done = foState == FO_DONE;
  for (int i = 0; i < 2 * RING_LEDS; i++) {
    px[i][0] = done ? 0 : 0.25f;
    px[i][1] = done ? 0.6f : 0.2f;
    px[i][2] = 0.02f;
  }
}

// knobs 1-4 and the menu knob during these games
bool gameWantsKnobs() {
  if (gameId && hsActive()) return true;  // highscore letters
  int id = gameId ? gameId : webGameId;  // a browser game gets the knobs as well
  return id == GAME_TOUCH || id == GAME_FORM || id == GAME_TICK || id == GAME_SCANNER;
}

void gameKnobTurn(int k, int d) {
  if (gameId && hsActive()) hsKnobTurn(k, d);
  else if (!gameId && webGameId) emitf("WEBGAME kturn %d %d", k + 1, d);
}

void gameKnob(int k) {
  if (gameId && hsActive()) hsKnobPress(k);
  else if (!gameId && webGameId) emitf("WEBGAME knob %d", k + 1);
  else if (gameId == GAME_SCANNER) scannerKnob(k);  // the controller's buttons (party_scanner.ino)
  else if (gameId == GAME_TOUCH) touchAct(k);
  else if (gameId == GAME_FORM) formPress();
  else if (gameId == GAME_TICK) tickPress();
}

void gameTurn(int dir) {
  if (hsActive()) hsTurn(dir);
  else if (gameId == GAME_TOUCH) toSel = (toSel + (dir > 0 ? 1 : 3)) % 4;
}
