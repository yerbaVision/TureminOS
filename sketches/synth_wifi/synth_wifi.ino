// Turemin: theremin-style synth with WiFi control: VL53L0X distance -> pitch on MAX98357A (I2S).
// Controllable over Serial (115200) and over WiFi (web UI + WebSocket at /ws).
//
// WiFi: the board always runs its own access point (see config.h). Optionally it also
// joins a home network; credentials are entered in the web UI and stored in NVS.
// Web UI: http://turemin.local or the IP shown in the "NET" line.
// The UI is ui/index.html, embedded as gzip by tools/embed_ui.py -> ui_html.h.
//
// Protocol (Serial and WebSocket, one command per line):
//   set <key> <value>        change a parameter, answer "P <key> <value>"
//   get                      all parameters as "P <key> <value>", "NET ...", then "P end"
//   save                     store parameters in flash (NVS)
//   defaults                 restore default parameters
//   qr [0|1|2|off]           QR codes on the display (join WiFi / open app)
//   play <note> [ms]         test note without a hand (default 1 s)
//   osc [ip <a.b.c.d>|auto | here]  OSC target (see osc.ino)
//   btn [<1-3> short|long]   button pin levels / run a button's action (diagnostics)
//   autosave off|on          autosave (2 s after the last change) off/on until the next reboot (tests)
//   stats                    audio render time per block (budget ~1451 us)
//   net                      network status line "NET ..."
//   wifi\t<ssid>\t<pass>     join a home network (tab separated), stored in NVS
//   wifiscan                 list the networks in range: "WIFISCAN <rssi> <secured> <name>" ... "WIFISCAN end"
//   mem                      free internal RAM and PSRAM (the network needs ~30 KB internal RAM free)
//   wifioff                  forget the home network
//   radiooff                 switch the WiFi radio off until reboot (audio noise test)
//   meter on|off             output level 10x per second (diagnostics):
//                            "LVL <rms> <dBFS> <quietest 12 ms while a hand played> <hand blocks> <underruns>"
//   sensor1 off|on           stop/start sensor 1's laser (audio noise test, use with hold)
//   hue <sub> [arg]          Philips Hue, see hue.ino
//   preset <sub> [args]      sound presets, see presets.ino
//   calib 1|2|cancel         range calibration by gesture (calib.ino)
//   panic                    back to the classic theremin sound, all notes off (presets.ino)
//   clock                    MIDI clock status "CLOCK out .. in .. ext <bpm>|none ..." (midi.ino)
// Firmware updates over WiFi: ArduinoOTA (password from NVS, see loadSecrets in updater.ino),
//   and from GitHub releases: update [check|install] (updater.ino)
//   secrets [ap|ota <pw>]    show / set the AP and OTA passwords (USB cable only)
// Second sensor (modulation, freely assignable): see mod.ino
// USB-MIDI out on the native USB port: see midi.ino (needs USBMode=default)
// Status lines (~20/s):
//   "<ms> ms  <mm> mm  (status <s>)  <hz> Hz  <note>"  or  "<ms> ms  Out of range"
//
// Sensor: SDA=GPIO8, SCL=GPIO9. I2S: BCLK=GPIO4, LRC=GPIO5, DIN=GPIO6. LED: GPIO48.
#include <Wire.h>
#include <Adafruit_VL53L0X.h>
#include <driver/i2s_std.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <ESPmDNS.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoOTA.h>
#include "config.h"
#include "version.h"
#include "nvs.h"
#include "ui_html.h"
#include "games_html.h"  // games for a big screen (ui/games.html), served at /games and /pong
#ifndef TUREMIN_RELEASE
#include "lab_html.h"  // Design Lab (ui/lab.html): UI candidates, served at /lab (own builds only, #28: ~50 KB)
#endif
#include "voice.h"
#include "fx.h"
#include "fastmath.h"
#include "wavetable.h"
const int W_WAVETABLE = 20;  // morphing wavetable (wavetable.h), a synth wave like 0..4
#include "organ.h"
#include "drums.h"
#include "display_cfg.h"  // here so the auto-prototypes for display.ino know its types
#include "logo_bitmap.h"  // start logo (tools/make_logo_assets.py)
#include "icons.h"        // home screen icons
#include "menu_types.h"   // encoder menu (encoder.ino)
#include "lang_texts.h"   // texts in English / Deutsch / Español (lang.ino)
#include "menu_tx.h"      // menu labels in Deutsch / Español (tools/gen_menu_tx.py)
#include "help_tx.h"      // help tips per menu entry, EN/DE/ES (tools/gen_help.py from tools/help_texts.py, #75)
#include "whatsnew.h"     // the What's new page + new menu entries (tools/gen_whatsnew.py from CHANGELOG.md, #84)
#include "fxtail.h"       // echo + reverb on core 0 (fxtail.ino)
#include "hiscore.h"      // highscore entries (hiscore.ino)
#include <esp_task_wdt.h>
#include "alles1.h"       // Alles1 party mode: portals (alles1.ino)
#include <DNSServer.h>
#include "esp32-hal-tinyusb.h"  // usb_persist_restart: "bootloader" command (commands.ino)
#include "driver/rmt_tx.h"  // LED rings: RMT with DMA (lights.ino)
#include "usb/usb_host.h"  // USB host mode: a MIDI keyboard directly on the USB-C port (usbhost.ino, #71)
const int MIDI_TX_PIN = 17;   // TRS MIDI out (Type A)
const int W_ORGAN = 21;      // tonewheel organ with drawbars (organ.h), also a synth wave
const int W_JUNO = 25;       // JUNO voice (internal test name): saw + pulse + sub + noise into a 4-pole ladder, a synth wave
const int W_KR106 = 26;      // KR-106 (Juno-60/106 emulation, GPL-3.0, internal tests only: silent in release builds), kr106.ino
const int W_QUENA = 28;      // Andean notched flute: all harmonics (open pipe) + breath, a synth wave
const int W_PANFLUTE = 29;   // pan flute (zampoña / siku): odd harmonics (stopped pipe) + more breath, a synth wave
const int W_SHEPARD = 30;    // Shepard tone: seven octaves under a bell curve that glide on forever (shrate), a synth wave
const int WAVE_COUNT = 31;
// Preset slots (presets.ino). Here, not in presets.ino: encoder.ino (compiled before it) sizes its menu list with it.
// 32 until set 14 (37 factory sounds); 48 costs 16 x 28 B of presetInfo + 16 x 25 B of the menu list in internal RAM.
// (2026-11-10: the menu list stayed [32] and the 33rd..37th name overwrote the encoder's counter: restart on every menu open)
const int PRESET_SLOTS_MAX = 48;
const int MOD_TARGET_LAST = 35;  // highest index in MOD_TARGETS (mod.ino) / TARGET_NAMES (display.ino), 30 Tension, 31 Rise speed, 32 Ring freq, 33 Whammy, 34/35 Sweep amount/speed
// Order of the instruments when turning through them (device) and in the app's picker: by family, not by number
// (the numbers stay, presets store them). Theremin · analog · digital · keys · bells · organ · winds · bass & voice
const int8_t WAVE_ORDER[WAVE_COUNT] = {22, 0, 2, 3, 1, 25, 19, 26, 20, 23, 30, 7, 16, 5, 15, 14, 6, 8, 24, 27, 4, 21, 17,
                                       10, 28, 29, 11, 12, 13, 9, 18};
