// Three push buttons (GPIO -> button -> GND, internal pull-ups). Each has an action for a
// short and one for a long press (btn1s/btn1l ...), chosen in the UI (Settings > Buttons).
// Without a long action the short action fires on press (no delay, e.g. tap tempo);
// otherwise on release, or the long action after 0.6 s held.
// Action numbers must match BUTTON_ACTIONS in ui/index.html.

const int BUTTON_PINS[3] = {15, 16, 18};
const int BUTTON_PARAM[3][2] = {{P_BTN1S, P_BTN1L}, {P_BTN2S, P_BTN2L}, {P_BTN3S, P_BTN3L}};
const uint32_t LONG_PRESS_MS = 600;

enum ButtonAction {
  BTN_NONE, BTN_HOLD, BTN_TAP, BTN_MUTE, BTN_PRESET_NEXT, BTN_PRESET_PREV,
  BTN_OCT_UP, BTN_OCT_DOWN, BTN_ARP, BTN_METRO, BTN_S2, BTN_DRIVE, BTN_ECHO, BTN_REVERB,
  BTN_LESLIE, BTN_CLASSIC, BTN_DRUMS, BTN_DRFILL, BTN_DICE, BTN_DICE_PAT, BTN_LOOP_REC, BTN_LOOP_STOP,
  BTN_LOOP_CLEAR, BTN_LIGHTS, BTN_FILTER, BTN_FREEZE, BTN_PEDALS, BTN_PRESETS
};

// On/off state behind an action (-1 = none, e.g. next preset): the knob row marks it, knob presses show it
int actionParam(int action) {
  switch (action) {
    case BTN_HOLD: return P_HOLD;
    case BTN_MUTE: return P_MUTE;
    case BTN_ARP: return P_ARP;
    case BTN_METRO: return P_MET;
    case BTN_S2: return P_S2ON;
    case BTN_DRIVE: return P_FXDRIVE;
    case BTN_FILTER: return P_FXFILT;
    case BTN_FREEZE: return P_FXFRZ;
    case BTN_ECHO: return P_FXECHO;
    case BTN_REVERB: return P_FXREV;
    case BTN_LESLIE: return P_LSPEED;
    case BTN_DRUMS: return P_DRUMS;
  }
  return -1;
}

void buttonsSetup() {
  if (boardV2) {  // no buttons; GPIO 16 = headphone detect, a pull-up would mute the speaker (board.ino)
    pinMode(16, INPUT);
    return;
  }
  for (int i = 0; i < 3; i++) pinMode(BUTTON_PINS[i], INPUT_PULLUP);
}

void toggleParam(int p) {
  setParam(p, params[p] > 0.5f ? 0 : 1);
  soundEdit(p);
  printParam(p);
}

// Tap tempo: average of the last taps (a pause of 2 s starts over), like the UI button
void tapTempo(uint32_t when) {
  static uint32_t taps[5];
  static int count = 0;
  if (count && when - taps[count - 1] > 2000) count = 0;
  if (count == 5) {
    memmove(taps, taps + 1, 4 * sizeof(uint32_t));
    count = 4;
  }
  taps[count++] = when;
  lastTapMs = millis() | 1;  // the LED rings flash on every tap
  if (count < 2) return;
  float bpm = 60000.0f / ((float)(taps[count - 1] - taps[0]) / (count - 1));
  setParam(P_BPM, roundf(bpm));
  printParam(P_BPM);
}

