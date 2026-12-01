// USB-MIDI out on the native USB port ("USB" socket), e.g. into Logic or Ableton.
// Needs USBMode=default (TinyUSB) in the FQBN; upload and Serial stay on the UART port.
//
// Sends (channel = param "midich"):
//   Note On/Off  for the note that sounds (incl. arpeggio steps and hold), if "midinotes"
//   Pitch bend   fine pitch in continuous scale mode (bend range +-2 semitones), if "midibend"
//   CC <midicc>  hand distance, near = 127 (midicc 0 = off)
//   CC <s2cc>    second sensor position (see mod.ino)
//
//   MIDI clock   24 per quarter note + Start (at the next bar) / Stop, if "mclkout" (see below)
// Receives (USB-MIDI): MIDI clock, Start, Continue, Stop, if "mclkin": Turemin then follows the
// external tempo and beat position (arpeggiator, metronome, tremolo/filter-LFO sync).
//
// The audio task and loop() only queue events; midiTask does the USB writes and reads.
// Every message also goes out of the 3.5 mm TRS jack (MIDI Type B, 31250 baud) if "miditrs".
#if ARDUINO_USB_MODE
#error "USB-MIDI needs USBMode=default (USB-OTG/TinyUSB) in the FQBN"
#endif
#include "USB.h"
#include "USBMIDI.h"
#include "tusb.h"  // tud_mounted / tud_connect / tud_disconnect (usbAttachTick)

USBMIDI midi("Turemin");
QueueHandle_t midiQueue;

enum { MIDI_NOTE_ON = 0x90, MIDI_NOTE_OFF = 0x80, MIDI_CC = 0xB0, MIDI_BEND = 0xE0,
       MIDI_CLOCK = 0xF8, MIDI_START = 0xFA, MIDI_CONTINUE = 0xFB, MIDI_STOP = 0xFC };  // real-time: 1 byte

void midiClockIn(uint8_t rt);

// Any MIDI output in use: USB ("midi") or the jack ("miditrs"). Notes, CCs and clock are only generated
// then; each output has its own switch (the jack works with USB-MIDI off).
bool midiOutOn() {
  return params[P_MIDI] > 0.5f || params[P_MIDITRS] > 0.5f;
}

// Events are packed into one uint32: type << 16 | data1 << 8 | data2
inline void midiQueueEvent(uint8_t type, uint8_t a, uint8_t b) {
  uint32_t ev = (uint32_t)type << 16 | (uint32_t)a << 8 | b;
  xQueueSend(midiQueue, &ev, 0);  // never block the caller; drop if full
}

// ---- MIDI in (#70): keys play the voice (mono, last note wins), pads on channel 10 play the drums ----
static uint8_t keyStack[16], keyCount = 0;
static bool sustainDown = false;

static void keyUpdate() {
  if (keyCount) {
    keyNote = keyStack[keyCount - 1];
    keyHeld = true;
  } else if (!sustainDown) keyHeld = false;  // sustain: the last note keeps sounding
}

static int padDrum(uint8_t n) {  // General MIDI drum notes -> kick, snare, hat, open hat/crash, clap, perc, tom
  switch (n) {
    case 35: case 36: return 0;
    case 37: case 38: case 40: return 1;
    case 42: case 44: return 2;
    case 46: case 49: case 51: case 52: case 55: case 57: case 59: return 3;
    case 39: return 4;
    case 41: case 43: case 45: case 47: case 48: case 50: return 6;
  }
  return 5;
}

void midiInMessage(uint8_t status, uint8_t a, uint8_t b) {
  if (params[P_MIDIIN] < 0.5f) return;
  uint8_t type = status & 0xF0, ch = (status & 0x0F) + 1;
  int want = (int)params[P_MIDIINCH];
  if (ch == 10 && (type == MIDI_NOTE_ON) && b > 0) {  // pads
    drumHit(min(padDrum(a), drums::NUM_DRUMS - 1), b / 127.0f);
    return;
  }
  if (ch == 10 || (want && ch != want)) return;
  if (type == MIDI_NOTE_ON && b > 0) {
    for (int i = 0; i < keyCount; i++)
      if (keyStack[i] == a) {  // pressed again: to the top
        memmove(&keyStack[i], &keyStack[i + 1], keyCount - i - 1);
        keyCount--;
        break;
      }
    if (keyCount == sizeof(keyStack)) {
      memmove(keyStack, keyStack + 1, keyCount - 1);
      keyCount--;
    }
    keyStack[keyCount++] = a;
    if (keyCount == 1) keyStrikes = keyStrikes + 1;  // detached: a new attack (legato = glide, like the hand)
    keyUpdate();
  } else if (type == MIDI_NOTE_OFF || type == MIDI_NOTE_ON) {
    for (int i = 0; i < keyCount; i++)
      if (keyStack[i] == a) {
        memmove(&keyStack[i], &keyStack[i + 1], keyCount - i - 1);
        keyCount--;
        break;
      }
    keyUpdate();
  } else if (type == MIDI_BEND) {
    keyBend = ((int)(b << 7 | a) - 8192) / 8192.0f * params[P_BENDRNG];
  } else if (type == MIDI_CC) {
    if (a == 1) midiWheel = b / 127.0f;  // mod wheel / strip
    else if (a == 64) {                  // sustain pedal
      sustainDown = b >= 64;
      keyUpdate();
    } else if (a == 123 || a == 120) {   // all notes / sound off
      keyCount = 0;
      sustainDown = false;
      keyUpdate();
    }
  }
}

