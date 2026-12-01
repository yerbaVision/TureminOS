// Tutorial: a guided tour on the display. v2 (#10) starts by getting to know the player: language (English,
// Deutsch, Español, and one that does not exist), a nickname from a letter wheel, generation, job, and an
// "are you human" hand scan with satirical lines; a bossa nova plays like in an elevator (bossa.ino). Then the
// lessons; each says one thing and waits until the player has done it (hand over the sensor, moved it, turned the
// knob ...), and after each the Turemin says something cheeky (texts in lang_texts.h). The tour sets up the sound it needs
// and puts everything back at the end (only the volume the player chose stays); nothing is saved.
//
// Starts by itself on a brand-new device (no presets written yet) or once on the next start after "tutstart" 1
// (Device > Help > "Tutorial on next start"; it switches itself off again), from the menu (Device > Tutorial), or with
// "tutorial start". The hands make no sound before the "hand" lesson, the four knobs do nothing before theirs. "tutorial stop" / hold ends it.
// In the tour: press = next / skip, hold = exit; the knob does what the step says.
// Drawn in display.ino (drawTutorial). Nickname, generation and job are stored (NVS "user", lang.ino).

const int TUT_SOUNDS_LIST[] = {0, 12, 4, 18, 1, 6};  // factory sounds offered in the "sounds" step

float *tutSaved = nullptr;  // all parameters while the tour runs (PSRAM, #87)
int tutSavedPreset = -1;
char tutSavedName[24];
uint32_t tutStepStart = 0, tutLastActivity = 0, tutCondSince = 0;
float tutLo = 1, tutHi = 0;  // range a hand has covered in this step
int tutCount = 0;            // knob detents / sounds tried / notes played in this step
int tutSoundIdx = 0;
int tutLastNote = -1;
bool tutPlayedSince = false;
int tutMusicNo = 0;      // how often "Electro" was chosen (the 4th time the Turemin picks Rock itself)
bool tutMusicRetry = false;  // the reply to "Electro" is up: afterwards back to choosing
int tutMusicAuto = 0;        // 4th "Electro": 1 = the "I'll choose for you" reply is up, 2 = the cursor moves to Rock by itself
uint32_t tutMusicAutoAt = 0;
int tutKpageStart = 0;   // knob page when the knobs step began (holding a knob changes it)
float tutVolLast = -1;   // volume wheel: last value seen (TUT_VOLUME counts its movement)

static void tutBeep(float hz, int ms) {  // the tutorial's own sounds (not the menu clicks, they can be off)
  uiCustomHz = hz;
  uiCustomMs = ms;
  uiTickReq = 5;
}

// knobs.ino: detents turned while the knobs step runs
void tutKnobTurned(int n) {
  if (tutStep == TUT_KNOBS) tutCount += abs(n);
}

bool tutActive() {
  return tutStep >= 0;
}

const uint32_t TUT_REPLY_MS = 5700;  // +1.5 s (2026-11-15: too short to read)