void runButtonAction(int action, uint32_t pressedAt) {
  switch (action) {
    case BTN_HOLD: toggleParam(P_HOLD); return;  // hold and mute are never saved
    case BTN_MUTE: toggleParam(P_MUTE); return;
    case BTN_TAP: tapTempo(pressedAt); break;
    case BTN_PRESET_NEXT: emit("INPUT button/knob action: next preset"); batchBegin(); presetStep(1); batchEnd(); break;
    case BTN_PRESET_PREV: emit("INPUT button/knob action: previous preset"); batchBegin(); presetStep(-1); batchEnd(); break;
    case BTN_OCT_UP:
    case BTN_OCT_DOWN: {
      // shift the playing range by an octave, keeping its top within the keyboard (B8)
      float top = 119.0f - params[P_OCT] * 12.0f;  // B8 = 119
      float lo = params[P_LO] + (action == BTN_OCT_UP ? 12 : -12);
      setParam(P_LO, constrain(lo, PARAM_DEFS[P_LO].min, fmaxf(top, PARAM_DEFS[P_LO].min)));
      printParam(P_LO);
      break;
    }
    case BTN_ARP: {  // off <-> the last used mode (repeat if none yet)
      static float lastMode = 5;
      if (params[P_ARP] > 0.5f) {
        lastMode = params[P_ARP];
        setParam(P_ARP, 0);
      } else {
        setParam(P_ARP, lastMode);
      }
      printParam(P_ARP);
      break;
    }
    case BTN_METRO: toggleParam(P_MET); break;
    case BTN_S2: toggleParam(P_S2ON); break;
    case BTN_DRIVE: toggleParam(P_FXDRIVE); break;
    case BTN_ECHO: toggleParam(P_FXECHO); break;
    case BTN_REVERB: toggleParam(P_FXREV); break;
    case BTN_LESLIE: toggleParam(P_LSPEED); break;  // slow <-> fast, the rotors ramp
    case BTN_DRUMS: toggleParam(P_DRUMS); break;
    case BTN_DRFILL: drumFillOnce(); return;  // a fill up to the next bar line
    case BTN_DICE: handleDiceCommand("sound"); return;
    case BTN_DICE_PAT: handleDiceCommand("pattern"); return;
    case BTN_LOOP_REC: loopRequest(1); return;
    case BTN_LOOP_STOP: loopRequest(2); return;
    case BTN_LOOP_CLEAR: loopRequest(3); return;
    case BTN_FILTER: toggleParam(P_FXFILT); return;
    case BTN_FREEZE: toggleParam(P_FXFRZ); return;
    case BTN_PEDALS:  // the pedal board, again = close it
      if (pedalView) pedalView = false;
      else {
        pedalsOpen();
        pedalFromPlay = pedalView;
      }
      return;
    case BTN_PRESETS:  // the preset browser (turn = next sound), again = close it
      presetBrowseToggle();  // encoder.ino (presetBrowse lives there)
      return;
    case BTN_LIGHTS: {  // next light mode
      char t[32];
      changeParam(P_RINGMODE, ((int)params[P_RINGMODE] + 1) % LIGHT_MODE_COUNT);
      snprintf(t, sizeof(t), "Light: %s", LIGHT_MODE_NAMES[(int)params[P_RINGMODE]]);
      menuToast(t);
      return;
    }
    case BTN_CLASSIC:  // panic: back to the classic theremin sound
      batchBegin();
      presetClassic();
      sendAllParams();
      presetList();
      batchEnd();
      break;
    default: return;
  }
  markDirty();
}

// Called from loop() every ~5 ms
void buttonsTick() {
  static bool down[3] = {false, false, false};
  static bool longFired[3] = {false, false, false};
  static uint32_t changed[3] = {0, 0, 0}, pressedAt[3] = {0, 0, 0};
  if (boardV2) return;
  uint32_t now = millis();
  for (int i = 0; i < 3; i++) {
    if (i == 0 && buttonPin15Taken) continue;  // GPIO 15 = interrupt of the knob chip (board V2 has no buttons)
    int shortAction = (int)params[BUTTON_PARAM[i][0]];
    int longAction = (int)params[BUTTON_PARAM[i][1]];
    bool pressed = digitalRead(BUTTON_PINS[i]) == LOW;
    if (pressed != down[i] && now - changed[i] > 30) {  // 30 ms debounce
      changed[i] = now;
      down[i] = pressed;
      if (pressed) {
        pressedAt[i] = now;
        longFired[i] = false;
        if (longAction == BTN_NONE) runButtonAction(shortAction, now);
      } else if (longAction != BTN_NONE && !longFired[i]) {
        runButtonAction(shortAction, pressedAt[i]);
      }
    }
    if (down[i] && longAction != BTN_NONE && !longFired[i] && now - pressedAt[i] > LONG_PRESS_MS) {
      longFired[i] = true;
      runButtonAction(longAction, pressedAt[i]);
    }
  }
}

// Diagnostics: "btn" prints the pin levels (1 = released, 0 = pressed or shorted to GND),
// "btn <1-3> short|long" runs that button's action as if it were pressed
void handleButtonCommand(char *args) {
  char *num = strtok(args, " \t");
  char *kind = strtok(nullptr, " \t");
  if (!num) {
    emitf("BTN pins %d %d %d", digitalRead(BUTTON_PINS[0]), digitalRead(BUTTON_PINS[1]),
          digitalRead(BUTTON_PINS[2]));
    return;
  }
  int i = atoi(num) - 1;
  if (i < 0 || i > 2) {
    emit("ERR usage: btn | btn <1-3> short|long");
    return;
  }
  bool isLong = kind && !strcmp(kind, "long");
  runButtonAction((int)params[BUTTON_PARAM[i][isLong ? 1 : 0]], millis());
  emitf("OK btn %d %s", i + 1, isLong ? "long" : "short");
}