void midiTask(void *) {
  uint32_t ev;
  while (true) {
    midiEventPacket_t in;
    while (!usbHostMode && midi.readPacket(&in)) {  // incoming USB-MIDI: clock / transport, and a keyboard (MIDI in)
      uint8_t cin = in.header & 0x0F;
      if (cin == 0x0F && in.byte1 >= MIDI_CLOCK) midiClockIn(in.byte1);
      else if (cin >= 0x08 && cin <= 0x0E) midiInMessage(in.byte1, in.byte2, in.byte3);
    }
    if (xQueueReceive(midiQueue, &ev, 1) != pdTRUE) continue;  // 1 tick: poll the input every ~1 ms
    uint8_t type = ev >> 16, a = ev >> 8, b = ev;
    bool usb = params[P_MIDI] > 0.5f && !usbHostMode;  // host mode: the port belongs to the keyboard
    if (type >= 0xF0) {  // real-time (clock): one byte, no channel
      if (params[P_MIDITRS] > 0.5f) Serial1.write(type);
      if (usb) {
        midiEventPacket_t p = {0x0F, type, 0, 0};
        midi.writePacket(&p);
      }
      continue;
    }
    uint8_t ch = (uint8_t)params[P_MIDICH];
    if (params[P_MIDITRS] > 0.5f) {  // same message on the TRS jack (serial MIDI, 3 bytes)
      uint8_t msg[3] = {(uint8_t)(type | ((ch - 1) & 0x0F)), a, b};
      if (type == MIDI_NOTE_OFF) msg[2] = 0;
      Serial1.write(msg, 3);
    }
    if (!usb) continue;
    switch (type) {
      case MIDI_NOTE_ON:
        midi.noteOn(a, b, ch);
        break;
      case MIDI_NOTE_OFF:
        midi.noteOff(a, 0, ch);
        break;
      case MIDI_CC:
        midi.controlChange(a, b, ch);
        break;
      case MIDI_BEND:
        midi.pitchBend((uint16_t)(a << 7 | b), ch);  // 14 bit, 8192 = center
        break;
    }
  }
}

void startMidi() {
  midiQueue = xQueueCreate(64, sizeof(uint32_t));
  // TRS MIDI out (Type B): TX on GPIO 17 -> 10 ohm -> ring; 3V3 -> 33 ohm -> tip; sleeve GND (WIRING.md)
  Serial1.begin(31250, SERIAL_8N1, -1, MIDI_TX_PIN);
  usbHostMode = params[P_USBHOST] > 0.5f;
  if (usbHostMode) usbHostStart();  // usbhost.ino: a keyboard on the USB-C port (no USB-MIDI device then)
  else {
    USB.productName("Turemin");
    USB.manufacturerName("Turemin");
    midi.begin();
    USB.begin();
  }
  xTaskCreatePinnedToCore(midiTask, "midi", 2048, nullptr, 3, nullptr, 0);
}

