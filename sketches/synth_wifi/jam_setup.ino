// Guided jam session (2026-11-19): when a jam starts (menu, app, the nearby card) the display walks through what
// everyone wants: role, then (only the leader) music style, tempo, key, scale, then instrument and auto jam.
// Turn = change, press = next, hold = one step back (on the first step: close, the jam stays). 60 s idle = close.
// Roles (param jrole): Free (nothing changes), Lead (single notes, guitar with drive), Chords (chords from the
// scale), Bass, Voice (choir), Drums (this Turemin plays the drums; as soon as a drummer is in the jam, the
// other roles except Free switch their drums off, jam.ino, so one drummer keeps the beat). The style is the drum style; it travels with the jam (jam.ino), and in auto jam "play
// along" it picks the chord progression and the rhythms of bass and chords (jam_auto.ino).
// Param jguide (Jam -> Guided start) switches the guide off; Jam -> Session setup opens it any time.

enum { JS_ROLE, JS_STYLE, JS_TEMPO, JS_KEY, JS_SCALE, JS_INST, JS_AUTO, JS_GO };
static int jsStep = -1, jsLeader = 0;
static int jsSteps[8], jsStepN = 0, jsPos = 0;
static int jsRole = 0, jsStyle = 0, jsBpm = 120, jsKey = 1, jsScale = 4, jsWave = 0, jsAuto = 0;
static uint32_t jsLastInput = 0, jsAppliedMs = 0;

const char *const JS_ROLES[6] = {"Free", "Lead", "Chords", "Bass", "Voice", "Drums"};
const char *const JS_ROLE_DESC[6] = {"you decide everything yourself", "melodies and solos", "chords and rhythm",
                                     "the low end", "sings the melody", "keeps the beat for everyone"};