void tutEnter(int step) {
  tutStep = step;
  tutReplyAt = 0;
  tutReply = nullptr;
  tutScan = 0;
  tutChoice = step == TUT_LANG ? (int)params[P_LANG] : step == TUT_NICK ? 0 : step == TUT_GEN ? (userGen >= 0 ? userGen : 3)
            : step == TUT_JOB ? (userJob >= 0 ? userJob : 0) : 0;
  if (step == TUT_MUSIC) {
    tutMusicNo = 0;
    tutMusicRetry = false;
  }
  tutMusicAuto = 0;
  bossaTarget = step == TUT_DRUMS ? 0 : 1;  // the drums bring their own groove
  tutDoneAt = 0;
  tutProgress = 0;
  tutHint = false;
  tutStepStart = tutLastActivity = millis();
  tutCondSince = 0;
  tutLo = 1;
  tutHi = 0;
  tutCount = 0;
  tutLastNote = -1;
  tutPlayedSince = false;
  switch (step) {
    case TUT_LANG:
    case TUT_NICK:
    case TUT_GEN:
    case TUT_JOB:
    case TUT_HUMAN:
    case TUT_WELCOME:
    case TUT_HAND:
      applyFactorySound(0);  // classic theremin
      setParam(P_DRUMS, 0);
      setParam(P_HOLD, 0);
      setParam(P_MUTE, 0);
      setParam(P_LOCAL, 1);
      setParam(P_S2TGT, 0);
      break;
    case TUT_MOD:  // a bright saw, the mod hand opens and closes the filter
      if (!muxPresent) {  // no second sensor: nothing to show
        tutEnter(step + 1);
        return;
      }
      applyFactorySound(0);
      tutFilterHand();
      break;
    case TUT_VOLUME:
      modRelease();
      applyFactorySound(0);
      tutVolLast = params[P_VOL];
      break;
    case TUT_KNOBS:  // the four knobs: turn = amount, press = on/off, hold = next page; an arpeggio plays (tutorialTick)
      applyFactorySound(0);
      setParam(P_WAVE, 2);     // a saw: drive, the filter, echo and reverb are easy to hear on it
      setParam(P_FXFILT, 1);
      setParam(P_CUT, 2500);
      setParam(P_RES, 0.3f);
      setParam(P_KPAGE, 0);
      tutKpageStart = 0;
      break;
    // ---- tour 2 ----
    case TUT2_HOLD:
      applyFactorySound(0);
      setParam(P_HOLD, 0);
      break;
    case TUT2_FREEZE:
      setParam(P_HOLD, 0);
      applyFactorySound(0);
      setParam(P_FXREV, 1);
      setParam(P_RMIX, 0.35f);
      setParam(P_FXFRZ, 0);
      break;
    case TUT2_WHAMMY:
      setParam(P_FXFRZ, 0);
      applyFactorySound(0);
      setParam(P_WAVE, 2);
      setParam(P_FXWHAM, 1);
      setParam(P_WHSHIFT, 12);
      setParam(P_WHMIX, 1);
      setParam(P_WHPOS, 0);
      setParam(P_S2ON, 1);
      setParam(P_S2TGT, 33);  // Whammy
      setParam(P_S2MIN, 0);
      setParam(P_S2MAX, 1);
      setParam(P_S2START, 0);
      setParam(P_S2REST, 1);
      break;
    case TUT2_LOOP:
      modRelease();
      applyFactorySound(0);
      setParam(P_SCALE, 5);
      setParam(P_LOOPLEN, 1);  // two bars
      setParam(P_MET, 1);      // the click tells where the bars are
      loopRequest(3);
      break;
    case TUT2_PEDALS:
      loopRequest(3);
      setParam(P_MET, 0);
      break;
    case TUT_SOUNDS:
      tutSoundIdx = 0;
      applyFactorySound(TUT_SOUNDS_LIST[0]);
      break;
    case TUT_SCALE:
      applyFactorySound(0);
      setParam(P_SCALE, 5);  // major pentatonic: nothing sounds wrong
      setParam(P_GLIDE, 0);
      break;
    case TUT_DRUMS:  // the scale stays; the other hand opens a filter, so playing along is not just one sound (2026-11-27)
      if (muxPresent) tutFilterHand();
      setParam(P_DRMODE, 0);
      setParam(P_DRSTYLE, 0);
      setParam(P_DRDENS, 0.7f);
      setParam(P_DRLEFT, 1);
      break;
  }
  if (step != TUT_SOUNDS) strlcpy(presetName, "Tutorial", sizeof(presetName));
  sendAllParams();
}

// The lessons with the second hand (mod, drums): a saw through a filter, the mod hand opens and closes it
void tutFilterHand() {
  setParam(P_WAVE, 2);
  setParam(P_FXFILT, 1);
  setParam(P_CUT, 700);
  setParam(P_RES, 0.45f);
  setParam(P_S2ON, 1);
  setParam(P_S2TGT, 3);
  setParam(P_S2MIN, 0.1f);
  setParam(P_S2MAX, 0.85f);
  setParam(P_S2REST, 1);
  setParam(P_S2CURVE, 0);
  setParam(P_S2START, 0);
}

void tutorialStart() { tutorialStartAt(TUT_LANG); }

void tutorialStartAt(int first) {
  if (tutActive()) return;
  if (!tutSaved) tutSaved = (float *)heap_caps_calloc(P_COUNT, sizeof(float), MALLOC_CAP_SPIRAM);
  for (int i = 0; i < P_COUNT; i++) tutSaved[i] = modBaseValue(i);
  tutSavedPreset = currentPreset;
  strlcpy(tutSavedName, presetName, sizeof(tutSavedName));
  menuOpen = false;
  qrPage = -1;
  if (params[P_DISP] < 0.5f) setParam(P_DISP, 1);
  emit(first == TUT_LANG ? "TUT start" : "TUT start tour 2");
  tutEnter(first);
}