int waveStep(int wave, int dir) {  // the instrument dir places away in WAVE_ORDER (wraps)
  int at = 0;
  for (int i = 0; i < WAVE_COUNT; i++) if (WAVE_ORDER[i] == wave) at = i;
  return WAVE_ORDER[((at + dir) % WAVE_COUNT + WAVE_COUNT) % WAVE_COUNT];
}
// Sound categories (pcat, presets.ino): the device browses presets in this order, the app groups them
const int CATEGORY_COUNT = 12;
const char *const CATEGORY_NAMES[CATEGORY_COUNT] = {"Other", "Theremin", "Lead", "Bass", "Pads & strings", "Keys",
                                                    "Bells & mallets", "Organ", "Voice", "Rhythm & arp", "FX & fun",
                                                    "Cinematic"};   // instruments (P_WAVE 0..WAVE_COUNT-1, WAVE_NAMES in display.ino)
const int W_PLAITS = 23;     // Mutable Instruments Plaits, 24 engines (plaits.ino, src/plaits), a synth wave
const int W_THEREMIN = 22;   // theremin wave like a Moog Etherwave: brightness + waveform (thbri, thwave)

const uint8_t I2S_BCLK = 4;
const uint8_t I2S_LRC = 5;
const uint8_t I2S_DIN = 6;
// second I2S output for the speaker amp (param i2s2): sharing 4/5/6 with the PCM5102A made the MAX98357A chop and
// crackle on the breadboard (alone it was clean, the line-out always was), 2026-10-28
const uint8_t I2S2_BCLK = 41, I2S2_LRC = 42, I2S2_DIN = 2;
const uint8_t LED_PIN = 48;
const uint8_t BOOT_BUTTON = 0;  // toggles hold

const uint32_t SAMPLE_RATE = 44100;
const int BLOCK = 64;                  // frames per control block (~1.5 ms)
const float MAX_AMPLITUDE = 12000.0f;  // output at vol = 1.0
const int DELAY_MAX = SAMPLE_RATE;     // longest echo time: 1 s
const int DELAY_BUF = 2 * DELAY_MAX;   // echo buffer (PSRAM): ping-pong also reads at twice the echo time
const int SINE_SIZE = 2048;
const float PI_F = 3.14159265f;  // Arduino's PI is a double; the S3 FPU only does float

#include "params.h"  // parameter ids and their table (keys, defaults, ranges)

// Written by loop()/commands, read by the audio task.
// Aligned 32-bit floats are read/written atomically on the ESP32.
volatile float params[P_COUNT];
volatile uint8_t midiNoteVelocity = 100;  // accented pattern steps play harder (midi.ino)
volatile float pitchPos = 0;  // pitch hand in its range, 0 low .. 1 high: colour of the board LED and the particles
volatile float targetSemi = 45;  // MIDI note number (fractional when not quantized)
volatile bool handPresent = false;
// Duo (duo.ino): the left (mod) hand plays a second, simple synth voice instead of modulating (duo 1)
volatile float duoTarget = 48;    // its note (MIDI number)
volatile bool duoPresent = false; // a hand is over the left sensor
volatile float uiCustomHz = 0, uiCustomMs = 0;  // uiTickReq 5: a blip of this pitch/length (tutorial scan)
volatile uint8_t uiTickReq = 0;   // menu click sound to play (audio.ino): 1 turn, 2 press, 3 back, 4 end of list
char presetName[24] = "";       // name of the loaded preset ("" = none), for the display
volatile bool soundEdited = false;  // changed by hand since the sound was loaded: the display shows "Name*" (presets.ino)
volatile uint32_t lastBeatMs = 0;
// Encoder menu (encoder.ino), drawn by display.ino
volatile bool menuOpen = false, menuEdit = false;
volatile int menuSel = 0;
volatile uint32_t volumeShownUntil = 0;  // volume overlay after turning in the normal view
const int QR_SOON = 20, QR_SHARE = 30, QR_PACKS = 40;  // qrPage: single QR cards (display.ino drawQrCard)
int soonIdx = 0;                        // which "coming soon" feature was picked (SOON_NAMES)
char *shareBuf = nullptr;               // "sound + …" collects a shared sound in pieces (PSRAM, 1 KB)
volatile float bossaTarget = 0;         // tutorial bossa nova: 1 = playing (bossa.ino), the audio task fades
float bossaGain = 0;
char userNick[12] = "";                 // the player as the tutorial got to know them (lang.ino, NVS "user")
int userGen = -1, userJob = -1;
volatile bool pedalView = false;        // the pedal board on the display (pedals.ino)
bool pedalFromPlay = false;             // opened from the play view (menu knob hold / a knob): holding closes it to there
int pedalSel = 0;
const int PEDAL_COUNT = 19;             // = PEDALS in pedals.ino (commands.ino is compiled before it)
volatile uint32_t nearbyPromptUntil = 0;  // "I sense another Turemin nearby" card on the display (nearby.ino)
char sassText[96] = "";                // the Turemin's comment in the bubble (persona.ino)
volatile uint32_t sassUntil = 0;
volatile bool standbyOn = false;        // the Turemin sleeps (standby.ino): display 10 %, rings off, poops
bool faceClosed = false;                // drawFace: eyes as closed lines (games.ino)
volatile int qrPage = -1;  // "Connect phone" QR codes on the display (-1 = off, see display.ino)  // millis() of the last metronome beat (display flash)
// "play <note> [ms]": test note without a hand (diagnostics, e.g. level/CPU measurements)
volatile uint32_t testNoteUntil = 0;
// MIDI in (midi.ino, #70): a keyboard is a second "pitch hand" with priority (audio.ino), mod wheel = the mod hand (sensors.ino)
volatile bool keyHeld = false;          // a key (or sustain) holds a note
volatile float keyNote = 60;            // its MIDI note
volatile float keyBend = 0;             // pitch bend, semitones
bool usbHostMode = false;               // "usbhost" 1 at boot: the USB-C port is a host for a keyboard, not USB-MIDI to a computer
StartEv startMel[START_EV_MAX];       // startmel.ino: the own start melody (welcome 3), from NVS "startmel"
int startMelN = 0;
float startMelBpm = 120;
volatile bool startMelReq = false;      // "startmel play": the audio task plays it now
volatile bool autoHeld = false;        // jam_auto.ino (auto jam): an auto note sounds now ...
volatile float autoNote = 60;           // ... this one (MIDI, with transpose)
volatile uint32_t autoStrikes = 0;      // ... counts new auto notes (instruments strike again)
volatile int ajState = 0;               // auto jam for the display: 0 off, 1 plays, 2 listens, 3 your turn
volatile int ajPlayers = 1, ajMyIdx = 0, ajBarsNow = 2;  // auto jam turns (jam_auto.ino autoJamTick)
const char *const JS_ROLES_EXT[6] = {"free", "lead", "chords", "bass", "voice", "drums"};  // jrole (menu values)
// Pitch sweep (#86, audio.ino): menu values; swNotes = the notes it steps through with "Snap to scale" (built in loop)
extern const char *const BK_PROG_NAMES[9], *const BK_CHORD_NAMES[4], *const BK_BARS_NAMES[3];  // backing.ino
extern volatile int bkIdx;
const char *const SWEEP_SHAPES[5] = {"up-down", "smooth", "up", "down", "random"};
const char *const SWEEP_DIVS[7] = {"4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16"};
float swNotes[96];
volatile int swNoteCount = 0;
volatile float handPosNow = 0;
volatile bool whatsNewOpen = false;  // What's new page (whatsnew.ino, #84)
int whatsNewScroll = 0;
uint32_t newSeenMask = 0;  // bit i = NEW_MENU[i] used once
volatile uint32_t presetWriteMs = 0;  // last preset file write (presets.ino): the update check waits 30 s
volatile bool padViewOpen = false;  // game controller page (padview.ino)
volatile uint32_t padHitAt[18] = {0};  // when each controller button was pressed (the app sends padhit)  // pitch hand position 0..1 (1 = highest), sensors.ino; the sweep blends with it
volatile int ajDrumSec = -1;            // auto jam: drum section for this turn (-1 = the setting), audio.ino
volatile float ajDrumDens = 0;          // auto jam: drum density offset for this turn
volatile uint32_t keyStrikes = 0;       // counts detached key presses (not legato): the audio strikes / retriggers
volatile float midiWheel = 0;           // mod wheel 0..1 (0 = no "mod hand")
volatile float testNote = 69;
volatile float handT = 0;
volatile float s2Dist = 0;
volatile bool displayFreeze = false;
volatile uint32_t demoUntil = 0;  // "demo": UI screenshots without a hand, sensors paused until then  // "shot": the display task pauses so the copy is one whole frame  // sensor 2 hand position 0 near .. 1 far (display gauge)
volatile bool otaActive = false;  // firmware update running: output muted
// I2C bus shared by the sensor task and the knob task: Wire locks single transfers, but its receive buffer is
// shared, so a whole request + read-out must hold this (recursive) lock. Without it the knob task now and then read
// the sensors' bytes: values jumped, a turn showed up on the neighbouring knob (2026-10-23).
SemaphoreHandle_t i2cMutex = nullptr;
struct I2cLock {
  I2cLock() { xSemaphoreTakeRecursive(i2cMutex, portMAX_DELAY); }
  ~I2cLock() { xSemaphoreGiveRecursive(i2cMutex); }
};
enum GameId { GAME_NONE, GAME_PONG, GAME_FLAPPY, GAME_DUEL, GAME_SKI, GAME_ROCKET, GAME_BANDITOS, GAME_BEER, GAME_TICK, GAME_TOUCH, GAME_FORM,
             GAME_RUNNER, GAME_POLICE, GAME_DISCO, GAME_DIVA, GAME_MANDALA, GAME_SCANNER };  // from Runner on: Alles1 only