// music styles: name, drum style, tempo, key (1 = C ... 12 = B), scale (2 major, 3 minor, 4 pent. minor, 5 pent. major)
struct JamStyle { const char *name; int8_t drum; uint8_t bpm, key, scale; };
const JamStyle JS_STYLES[] = {
  {"Keep as it is", -1, 0, 0, 0}, {"Rock", 3, 120, 5, 4},   {"Punk", 14, 170, 5, 4}, {"Blues", 13, 90, 10, 4},
  {"Jazz", 12, 130, 6, 2},        {"Cumbia", 11, 95, 10, 3}, {"House", 0, 124, 10, 3}, {"Hip hop", 2, 90, 3, 3},
  {"Techno", 1, 130, 10, 3},      {"Dembow", 5, 100, 10, 3}, {"Breakbeat", 4, 130, 5, 3}, {"Halftime", 8, 80, 3, 3},
  {"Trap", 9, 140, 1, 3},
};
const int JS_STYLE_N = sizeof(JS_STYLES) / sizeof(JS_STYLES[0]);
const char *const JS_KEYS[13] = {"lowest note", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
const char *const JS_SCALES[6] = {"continuous", "chromatic", "major", "minor", "pent. minor", "pent. major"};
const char *const JS_AUTOS[4] = {"Off - you play", "Call & answer", "Play along", "Swap instruments"};
const char *const JS_AUTO_DESC[4] = {"your hands play, nothing by itself", "takes turns with the others (or you)",
                                     "plays its role all the time", "answers, a new instrument every turn"};

bool jamSetupOn() { return jsStep >= 0; }

// a fitting instrument for a role (Free / Drums: the current one)
static int jsRoleWave(int role, int style) {
  bool rocky = style == 1 || style == 2 || style == 3;
  switch (role) {
    case 1: return rocky ? I_GUITAR : style == 4 ? 12 /* Sax */ : 2 /* Saw */;
    case 2: return rocky || style == 5 ? I_GUITAR : 7 /* E-Piano */;
    case 3: return I_BASS;
    case 4: return 18;  // Choir
  }
  return (int)params[P_WAVE];
}

void jamSetupStart(bool leader) {
  if (jsAppliedMs && millis() - jsAppliedMs < 3000) return;  // the jam the setup itself just switched on
  jsLeader = leader;
  jsStepN = 0;
  jsSteps[jsStepN++] = JS_ROLE;
  if (leader) {
    jsSteps[jsStepN++] = JS_STYLE;
    jsSteps[jsStepN++] = JS_TEMPO;
    jsSteps[jsStepN++] = JS_KEY;
    jsSteps[jsStepN++] = JS_SCALE;
  }
  jsSteps[jsStepN++] = JS_INST;
  jsSteps[jsStepN++] = JS_AUTO;
  jsSteps[jsStepN++] = JS_GO;
  jsPos = 0;
  jsStep = jsSteps[0];
  jsRole = constrain((int)params[P_JROLE], 0, 5);
  jsStyle = 0;
  jsBpm = (int)params[P_BPM];
  jsKey = (int)params[P_KEY];
  jsScale = (int)params[P_SCALE];
  jsWave = (int)params[P_WAVE];
  jsAuto = (int)params[P_AUTOJAM];
  jsLastInput = millis();
  menuOpen = false;
  presetBrowse = false;
  emitf("JAMSETUP start %s", leader ? "lead" : "join");
}

void jamSetupClose() {
  jsStep = -1;
}

static void jsApply() {
  if (jsLeader && jsStyle > 0) {
    const JamStyle &s = JS_STYLES[jsStyle];
    changeParam(P_DRSTYLE, s.drum);
  }
  if (jsLeader) {
    changeParam(P_BPM, jsBpm);
    changeParam(P_KEY, jsKey);
    changeParam(P_SCALE, jsScale);
  }
  changeParam(P_JROLE, jsRole);
  if (jsWave != (int)params[P_WAVE]) changeParam(P_WAVE, jsWave);
  switch (jsRole) {
    case 1:  // lead: single notes; a guitar gets its drive
      changeParam(P_HARM, 0);
      changeParam(P_ARP, 0);
      if (jsWave == I_GUITAR) changeParam(P_FXDRIVE, 1);
      break;
    case 2:  // chords from the scale
      changeParam(P_HARM, 1);
      changeParam(P_ARP, 0);
      break;
    case 3:
    case 4:
      changeParam(P_HARM, 0);
      changeParam(P_ARP, 0);
      break;
  }
  if (jsRole == 5) {  // the drummer: drums on, running under the hands
    changeParam(P_DRUMS, 1);
    changeParam(P_DRMODE, 0);
  }  // the others switch their drums off as soon as a drummer is in the jam (jam.ino)
  if ((int)params[P_JAM] == 0) {  // opened from the menu without a jam: start one, leading
    jsAppliedMs = millis() | 1;
    changeParam(P_JAM, 1);
  }
  setParam(P_AUTOJAM, jsAuto);
  printParam(P_AUTOJAM);
  emitf("JAMSETUP done role %s style %s auto %d", JS_ROLES[jsRole], JS_STYLES[jsStyle].name, jsAuto);
  menuToast(jsAuto ? "Let's jam! (auto)" : "Let's jam!");
}

void jamSetupTurn(int dir) {
  jsLastInput = millis();
  switch (jsStep) {
    case JS_ROLE:
      jsRole = (jsRole + dir + 6) % 6;
      jsWave = jsRoleWave(jsRole, jsStyle);
      break;
    case JS_STYLE: {
      jsStyle = (jsStyle + dir + JS_STYLE_N) % JS_STYLE_N;
      const JamStyle &s = JS_STYLES[jsStyle];
      if (jsStyle > 0) {
        jsBpm = s.bpm;
        jsKey = s.key;
        jsScale = s.scale;
      }
      jsWave = jsRoleWave(jsRole, jsStyle);
      break;
    }
    case JS_TEMPO: jsBpm = constrain(jsBpm + dir * 2, 40, 240); break;
    case JS_KEY: jsKey = (jsKey + dir + 13) % 13; break;
    case JS_SCALE: jsScale = (jsScale + dir + 6) % 6; break;
    case JS_INST: jsWave = waveStep(jsWave, dir); break;
    case JS_AUTO: jsAuto = (jsAuto + dir + 4) % 4; break;
  }
}

void jamSetupPress() {
  jsLastInput = millis();
  if (jsStep == JS_GO) {
    jsApply();
    jsStep = -1;
    return;
  }
  jsPos = min(jsPos + 1, jsStepN - 1);
  jsStep = jsSteps[jsPos];
}

void jamSetupHold() {
  jsLastInput = millis();
  if (jsPos == 0) {
    jsStep = -1;
    menuToast("Jam on, setup skipped");
    return;
  }
  jsStep = jsSteps[--jsPos];
}

// loop(): close after a minute without input
void jamSetupTick() {
  if (jsStep >= 0 && millis() - jsLastInput > 60000) jsStep = -1;
}

void drawJamSetup() {
  int w = frame.width(), cx = w / 2;
  frame.fillScreen(C_BG);
  frame.setTextDatum(textdatum_t::middle_center);
  frame.setFont(&fonts::Font0);
  frame.setTextColor(C_ACCENT);
  frame.drawString(jsLeader ? "JAM SESSION - YOU LEAD" : "JAM SESSION - YOU JOIN", cx, 14);
  // progress dots
  for (int i = 0; i < jsStepN; i++) {
    int x = cx + (i - (jsStepN - 1) / 2.0f) * 14;
    if (i == jsPos) frame.fillCircle(x, 30, 4, C_ACCENT);
    else frame.drawCircle(x, 30, 3, i < jsPos ? C_ACCENT : C_LINE);
  }
  const char *title = "", *desc = "";
  char value[40];
  value[0] = 0;
  switch (jsStep) {
    case JS_ROLE:
      title = "Your role";
      snprintf(value, sizeof(value), "%s", JS_ROLES[jsRole]);
      desc = JS_ROLE_DESC[jsRole];
      break;
    case JS_STYLE:
      title = "Music style";
      snprintf(value, sizeof(value), "%s", JS_STYLES[jsStyle].name);
      desc = jsStyle ? "sets drums, tempo, key and scale" : "keeps drums, tempo and key";
      break;
    case JS_TEMPO:
      title = "Tempo";
      snprintf(value, sizeof(value), "%d BPM", jsBpm);
      desc = "everyone in the jam follows";
      break;
    case JS_KEY:
      title = "Key";
      snprintf(value, sizeof(value), "%s", JS_KEYS[constrain(jsKey, 0, 12)]);
      desc = "the root note for everyone";
      break;
    case JS_SCALE:
      title = "Scale";
      snprintf(value, sizeof(value), "%s", JS_SCALES[constrain(jsScale, 0, 5)]);
      desc = jsScale >= 4 ? "five notes: hard to play wrong" : jsScale == 0 ? "free gliding like a theremin" : "the notes everyone plays";
      break;
    case JS_INST:
      title = "Instrument";
      snprintf(value, sizeof(value), "%s", WAVE_NAMES[constrain(jsWave, 0, WAVE_COUNT - 1)]);
      desc = jsWave == jsRoleWave(jsRole, jsStyle) && jsRole ? "suggested for your role" : "turn for another";
      break;
    case JS_AUTO:
      title = "Auto jam";
      snprintf(value, sizeof(value), "%s", JS_AUTOS[constrain(jsAuto, 0, 3)]);
      desc = JS_AUTO_DESC[constrain(jsAuto, 0, 3)];
      break;
    case JS_GO: {
      title = "Ready?";
      snprintf(value, sizeof(value), "Let's jam!");
      static char sum[64];
      snprintf(sum, sizeof(sum), "%s - %s%s%s", JS_ROLES[jsRole], WAVE_NAMES[constrain(jsWave, 0, WAVE_COUNT - 1)],
               jsLeader && jsStyle ? " - " : "", jsLeader && jsStyle ? JS_STYLES[jsStyle].name : "");
      desc = sum;
      break;
    }
  }
  frame.setFont(&fonts::FreeSansBold9pt7b);
  frame.setTextColor(C_MUTED);
  frame.drawString(title, cx, 62);
  frame.setFont(&fonts::FreeSansBold18pt7b);
  if (frame.textWidth(value) > w - 40) frame.setFont(&fonts::FreeSansBold12pt7b);
  frame.setTextColor(C_TEXT);
  frame.drawString(value, cx, 108);
  if (jsStep != JS_GO && jsStep != JS_TEMPO) {  // arrows: there is more to turn through
    frame.fillTriangle(20, 108, 30, 100, 30, 116, C_LINE);
    frame.fillTriangle(w - 20, 108, w - 30, 100, w - 30, 116, C_LINE);
  }
  frame.setFont(&fonts::Font2);
  frame.setTextColor(C_ACCENT);
  frame.drawString(desc, cx, 150);
  frame.setTextDatum(textdatum_t::top_left);
  if (w == 320) drawWheelHints(jsStep == JS_GO ? nullptr : "change", jsStep == JS_GO ? "start" : "next",
                               jsPos ? "back" : "skip");
}