// Board V2.5: plugged in while running = no power, not recognised (2026-11-27). The D+ pull-up of the ESP32 (on as
// soon as USB.begin() runs, there is no VBUS sense) feeds about 2.5-3 V through the ESD diode array U1 (USBLC6, pin 5 on
// VBUS_F) back onto the connector's VBUS. A USB-C source (Mac, USB-C charger) switches VBUS on only from vSafe0V (< 0.8 V),
// so it never does. A restart worked because the pull-up is off while booting. Until a host has set us up, drop the pull-up
// for 1.5 s every 6 s: VBUS falls, the source switches on, we connect again. Fix in hardware: U1 pin 5 not on VBUS (#53).
void usbAttachTick() {
  if (usbHostMode || !boardV2) return;
  static uint32_t lastOk = 0, offAt = 0;
  static bool off = false, said = false;
  uint32_t now = millis();
  if (off) {
    if (now - offAt > 1500) {
      tud_connect();
      off = false;
      lastOk = now;
    }
    return;
  }
  // tud_ready = set up and not suspended: after unplugging, TinyUSB keeps "mounted" and only sees a suspended bus (no VBUS
  // sense), so tud_mounted() alone never let this start (tested 2026-11-27). A sleeping Mac also suspends: then the Turemin
  // reconnects every 7.5 s, which it ignores.
  if (tud_ready() || now < 10000) {  // a computer has us (or still starting): nothing to do
    lastOk = now;
    said = false;
    return;
  }
  if (now - lastOk > 6000) {
    if (!said) emit("USB not set up by a host: releasing D+ now and then (VBUS back-feed, board V2.5)");
    said = true;
    tud_disconnect();
    off = true;
    offAt = now;
  }
}

// "midi test": C4 E4 G4 C5 (velocity 100, 300 ms each) on the MIDI channel, USB and TRS jack alike.
// For checking a cable / the jack without playing. Its own short task, so nothing waits for it.
void midiTestTask(void *) {
  static const uint8_t NOTES[4] = {60, 64, 67, 72};
  for (uint8_t n : NOTES) {
    midiQueueEvent(MIDI_NOTE_ON, n, 100);
    vTaskDelay(pdMS_TO_TICKS(300));
    midiQueueEvent(MIDI_NOTE_OFF, n, 0);
    vTaskDelay(pdMS_TO_TICKS(60));
  }
  vTaskDelete(nullptr);
}

void midiTest() {
  xTaskCreatePinnedToCore(midiTestTask, "miditest", 2048, nullptr, 2, nullptr, 0);
  emitf("MIDI test: C4 E4 G4 C5 on channel %d, USB%s", (int)params[P_MIDICH],
        params[P_MIDITRS] > 0.5f ? " + 3.5 mm jack" : " (jack off)");
}

// Called once per audio block with the note that should sound now (-1 = none).
// retrigger = a new strike on the same note (arpeggio step, instrument pluck).
void midiUpdateNote(float noteNow, bool sounding, bool retrigger, bool continuous) {
  static int current = -1;
  static int16_t lastBend = 0;
  bool enabled = midiOutOn() && params[P_MIDINOTES] > 0.5f;
  int want = enabled && sounding ? constrain((int)roundf(noteNow), 0, 127) : -1;

  if (want != current || (retrigger && want >= 0)) {
    if (current >= 0) midiQueueEvent(MIDI_NOTE_OFF, current, 0);
    if (want >= 0) midiQueueEvent(MIDI_NOTE_ON, want, midiNoteVelocity);
    current = want;
  }

  // Fine pitch around the held note, +-2 semitones = full bend range
  int16_t bend = 0;
  if (want >= 0 && continuous && params[P_MIDIBEND] > 0.5f) {
    bend = constrain((int)((noteNow - want) / 2.0f * 8191), -8192, 8191);
  }
  if (abs(bend - lastBend) > 16 || (bend == 0 && lastBend != 0)) {
    uint16_t v = bend + 8192;
    midiQueueEvent(MIDI_BEND, v >> 7, v & 0x7F);
    lastBend = bend;
  }
}

// Sends hand position x (0..1) as CC `cc` (0 = off). slot 0 = sensor 1, slot 1 = sensor 2.
void midiUpdateCC(int slot, int cc, float x) {
  static int last[2] = {-1, -1};
  if (!midiOutOn() || cc <= 0) return;
  int value = constrain((int)roundf(x * 127), 0, 127);
  if (value != last[slot]) {
    midiQueueEvent(MIDI_CC, cc, value);
    last[slot] = value;
  }
}

// ---------- MIDI clock ----------
// In: midiTask timestamps every clock; the audio task reads tempo and position.
portMUX_TYPE clockMux = portMUX_INITIALIZER_UNLOCKED;
int64_t clkLastUs = 0;      // time of the last clock tick
float clkIntervalUs = 0;    // smoothed time between ticks
long clkTicks = -1;         // ticks since Start (-1: Start received, the next tick is beat 1)
bool clkRunning = false;    // between Start/Continue and Stop
volatile float clkBpmNow = 0;     // external tempo while a clock arrives, else 0
volatile bool clkPresent = false;  // any clock in the last 0.3 s (then Turemin sends none itself)