void tutorialStop() { tutorialEnd(false); }

void tutorialEnd(bool finished) {
  if (!tutActive()) return;
  tutStep = -1;
  testNoteUntil = 0;
  loopRequest(3);  // a loop of tour 2 does not stay
  if (finished) tutWelcomeUntil = millis() + 5500;  // the logo and "Welcome, <name>. Now have fun!"
  bossaTarget = 0;
  modRelease();
  float vol = params[P_VOL], lang = params[P_LANG];
  if (tutSaved)
    for (int i = 0; i < P_COUNT; i++) setParam(i, tutSaved[i]);
  setParam(P_VOL, vol);  // the volume the player set in the tour stays, and the language
  setParam(P_LANG, lang);
  setParam(P_TUTSTART, 0);  // "on next start" is used up (it was saved with the other values above)
  setParam(P_HOLD, 0);
  setParam(P_DRFILL, 0);
  setParam(P_DRSTUT, 0);
  currentPreset = tutSavedPreset;
  strlcpy(presetName, tutSavedName, sizeof(presetName));
  soundEdited = false;
  batchBegin();
  sendAllParams();
  presetList();
  batchEnd();
  emit("TUT end");
  markDirty();  // only the volume differs from what was stored
}

void tutNext() {
  if (tutStep == TUT_DONE || tutStep + 1 >= TUT2_END) tutorialEnd(true);
  else tutEnter(tutStep + 1);
}

// A step's task is done: show the tick for a moment, then go on (tutorialTick)
// Never before the text could be read: a step stays at least TUT_MIN_MS, however quick the player is.
const uint32_t TUT_MIN_MS = 7000, TUT_NICE_MS = 4900;  // the cheeky line needs a moment to read
void tutDone() {
  if (millis() - tutStepStart < TUT_MIN_MS) return;
  if (!tutDoneAt) tutDoneAt = millis() | 1;
}

// ---- encoder (called from encoder.ino while the tour runs) ----
static void tutSay(const char *text) {
  tutReply = text;
  tutReplyAt = millis() | 1;
}

void tutorialPress() {
  tutLastActivity = millis();
  if (tutMusicAuto) return;  // the Turemin is choosing Rock by itself
  if (tutReplyAt) {  // a reply is up: on (the fake language, "Electro": back to choosing)
    if (tutStep == TUT_LANG || tutMusicRetry) {
      tutReplyAt = 0;
      tutMusicRetry = false;
    } else tutNext();
    return;
  }
  switch (tutStep) {  // tour 2: the press does the trick of the step
    case TUT2_HOLD:
      setParam(P_HOLD, params[P_HOLD] > 0.5f ? 0 : 1);
      printParam(P_HOLD);
      return;
    case TUT2_FREEZE:
      setParam(P_FXFRZ, params[P_FXFRZ] > 0.5f ? 0 : 1);
      printParam(P_FXFRZ);
      return;
    case TUT2_LOOP:
      loopRequest(1);  // record (on the next bar), again: overdub
      return;
  }
  switch (tutStep) {
    case TUT_LANG:
      if (tutChoice == 3) tutSay(TX_NOT_REAL);  // Glorbish
      else {
        setParam(P_LANG, tutChoice);
        printParam(P_LANG);
        tutNext();
      }
      return;
    case TUT_NICK: {
      int len = strlen(userNick);
      if (tutChoice == NICK_OK) {
        userStore();
        tutNext();
      } else if (tutChoice == NICK_DEL) {
        if (len) userNick[len - 1] = 0;
      } else if (len < (int)sizeof(userNick) - 2) {
        char c = NICK_WHEEL[tutChoice];
        userNick[len] = len && c >= 'A' && c <= 'Z' ? c + 32 : c;  // "Kim", not "KIM"
        userNick[len + 1] = 0;
        if (len + 1 >= 10) tutChoice = NICK_OK;
      }
      return;
    }
    case TUT_GEN:
      userGen = tutChoice;
      tutSay(tx(TX_GEN_REPLY[tutChoice]));
      return;
    case TUT_JOB:
      userJob = tutChoice;
      userStore();
      tutSay(tx(TX_JOB_REPLY[tutChoice < JOB_SERIOUS ? 0 : tutChoice <= 6 ? 1 : tutChoice == 7 ? 2 : 3]));
      return;
    case TUT_HUMAN:
      tutSay(tx(TX_ROBOT));
      return;
    case TUT_MUSIC:
      if (tutChoice == 0) tutSay(tx(TX_MUSIC_ROCK));
      else if (++tutMusicNo < 4) {
        tutMusicRetry = true;
        tutSay(tx(TX_MUSIC_NO[tutMusicNo - 1]));
      } else {
        tutMusicAuto = 1;  // "I'll choose for you", then the cursor moves to Rock and presses itself (tutorialTick)
        tutSay(tx(TX_MUSIC_FIX));
      }
      return;
  }
  if (tutStep == TUT_DRUMS && params[P_DRUMS] < 0.5f) {  // this step asks for the press
    setParam(P_DRUMS, 1);
    printParam(P_DRUMS);
    tutStepStart = millis();
    return;
  }
  tutNext();  // next, or skip the step
}