const int GAME_LAST = GAME_SCANNER;
volatile int gameId = GAME_NONE;
volatile int webGameId = GAME_NONE;  // a game in the browser (gamesound): the board owns the hands for it
volatile float pongHand[2] = {0.5f, 0.5f};  // games: hand height per logical sensor (0 pitch, 1 mod), 0 near .. 1 far
volatile uint32_t pongSeen[2] = {0, 0};     // millis() of its last reading with a hand
const int RING_LEDS = 12;                   // LEDs per light ring (lights.ino, games)        // games.ino: a game owns display, light rings and knob (pong, flappy, duel)
volatile uint32_t pongBlipInc = 0;      // pong.ino -> audio task: square blip, phase step and length in samples
volatile int32_t pongBlipLeft = 0;
volatile float gameNoiseAmp = 0, gameNoiseCoef = 0.1f;  // games -> audio task: filtered noise (ski: the snow)
volatile uint32_t knobTurnedAt[4] = {0, 0, 0, 0};  // knobs.ino: last turn of each knob (its label lights up)
volatile bool buttonPin15Taken = false;  // knobs.ino: GPIO 15 is the TCA9555 interrupt (board V2), not button 1
bool boardV2 = false;  // board.ino: main board V2.x detected (TCA9555 at 0x20)
volatile uint32_t sensorReads[2] = {0, 0};  // completed measurements (rate in "stats")
volatile uint32_t senStartUs = 0, senWaitUs = 0, senReadUs = 0, senTimed = 0;  // time per phase (sums)
volatile uint32_t audioStateResets = 0;  // audio states cleared after a NaN/inf (shown by "stats")
volatile uint32_t netUpMs = 0;  // millis() when the network was set up: the sensors start 2 s later (soft start)
volatile uint32_t presetStoreAt = 0;  // a preset was loaded: store sound + pointer at this time even while it plays  // millis() when the network was set up: the sensors start 2 s later (soft start)
volatile uint32_t welcomeStartMs = 0;  // millis() of the first chime note: the display's logo blinks in sync
// Tutorial (tutorial.ino, drawn by display.ino): step 0.., -1 = not running
volatile int tutStep = -1;
volatile uint32_t tutDoneAt = 0;   // the step's task was done at this time (0 = not yet)
volatile float tutProgress = 0;    // how far the task is, 0..1
volatile bool tutHint = false;     // nothing happened for a while: say how to skip
// tutorial v2 (#10): first who the player is, then the lessons (tutorial.ino; display.ino draws them)
enum { TUT_LANG, TUT_NICK, TUT_GEN, TUT_JOB, TUT_MUSIC, TUT_HUMAN, TUT_WELCOME, TUT_HAND, TUT_PITCH, TUT_MOD, TUT_VOLUME, TUT_KNOBS,
       TUT_SOUNDS, TUT_SCALE, TUT_DRUMS, TUT_MENU, TUT_PHONE, TUT_DONE, TUT_STEPS,
       // tour 2 "More tricks" (Device > Help), same engine, its own count
       TUT2_HOLD = TUT_STEPS, TUT2_FREEZE, TUT2_WHAMMY, TUT2_LOOP, TUT2_PEDALS, TUT2_GAMES, TUT2_DONE, TUT2_END };