// Out: derived from the audio task's transport, so it is locked to the arpeggiator and metronome.
// Called once per audio block (1.45 ms; one clock tick lasts >= 10 ms up to 240 bpm).
// Start is sent at the next bar line (metronome beats per bar), Stop when switched off.
// Nothing is sent while an external clock arrives (no echo back to the master).
void midiClockTick(double quarterPos, bool eighthBeats) {
  static long lastTick = -1;
  static bool startPending = true, started = false;
  bool on = midiOutOn() && params[P_MCLKOUT] > 0.5f && !clkPresent;
  long tick = (long)floor(quarterPos * 24);
  if (!on) {
    if (started) midiQueueEvent(MIDI_STOP, 0, 0);
    started = false;
    startPending = true;
  }
  if (tick == lastTick) return;
  lastTick = tick;
  if (!on) return;
  long barTicks = max(1, (int)params[P_MBEATS]) * (eighthBeats ? 12 : 24);
  if (startPending && tick % barTicks == 0) {
    midiQueueEvent(MIDI_START, 0, 0);
    startPending = false;
    started = true;
  }
  midiQueueEvent(MIDI_CLOCK, 0, 0);
}

void midiClockIn(uint8_t rt) {
  if (params[P_MCLKIN] < 0.5f) return;
  int64_t now = esp_timer_get_time();
  portENTER_CRITICAL(&clockMux);
  if (rt == MIDI_CLOCK) {
    int64_t dt = now - clkLastUs;
    if (clkLastUs && dt > 2000 && dt < 125000) {  // 20..1250 bpm; a pause restarts the average
      clkIntervalUs = clkIntervalUs > 0 ? clkIntervalUs + (dt - clkIntervalUs) * 0.1f : (float)dt;
    }
    clkLastUs = now;
    if (clkRunning) clkTicks++;
  } else if (rt == MIDI_START) {
    clkTicks = -1;
    clkRunning = true;
  } else if (rt == MIDI_CONTINUE) {
    clkRunning = true;
  } else if (rt == MIDI_STOP) {
    clkRunning = false;
  }
  portEXIT_CRITICAL(&clockMux);
}

// Audio task, once per block. Returns the external tempo (0 = none, use the own tempo) and sets
// quarter to the clock's position in quarter notes while it runs (else -1). If ticks stop
// arriving, the own transport carries on at the last tempo (no standstill).
float midiClockFollow(double &quarter) {
  quarter = -1;
  if (params[P_MCLKIN] < 0.5f) {
    clkBpmNow = 0;
    clkPresent = false;
    return 0;
  }
  portENTER_CRITICAL(&clockMux);
  int64_t last = clkLastUs;
  float interval = clkIntervalUs;
  long ticks = clkTicks;
  bool running = clkRunning;
  portEXIT_CRITICAL(&clockMux);
  int64_t since = esp_timer_get_time() - last;
  clkPresent = last && since < 300000;
  if (!clkPresent || interval <= 0) {  // no clock for 0.3 s (or tempo not known yet): own tempo
    clkBpmNow = 0;
    return 0;
  }
  if (running && ticks >= 0 && since < 2 * interval) quarter = (ticks + fminf((float)since / interval, 0.999f)) / 24.0;
  clkBpmNow = 60e6f / (interval * 24);
  return clkBpmNow;
}
// loop(): show the followed tempo as "bpm" (UI, display); not saved, the own tempo takes over at that value
void midiClockShowTempo() {
  static uint32_t last = 0;
  if (millis() - last < 250) return;
  last = millis();
  float b = clkBpmNow;
  if (b > 0 && fabsf(b - params[P_BPM]) >= 0.5f) {
    setParam(P_BPM, roundf(b));
    printParam(P_BPM);
  }
}

void midiClockStatus() {
  portENTER_CRITICAL(&clockMux);
  long ticks = clkTicks;
  bool running = clkRunning;
  portEXIT_CRITICAL(&clockMux);
  float b = clkBpmNow;
  if (b > 0) {
    emitf("CLOCK out %s in on ext %.1f bpm %s ticks %ld", params[P_MCLKOUT] > 0.5f ? "on" : "off", b,
          running ? "running" : "stopped", ticks);
  } else {
    emitf("CLOCK out %s in %s ext none bpm %g", params[P_MCLKOUT] > 0.5f ? "on" : "off",
          params[P_MCLKIN] > 0.5f ? "on" : "off", (float)params[P_BPM]);
  }
}