// Knob 1 (the left small knob) = back to the page before (2026-11-15). Not in the knobs step: there the knobs are the lesson.
bool tutBackKnob() {
  return tutActive() && tutStep != TUT_KNOBS;
}

bool tutCanGoBack() {
  int first = tutStep >= TUT_STEPS ? (int)TUT2_HOLD : (int)TUT_LANG;
  return tutBackKnob() && tutStep > first;
}

void tutorialBack() {
  tutLastActivity = millis();
  if (!tutCanGoBack()) return;
  int s = tutStep - 1;
  if (s == TUT_MOD && !muxPresent) s--;  // that step skips itself forwards
  tutMusicRetry = false;
  uiTick(3);
  tutEnter(s);
}

void tutorialTurn(int dir) {
  tutLastActivity = millis();
  if (tutReplyAt || tutMusicAuto) return;
  int n = tutStep == TUT_LANG ? 4 : tutStep == TUT_NICK ? NICK_N : tutStep == TUT_GEN ? 6 : tutStep == TUT_JOB ? 9
        : tutStep == TUT_MUSIC ? 2 : tutStep == TUT_MENU ? 7 : 0;
  if (n) {
    tutChoice = ((tutChoice + dir) % n + n) % n;
    if (tutStep == TUT_LANG && tutChoice < 3) setParam(P_LANG, tutChoice);  // the page switches language at once
    uiTick(1);
    return;
  }
  if (tutStep == TUT_VOLUME && params[P_VOLWHEEL] > 0.5f) return;  // the volume wheel does it (tutorialTick)
  if (tutStep == TUT_VOLUME) {
    setParam(P_VOL, constrain(params[P_VOL] + dir * 0.01f, 0.0f, 1.0f));
    printParam(P_VOL);
    tutCount++;
    tutProgress = min(1.0f, tutCount / 10.0f);
    if (tutCount >= 10) tutDone();
  } else if (tutStep == TUT_SOUNDS) {
    int n = sizeof(TUT_SOUNDS_LIST) / sizeof(TUT_SOUNDS_LIST[0]);
    tutSoundIdx = ((tutSoundIdx + dir) % n + n) % n;
    applyFactorySound(TUT_SOUNDS_LIST[tutSoundIdx]);
    sendAllParams();
    if (tutPlayedSince || tutCount == 0) tutCount++;  // counts once it was played (the first turn always)
    tutPlayedSince = false;
    tutCondSince = 0;
  }
}