volatile uint32_t tutWelcomeUntil = 0;  // after a finished tour: the logo and "Welcome, <name>. Now have fun!"
volatile int tutChoice = 0;            // language / letter / generation / job under the knob
volatile uint32_t tutReplyAt = 0;      // a reply to the choice is shown since (0 = none)
const char *volatile tutReply = nullptr;
volatile float tutScan = 0;            // "are you human" scan, 0..1
const char NICK_WHEEL[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ-";  // the nickname's letter wheel, then DEL, OK
const int NICK_DEL = sizeof(NICK_WHEEL) - 1, NICK_OK = NICK_DEL + 1, NICK_N = NICK_OK + 1;
bool firstBoot = false;            // no presets had been written yet: a brand-new device
volatile bool bootLogoShown = false;   // the display shows the start logo (or has none): chime may start
String apPass, otaPass;  // access point / OTA passwords from NVS (updater.ino: loadSecrets)
volatile uint32_t metroBeatSeq = 0;  // counts metronome beats (loop() shows them in the UI)
volatile uint8_t metroBeat = 0;      // beat within the bar of the last click
volatile float transportBeat = 0;   // audio task: transport position in beats (metronome beats), wraps every 64
volatile int jamPeers = 0;          // jam.ino: Turemins in the jam incl. this one (0 = jam off / no network)
volatile bool jamLocked = false;    // jam.ino: joined and a leader is heard
volatile float jamOffsetMs = 0;     // audio task: follower's beat minus the leader's before the correction (ms)
volatile uint32_t lastTapMs = 0;     // tap tempo: millis() of the last tap (the LED rings flash)
const int KNOB_PAGE_COUNT = 6;  // knob pages (kpage, knobs.ino)
const char *const KNOB_PAGES[KNOB_PAGE_COUNT] = {"FX", "OSC", "FILTER", "ENVELOPE", "LFO", "CYCLE ENV"};
const char *const PLAITS_NAMES[24] = {  // plmodel: Plaits' engines in its own order (src/plaits/dsp/voice.cc)
  "VA filter", "Phase dist.", "DX7 bank 1", "DX7 bank 2", "DX7 bank 3", "Wave terrain", "String machine", "Chiptune",
  "Virtual analog", "Waveshaper", "FM", "Formant", "Harmonic", "Wavetable", "Chords", "Speech",
  "Swarm", "Noise", "Particles", "String", "Modal", "Kick", "Snare", "Hi-hat"};
const int LIGHT_MODE_COUNT = 8;
const char *const LIGHT_MODE_NAMES[LIGHT_MODE_COUNT] = {"Hands", "Glow", "Rainbow", "Orbit", "Beat", "Level", "Lamp", "Drums"};  // ringmode
// Output level meter ("meter on"): mean square of the output, before the volume
volatile float meterSum = 0;
volatile float meterSideSum = 0;  // (L - R) / 2 squared: how much stereo there is ("meter on" prints "ST <dBFS>")
volatile uint32_t meterCount = 0;
volatile float meterJump = 0;  // largest sample-to-sample step of the output (clicks)
volatile float meterPeak = 0;      // largest |l|,|r| before the soft limiter (1.4 = limiter starts)
volatile uint32_t meterLimited = 0;  // samples the limiter bent since the last LVL line
volatile float meterCompMin = 1;     // lowest gain of the master compressor since the last LVL line
// Gain staging (2026-11-10, the scratchy sound): tunable over USB with "gs <name> <value>" while measuring
volatile float gsRevWet = 3.0f;     // reverb wet level (x rmix), was 6: Classic Theremin peaked at 3.5
volatile float gsRevDry = 0.4f;     // dry part taken away as the reverb mix goes up (x rmix)
volatile float gsEchoDry = 0.0f;    // the same for the echo (x dmix)
volatile float gsResComp = 0.7f;    // filter output x (1 - this x resonance): Acid Square peaked at 9
volatile float gsCompT = 1.0f;      // master compressor: peaks above this are turned down (block look-ahead)
volatile float gsCompRel = 0.0058f; // release per block (0.0058 = ~250 ms)
volatile bool gsCompOn = true;
volatile float gsLimT = 1.4f;       // soft limiter threshold (knee 3/7 of it); 0.7 = the old one, for A/B
volatile float meterMinBlock = 1e9f;  // quietest ~12 ms window while a hand plays
volatile uint32_t meterHandBlocks = 0;
bool meterOn = false;  // hand position, 0 = near limit .. 1 = far limit
volatile uint32_t renderUsMax = 0;  // worst block render time since last "stats"
volatile uint32_t renderUsAvg = 0;
volatile uint32_t renderUsSum = 0, renderBlocks = 0, renderSlow = 0;  // since last "stats"
volatile uint64_t ctrlCycSum = 0;
volatile uint32_t krBlocks = 0, krLate = 0, krUsSum = 0;            // kr106.ino task on core 0 (since last "stats")
volatile uint32_t plaitsBlocks = 0, plaitsLate = 0, plaitsUsSum = 0;   // plaits.ino task on core 0 (since last "stats")
volatile uint32_t ftLate = 0, ftBlocks = 0, ftUsSum = 0;  // fxtail.ino: echo + reverb on core 0 (since last "stats")
// Real dropouts: the I2S driver reports when its DMA queue ran empty
volatile uint32_t i2sUnderruns = 0;
// Processor load of the audio task in % of the time a block may take (every ~0.4 s, audio.ino). From 85 % on
// the board warns (display chip, "LOAD" lines for the apps); above ~100 % the sound drops out.
volatile uint8_t cpuLoadPct = 0;
volatile uint8_t cpuLoadState = 0;  // 0 fine, 1 high (>= 85 %), 2 at the limit (>= 95 %)

bool IRAM_ATTR onI2sUnderrun(i2s_chan_handle_t, i2s_event_data_t *, void *) {
  i2sUnderruns = i2sUnderruns + 1;
  return false;
}

i2s_chan_handle_t i2sTx = nullptr;  // I2S out, set up directly (own DMA sizes, see setup)
i2s_chan_handle_t i2sTx2 = nullptr;  // the speaker amp's own output (i2s2), nullptr = off
Adafruit_VL53L0X lox[2];  // [0] pitch hand, [1] modulation hand (via TCA9548A)
bool s1Paused = false;   // noise test: sensor 1 laser stopped ("sensor1 off")
Preferences prefs;
float sineTable[SINE_SIZE];
float *delayBuf = nullptr;

// Display visuals (visual.ino): the audio task copies only what the shown visual needs into one small
// ring in internal RAM (PSRAM writes from the audio task cost ~65 us per block, measured 2026-10-15):
// visMode 1 = the voice after drive/filter/voice filter (wave), 2 = the output as mono (spectrum),
// 3 = the output left/right interleaved (stereo). Particles only need the level (visOutRms, every block).
const int VIS_N = 2048;  // ring length in int16, power of 2
int16_t visRing[VIS_N];
volatile uint8_t visMode = 0;
volatile uint32_t visWrite = 0;     // frames written so far
volatile float visDt = 0;           // the played note's phase increment (cycles per sample)
volatile float visOutRms = 0;       // output level of the last block
// Battery gauge (battery.ino): divider 2 x 100k from B+ to GPIO 1; -1 = no battery seen (divider missing or "batt" off)
volatile int battMv = 0, battPct = -1;
volatile bool battCharging = false;  // battery.ino: guessed from the voltage (no charge-status pin on the boards)
bool i2s16 = false;  // I2S runs with 16-bit frames (param i2s16, read once at start)
const int BATT_LOW = 15;  // % : chip "BATTERY" in the play view + one toast
int visFps = 20;                    // frame rate while it moves ("visfps", diagnostics)
bool visNoCapture = false;          // "visfps <n> nocap": draw without copying (load tests)

float oscPw = 0.5f;  // pulse width of the square wave, set per block by the audio task
float junoSaw = 1, junoPulse = 0;  // JUNO voice: levels of saw and pulse, set per block by the audio task
float junoSubSign = 1;             // JUNO sub: flips at every wrap of the main oscillator (like the CD4013 flip-flop)
float junoLadder[4] = {0, 0, 0, 0}, junoHpZ = 0;  // JUNO filter states (4-pole ladder, high-pass)
float thBri = 0.35f, thShape = 0.3f;  // theremin wave, set per block

// Freeverb (Jezar): 8 parallel lowpass-feedback combs + 4 series allpasses
const int COMB_LEN[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
const int AP_LEN[4] = {556, 441, 341, 225};
float *combBuf[8], *apBuf[4], *apBufR[4];  // stereo: combs 0,2,4,6 + apBuf left, combs 1,3,5,7 + apBufR right
int apIdxR[4];
const int AP_SPREAD = 23;  // the right allpasses are a little longer
int combIdx[8], apIdx[4];
float combStore[8];
bool reverbReady = false;

// ---------- instrument voices (percussive, polyphonic) ----------
// Voice struct lives in voice.h (Arduino's auto-prototypes need it declared early)
Voice voices[NUM_VOICES];
int nextVoice = 0;
bool voicesReady = false;

volatile uint32_t voiceSteals = 0;  // notes cut off because all voices were busy (meter)

// ---------- arpeggiator ----------
const int8_t CHORDS[12][4] = {
  {0, 4, 7, -1},   // major
  {0, 3, 7, -1},   // minor
  {0, 4, 7, 11},   // major 7
  {0, 3, 7, 10},   // minor 7
  {0, 4, 7, 10},   // dominant 7
  {0, 5, 7, -1},   // sus4
  {0, 7, -1, -1},  // power chord
  {0, -1, -1, -1}, // octaves only
  {0, 3, 6, -1},   // diminished (8-11: the scary ones, 2026-11-10)
  {0, 3, 6, 9},    // diminished 7
  {0, 4, 8, -1},   // augmented
  {0, 1, 7, -1},   // minor second + fifth (a cluster)
};
// arpdiv -> steps per quarter note. Values 0..3 keep their old meaning (old presets).
const float STEPS_PER_QUARTER[9] = {
  1,     // 0 1/4
  2,     // 1 1/8
  3,     // 2 1/8 triplet
  4,     // 3 1/16
  0.5f,  // 4 1/2
  0.25f, // 5 1/1
  1.5f,  // 6 1/4 triplet
  6,     // 7 1/16 triplet
  8,     // 8 1/32
};

// Effect units (fx.h); delay lines allocated in setup()
fx::Adsr ampEnv, filtEnv;
fx::Chorus chorus;
fx::Leslie leslie;
organ::Organ tonewheel;
fx::Phaser phaser;
fx::AutoWah autoWah;
fx::Crusher crusher;
fx::OctaveUp octaveUp;
fx::Eq3 outputEq, outputEqR;
fx::Formant formant;
fx::PitchShift whammy;  // Whammy pedal
fx::Freeze freezer;     // Freeze pedal
// Looper: stereo audio loop in PSRAM, in bars of the shared tempo (logic in the audio task, commands in looper.ino)
enum { LOOP_EMPTY, LOOP_ARMED, LOOP_REC, LOOP_PLAY, LOOP_DUB };
const uint32_t LOOP_MAX = SAMPLE_RATE * 20;  // frames: 20 s stereo, 3.5 MB
const float LOOP_SCALE = 20000.0f;           // float 1.0 -> int16, headroom for overdubs
int16_t *loopBuf = nullptr;
volatile int loopCmd = 0;                    // request from other tasks: 1 record/overdub, 2 play/stop, 3 clear
volatile int loopState = LOOP_EMPTY, loopBars = 4;
volatile bool loopMuted = false;
volatile float loopFrac = 0;                 // position in the loop 0..1 (display)
// Drums: the kit and sequencer belong to the audio task; other tasks hand over hits here
drums::Kit drumKit;
drums::Sequencer drumSeq;
volatile uint8_t drumPending[drums::NUM_DRUMS];  // velocity 1..255 of a hit to play (air drums, app pads)
volatile bool drumHandPresent = false;           // solo modes: the pitch hand plays the drums (display)
volatile int drumLastHit = -1, drumZone = -1;    // air drums: last drum hit, drum of the hand's zone
volatile uint32_t drumLastHitMs = 0;
// loop() stack: 8 KB by default, the highest use seen was ~5.6 KB (2026-11-15, `mem tasks`): 7 KB, 1 KB more for WiFi (#43)
SET_LOOP_TASK_STACK_SIZE(7 * 1024);
bool fxReady = false;
bool radioOff = false;  // WiFi radio switched off ("wifi" 0, network.ino radioApply)
bool whammyReady = false, freezeReady = false;  // Whammy / Freeze buffers (PSRAM)

// Helpers in later .ino files that the audio task calls every block: into RAM as well
void midiUpdateNote(float noteNow, bool sounding, bool retrigger, bool continuous) IRAM_ATTR;
void plateProcess(float *l, float *r, float size, float damp);  // plate.ino (noinline: the auto-prototypes skip it)
void midiClockTick(double quarterPos, bool eighthBeats) IRAM_ATTR;
float midiClockFollow(double &quarter) IRAM_ATTR;
void stkSelect(int wave) IRAM_ATTR;
void bossaBlock(float *out, int n) IRAM_ATTR;  // tutorial music (bossa.ino)
void backingBlock(float *out, int n, double q, double qps) IRAM_ATTR;  // backing track (backing.ino)
void knobIsr() IRAM_ATTR;  // knobs.ino: TCA9555 interrupt
float stkTick() IRAM_ATTR;
bool stkIsSounding() IRAM_ATTR;
void stkSetNote(float note) IRAM_ATTR;
int chordIntervals(float note, int harm, float *iv) IRAM_ATTR;
void audioTask(void *) IRAM_ATTR;  // audio.ino (the auto-prototypes do not see functions declared with IRAM_ATTR)
void noteOn(int type, float semi, float decaySec) IRAM_ATTR;
float arpNote(int step, float root, int mode, int chord, int octaves) IRAM_ATTR;

// ---------- output to Serial + all WebSocket clients ----------
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// Batch: lines emitted by one task between batchBegin()/batchEnd() go out as ONE WebSocket
// message (the UI splits on newlines). ~130 single messages for "get" blocked the audio
// task for ~25 ms (16 underruns) on every app connect or preset change.
String wsBatch;
TaskHandle_t batchOwner = nullptr;
int batchDepth = 0;

// Tasks on both cores print lines (sensors on core 0, commands and audio on core 1): each line goes
// out in ONE write, otherwise two lines can end up inside each other. "shot" keeps the port to itself.
volatile bool serialBusy = false;

// Autosave: every change through commands, presets or the BOOT button is written to flash
// 2 s after the last change (at the latest 10 s after the first one while changes keep
// coming), so a restart continues where the player left off. Sensor 2 modulation is not
// a change (storeParams saves the base values). NVS spreads the writes over its pages.
bool autosaveOn = true;
bool paramsDirty = false;
uint32_t dirtyFirst = 0, dirtyLast = 0;

// ---------- network ----------
String staSsid;  // home network, empty = none
bool staGuest = false;  // joined another Turemin's WiFi for a jam (nearby.ino); wifiTick leaves the station alone
char apSsid[20] = AP_SSID;  // the own WiFi: "Turemin-XXXX" (last two MAC bytes, = jam id), set in setupNetwork
bool staResting = false;  // home network not found: waiting before the next try (wifiTick)
DNSServer dnsServer;  // captive portal: every name on the board's own WiFi points to the board

// While the board looks for an unreachable home network, the radio keeps leaving the access point's
// channel to scan, and phones cannot join the Turemin WiFi. So: try for 30 s, then rest and try again
// every 5 min for 30 s, and only while no phone is on the access point (wifiTick).
const uint32_t STA_TRY_MS = 30000, STA_REST_MS = 300000;
uint32_t staTryStart = 0;
// WiFi diagnostics, printed by wifiTick from loop(): phones joining/leaving the access point, home network drops
volatile uint32_t apJoins = 0, apLeaves = 0, staDrops = 0;
volatile int staDropReason = 0;

// "wifiscan": the networks in range, so nobody has to type a name. The scan runs in the background;
// wifiScanTick (loop) sends "WIFISCAN <rssi dBm> <secured 0|1> <name>" per network, strongest first,
// then "WIFISCAN end". While the board is still trying to join a network the radio cannot scan, so
// that attempt is paused and taken up again afterwards.
bool wifiScanPending = false, wifiScanResume = false;

// ---------- commands ----------
// WebSocket callbacks run in the AsyncTCP task; commands are queued and
// executed in loop() so all parameter/flash/WiFi changes happen in one place.
struct CommandLine {
  char text[112];
  uint32_t from;  // client IP (for "osc here")
  bool app;       // the client is a page served by this Turemin (its app), see commands.ino commandNeedsApp
  bool paired;    // paired client or the Turemin's own WiFi (#47 B, pair.ino); others may only read and play games
  uint32_t client;  // WebSocket client id (answers only for it: pair.ino)
};
uint32_t cmdFromIp = 0;  // IP of the WebSocket client whose command runs now (0 = Serial)
bool cmdFromApp = false;  // ... and whether that client is the Turemin's own app
bool wsNextIsApp = false;  // set by the WebSocket handshake (network.ino), taken by the connect event right after it
bool wsNextPaired = false;  // ... the same for "paired" (pair.ino)
bool cmdPaired = false;     // the client of the running command is paired (or USB)
uint32_t cmdClientId = 0;   // its WebSocket client id
char pairPin[5] = "";       // the pairing code on the display (pair.ino)
uint32_t pairPinUntil = 0;
QueueHandle_t commandQueue;

const char *NOTE_NAMES[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

// ---------- sensors ----------
// Two VL53L0X behind a TCA9548A I2C multiplexer (0x70): sensor 0 on channel 0,
// sensor 1 on channel 1. Both keep their default address 0x29. Without a mux the
// firmware falls back to a single sensor directly on the bus.
// Single-shot measurements, one sensor at a time (pattern S1, S1, S2): with both
// lasers running at once each sensor picked up the other's pulses (ghost readings).
const uint8_t SDA_PIN = 8;
const uint8_t SCL_PIN = 9;
const uint8_t MUX_ADDR = 0x70;
const uint16_t NO_RANGE = 0xFFFF;
// "fake <mm1|-> <mm2|> [ms]" (USB only, demos and videos): both sensors report these distances instead of measuring;
// the whole path runs as with real hands (pitch, mod targets, display, rings). "-" = no hand.
volatile uint32_t fakeUntil = 0;
volatile uint16_t fakeMm[2] = {0xFFFF, 0xFFFF};
bool muxPresent = false;
bool sensorOk[2] = {false, false};
#define MIN_MM ((uint16_t)params[P_MINMM])  // "minmm": closer = invalid (sensor minimum 30 mm, or the enclosure's echo)

int muxChannel = -1;  // channel the mux is switched to (-1 = unknown)

// ---------- setup / loop ----------
// Why the board started last time (esp_reset_reason), for "stats" and the start line: brownout = supply too low
const char *resetReasonText() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_BROWNOUT: return "BROWNOUT (supply dipped)";
    case ESP_RST_PANIC: return "crash (panic)";
    case ESP_RST_INT_WDT: return "interrupt watchdog";
    case ESP_RST_TASK_WDT: return "task watchdog";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_SW: return "software (update / restart)";
    case ESP_RST_EXT: return "reset pin";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    default: return "other";
  }
}

void setup() {
  // #87 internal RAM: the core sends every malloc below 4 KB to internal RAM (CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL),
  // also web server buffers and long Strings. From 1 KB on they go to PSRAM now; task stacks, DMA and ISR buffers ask
  // for internal memory themselves.
  heap_caps_malloc_extmem_enable(1024);
  devlogSetup();  // problem reports: the log, and what the last run left before a crash (devlog.ino)
  // The speaker amp's own I2S pins low at once: until I2S starts (seconds later) they floated, picked up noise and
  // the MAX98357A played it as hiss before the welcome chime. Without a clock the amp stays silent.
  for (int pin : {I2S2_BCLK, I2S2_LRC, I2S2_DIN}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }
  Serial.begin(115200);
  delay(200);
  Serial.println();
  Serial.println("Turemin synth (WiFi)");
  Serial.printf("Last reset: %s\n", resetReasonText());

  commandQueue = xQueueCreate(16, sizeof(CommandLine));
  i2cMutex = xSemaphoreCreateRecursiveMutex();
  loadDefaults();
  loadSaved();
  startMelLoad();  // startmel.ino: the own start melody (welcome 3)
  userLoad();  // nickname, generation, job (lang.ino)
  detectBoard();   // main board V2 or DevKit: sets senspwr/i2s2 before GPIO 48 and I2S are touched (board.ino)
  startDisplay();  // start logo during the rest of the boot (display.ino)
  lightsSetup();   // LED rings: orange start animation during the rest of the boot (lights.ino)
  presetsSetup();
  whatsNewSetup();  // after an update: show what is new (whatsnew.ino)
  pairSetup();      // paired phones in the home network (pair.ino)

  for (int i = 0; i < SINE_SIZE; i++) sineTable[i] = sinf(2.0f * PI * i / SINE_SIZE);

  delayBuf = (float *)ps_calloc(DELAY_BUF, sizeof(float));
  Serial.println(delayBuf ? "Echo buffer in PSRAM" : "PSRAM alloc FAILED - echo disabled");
  allocReverb();
  Serial.println(allocVoices() ? "Instrument voices in PSRAM" : "PSRAM alloc FAILED - instruments silent");
  Serial.println(allocFx() ? "Chorus/shimmer buffers ready" : "alloc FAILED - chorus/shimmer disabled");
  uint32_t wtStart = millis();
  bool wtOk = wt::init();
  loopBuf = (int16_t *)heap_caps_malloc(LOOP_MAX * 2 * sizeof(int16_t), MALLOC_CAP_SPIRAM);
  Serial.printf("Looper: %s, PSRAM free %u KB\n", loopBuf ? "20 s buffer in PSRAM" : "PSRAM alloc FAILED - looper off",
                (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
  Serial.printf(wtOk ? "Wavetables ready (%lu ms)\n" : "alloc FAILED - wavetables disabled (%lu ms)\n",
                millis() - wtStart);
  Serial.printf(reverbReady ? "Reverb buffers ready (internal heap left %u)\n" : "alloc FAILED - reverb disabled\n",
                heap_caps_get_free_size(MALLOC_CAP_INTERNAL));

  // 32-bit frames (BCLK = 64 fs): PCM5102A and MAX98357A both take them; the audio task writes 24-bit precision.
  // Set up with the IDF driver: ESP_I2S's default DMA (6 x 240 frames) doubled to 11.5 KB of internal RAM at 32 bit;
  // 6 x 128 frames (6 KB) still hold 17 ms, more than the longest stall seen (stats: render max ~4 ms).
  // "i2s16": 16-bit frames (BCLK 32 fs) for an amplifier that does not take the 32-bit frames (A/B test 2026-10-28)
  i2s16 = params[P_I2S16] > 0.5f;
  i2s_chan_config_t chanCfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  chanCfg.dma_desc_num = 6;
  chanCfg.dma_frame_num = 128;
  chanCfg.auto_clear = true;  // an underrun plays silence, not the old buffer
  i2s_std_config_t stdCfg = {
    .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(i2s16 ? I2S_DATA_BIT_WIDTH_16BIT : I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
    .gpio_cfg = {.mclk = I2S_GPIO_UNUSED, .bclk = (gpio_num_t)I2S_BCLK, .ws = (gpio_num_t)I2S_LRC,
                 .dout = (gpio_num_t)I2S_DIN, .din = I2S_GPIO_UNUSED, .invert_flags = {}},
  };
  i2s_event_callbacks_t i2sCallbacks = {};
  i2sCallbacks.on_send_q_ovf = onI2sUnderrun;
  if (i2s_new_channel(&chanCfg, &i2sTx, nullptr) != ESP_OK || i2s_channel_init_std_mode(i2sTx, &stdCfg) != ESP_OK ||
      i2s_channel_register_event_callback(i2sTx, &i2sCallbacks, nullptr) != ESP_OK || i2s_channel_enable(i2sTx) != ESP_OK) {
    Serial.println("I2S init FAILED");
    while (true) delay(1000);
  }
  if (params[P_I2S2] > 0.5f) {  // same clock source and divider as the first: both run at exactly the same rate
    i2s_chan_config_t c2 = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
    c2.dma_desc_num = 6;  // as long as the first (17 ms): with less it would overflow and drop blocks
    c2.dma_frame_num = 128;
    c2.auto_clear = true;
    i2s_std_config_t s2 = stdCfg;  // 16-bit frames: plenty for the small speaker, half the DMA RAM (3 KB)
    s2.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
    s2.gpio_cfg.bclk = (gpio_num_t)I2S2_BCLK;
    s2.gpio_cfg.ws = (gpio_num_t)I2S2_LRC;
    s2.gpio_cfg.dout = (gpio_num_t)I2S2_DIN;
    if (i2s_new_channel(&c2, &i2sTx2, nullptr) != ESP_OK || i2s_channel_init_std_mode(i2sTx2, &s2) != ESP_OK ||
        i2s_channel_enable(i2sTx2) != ESP_OK) {
      Serial.println("I2S 2 (speaker) init FAILED");
      i2sTx2 = nullptr;
    }
  }

  initBus();
  Serial.println(muxPresent ? "TCA9548A found - two sensor mode" : "No TCA9548A - single sensor mode");
  for (int i = 0; i < 2; i++) {
    if (i == 1 && params[P_S2ON] < 0.5f) {  // switched off: leave it alone
      Serial.println("Sensor 2 off");
      continue;
    }
    sensorOk[i] = initSensor(i);
    if (i == 0 || muxPresent) {
      Serial.printf("Sensor %d %s\n", i + 1, sensorOk[i] ? "ready" : "init FAILED - will keep retrying");
    }
  }

  // WiFi runs on core 0, so audio moves to core 1 with a priority above loop()
  stkSetup();
  startMidi();  // before the audio task: it queues MIDI events from its first block
  // WiFi runs on core 0, so audio runs on core 1 (on core 0 WiFi preemption pushed block
  // render times above budget). Sensors get their own task on core 0, see sensorTask.
  plaitsSetup();  // before the audio task: wave 23 (PSRAM)
  if (!fxTailSetup()) Serial.println("fxtail FAILED - no echo/reverb");  // echo + reverb on core 0
  // Safety net for the party: a short overload on core 0 (heavy sound + visuals + WiFi) costs a moment of reverb,
  // never a restart. The audio core keeps its watchdog.
  // (disableCore0WDT() removed IDLE0 but its idle hook kept resetting: "task not found" every few ms on the console;
  // the task watchdog is reconfigured instead to watch only core 1's idle task)
  esp_task_wdt_config_t wdt = {.timeout_ms = 5000, .idle_core_mask = 1u << 1, .trigger_panic = true};
  esp_task_wdt_reconfigure(&wdt);
  plateSetup();   // plate reverb (rtype 1, PSRAM)
  xTaskCreatePinnedToCore(audioTask, "audio", 4608, nullptr, 20, nullptr, 1);

  pinMode(BOOT_BUTTON, INPUT_PULLUP);  // GPIO0 is a normal input after boot
  buttonsSetup();
  encoderSetup();
  oscSetup();
  jamSetup();
  ma3Setup();

  // Core 0: I2C transfers are CPU work (interrupt per byte), ~4 ms per reading and 43 readings/s
  // took ~18 % of the audio core. Above the network stack's own tasks' housekeeping, below WiFi.
  xTaskCreatePinnedToCore(sensorTask, "sensors", 3584, nullptr, 19, nullptr, 0);
  knobsSetup();  // after the sensor task: shares the I2C bus (Wire locks every transfer)

  setupNetwork();
  netUpMs = millis() | 1;
  startUpdater();
  startHue();
  printNet();
  emit("Synth ready");
  // loop() handles commands, UI and buttons: it must answer at once even when the audio
  // task is busy, so it runs above audio (20) and the sensors (21) and sleeps 5 ms per pass.
  vTaskPrioritySet(nullptr, 22);
}

void loop() {
  static uint32_t lastCleanup = 0;
  static wl_status_t lastWifi = WL_IDLE_STATUS;
  static bool lastButton = HIGH;
  static uint32_t buttonChanged = 0;

  processCommands();
  autosaveTick();
  presetDrumsTick();  // a sound that brings its own drums (presets.ino)
  sweepTableTick();   // pitch sweep: the notes of the range (sensors.ino, #86)
  whatsNewTick();     // after an update: the What's new page (whatsnew.ino, #84)
  backingTick();      // backing track: chord table, drums, Surprise (backing.ino)
  midiClockShowTempo();
  updaterTick();
  calibTick();
  looperTick();
  batteryTick();
  tutorialTick();
  standbyTick();
  pedalsTick();
  nearbyTick();
  personaTick();
  loadTick();
  wifiScanTick();
  wifiTick();
  static bool memChecked = false;  // WiFi and the web server stop working quietly when internal RAM runs out
  if (!memChecked && millis() > 20000) {
    memChecked = true;
    size_t freeKb = heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024;
    if (freeKb < 30) emitf("ERR low internal memory: %u KB free - network may fail (see 'mem')", (unsigned)freeKb);
  }
#ifndef TUREMIN_RELEASE
  ArduinoOTA.handle();
#endif

  static uint32_t lastMeter = 0;
  if (meterOn && millis() - lastMeter >= 100) {
    lastMeter = millis();
    static uint32_t lastUnderruns = 0;
    float sum = meterSum;
    uint32_t n = meterCount;
    float minBlock = meterMinBlock;
    uint32_t hand = meterHandBlocks;
    meterSum = 0;
    meterCount = 0;
    meterMinBlock = 1e9f;
    meterHandBlocks = 0;
    uint32_t ur = i2sUnderruns - lastUnderruns;
    lastUnderruns = i2sUnderruns;
    float rms = n ? sqrtf(sum / n) : 0;
    float sideRms = n ? sqrtf(meterSideSum / n) : 0;
    meterSideSum = 0;
    emitf("ST %.1f", sideRms > 1e-5f ? 20.0f * log10f(sideRms) : -99.0f);
    // LVL <rms> <dBFS> <quietest 12 ms dBFS while a hand played, -99 = none> <hand blocks> <underruns>
    static uint32_t lastSteals = 0;
    uint32_t steals = voiceSteals - lastSteals;
    lastSteals = voiceSteals;
    float jump = meterJump, peak = meterPeak;
    uint32_t limited = meterLimited;
    meterJump = 0;
    meterPeak = 0;
    meterLimited = 0;
    float compMin = meterCompMin;
    meterCompMin = 1;
    // ... <underruns> <largest step (clicks)> <stolen voices>
    // ... <peak before the compressor> <samples the limiter bent> <lowest compressor gain>
    emitf("LVL %.3f %.1f %.1f %u %u %.3f %u %.3f %lu %.3f", rms, rms > 0 ? 20.0f * log10f(rms) : -99.0f,
          hand && minBlock > 0 ? 20.0f * log10f(minBlock) : -99.0f, hand, ur, jump, steals, peak, (unsigned long)limited, compMin);
  }

  static uint32_t lastBeatSeq = 0;
  if (metroBeatSeq != lastBeatSeq) {
    lastBeatSeq = metroBeatSeq;
    emitf("BEAT %u", metroBeat);
    lastBeatMs = millis();
  }

  // BOOT button: short press toggles hold, long press (0.6 s) loads the next preset
  static uint32_t pressStart = 0;
  static bool longFired = false;
  bool button = digitalRead(BOOT_BUTTON);
  if (button != lastButton && millis() - buttonChanged > 50) {
    buttonChanged = millis();
    lastButton = button;
    if (button == LOW) {
      pressStart = millis();
      longFired = false;
    } else if (!longFired) {
      setParam(P_HOLD, params[P_HOLD] > 0.5f ? 0 : 1);
      printParam(P_HOLD);
    }
  }
  if (lastButton == LOW && !longFired && millis() - pressStart > 600) {
    longFired = true;
    emit("INPUT BOOT button held: next preset");
    batchBegin();
    presetNext();
    batchEnd();
    markDirty();
  }

  buttonsTick();
  encoderTick();
  knobsTick();
  usbAttachTick();  // midi.ino: V2.5 back-feeds VBUS through D+; lets a Mac/charger plugged in later switch power on
  volWheelTick();
  handsTick();
  alles1Tick();
  hueTick();
  menuIdleTick();
  oscTick();
  ma3Tick();
  jamTick();
  autoJamTick();  // jam_auto.ino: whose turn, send phrases
  jamSetupTick();  // jam_setup.ino: the guide closes after a minute without input
  kr106Tick();
  plaitsTick();

  wl_status_t wifi = WiFi.status();
  if (staSsid.length() && (wifi == WL_CONNECTED) != (lastWifi == WL_CONNECTED)) printNet();
  lastWifi = wifi;

  if (millis() - lastCleanup > 1000) {
    lastCleanup = millis();
    ws.cleanupClients();
  }

  vTaskDelay(5);  // high priority: sleep between passes (1 ms cost audio too much time)
}