// ---- called from loop() ----
void tutorialTick() {
  static bool autoChecked = false;
  uint32_t now = millis();
  if (!autoChecked && now > 7000 && bootLogoShown) {  // after the start logo and the chime
    autoChecked = true;
    if (firstBoot || params[P_TUTSTART] > 0.5f) {
      tutorialStart();
      // Bug until 2026-11-27: the rest of this tick compared the older "now" with the newer tutLastActivity, the unsigned
      // difference wrapped to ~4e9 > 3 min "nobody there" and the tour ended right after it started (TUT start, TUT end).
      return;
    }
  }
  if (!tutActive()) return;
  if (tutDoneAt) {
    if (now - tutDoneAt > TUT_NICE_MS) tutNext();
    return;
  }
  if (tutReplyAt) {  // reply to a choice: read it, then on (the fake language: back to choosing)
    if (now - tutReplyAt > TUT_REPLY_MS + (tutStep == TUT_HUMAN ? 2500 : 800)) {  // the scan result (green) stays longer
      if (tutMusicAuto == 1) {  // back to the list (Electro still marked): the cursor moves to Rock by itself
        tutReplyAt = 0;
        tutMusicAuto = 2;
        tutMusicAutoAt = now;
      } else if (tutStep == TUT_LANG || tutMusicRetry) {
        tutReplyAt = 0;
        tutMusicRetry = false;
      } else tutNext();
    }
    return;
  }
  bool hand = handPresent, mod = oscS2Hand;
  if (hand || mod) tutLastActivity = now;
  tutHint = (int32_t)(now - tutLastActivity) > 20000;  // "press to skip"
  if ((int32_t)(now - tutLastActivity) > 180000) {  // nobody there: back to normal (signed: never wraps)
    tutorialStop();
    return;
  }
  static uint32_t lastTick = 0;
  uint32_t dt = lastTick ? min(now - lastTick, (uint32_t)50) : 0;
  lastTick = now;
  if (tutMusicAuto == 2) {  // Electro -> Rock, a click, then the "Rock" reply and on
    if (tutChoice != 0 && now - tutMusicAutoAt > 900) {
      tutChoice = 0;
      uiTick(1);
    }
    if (now - tutMusicAutoAt > 2000) {
      tutMusicAuto = 0;
      uiTick(2);
      tutSay(tx(TX_MUSIC_ROCK));
    }
    return;
  }
  switch (tutStep) {
    case TUT_HUMAN: {  // a hand over the pitch sensor for 7 s: the scan runs while it stays
      int linesBefore = (int)(tutScan * 6.99f);
      if (hand) tutScan = min(1.0f, tutScan + dt / 7000.0f);
      tutProgress = tutScan;
      static uint32_t lastPing = 0;
      if (hand && tutScan < 1.0f && now - lastPing > 220) {  // the scanner's pulse, rising with the progress
        lastPing = now;
        tutBeep(700.0f + 900.0f * tutScan, 25);
      }
      if ((int)(tutScan * 6.99f) > linesBefore) tutBeep(1900, 60);  // a new line of the scan appears
      if (tutScan >= 1.0f) {
        tutSay(tx(TX_SCAN_RESULT));
        tutBeep(1320, 160);
      }
      break;
    }
    case TUT_HAND:  // a hand that stays for a moment
      if (!hand) tutCondSince = 0;
      else if (!tutCondSince) tutCondSince = now;
      tutProgress = tutCondSince ? min(1.0f, (now - tutCondSince) / 2500.0f) : 0;
      if (tutCondSince && now - tutCondSince > 2500) tutDone();
      break;
    case TUT_PITCH:  // moved over a good part of the range
      if (hand) {
        tutLo = min(tutLo, (float)handT);
        tutHi = max(tutHi, (float)handT);
      }
      if (hand) tutCount++;  // ~5 ms per tick: also play for a while, not one quick sweep
      tutProgress = min(constrain((tutHi - tutLo) / 0.55f, 0.0f, 1.0f), tutCount / 800.0f);
      if (tutHi - tutLo > 0.55f && tutCount >= 800) tutDone();
      break;
    case TUT_MOD:
      if (mod) {
        tutLo = min(tutLo, (float)s2Dist);
        tutHi = max(tutHi, (float)s2Dist);
      }
      if (mod && hand) tutCount++;
      tutProgress = min(constrain((tutHi - tutLo) / 0.5f, 0.0f, 1.0f), tutCount / 800.0f);
      if (tutHi - tutLo > 0.5f && tutCount >= 800) tutDone();  // ... for a few seconds, while the other hand plays
      break;
    case TUT_VOLUME:  // enough turns of the knob (tutorialTurn) or the volume wheel (here); done once the page was up long enough
      if (params[P_VOLWHEEL] > 0.5f) {
        float v = params[P_VOL];
        if (tutVolLast < 0) tutVolLast = v;
        if (fabsf(v - tutVolLast) >= 0.01f) {
          tutCount += (int)roundf(fabsf(v - tutVolLast) * 100);
          tutVolLast = v;
          tutLastActivity = now;
        }
        tutProgress = min(1.0f, tutCount / 20.0f);
        if (tutCount >= 20) tutDone();
      } else if (tutCount >= 10) tutDone();
      break;
    case TUT_KNOBS: {  // a few detents, then a hold for the next page
      static const uint8_t ARP[8] = {48, 55, 60, 63, 67, 63, 60, 55};  // an arpeggio, so every turn is heard at once
      static uint32_t arpAt = 0;
      static int arpI = 0;
      if (now - arpAt > 230) {
        arpAt = now;
        arpI = (arpI + 1) % 8;
        testNote = ARP[arpI];
      }
      testNoteUntil = now + 400;
      bool paged = (int)params[P_KPAGE] != tutKpageStart;
      tutProgress = min(1.0f, tutCount / 8.0f) * 0.5f + (paged ? 0.5f : 0.0f);
      if (tutCount >= 8 && paged) tutDone();
      break;
    }
    case TUT_SOUNDS:  // three sounds chosen, each played for a moment
      if (!hand) tutCondSince = 0;  // "played" = a hand on it for a good second
      else if (!tutCondSince) tutCondSince = now;
      if (tutCondSince && now - tutCondSince > 1200) tutPlayedSince = true;
      tutProgress = min(1.0f, (tutCount + (tutPlayedSince && tutCount ? 0.5f : 0)) / 3.5f);
      if (tutCount >= 3 && tutPlayedSince) tutDone();
      break;
    case TUT_SCALE: {  // a few different notes
      int n = hand ? (int)roundf(targetSemi) : -1;
      if (n >= 0 && n != tutLastNote) {
        tutLastNote = n;
        tutCount++;
      }
      tutProgress = min(1.0f, tutCount / 10.0f);
      if (tutCount >= 10) tutDone();
      break;
    }
    case TUT2_HOLD:  // hold on, hand away, the note keeps sounding for 2 s
      if (params[P_HOLD] > 0.5f && !hand) {
        if (!tutCondSince) tutCondSince = now;
      } else tutCondSince = 0;
      tutProgress = tutCondSince ? min(1.0f, (now - tutCondSince) / 2000.0f) : (params[P_HOLD] > 0.5f ? 0.3f : 0.0f);
      if (tutCondSince && now - tutCondSince > 2000) tutDone();
      break;
    case TUT2_FREEZE:  // frozen and played over for 3 s
      if (params[P_FXFRZ] > 0.5f && hand) tutCount++;
      tutProgress = min(1.0f, tutCount / 600.0f);
      if (tutCount >= 600) tutDone();
      break;
    case TUT2_WHAMMY:
      if (mod) {
        tutLo = min(tutLo, (float)s2Dist);
        tutHi = max(tutHi, (float)s2Dist);
      }
      if (mod && hand) tutCount++;
      tutProgress = min(constrain((tutHi - tutLo) / 0.5f, 0.0f, 1.0f), tutCount / 600.0f);
      if (tutHi - tutLo > 0.5f && tutCount >= 600) tutDone();
      break;
    case TUT2_LOOP:  // the loop plays and a hand plays on top for a few seconds
      if (loopState == LOOP_PLAY || loopState == LOOP_DUB) {
        if (hand) tutCount++;
        tutProgress = 0.4f + 0.6f * min(1.0f, tutCount / 800.0f);
        if (tutCount >= 800) tutDone();
      } else tutProgress = loopState == LOOP_REC ? 0.25f : loopState == LOOP_ARMED ? 0.1f : 0.0f;
      break;
    case TUT_DRUMS:  // drums on, then played along for a few seconds
      if (params[P_DRUMS] > 0.5f) {
        if (hand) tutCount++;  // ~5 ms per tick
        tutProgress = min(1.0f, tutCount / 2000.0f);  // about ten seconds of playing along
        if (tutCount >= 2000) tutDone();
      }
      break;
  }
}

void handleTutorialCommand(const char *what) {
  if (what && !strcmp(what, "start")) tutorialStart();
  else if (what && !strcmp(what, "tour2")) tutorialStartAt(TUT2_HOLD);
  else if (what && !strcmp(what, "at")) {  // tutorial at <step 1..>: start on one page (screenshots, tests)
    const char *n = strtok(nullptr, " \t");
    int st = n ? atoi(n) - 1 : 0;
    if (st >= 0 && st < TUT2_END) tutorialStartAt(st);
  }
  else if (what && !strcmp(what, "stop")) tutorialStop();
  else if (what && !strcmp(what, "next") && tutActive()) tutNext();
  else emitf("TUT %s %d", tutActive() ? "step" : "off", (int)tutStep + 1);
}
