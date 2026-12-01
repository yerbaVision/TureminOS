// Status display (display_cfg.h): preset, instrument, note with tuning needle, both hands,
// state chips. Own task on Core 0 at priority 1 (below WiFi), draws into a PSRAM sprite
// and pushes it ~20x per second while something changes, otherwise 4x per second.
// Parameters: disp (on/off), dispbri (backlight).
#include "display_cfg.h"

extern volatile float oscS2;     // osc.ino: sensor 2 position 0..1
extern volatile bool oscS2Hand;  // osc.ino: sensor 2 hand present
extern int menuPresetSlot;       // encoder.ino
extern int menuNewWave;          // encoder.ino

Display tft;
LGFX_Sprite frame(&tft);

const char *const WAVE_NAMES[WAVE_COUNT] = {
  "Sine", "Triangle", "Saw", "Square", "Organ", "Guitar", "Bell", "E-Piano", "Marimba", "Bass",
  "Flute", "Clarinet", "Sax", "Violin", "Sitar", "Mandolin", "Rouds", "Jamond (STK)", "Choir",
  "Mogg", "Wavetable", "Drawbar organ", "Theremin", "Plaits", "Xylophone", "IUNO", "KR-106 (test)", "Kalimba",
  "Quena", "Pan flute", "Shepard"};
// must match MOD_TARGETS (mod.ino)
const char *const TARGET_NAMES[MOD_TARGET_LAST + 1] = {
  "MIDI CC", "Volume", "Drive", "Cutoff", "Resonance", "Reverb", "Echo", "Vibrato", "Octaver",
  "Tempo", "Hue", "Glide", "Decay", "Wavetable", "Leslie", "LFO rate", "LFO depth",
  "Drum density", "Drum swing", "Drum tone", "Drum fill", "Drum stutter", "Pulse width", "Noise",
  "Brightness", "Vowel", "Harmonics", "Timbre", "Morph", "Chord", "Tension", "Rise speed", "Ring freq", "Whammy",
  "Sweep amount", "Sweep speed"};
extern const char *const DRUM_NAMES[], *const DRUM_SECTIONS[], *const DRUM_MODES[];  // drums.ino
// Short target names for the knob row at the bottom of the play view (<= 8 characters, same order as TARGET_NAMES)
const char *const KNOB_SHORT[MOD_TARGET_LAST + 1] = {
  "MIDI CC", "Volume", "Drive", "Cutoff", "Reso", "Reverb", "Echo", "Vibrato", "Octaver",
  "Tempo", "Hue", "Glide", "Decay", "Wave", "Leslie", "LFO rate", "LFO dep",
  "Density", "Swing", "Dr tone", "Fill", "Stutter", "Pulse w", "Noise",
  "Bright", "Vowel", "Harmon.", "Timbre", "Morph", "Chord", "Tension", "Rise", "Ring Hz", "Whammy",
  "Sweep", "Sw speed"};
extern volatile int knobHw;  // knobs.ino: 0 = no knob hardware

// Palette: black with cyan and amber, or light ("theme" 1). Set before every frame (applyTheme).
uint16_t C_BG = 0x0000, C_PANEL = 0x10A2, C_LINE = 0x2167, C_TEXT = 0xDF3E, C_MUTED = 0x6BF2;
uint16_t C_ACCENT = 0x1EBD;  // cyan: pitch hand
uint16_t C_AMBER = 0xFE2D;   // amber: mod hand
uint16_t C_EDIT = 0x3166;    // row being edited
uint16_t C_OK = 0x5FEB;      // in tune / on

void applyTheme() {
  bool light = params[P_THEME] > 0.5f;
  C_BG = light ? 0xF79D : 0x0000;
  C_PANEL = light ? 0xDEDA : 0x10A2;
  C_LINE = light ? 0xBDD6 : 0x2167;
  C_TEXT = light ? 0x18C3 : 0xDF3E;
  C_MUTED = light ? 0x6B4D : 0x6BF2;
  C_ACCENT = light ? 0x0C96 : 0x1EBD;
  C_AMBER = light ? 0xB281 : 0xFE2D;
  C_EDIT = light ? 0xFF56 : 0x3166;
  C_OK = light ? 0x2C47 : 0x5FEB;
  if (alles1On()) {  // Alles1 mode: the portal's colours
    const Portal &p = PORTALS[portalIdx()];
    C_BG = p.bg;
    C_PANEL = p.panel;
    C_LINE = p.line;
    C_TEXT = p.text;
    C_MUTED = p.muted;
    C_ACCENT = p.accent;
    C_AMBER = p.amber;
    C_EDIT = p.line;
  }
}

// The glass has rounded corners: everything stays inside a centred safe area
const int SAFE_L = 22, SAFE_R = 218;
const PlayGeo GEO_LANDSCAPE = {320, 240, 160, 58, 206, 18, 290, 100, 134, 156, 212, 44, 276, 54, 206, 8, 312};
PlayGeo pg = GEO_LANDSCAPE;  // the play view's geometry (drawFrame): 2.8" landscape

// Full-saturation colour of a hue (0..1) for the screen (the colour wheel of the ring colours)
uint16_t hueTo565(float h) {
  h -= floorf(h);
  float r = fabsf(h * 6 - 3) - 1, g = 2 - fabsf(h * 6 - 2), b = 2 - fabsf(h * 6 - 4);
  r = constrain(r, 0.0f, 1.0f); g = constrain(g, 0.0f, 1.0f); b = constrain(b, 0.0f, 1.0f);
  return frame.color565((uint8_t)(r * 255), (uint8_t)(g * 255), (uint8_t)(b * 255));
}

void chipRow(int y, const Chip *chips, int n) {
  frame.setFont(&fonts::Font2);
  int total = 0;
  for (int i = 0; i < n; i++) total += frame.textWidth(chips[i].label) + 12 + (i ? 5 : 0);
  int x = frame.width() / 2 - total / 2;
  for (int i = 0; i < n; i++) {
    int w = frame.textWidth(chips[i].label) + 12;
    if (chips[i].on) frame.fillRoundRect(x, y, w, 22, 6, chips[i].col);
    else frame.drawRoundRect(x, y, w, 22, 6, C_PANEL);
    frame.setTextColor(chips[i].on ? C_BG : C_MUTED);
    frame.drawString(chips[i].label, x + 6, y + 3);
    x += w + 5;
  }
}

void bar(int y, const char *label, const char *value, bool active, float v, uint16_t col) {
  frame.setFont(&fonts::Font2);
  frame.setTextColor(C_MUTED);
  frame.drawString(label, SAFE_L, y);
  frame.setTextDatum(textdatum_t::top_right);
  frame.setTextColor(active ? C_TEXT : C_MUTED);
  frame.drawString(value, SAFE_R, y);
  frame.setTextDatum(textdatum_t::top_left);
  int w = SAFE_R - SAFE_L;
  frame.fillSmoothRoundRect(SAFE_L, y + 19, w, 10, 5, C_PANEL);
  if (active) frame.fillSmoothRoundRect(SAFE_L, y + 19, (int)(10 + (w - 10) * constrain(v, 0.0f, 1.0f)), 10, 5, col);
}

// ---------- "Connect phone": QR codes ----------
// Page 0: join the board's own WiFi (standard WIFI: format, the phone camera offers to join),
// page 1: open the app there (192.168.4.1), page 2: open the app in the home network (only
// while connected). Shows the AP password as a code: anyone who can see the display can join.
int qrPageCount() {
  return WiFi.status() == WL_CONNECTED ? 3 : 2;
}

String qrEscape(const char *s) {  // WIFI: format needs \ before \ ; , : "
  String out;
  for (; *s; s++) {
    if (strchr("\\;,:\"", *s)) out += '\\';
    out += *s;
  }
  return out;
}


// ---------- icons: drawn from primitives (crisp at any size), 22 x 22 box at (x, y) ----------
enum Icon { IC_GAMES = 21, IC_DRUMS = 20, IC_SOUND = 0, IC_EFFECTS, IC_MOD, IC_OUTPUT, IC_DEVICE, IC_CLOSE, IC_UPDATE, IC_INFO };

void drawIcon(int icon, int x, int y, uint16_t c) {
  switch (icon) {
    case IC_SOUND:  // speaker + two sound waves
      frame.fillRect(x + 2, y + 8, 5, 7, c);
      frame.fillTriangle(x + 6, y + 11, x + 12, y + 4, x + 12, y + 19, c);
      frame.drawArc(x + 12, y + 11, 6, 5, 300, 60, c);
      frame.drawArc(x + 12, y + 11, 10, 9, 300, 60, c);
      break;
    case IC_DRUMS:  // drum from the side: two hoops, shell, crossed sticks above
      frame.drawRoundRect(x + 3, y + 9, 16, 11, 3, c);
      frame.drawFastHLine(x + 3, y + 12, 16, c);
      frame.drawFastHLine(x + 3, y + 17, 16, c);
      for (int d = 0; d <= 1; d++) {
        frame.drawLine(x + 3, y + 1 + d, x + 13, y + 7 + d, c);
        frame.drawLine(x + 19, y + 1 + d, x + 9, y + 7 + d, c);
      }
      break;
    case IC_EFFECTS:  // stomp box: body, two knobs, foot switch
      frame.drawRoundRect(x + 3, y + 1, 16, 20, 3, c);
      frame.fillCircle(x + 8, y + 6, 2, c);
      frame.fillCircle(x + 14, y + 6, 2, c);
      frame.fillRoundRect(x + 7, y + 13, 8, 5, 2, c);
      break;
    case IC_MOD:  // hand height -> wave: sine over a baseline
      for (int i = 0; i < 18; i++) {
        int y1 = y + 11 - (int)(7 * sinf(i * 0.37f)), y2 = y + 11 - (int)(7 * sinf((i + 1) * 0.37f));
        frame.drawLine(x + 2 + i, y1, x + 3 + i, y2, c);
        frame.drawLine(x + 2 + i, y1 + 1, x + 3 + i, y2 + 1, c);
      }
      break;
    case IC_OUTPUT:  // jack plug with an arrow out
      frame.fillRoundRect(x + 1, y + 8, 9, 7, 2, c);
      frame.fillRect(x + 10, y + 10, 6, 3, c);
      frame.fillTriangle(x + 16, y + 6, x + 21, y + 11, x + 16, y + 17, c);
      break;
    case IC_DEVICE:  // gear: ring + 8 teeth
      for (int k = 0; k < 8; k++) {
        float a = k * 0.785f;
        frame.fillCircle(x + 11 + (int)roundf(8 * cosf(a)), y + 11 + (int)roundf(8 * sinf(a)), 2, c);
      }
      frame.fillCircle(x + 11, y + 11, 7, c);
      frame.fillCircle(x + 11, y + 11, 3, C_BG);
      break;
    case IC_GAMES:  // game pad: body, cross on the left, two buttons on the right
      frame.drawRoundRect(x + 1, y + 6, 20, 12, 5, c);
      frame.fillRect(x + 5, y + 11, 6, 2, c);
      frame.fillRect(x + 7, y + 9, 2, 6, c);
      frame.fillCircle(x + 14, y + 13, 1, c);
      frame.fillCircle(x + 17, y + 10, 1, c);
      break;
    case IC_CLOSE:  // x
      for (int d = -1; d <= 1; d++) {
        frame.drawLine(x + 5 + d, y + 5, x + 17 + d, y + 17, c);
        frame.drawLine(x + 17 + d, y + 5, x + 5 + d, y + 17, c);
      }
      break;
    case IC_UPDATE:  // arrow down into a tray
      frame.fillRect(x + 9, y + 2, 4, 9, c);
      frame.fillTriangle(x + 5, y + 10, x + 17, y + 10, x + 11, y + 16, c);
      frame.fillRect(x + 3, y + 18, 16, 3, c);
      break;
    case IC_INFO:  // i in a circle
      frame.drawCircle(x + 11, y + 11, 9, c);
      frame.fillRect(x + 10, y + 9, 3, 7, c);
      frame.fillRect(x + 10, y + 5, 3, 3, c);
      break;
  }
}


// ---------- sound icons (presets): 22 x 22 box at (x, y), drawn from primitives like the menu icons ----------
// picon 1..19; 0 = by the instrument. Names must match SOUND_ICONS in ui/index.html and L.picon in ui/lab/core.js.
const char *const SOUND_ICON_NAMES[20] = {"Auto", "Sine", "Bell", "Bolt", "Drone", "Flute", "Arp", "Acid", "Saw",
                                          "Strings", "Bass", "Wind", "Chip", "Crystal", "Keys", "Organ", "Pluck",
                                          "Voice", "Wavetable", "Spark"};

// Name of the sound for the headers, "Name*" once it was changed by hand after loading (soundEdited, presets.ino)
const char *soundTitle() {
  static char t[28];
  snprintf(t, sizeof(t), "%s%s", presetName[0] ? presetName : "Turemin", soundEdited ? "*" : "");
  return t;
}

int soundIconFor(int picon, int wave) {
  if (picon > 0) return constrain(picon, 1, 19);
  static const int8_t BY_WAVE[WAVE_COUNT] = {1, 1, 8, 12, 15, 16, 2, 14, 14, 10, 5, 5, 5, 9, 16, 16, 14, 15, 17, 8, 18, 15, 1, 18, 14, 8, 12,
                                             16, 5, 11, 4};
  return BY_WAVE[constrain(wave, 0, WAVE_COUNT - 1)];
}

// A wave line across w pixels: amp in pixels, cycles over the width, two pixels thick
void iconWave(int x, int y, int w, float amp, float cycles, uint16_t c) {
  int py = y;
  for (int i = 0; i <= w; i++) {
    int ny = y - (int)roundf(amp * sinf(i * 6.2832f * cycles / w));
    if (i) {
      frame.drawLine(x + i - 1, py, x + i, ny, c);
      frame.drawLine(x + i - 1, py + 1, x + i, ny + 1, c);
    }
    py = ny;
  }
}

void iconThickLine(int x0, int y0, int x1, int y1, uint16_t c) {
  frame.drawLine(x0, y0, x1, y1, c);
  frame.drawLine(x0 + 1, y0, x1 + 1, y1, c);
  frame.drawLine(x0, y0 + 1, x1, y1 + 1, c);
}

void drawSoundIcon(int id, int x, int y, uint16_t c, uint16_t bg) {
  switch (id) {
    case 1:  // sine: the theremin's own wave
      iconWave(x + 1, y + 11, 20, 7, 1.0f, c);
      break;
    case 2:  // bell
      frame.fillCircle(x + 11, y + 9, 6, c);
      frame.fillRect(x + 5, y + 9, 13, 6, c);
      frame.fillRoundRect(x + 2, y + 15, 19, 3, 1, c);
      frame.fillCircle(x + 11, y + 20, 2, c);
      frame.fillRect(x + 10, y + 1, 3, 3, c);
      break;
    case 3:  // bolt: drive, fuzz
      frame.fillTriangle(x + 14, y + 0, x + 5, y + 13, x + 12, y + 12, c);
      frame.fillTriangle(x + 10, y + 9, x + 17, y + 9, x + 8, y + 22, c);
      break;
    case 4:  // drone: two long, slow waves
      iconWave(x + 1, y + 7, 20, 3, 0.5f, c);
      iconWave(x + 1, y + 15, 20, 3, 0.5f, c);
      break;
    case 5:  // flute: a pipe with holes
      for (int d = -1; d <= 1; d++) iconThickLine(x + 2, y + 18 + d, x + 19, y + 4 + d, c);
      for (int k = 0; k < 3; k++) frame.fillCircle(x + 8 + k * 4, y + 13 - k * 3, 1, bg);
      break;
    case 6:  // arpeggio: steps up
      frame.fillRect(x + 2, y + 15, 5, 6, c);
      frame.fillRect(x + 8, y + 10, 5, 11, c);
      frame.fillRect(x + 14, y + 4, 5, 17, c);
      break;
    case 7:  // acid: the smiley
      frame.drawCircle(x + 11, y + 11, 10, c);
      frame.drawCircle(x + 11, y + 11, 9, c);
      frame.fillCircle(x + 8, y + 8, 1, c);
      frame.fillCircle(x + 14, y + 8, 1, c);
      frame.drawArc(x + 11, y + 11, 6, 5, 20, 160, c);
      break;
    case 8:  // saw
      iconThickLine(x + 1, y + 17, x + 7, y + 5, c);
      iconThickLine(x + 7, y + 5, x + 7, y + 17, c);
      iconThickLine(x + 7, y + 17, x + 14, y + 5, c);
      iconThickLine(x + 14, y + 5, x + 14, y + 17, c);
      iconThickLine(x + 14, y + 17, x + 20, y + 5, c);
      break;
    case 9:  // strings: violin body and neck
      frame.fillCircle(x + 11, y + 16, 5, c);
      frame.fillCircle(x + 11, y + 9, 4, c);
      frame.fillRect(x + 10, y + 0, 3, 6, c);
      frame.drawLine(x + 8, y + 14, x + 8, y + 18, bg);
      frame.drawLine(x + 14, y + 14, x + 14, y + 18, bg);
      break;
    case 10:  // bass: speaker cone
      frame.drawCircle(x + 11, y + 11, 10, c);
      frame.drawCircle(x + 11, y + 11, 9, c);
      frame.fillCircle(x + 11, y + 11, 4, c);
      break;
    case 11:  // wind
      iconWave(x + 1, y + 5, 15, 1.5f, 1.0f, c);
      iconWave(x + 5, y + 11, 16, 1.5f, 1.0f, c);
      iconWave(x + 1, y + 17, 13, 1.5f, 1.0f, c);
      break;
    case 12:  // chip: 8-bit
      frame.drawRect(x + 5, y + 5, 12, 12, c);
      frame.drawRect(x + 6, y + 6, 10, 10, c);
      for (int k = 0; k < 3; k++) {
        int p = 7 + k * 4;
        frame.drawFastVLine(x + p, y + 1, 4, c);
        frame.drawFastVLine(x + p, y + 17, 4, c);
        frame.drawFastHLine(x + 1, y + p, 4, c);
        frame.drawFastHLine(x + 17, y + p, 4, c);
      }
      break;
    case 13:  // crystal: a cut stone
      frame.fillTriangle(x + 2, y + 8, x + 20, y + 8, x + 11, y + 21, c);
      frame.fillTriangle(x + 6, y + 2, x + 2, y + 8, x + 11, y + 8, c);
      frame.fillTriangle(x + 6, y + 2, x + 16, y + 2, x + 11, y + 8, c);
      frame.fillTriangle(x + 16, y + 2, x + 11, y + 8, x + 20, y + 8, c);
      frame.drawLine(x + 3, y + 8, x + 19, y + 8, bg);
      frame.drawLine(x + 11, y + 8, x + 11, y + 19, bg);
      break;
    case 14:  // keys
      frame.drawRect(x + 1, y + 4, 21, 15, c);
      for (int k = 1; k < 4; k++) frame.drawFastVLine(x + 1 + k * 5, y + 4, 15, c);
      for (int k : {4, 9, 14}) frame.fillRect(x + k, y + 4, 3, 8, c);
      break;
    case 15:  // organ: drawbars
      for (int k = 0; k < 5; k++) {
        static const int8_t HGT[5] = {17, 11, 17, 7, 13};
        frame.fillRect(x + 2 + k * 4, y + 3, 3, HGT[k], c);
      }
      frame.fillRect(x + 1, y + 20, 20, 2, c);
      break;
    case 16:  // pluck: a guitar pick
      frame.fillCircle(x + 11, y + 8, 7, c);
      frame.fillTriangle(x + 4, y + 10, x + 18, y + 10, x + 11, y + 21, c);
      break;
    case 17:  // voice: speech bubble
      frame.fillRoundRect(x + 1, y + 2, 20, 13, 4, c);
      frame.fillTriangle(x + 5, y + 14, x + 11, y + 14, x + 4, y + 21, c);
      for (int k = 0; k < 3; k++) frame.fillCircle(x + 6 + k * 5, y + 8, 1, bg);
      break;
    case 18:  // wavetable: waves stacked in depth
      iconWave(x + 5, y + 5, 16, 2.5f, 1.0f, c);
      iconWave(x + 3, y + 11, 16, 2.5f, 1.0f, c);
      iconWave(x + 1, y + 17, 16, 2.5f, 1.0f, c);
      break;
    default:  // 19 spark: dice, anything else
      for (int d = -1; d <= 1; d++) {
        frame.drawLine(x + 11 + d, y + 1, x + 11 + d, y + 21, c);
        frame.drawLine(x + 1, y + 11 + d, x + 21, y + 11 + d, c);
      }
      frame.drawLine(x + 4, y + 4, x + 18, y + 18, c);
      frame.drawLine(x + 18, y + 4, x + 4, y + 18, c);
      frame.fillCircle(x + 11, y + 11, 3, c);
      break;
  }
}

const int SECTION_ICONS[8] = {IC_SOUND, IC_DRUMS, IC_EFFECTS, IC_MOD, IC_OUTPUT, IC_GAMES, IC_DEVICE, IC_CLOSE};
int sectionIcon(int i) {  // Alles1 mode: Portal, Games, Party, Close
  static const int A1[4] = {IC_SOUND, IC_GAMES, IC_DEVICE, IC_CLOSE};
  return alles1On() ? A1[constrain(i, 0, 3)] : SECTION_ICONS[constrain(i, 0, 7)];
}
extern volatile int menuLevel, menuSection, menuScroll, menuSub;  // encoder.ino
extern volatile bool presetBrowse;                       // encoder.ino: preset browsing in the play view
extern int currentPreset;                                // presets.ino
extern char menuToastText[];
extern volatile uint32_t menuToastUntil;
extern volatile int updProgress;  // updater.ino
extern int PRESET_SLOTS;          // presets.ino

void drawFooter(const char *hint) {
  frame.setTextDatum(textdatum_t::middle_center);
  frame.setFont(&fonts::Font0);
  frame.setTextColor(C_MUTED);
  frame.drawString(hint, frame.width() / 2, frame.height() - 18);
}

// Header: icon + title, position "3/12" on the right
void drawHeader(int icon, const char *title, int pos, int count) {
  if (icon >= 0) drawIcon(icon, SAFE_L, 14, C_ACCENT);
  frame.setTextDatum(textdatum_t::middle_left);
  frame.setFont(&fonts::FreeSansBold12pt7b);
  int tx = SAFE_L + (icon >= 0 ? 30 : 0);
  if (count > 0 && tx + frame.textWidth(title) > SAFE_R - 34) frame.setFont(&fonts::FreeSansBold9pt7b);  // keep clear of "3/19"
  frame.setTextColor(C_TEXT);
  frame.drawString(title, tx, 26);
  if (count > 0) {
    char p[24];
    snprintf(p, sizeof(p), "%d/%d", pos + 1, count);
    frame.setTextDatum(textdatum_t::middle_right);
    frame.setFont(&fonts::Font0);
    frame.setTextColor(C_MUTED);
    frame.drawString(p, SAFE_R, 26);
  }
  frame.drawFastHLine(SAFE_L, 46, SAFE_R - SAFE_L, C_LINE);
}

void drawSwitch(int x, int y, bool on) {  // pill switch, 30 x 16, right edge at x
  frame.fillRoundRect(x - 30, y - 8, 30, 16, 8, on ? C_ACCENT : C_LINE);
  frame.fillCircle(on ? x - 8 : x - 22, y, 6, on ? C_BG : C_MUTED);
}

void drawChevron(int x, int y, uint16_t c) {
  frame.drawLine(x - 4, y - 5, x, y, c);
  frame.drawLine(x - 4, y + 5, x, y, c);
  frame.drawLine(x - 5, y - 5, x - 1, y, c);
  frame.drawLine(x - 5, y + 5, x - 1, y, c);
}



// Word wrap of the release notes into lines of at most maxW pixels (Font2)
int wrapNotes(const char *notes, char lines[][44], int maxLines, int maxW) {
  frame.setFont(&fonts::Font2);
  int n = 0;
  const char *p = notes;
  while (*p && n < maxLines) {
    while (*p == '\n' || *p == ' ' || *p == '-' || *p == '*') p++;  // bullets come as "- text"
    if (!*p) break;
    char cur[44] = "\x95 ";  // bullet
    cur[0] = '-';
    int len = 2;
    while (*p && *p != '\n') {
      const char *w = p;
      while (*w && *w != ' ' && *w != '\n') w++;
      char word[44];
      int wl = min((int)(w - p), 42);
      memcpy(word, p, wl);
      word[wl] = 0;
      char test[96];
      snprintf(test, sizeof(test), "%s%s%s", cur, len > 2 ? " " : "", word);
      if (frame.textWidth(test) > maxW && len > 2) {
        strlcpy(lines[n++], cur, 44);
        if (n >= maxLines) return n;
        snprintf(cur, sizeof(cur), "  %.41s", word);
        len = strlen(cur);
      } else {
        strlcpy(cur, test, sizeof(cur));
        len = strlen(cur);
      }
      p = *w == ' ' ? w + 1 : w;
    }
    strlcpy(lines[n++], cur, 44);
  }
  return n;
}





// ---------- 2.8" landscape (320 x 240): menu, QR, update screen ----------
// Made for one wheel with a click, after the ARRI ALEXA 35 menu: the sections stay as a column on the left, the
// right pane shows the section's rows with their values - already while choosing the section (preview), so one
// turn shows what is where. Turn = move, press = open / edit / confirm, hold = back. A value being edited gets an
// amber frame, a bar for its range (numbers) or its neighbours (lists), so the next turn is predictable.
#define ML_SECTIONS sectionCount()  // encoder.ino: 7, or 3 in Alles1 mode
const int ML_W = 104, ML_TOP = 30, ML_RH = 26, MR_X = ML_W + 10, MR_R = 310, MF_Y = 222;

// Footer: the three wheel gestures as key caps with what they do now
const char *menuHelpText();  // encoder.ino: help tip of the entry under the cursor (#75)

// Help tip in the footer (instead of the key caps): up to two lines of the small font, words wrapped
void drawHelpLine(const char *text) {
  frame.setFont(&fonts::Font0);
  char line[64] = "";
  int y = MF_Y - 1, lines = 0;
  const char *p = text;
  while (*p && lines < 2) {
    char word[40];
    int n = 0;
    while (*p == ' ') p++;
    while (*p && *p != ' ' && n < (int)sizeof(word) - 1) word[n++] = *p++;
    word[n] = 0;
    if (!n) break;
    char next[104];
    snprintf(next, sizeof(next), "%s%s%s", line, *line ? " " : "", word);
    if (*line && txWidth(next) > 300) {
      drawTx(line, 10, y, false, C_TEXT);
      y += 10;
      lines++;
      strlcpy(line, word, sizeof(line));
    } else strlcpy(line, next, sizeof(line));
  }
  if (*line && lines < 2) drawTx(line, 10, y, false, C_TEXT);
}

void drawWheelHints(const char *turn, const char *press, const char *hold) {
  frame.fillRect(0, MF_Y - 4, 320, 240 - MF_Y + 4, C_BG);
  frame.drawFastHLine(8, MF_Y - 4, 304, C_LINE);
  if (const char *help = menuHelpText()) {  // the cursor stayed on an entry: one line about it
    drawHelpLine(help);
    return;
  }
  frame.setFont(&fonts::Font0);
  frame.setTextDatum(textdatum_t::middle_left);
  const char *keys[3] = {"TURN", "PRESS", "HOLD"}, *what[3] = {turn, press, hold};
  int x = 10;
  for (int k = 0; k < 3; k++) {
    if (!what[k] || !*what[k]) continue;
    frame.setTextDatum(textdatum_t::middle_left);  // drawTxMid leaves top_left
    int kw = frame.textWidth(keys[k]) + 8;
    frame.drawRoundRect(x, MF_Y + 2, kw, 13, 3, C_MUTED);
    frame.setTextColor(C_MUTED);
    frame.drawString(keys[k], x + 4, MF_Y + 9);
    const char *w = menuTx(what[k]);  // hint words in the chosen language
    drawTxMid(w, x + kw + 4, MF_Y + 9, C_TEXT);
    x += kw + 8 + txWidth(w) + 12;
  }
}

// Header: breadcrumb on the left ("MENU > SOUND"), the preset on the right
void drawHeaderL(const char *crumb) {
  frame.setFont(&fonts::Font2);
  frame.setTextDatum(textdatum_t::middle_left);
  drawTxMid(crumb, 10, 13, C_ACCENT);
  frame.setFont(&fonts::Font0);
  frame.setTextDatum(textdatum_t::middle_right);
  frame.setTextColor(C_MUTED);
  frame.drawString(soundTitle(), 310, 13);
  if (updAvailableNow()) frame.fillCircle(314, 13, 3, 0xFAC3);
  frame.drawFastHLine(8, 25, 304, C_LINE);
}

// Left column: the sections and "Close"; focused = the wheel moves here (root page)
void drawSectionColumn(int sel, bool focused) {
  const int CRH = min(ML_RH, (MF_Y - 8 - ML_TOP) / (ML_SECTIONS + 1));  // 7 sections + Close: 23 px
  for (int i = 0; i <= ML_SECTIONS; i++) {
    int y = ML_TOP + i * CRH;
    bool isSel = i == sel;
    if (isSel) {
      frame.fillRoundRect(4, y, ML_W - 2, CRH - 2, 6, focused ? C_PANEL : C_BG);
      frame.fillRoundRect(4, y + 5, 3, CRH - 12, 1, focused ? C_ACCENT : C_MUTED);
      if (!focused) frame.drawRoundRect(4, y, ML_W - 2, CRH - 2, 6, C_PANEL);
    }
    uint16_t c = isSel ? (focused ? C_ACCENT : C_TEXT) : C_MUTED;
    drawIcon(sectionIcon(i), 11, y + (CRH - 22) / 2, c);
    if (i == ML_SECTIONS - 1 && updAvailableNow()) frame.fillCircle(31, y + 3, 3, 0xFAC3);
    if (i < ML_SECTIONS && sectionHasNew(i)) drawNewDot(31, y + CRH - 7);  // something new inside (whatsnew.ino)
    frame.setFont(&fonts::Font2);
    frame.setTextDatum(textdatum_t::middle_left);
    drawTxMid(sectionLabel(i), 38, y + CRH / 2 - 1, isSel ? C_TEXT : C_MUTED);
  }
  frame.drawFastVLine(ML_W + 4, ML_TOP, MF_Y - 8 - ML_TOP, C_LINE);
}

// One row of the right pane: label left, value / switch / chevron right
void drawRowL(int y, const char *label, int kind, const char *val, bool on, bool isSel, bool edit, bool preview) {
  if (isSel) {
    frame.fillRoundRect(MR_X - 4, y, MR_R - MR_X + 8, ML_RH - 2, 6, edit ? C_EDIT : C_PANEL);
    frame.fillRoundRect(MR_X - 4, y + 5, 3, ML_RH - 12, 1, edit ? C_AMBER : C_ACCENT);
  }
  int cy = y + ML_RH / 2 - 1;
  uint16_t dim = preview ? C_LINE : C_MUTED;
  frame.setFont(&fonts::Font2);
  frame.setTextDatum(textdatum_t::middle_left);
  drawTxMid(label, MR_X + 4, cy, kind == 3 ? (isSel ? C_ACCENT : dim) : isSel ? C_TEXT : preview ? C_MUTED : C_MUTED);
  if (kind == 1) {
    drawSwitch(MR_R - 2, cy, on);
  } else if (kind == 2) {
    drawChevron(MR_R - 4, cy, isSel ? C_TEXT : dim);
    if (val[0]) {  // a submenu's short state ("2 on", the target)
      frame.setFont(&fonts::Font0);
      frame.setTextDatum(textdatum_t::middle_right);
      frame.setTextColor(isSel ? C_ACCENT : C_MUTED);
      frame.drawString(val, MR_R - 14, cy);
    }
  } else if (kind == 0 && val[0]) {
    frame.setTextDatum(textdatum_t::middle_right);
    frame.setTextColor(edit ? C_AMBER : isSel ? C_TEXT : preview ? C_MUTED : C_ACCENT);
    frame.setFont(&fonts::Font2);
    int maxW = MR_R - MR_X - 12 - txWidth(label);
    if (frame.textWidth(val) > maxW) frame.setFont(&fonts::Font0);
    frame.drawString(val, MR_R - 2, cy);
  }
}

void drawScrollL(int first, int rows, int n) {
  if (n <= rows) return;
  int top = ML_TOP, h = rows * ML_RH - 4, th = max(14, h * rows / n), ty = top + (h - th) * first / max(1, n - rows);
  frame.fillRoundRect(MR_R + 5, top, 3, h, 1, C_PANEL);
  frame.fillRoundRect(MR_R + 5, ty, 3, th, 1, C_MUTED);
}

void drawMenuRootL() {
  int sel = menuSel;
  drawHeaderL("MENU");
  drawSectionColumn(sel, true);
  char val[48];
  if (sel < ML_SECTIONS) {
    // preview of the section: its state in one line, then the first rows, dimmed (press opens them)
    sectionSummary(sel, val, sizeof(val));
    frame.setFont(&fonts::Font0);
    frame.setTextDatum(textdatum_t::middle_left);
    frame.setTextColor(C_ACCENT);
    for (char *c = val; *c; c++) *c = toupper(*c);
    frame.drawString(val, MR_X + 4, ML_TOP + 8);
    int n = sectionRows(sel), shown = 0;
    for (int i = 1; i < n && shown < 6; i++, shown++) {  // row 0 is "< Back"
      const MenuItem &m = sectionItem(sel, i);
      sectionRowValue(sel, i, val, sizeof(val));
      int kind = itemKind(m);
      drawRowL(ML_TOP + 18 + shown * ML_RH, menuTx(m.label), kind, val, kind == 1 && params[m.param] > 0.5f, false, false, true);
      if (sectionRowNew(sel, i)) {
        frame.setFont(&fonts::Font2);
        drawNewDot(MR_X + 4 + txWidth(menuTx(m.label)) + 7, ML_TOP + 18 + shown * ML_RH + ML_RH / 2 - 1);
      }
    }
    if (n - 1 > 6) {
      frame.setFont(&fonts::Font0);
      frame.setTextDatum(textdatum_t::middle_right);
      frame.setTextColor(C_MUTED);
      snprintf(val, sizeof(val), "+%d more", n - 1 - 6);
      frame.drawString(val, MR_R - 2, MF_Y - 12);
    }
    drawWheelHints("section", "open", "close");
  } else {
    frame.setFont(&fonts::FreeSansBold9pt7b);
    frame.setTextDatum(textdatum_t::middle_center);
    frame.setTextColor(C_TEXT);
    frame.drawString("Back to playing", (MR_X + MR_R) / 2, 110);
    drawWheelHints("section", "close", "close");
  }
}

void drawMenuSectionL() {
  int n = menuCount(), sel = menuSel;
  char crumb[64];
  const char *parent = menuParentTitle();
  if (parent) snprintf(crumb, sizeof(crumb), "MENU  >  %s  >  %s", parent, menuTitle());
  else snprintf(crumb, sizeof(crumb), "MENU  >  %s", menuTitle());
  for (char *c = crumb; *c; c++) *c = toupper(*c);
  drawHeaderL(crumb);
  drawSectionColumn(menuSection, false);
  bool scope = menuScopeShown();
  const int ROWS = scope ? 4 : 7;
  int first = constrain(sel - (ROWS - 1) / 2, 0, max(0, n - ROWS));
  char val[48];
  for (int r = 0; r < ROWS && first + r < n; r++) {
    int i = first + r, y = ML_TOP + r * ML_RH;
    bool isSel = i == sel, edit = isSel && menuEdit;
    menuValue(i, val, sizeof(val));
    drawRowL(y, menuLabel(i), menuKind(i), val, menuSwitchOn(i), isSel, edit, false);
    if (menuRowNew(i)) {  // new since the update, not used yet (whatsnew.ino)
      frame.setFont(&fonts::Font2);
      drawNewDot(MR_X + 4 + txWidth(menuLabel(i)) + 7, y + ML_RH / 2 - 1);
    }
    int icon = menuRowIcon(i);
    if (icon > 0 && menuKind(i) == 0) {  // the preset row: the sound's icon in front of its name
      frame.setFont(&fonts::Font2);
      drawSoundIcon(icon, MR_R - 2 - frame.textWidth(val) - 26, y + 1, edit ? C_AMBER : isSel ? C_ACCENT : C_MUTED,
                    isSel ? (edit ? C_EDIT : C_PANEL) : C_BG);
    }
  }
  drawScrollL(first, ROWS, n);
  int below = ML_TOP + min(ROWS, n) * ML_RH;
  if (menuEdit && curItem(sel).type == M_HUE) {  // a colour: a wheel over the rows, turning goes round it
    float h = params[curItem(sel).param];
    h -= floorf(h);
    int cx = (MR_X + MR_R) / 2, cy = (ML_TOP + MF_Y) / 2 + 4, ro = 74, ri = 52;
    frame.fillRoundRect(MR_X - 4, ML_TOP + ML_RH, MR_R - MR_X + 8, MF_Y - ML_TOP - ML_RH - 6, 8, C_BG);
    for (int k = 0; k < 72; k++) {  // 72 segments, red at the top, clockwise
      float hk = k / 72.0f;
      float a0 = hk * 360 - 90, a1 = a0 + 5.5f;
      frame.fillArc(cx, cy, ri, ro, a0, a1, hueTo565(hk));
    }
    float a = (h * 360 - 90) * 0.0174533f;
    int mx = cx + (int)(cosf(a) * (ri + ro) / 2), my = cy + (int)(sinf(a) * (ri + ro) / 2);
    frame.fillCircle(mx, my, 11, C_TEXT);
    frame.fillCircle(mx, my, 8, hueTo565(h));
    frame.fillCircle(cx, cy, ri - 10, hueTo565(h));
    frame.setFont(&fonts::FreeSansBold9pt7b);
    frame.setTextDatum(textdatum_t::middle_center);
    frame.setTextColor(h > 0.55f && h < 0.82f ? 0xFFFF : 0x0000);  // white on blue / violet
    frame.drawString(hueName(h), cx, cy);
    drawWheelHints("colour", "done", "");
    return;
  }
  if (menuEdit) {  // what the next turn does: neighbours of a list, the position of a number
    char lo[40], hi[40];
    float f = menuEditFrac(sel);
    int y = min(below + 4, MF_Y - 26);
    if (scope) y = ML_TOP + ROWS * ML_RH + 2;
    frame.fillRoundRect(MR_X - 4, y, MR_R - MR_X + 8, 20, 6, C_PANEL);
    frame.setFont(&fonts::Font0);
    if (f >= 0) {
      int bx = MR_X + 6, bw = MR_R - MR_X - 12;
      frame.fillRoundRect(bx, y + 8, bw, 4, 2, C_LINE);
      frame.fillRoundRect(bx, y + 8, max(4, (int)(bw * constrain(f, 0.0f, 1.0f))), 4, 2, C_AMBER);
      frame.fillCircle(bx + (int)(bw * constrain(f, 0.0f, 1.0f)), y + 10, 5, C_AMBER);
    } else {
      bool a = menuEditNeighbour(sel, -1, lo, sizeof(lo)), b = menuEditNeighbour(sel, 1, hi, sizeof(hi));
      frame.setTextColor(C_MUTED);
      if (a) {
        frame.setTextDatum(textdatum_t::middle_left);
        frame.drawString((String("< ") + lo).c_str(), MR_X + 4, y + 10);
      }
      if (b) {
        frame.setTextDatum(textdatum_t::middle_right);
        frame.drawString((String(hi) + " >").c_str(), MR_R - 2, y + 10);
      }
    }
  }
  if (scope) {
    int y = ML_TOP + ROWS * ML_RH + (menuEdit ? 26 : 2);
    drawMenuScopeAt(MR_X - 4, y, MR_R - MR_X + 8, MF_Y - 8 - y);
  }
  if (menuEdit) drawWheelHints("change", "done", "");
  else drawWheelHints("move", menuKind(sel) == 1 ? "switch" : menuKind(sel) == 0 ? "edit" : "open", "back");
}

void drawUpdatePageL() {
  static char state[96], *notes = (char *)heap_caps_calloc(1600, 1, MALLOC_CAP_SPIRAM);  // PSRAM, not internal (#87)
  updSnapshot(state, sizeof(state), notes, 1600);
  drawHeaderL("MENU  >  DEVICE  >  UPDATE");
  drawSectionColumn(ML_SECTIONS - 1, false);
  char st[24] = "", a[32] = "", b[32] = "", buf[112];
  sscanf(state, "%23s %31s %31s", st, a, b);
  const char *line2 = "not checked yet";
  uint16_t col = C_MUTED;
  if (!strcmp(st, "checking")) line2 = "checking ...";
  else if (!strcmp(st, "uptodate")) { snprintf(buf, sizeof(buf), "%s - up to date", b); line2 = buf; col = C_OK; }
  else if (!strcmp(st, "available")) { snprintf(buf, sizeof(buf), "%s available", b); line2 = buf; col = 0xFAC3; }
  else if (!strcmp(st, "dev")) { snprintf(buf, sizeof(buf), "release %s", b); line2 = buf; col = C_ACCENT; }
  else if (!strcmp(st, "error")) { snprintf(buf, sizeof(buf), "%s", state + 6); line2 = buf; col = 0xF206; }
  frame.setFont(&fonts::Font2);
  frame.setTextDatum(textdatum_t::top_left);
  frame.setTextColor(C_MUTED);
  frame.drawString("Installed", MR_X + 4, ML_TOP + 2);
  frame.drawString("Latest", MR_X + 4, ML_TOP + 20);
  frame.setTextColor(C_TEXT);
  frame.drawString(FW_VERSION, MR_X + 74, ML_TOP + 2);
  frame.setTextColor(col);
  frame.drawString(line2, MR_X + 74, ML_TOP + 20);
  static char(*lines)[44] = (char(*)[44])heap_caps_calloc(30, 44, MALLOC_CAP_SPIRAM);
  int n = notes[0] ? wrapNotes(notes, lines, 30, MR_R - MR_X - 8) : 0;
  if (n) {
    const int SHOW = 7, top = ML_TOP + 46;
    int first = min((int)menuScroll, max(0, n - SHOW));
    if (menuScroll > first) menuScroll = first;
    frame.setFont(&fonts::Font2);
    frame.setTextColor(C_TEXT);
    for (int i = 0; i < SHOW && first + i < n; i++) frame.drawString(lines[first + i], MR_X + 4, top + i * 18);
    if (n > SHOW) {
      int h = SHOW * 18, th = max(14, h * SHOW / n), ty = top + (h - th) * first / max(1, n - SHOW);
      frame.fillRoundRect(MR_R + 5, top, 3, h, 1, C_PANEL);
      frame.fillRoundRect(MR_R + 5, ty, 3, th, 1, C_MUTED);
    }
  }
  drawWheelHints(n > 7 ? "scroll" : "", updInstallable() ? "install" : "check again", "back");
}

void drawConfirmPageL() {
  static char state[96];
  updSnapshot(state, sizeof(state), nullptr, 0);
  char st[24] = "", a[32] = "", b[32] = "";
  sscanf(state, "%23s %31s %31s", st, a, b);
  drawHeaderL("MENU  >  DEVICE  >  INSTALL?");
  drawSectionColumn(ML_SECTIONS - 1, false);
  int cx = (MR_X + MR_R) / 2;
  frame.setTextDatum(textdatum_t::middle_center);
  frame.setFont(&fonts::FreeSansBold18pt7b);
  frame.setTextColor(0xFAC3);
  frame.drawString(b[0] ? b : "update", cx, 70);
  frame.setFont(&fonts::Font2);
  frame.setTextColor(C_TEXT);
  frame.drawString("The sound stops for about a minute,", cx, 112);
  frame.drawString("then Turemin restarts.", cx, 130);
  frame.drawString("Settings and presets stay.", cx, 156);
  if (!strcmp(st, "dev")) {
    frame.setTextColor(C_AMBER);
    frame.drawString("Replaces this development build", cx, 184);
  }
  drawWheelHints("", "install", "cancel");
}

void drawAboutPageL() {
  drawHeaderL("MENU  >  DEVICE  >  ABOUT");
  drawSectionColumn(ML_SECTIONS - 1, false);
  struct { const char *k; String v; } rows[] = {
    {"TureminOS", FW_VERSION},
    {"Board WiFi", String(apSsid)},
    {"Board app", "192.168.4.1"},
    {"Home WiFi", WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String("not connected")},
    {"Presets", String(PRESET_SLOTS) + " slots"},
    {"Display", "2.8\" 320 x 240"},
  };
  for (int i = 0; i < 6; i++) {
    int y = ML_TOP + i * ML_RH;
    drawRowL(y, rows[i].k, 0, rows[i].v.c_str(), false, false, false, false);
  }
  drawWheelHints("", "back", "back");
}

void drawMenuL() {
  frame.fillScreen(C_BG);
  switch (menuLevel) {
    case 0: drawMenuRootL(); break;
    case 2: drawUpdatePageL(); break;
    case 3: drawAboutPageL(); break;
    case 4: drawConfirmPageL(); break;
    default: drawMenuSectionL();
  }
}

// "Connect phone" in landscape: the code on the left, the step and what to do on the right
// Single QR cards (2.8"): "coming soon" (#12) and "share this sound" (#16). Code on the left, text on the right.
const char *const SOON_NAMES[] = {"Vocoder (microphone)", "Sampler", "Bluetooth MIDI"};  // = SUB_SOON
const char *SOON_URL = "https://turemin.com/club#feedback";  // the roadmap; later the open-source repository

void drawWrapped(const char *text, int x, int y, int maxW, int lineH) {
  String t = text, row;
  int from = 0;
  while (from <= (int)t.length()) {
    int sp = t.indexOf(' ', from);
    String w = t.substring(from, sp < 0 ? t.length() : sp);
    String next = row.length() ? row + " " + w : w;
    if (frame.textWidth(next.c_str()) > maxW && row.length()) {
      frame.drawString(row.c_str(), x, y);
      y += lineH;
      row = w;
    } else row = next;
    if (sp < 0) break;
    from = sp + 1;
  }
  if (row.length()) frame.drawString(row.c_str(), x, y);
}

// LovyanGFX qrcode() tries versions upwards and takes a new alloca() buffer for each try without freeing it: a 300-character
// link (version 11) piled up ~3 KB on the display task's stack (1.8 KB free) = crash. Start at the right version instead.
int qrVersionFor(int len) {
  static const int16_t CAP[] = {17, 32, 53, 78, 106, 134, 154, 192, 230, 271, 321, 367, 425, 458, 520, 586, 644, 718, 792, 858};
  for (int v = 0; v < 20; v++) if (len <= CAP[v]) return v + 1;  // byte mode, error correction L
  return 21;
}

void drawQrCard() {
  bool soon = qrPage == QR_SOON, packs = qrPage == QR_PACKS;
  String code = soon ? String(SOON_URL) : packs ? String("https://turemin.com/packs") : shareUrl();
  frame.fillScreen(C_BG);
  drawHeaderL(soon ? "COMING SOON" : packs ? "SOUND PACKS" : "SHARE THIS SOUND");
  frame.fillRoundRect(10, 32, 182, 182, 10, TFT_WHITE);
  frame.qrcode(code.c_str(), 17, 39, 168, qrVersionFor(code.length()));
  int x = 202, maxW = 302 - x;  // Font2 glyphs draw a little wider than textWidth says
  frame.setTextDatum(textdatum_t::top_left);
  frame.setFont(&fonts::Font0);
  frame.setTextColor(C_ACCENT);
  drawWrapped(soon ? SOON_NAMES[constrain(soonIdx, 0, 2)] : "SCAN WITH A PHONE", x, 36, maxW, 10);
  frame.setFont(&fonts::FreeSansBold9pt7b);
  frame.setTextColor(C_TEXT);
  if (soon) {
    drawWrapped("Sorry, that feature doesn't exist yet.", x, 60, maxW, 20);
    frame.setFont(&fonts::Font2);
    frame.setTextColor(C_MUTED);
    drawWrapped("Build it yourself? Scan for the roadmap.", x, 140, maxW, 16);
  } else if (packs) {
    drawWrapped("New sounds", x, 60, maxW, 20);
    frame.setFont(&fonts::Font2);
    frame.setTextColor(C_MUTED);
    drawWrapped("Pick a pack, tap Install: they go into free presets. Press to close.", x, 110, maxW, 16);
  } else {
    drawWrapped(presetName[0] ? presetName : "This sound", x, 60, maxW, 20);
    frame.setFont(&fonts::Font2);
    frame.setTextColor(C_MUTED);
    drawWrapped("Opens turemin.com/s, from there into any Turemin. Press to close.", x, 140, maxW, 16);
  }
}

void drawQrL() {
  if (qrPage >= QR_SOON) { drawQrCard(); return; }
  int page = constrain((int)qrPage, 0, qrPageCount() - 1), pages = qrPageCount();
  String text, title, sub, how;
  if (page == 0) {
    text = "WIFI:T:WPA;S:" + qrEscape(apSsid) + ";P:" + qrEscape(apPass.c_str()) + ";;";
    title = "Join the WiFi";
    sub = apSsid;
    how = "Point the phone camera at the code and join.";
  } else if (page == 1) {
    text = "http://192.168.4.1";
    title = "Open the app";
    sub = "192.168.4.1";
    how = "In the Turemin WiFi. Add it to the home screen.";
  } else {
    text = "http://" + WiFi.localIP().toString();
    title = "App in home WiFi";
    sub = WiFi.localIP().toString();
    how = String(HOSTNAME) + ".local also works.";
  }
  frame.fillScreen(C_BG);
  drawHeaderL("CONNECT PHONE");
  frame.fillRoundRect(10, 32, 182, 182, 10, TFT_WHITE);  // quiet zone around the code
  frame.qrcode(text.c_str(), 17, 39, 168, qrVersionFor(text.length()));
  int x = 204;
  frame.setTextDatum(textdatum_t::top_left);
  frame.setFont(&fonts::Font0);
  frame.setTextColor(C_ACCENT);
  frame.drawString((String("STEP ") + (page + 1) + " OF " + pages).c_str(), x, 40);
  frame.setFont(&fonts::FreeSansBold9pt7b);
  frame.setTextColor(C_TEXT);
  frame.drawString(title.c_str(), x, 56);
  frame.setFont(&fonts::Font2);
  frame.setTextColor(C_ACCENT);
  frame.drawString(sub.c_str(), x, 82);
  frame.setTextColor(C_MUTED);  // the how-to, wrapped to the column
  int y = 108, maxW = 312 - x;
  String row;
  int from = 0;
  while (from <= (int)how.length()) {
    int sp = how.indexOf(' ', from);
    String w = how.substring(from, sp < 0 ? how.length() : sp);
    String test = row.length() ? row + " " + w : w;
    if (row.length() && frame.textWidth(test) > maxW) {
      frame.drawString(row.c_str(), x, y);
      y += 17;
      row = w;
    } else row = test;
    if (sp < 0) break;
    from = sp + 1;
  }
  if (row.length()) frame.drawString(row.c_str(), x, y);
  if (page == 0) {  // join by hand (laptop, phone without a camera)
    frame.setFont(&fonts::Font0);
    frame.setTextColor(C_MUTED);
    frame.drawString("Password", x, 165);
    frame.setFont(&fonts::Font2);
    frame.setTextColor(C_ACCENT);
    frame.drawString(apPass.c_str(), x, 176);
  }
  for (int i = 0; i < pages; i++) {  // where in the steps
    int dx = x + 6 + i * 14;
    if (i == page) frame.fillCircle(dx, 200, 4, C_ACCENT);
    else frame.drawCircle(dx, 200, 3, C_LINE);
  }
  drawWheelHints("next step", "close", "close");
}

void drawUpdatingL() {
  frame.fillScreen(C_BG);
  drawIcon(IC_UPDATE, 149, 52, 0xFAC3);
  frame.setTextDatum(textdatum_t::middle_center);
  frame.setFont(&fonts::FreeSansBold12pt7b);
  frame.setTextColor(C_TEXT);
  frame.drawString("Updating", 160, 100);
  int pct = updProgress;
  if (pct >= 0) {
    frame.fillRoundRect(40, 122, 240, 12, 6, C_PANEL);
    frame.fillRoundRect(40, 122, max(12, 240 * pct / 100), 12, 6, 0xFAC3);
    char p[16];
    snprintf(p, sizeof(p), "%d %%", pct);
    frame.setFont(&fonts::Font2);
    frame.setTextColor(C_MUTED);
    frame.drawString(p, 160, 152);
  }
  frame.setFont(&fonts::Font0);
  frame.setTextColor(C_MUTED);
  frame.drawString("do not unplug", 160, 186);
}


// Short confirmation over any screen ("Preset loaded", "Effects off" ...)
void drawToast() {
  if (millis() >= menuToastUntil) return;
  frame.setFont(&fonts::Font2);
  int w = frame.textWidth(menuToastText) + 24;
  int cx = frame.width() / 2, y = frame.height() - 66;
  frame.fillRoundRect(cx - w / 2, y, w, 26, 13, C_ACCENT);
  frame.setTextDatum(textdatum_t::middle_center);
  frame.setTextColor(C_BG);
  frame.drawString(menuToastText, cx, y + 13);
}

// Vertical hand gauge (same idea as the app): top = hand far, bottom = hand near.
void vgaugeSpan(int x, int top, int bot, float fill, bool active, uint16_t col, uint16_t col2) {
  const int W = 12, R = 6;  // round ends: anti-aliased half circles (v1.11.0; before, two steps looked like stairs)
  int h = bot - top;
  frame.fillSmoothRoundRect(x, top, W, h, R, C_PANEL);
  if (!active || fill <= 0.01f) return;
  int fh = max(W, (int)(h * constrain(fill, 0.0f, 1.0f)));
  auto grad = [&](int y) {  // gradient bottom (col) -> top (col2)
    float t = (float)y / h;
    return frame.color565((uint8_t)(((col >> 11) * (1 - t) + (col2 >> 11) * t) * 255 / 31),
                          (uint8_t)((((col >> 5) & 63) * (1 - t) + ((col2 >> 5) & 63) * t) * 255 / 63),
                          (uint8_t)(((col & 31) * (1 - t) + (col2 & 31) * t) * 255 / 31));
  };
  for (int y = R; y < fh - R; y++) frame.drawFastHLine(x, bot - 1 - y, W, grad(y));
  frame.fillSmoothRoundRect(x, bot - W, W, W, R, grad(R));         // bottom end
  frame.fillSmoothRoundRect(x, bot - fh, W, W, R, grad(fh - R));   // top end, moves with the hand
}


// ---------- play view ----------
// What matters while playing: which note, in tune or not, where the hands are in their range,
// what the mod hand does. Everything else only appears while it matters (tempo with arp/metronome/
// clock, chips only for states that are on, mod target only while the hand is there).
extern volatile float clkBpmNow;  // midi.ino: followed MIDI clock tempo (0 = none)
extern volatile float s2HeldDist;  // mod.ino: kept position (keep mode), -1 = none
extern volatile bool s2Pickup;     // mod.ino: hand back, waiting to reach the kept position
extern volatile float modFrac[3];  // mod.ino: each slot's target position 0..1 (-1 none, -2 below its zone)
const char *const NOTE_NAMES_D[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
const char *const SCALE_SHORT[6] = {"", "chromatic", "major", "minor", "pent. minor", "pent. major"};

void noteName(int n, char *buf, int len) {
  snprintf(buf, len, "%s%d", NOTE_NAMES_D[((n % 12) + 12) % 12], n / 12 - 1);
}

// Battery: outline with a tip, filled by the charge (green, amber below 30 %, red below BATT_LOW), percent beside it
void drawBattery(int x, int y) {
  int pct = battPct;
  uint16_t col = pct < BATT_LOW ? 0xF206 : pct < 30 ? C_AMBER : C_OK;
  frame.drawRoundRect(x, y, 18, 10, 2, C_MUTED);
  frame.fillRect(x + 18, y + 3, 2, 4, C_MUTED);
  frame.fillRect(x + 2, y + 2, max(1, 14 * pct / 100), 6, col);
  if (battCharging) {  // lightning bolt over the cell while it charges
    frame.fillTriangle(x + 10, y - 1, x + 5, y + 6, x + 9, y + 5, 0xF800);  // red: white was lost on the green cell
    frame.fillTriangle(x + 8, y + 11, x + 13, y + 4, x + 9, y + 5, 0xF800);
  }
  char t[16];
  snprintf(t, sizeof(t), "%d%%", pct);
  auto datum = frame.getTextDatum();  // keep the caller's alignment (the play view header is centred: "BPM" ran off the right)
  frame.setFont(&fonts::Font0);
  frame.setTextDatum(textdatum_t::middle_left);
  frame.setTextColor(pct < BATT_LOW ? col : C_MUTED);
  frame.drawString(t, x + 23, y + 5);
  if (pct < BATT_LOW) {  // low: a red "!" right after the percent (instead of a chip further down)
    int ex = x + 23 + frame.textWidth(t) + 4;  // measured in Font0, before the bigger font
    frame.setFont(&fonts::FreeSansBold9pt7b);
    frame.drawString("!", ex, y + 5);
  }
  frame.setTextDatum(datum);
}

// WiFi state for the play view (2026-11-24: "am I connected?"): 0 off, 1 own WiFi only, 2 own WiFi + a phone in it,
// 3..5 home network with 1..3 bars
int wifiIconState() {
  if (radioOff) return 0;
  if (WiFi.status() == WL_CONNECTED) {
    int r = WiFi.RSSI();
    return r > -60 ? 5 : r > -72 ? 4 : 3;
  }
  return WiFi.softAPgetStationNum() > 0 ? 2 : 1;
}

// The icon: a fan of three arcs over a dot, opening upwards; (x, y) = top left of its 22 x 16 box
void drawWifiIcon(int x, int y, int st) {
  int cx = x + 11, cy = y + 15;
  int lit = st >= 3 ? st - 2 : 0;  // bars on the home network
  uint16_t on = C_OK, off = C_LINE;
  for (int k = 0; k < 3; k++) {
    int r = 5 + k * 4;
    frame.fillArc(cx, cy, r, r - 2, 225, 315, k < lit ? on : st >= 3 ? off : C_MUTED);
  }
  frame.fillCircle(cx, cy - 1, 2, st >= 3 ? on : C_MUTED);
  if (st == 0) frame.drawWideLine(cx - 9, cy - 1, cx + 9, cy - 15, 2.0f, 0xF206);  // off: struck through
  if (st == 2) frame.fillCircle(x + 20, y + 3, 3, C_ACCENT);                       // a phone in the Turemin's WiFi
}

// Singing monk (our own figure, not a copy of any plug-in's): shown in the play view while the vowel filter sings with
// the bass voice (fxform + fvoice 1, factory sound "Singing Monk"). Mouth closed when silent; while it sings the mouth
// opens with the level and takes the vowel's shape (fvowel, bass order u o a e i: round and small ... wide and flat).
bool monkOn() {
  return params[P_FXFORM] > 0.5f && params[P_FVOICE] > 0.5f;
}

float monkOpen() {  // 0 closed .. 1 wide open, follows the output level (auto-scaled to the loudest recent level)
  static float peak = 0.02f, open = 0;
  float rms = visOutRms;
  peak = rms > peak ? rms : peak * 0.995f + 0.0001f;
  float target = handPresent && rms > 0.002f ? constrain(rms / peak, 0.0f, 1.0f) : 0.0f;
  open += (target - open) * 0.4f;
  return open < 0.04f ? 0 : open;
}

// Middle of the free space between the monk's robe (cx + 46) and the right hand bar
int monkSideX(int cx) {
  int right = max(pg.gxL, pg.gxR) - 10;
  return (cx + 50 + right) / 2;
}

void drawMonk(int cx, int cy, float open, float vowel) {
  const uint16_t SKIN = 0xF5B0, SKIN_DARK = 0xC40C, ROBE = 0xFC40, SASH = 0x9800, MOUTH = 0x4000;
  // robe and shoulders, a maroon sash across, the hands pressed together in front
  frame.fillEllipse(cx, cy + 50, 46, 24, ROBE);
  frame.fillTriangle(cx - 30, cy + 30, cx - 18, cy + 30, cx + 26, cy + 74, SASH);
  frame.fillTriangle(cx - 30, cy + 30, cx + 14, cy + 74, cx + 26, cy + 74, SASH);
  frame.fillRect(cx - 50, cy + 52, 100, 24, C_BG);  // cut the robe off flat at the bottom
  frame.fillEllipse(cx - 4, cy + 42, 5, 11, SKIN);
  frame.fillEllipse(cx + 4, cy + 42, 5, 11, SKIN);
  frame.drawFastVLine(cx, cy + 33, 19, SKIN_DARK);
  // head: round, bald, ears
  frame.fillCircle(cx - 29, cy + 2, 6, SKIN);
  frame.fillCircle(cx + 29, cy + 2, 6, SKIN);
  frame.fillCircle(cx, cy, 29, SKIN);
  frame.fillCircle(cx - 9, cy - 18, 4, 0xFE79);  // shine on the head
  // eyes: closed (calm arcs) when silent, open while singing; brows lift with the mouth
  int brow = cy - 9 - (int)(open * 4);
  frame.drawLine(cx - 15, brow, cx - 6, brow - 1, SKIN_DARK);
  frame.drawLine(cx + 6, brow - 1, cx + 15, brow, SKIN_DARK);
  if (open > 0.15f) {
    frame.fillCircle(cx - 10, cy - 3, 3, C_BG);
    frame.fillCircle(cx + 10, cy - 3, 3, C_BG);
  } else {
    frame.drawArc(cx - 10, cy - 5, 4, 3, 20, 160, SKIN_DARK);
    frame.drawArc(cx + 10, cy - 5, 4, 3, 20, 160, SKIN_DARK);
  }
  frame.fillCircle(cx, cy + 3, 2, SKIN_DARK);  // nose
  // mouth: a calm line, or open in the vowel's shape (u o a e i from dark to bright)
  int my = cy + 14;
  if (open <= 0) {
    frame.drawArc(cx, my - 4, 7, 6, 30, 150, SKIN_DARK);
    return;
  }
  float v = constrain(vowel, 0.0f, 1.0f);
  float w = 3.0f + 8.0f * v;                          // u narrow .. i wide
  float h = (v < 0.5f ? 4.0f + 10.0f * v : 9.0f - 8.0f * (v - 0.5f)) + 2.0f;  // a tallest, i flat
  int rw = (int)(w * (0.5f + 0.5f * open)), rh = (int)(h * open) + 1;
  frame.fillEllipse(cx, my, rw, rh, MOUTH);
  if (rh > 4) frame.fillEllipse(cx, my + rh - 2, rw / 2 + 1, 2, 0xC1E6);  // tongue
}

void drawFrame() {
  frame.fillScreen(C_BG);
  char line[48];
  const int G_T = pg.gT, G_B = pg.gB, CX = pg.cx;  // gauge span, centre

  // Header: preset; below it the instrument, the scale (if one) and the tempo (only if something uses it)
  // Preset name with the sound's icon in front, centred together
  const char *title = soundTitle();
  frame.setFont(&fonts::FreeSansBold9pt7b);
  int titleRoom = pg.safeR - pg.safeL - (battPct >= 0 ? (battPct < BATT_LOW ? 116 : 96) : 64);  // battery top left (+ "!" when low), WiFi top right
  if (frame.textWidth(title) + 28 > titleRoom) frame.setFont(&fonts::Font2);
  int tw = frame.textWidth(title), tx = CX - (tw + 28) / 2;
  drawSoundIcon(soundIconFor((int)params[P_PICON], (int)params[P_WAVE]), tx, 9, C_ACCENT, C_BG);
  frame.setTextDatum(textdatum_t::top_left);
  frame.setTextColor(C_TEXT);
  frame.drawString(title, tx + 28, 14);
  frame.setTextDatum(textdatum_t::top_center);
  drawWifiIcon(pg.safeR - 22, 8, wifiIconState());  // top right: connected or not
  if (updAvailableNow()) frame.fillCircle(pg.safeR - 30, 20, 4, 0xFAC3);  // update ready (Menu > Device)
  if (battPct >= 0) drawBattery(pg.safeL, 15);  // battery.ino
  int wave = constrain((int)params[P_WAVE], 0, WAVE_COUNT - 1), scale = constrain((int)params[P_SCALE], 0, 5);
  bool tempoUsed = params[P_ARP] > 0.5f || params[P_MET] > 0.5f || params[P_MCLKOUT] > 0.5f || clkBpmNow > 0;
  // Drums: "loop" runs under the theremin (chip below); in the solo modes the pitch hand plays them
  bool drOn = params[P_DRUMS] > 0.5f, drSolo = drumSolo();
  int drMode = constrain((int)params[P_DRMODE], 0, 3);
  const char *drStyle = drums::styleName((int)params[P_DRSTYLE]);
  if ((drOn && drMode != 2) || loopState != LOOP_EMPTY) tempoUsed = true;
  int n = drSolo ? snprintf(line, sizeof(line), "DRUMS  %s", drMode == 2 ? "AIR" : drStyle)
                 : snprintf(line, sizeof(line), "%s", WAVE_NAMES[wave]);
  if (scale && !drSolo) n += snprintf(line + n, sizeof(line) - n, "  %s", SCALE_SHORT[scale]);
  if (tempoUsed) snprintf(line + n, sizeof(line) - n, "  %d BPM", (int)roundf(params[P_BPM]));
  for (char *c = line; *c; c++) *c = toupper(*c);
  frame.setFont(&fonts::Font0);
  frame.setTextColor(C_ACCENT);
  frame.setTextDatum(textdatum_t::top_center);
  frame.drawString(line, CX, 36);
  frame.drawFastHLine(pg.safeL, 50, pg.safeR - pg.safeL, C_LINE);
  drawPlayVisual();  // background: wave, particles, spectrum or stereo (visual.ino)

  // Hands on the side where their sensor sits: "swapsens" = pitch sensor on the right.
  // Gauges show hand height (near = bottom) without numbers.
  bool pitchRight = params[P_SWAPSENS] > 0.5f;
  int gxP = pitchRight ? pg.gxR : pg.gxL, gxM = pitchRight ? pg.gxL : pg.gxR;
  bool hand = drSolo ? (bool)drumHandPresent : (bool)handPresent;
  float f1 = constrain((float)handT, 0.0f, 1.0f);  // 0 near .. 1 far

  // Pitch hand: octave marks (C) along the bar, the range's notes at its two ends
  vgaugeSpan(gxP, G_T, G_B, f1, hand, C_ACCENT, 0x9FFD);
  if (drSolo) {  // height zones of the drum mode instead of notes
    static const char *const ZL[2][4] = {{"IN", "VS", "CH", "END"}, {"K", "S", "H", ""}};
    int zones = drMode == 1 ? 4 : drMode == 2 ? 3 : 5;
    frame.setFont(&fonts::Font0);
    frame.setTextDatum(pitchRight ? textdatum_t::middle_right : textdatum_t::middle_left);
    for (int z = 0; z < zones; z++) {
      int y0 = G_B - (G_B - G_T) * z / zones, y1 = G_B - (G_B - G_T) * (z + 1) / zones;
      if (z) frame.drawFastHLine(pitchRight ? gxP - 7 : gxP + 13, y0, 6, C_LINE);
      if (drMode == 3) continue;
      bool cur = drMode == 1 ? z == (int)params[P_DRSEC] : hand && z == (drumZone == drums::KICK ? 0 : drumZone == drums::SNARE ? 1 : 2);
      frame.setTextColor(cur ? C_ACCENT : C_MUTED);
      frame.drawString(ZL[drMode - 1][z], pitchRight ? gxP - 10 : gxP + 22, (y0 + y1) / 2);
    }
  } else {
  float lo = params[P_LO] + roundf(params[P_TRANSP]), span = params[P_OCT] * 12;
  bool inv = params[P_INV] > 0.5f;  // 0: near = high
  auto noteToY = [&](float note) {
    float pos = constrain((note - lo) / span, 0.0f, 1.0f);  // 0 = lowest note
    pos = handCurveInv(pos, (int)params[P_PCURVE], 2.0f);  // where the hand is for that note
    float f = inv ? pos : 1.0f - pos;                        // hand height of that note
    return G_B - (int)((G_B - G_T) * f);
  };
  for (int c = ((int)ceilf(lo) + 11) / 12 * 12; c <= lo + span; c += 12) {
    int y = noteToY(c);
    frame.drawFastHLine(pitchRight ? gxP - 7 : gxP + 13, y, 6, C_LINE);
  }
  frame.setFont(&fonts::Font0);
  frame.setTextColor(C_MUTED);
  frame.setTextDatum(pitchRight ? textdatum_t::middle_right : textdatum_t::middle_left);
  int lx = pitchRight ? gxP - 10 : gxP + 22;
  noteName((int)roundf(lo + span), line, sizeof(line));
  frame.drawString(line, lx, inv ? G_T + 4 : G_B - 4);
  noteName((int)roundf(lo), line, sizeof(line));
  frame.drawString(line, lx, inv ? G_B - 4 : G_T + 4);
  }
  if (hand) {  // marker at the hand
    int y = G_B - (int)((G_B - G_T) * f1);
    if (pitchRight) frame.fillTriangle(gxP - 2, y, gxP - 8, y - 4, gxP - 8, y + 4, C_ACCENT);
    else frame.fillTriangle(gxP + 14, y, gxP + 20, y - 4, gxP + 20, y + 4, C_ACCENT);
  }

  // Mod hand: bar + zone marks where targets start (zones are on the modulation value, which runs
  // the other way unless "s2inv")
  bool s2on = params[P_S2ON] > 0.5f, s2 = s2on && oscS2Hand;
  // Keep mode: the bar stays where the hand left; when it comes back it is a dot until it
  // reaches that position (pickup, mod.ino).
  bool held = s2HeldDist >= 0;
  if (s2on) {
    float fill = (s2 && !s2Pickup) ? s2Dist : s2HeldDist;
    vgaugeSpan(gxM, G_T, G_B, fill, (s2 && !s2Pickup) || held, C_AMBER, C_ACCENT);
    frame.setFont(&fonts::Font0);
    frame.setTextDatum(textdatum_t::middle_center);
    for (int i = 0; i < 3; i++) {  // zone starts, numbered like the targets
      if (!slotTargetIndex(i) || slotStart(i) < 0.01f) continue;  // (drums' left hand: mod.ino)
      float zp = params[P_S2INV] > 0.5f ? slotStart(i) : 1.0f - slotStart(i);
      int y = G_B - (int)((G_B - G_T) * zp);
      frame.drawFastHLine(pitchRight ? gxM + 13 : gxM - 7, y, 6, C_AMBER);
      frame.setTextColor(C_AMBER);
      frame.drawString(String(i + 1), pitchRight ? gxM + 27 : gxM - 15, y);
    }
    if (s2 && s2Pickup) {  // the hand, not yet picked up
      int y = G_B - (int)((G_B - G_T) * constrain((float)s2Dist, 0.0f, 1.0f));
      frame.fillCircle(gxM + 6, y, 6, 0xFAC3);
      frame.drawCircle(gxM + 6, y, 7, C_BG);
    }
  }

  // Centre: the note, big. Tuning bar in continuous pitch (with a scale every note is in tune).
  // No hand: the last note, dimmed (hold: amber).
  bool hold = params[P_HOLD] > 0.5f;
  if (drSolo) {
    // Drums solo: what plays now, big; what comes next, small; the bar's four beats as dots
    frame.setTextDatum(textdatum_t::middle_center);
    frame.setFont(&fonts::Font0);
    frame.setTextColor(C_MUTED);
    snprintf(line, sizeof(line), "%s", DRUM_MODES[drMode]);
    for (char *c = line; *c; c++) *c = toupper(*c);
    frame.drawString(line, CX, pg.noteY - 36);
    frame.setFont(&fonts::FreeSansBold18pt7b);
    const char *small = "";
    char smallBuf[32] = "";
    if (drMode == 1) {
      int playing = drumSeq.section, want = constrain((int)params[P_DRSEC], 0, 3);
      bool ended = playing == drums::SEC_ENDING && drumSeq.endState == 2;
      snprintf(line, sizeof(line), "%s", ended ? "End" : DRUM_SECTIONS[constrain(playing, 0, 3)]);
      frame.setTextColor(ended ? C_LINE : C_TEXT);
      if (want != playing) snprintf(smallBuf, sizeof(smallBuf), "NEXT BAR: %s", DRUM_SECTIONS[want]);
    } else if (drMode == 2) {
      bool fresh = millis() - drumLastHitMs < 250;
      snprintf(line, sizeof(line), "%s", drumLastHit >= 0 ? DRUM_NAMES[drumLastHit] : "-");
      frame.setTextColor(fresh ? C_TEXT : C_LINE);
      if (hand && drumZone >= 0) snprintf(smallBuf, sizeof(smallBuf), "DIP TO HIT: %s", DRUM_NAMES[drumZone]);
      else snprintf(smallBuf, sizeof(smallBuf), "HOVER, THEN DIP");
    } else {
      snprintf(line, sizeof(line), "%d%%", (int)roundf(params[P_DRDENS] * 100));
      frame.setTextColor(hand ? C_TEXT : C_MUTED);
      float d = params[P_DRDENS];
      small = d < drums::DENS_SNARE ? "KICK" : d < drums::DENS_HAT ? "+ SNARE" : d < drums::DENS_OPEN ? "+ HATS"
            : d < drums::DENS_EXTRA ? "+ OPEN HAT, PERC" : "+ EXTRAS";
    }
    if (drMode != 3) frame.setFont(&fonts::FreeSansBold12pt7b);  // words: narrower, clear of the zone labels
    frame.drawString(line, CX, pg.noteY - 2);
    frame.setFont(&fonts::Font0);
    frame.setTextColor(C_AMBER);
    for (char *c = smallBuf; *c; c++) *c = toupper(*c);
    frame.drawString(smallBuf[0] ? smallBuf : small, CX, pg.noteY + 28);
    int bs = drumSeq.beatStep;
    if (bs >= 0) {
      for (int b = 0; b < 4; b++) {
        if (b == bs / 4) frame.fillCircle(CX - 24 + b * 16, pg.noteY + 46, 4, b == 0 ? C_AMBER : C_ACCENT);
        else frame.drawCircle(CX - 24 + b * 16, pg.noteY + 46, 3, C_LINE);
      }
    }
  } else {
  // Calm tuner: the hand always trembles a little (and the sensor with it). The shown note only changes
  // 15 cents past the middle between two notes, the needle follows smoothed (~0.3 s), and within
  // +-10 cents it rests in the centre, green.
  static int lastNote = -1;
  static float shownCents = 0;
  static uint32_t lastTuneMs = 0;
  bool keyNow = keyHeld;  // MIDI in: the keyboard's note (with bend) wins, like in the audio
  float semi = keyNow ? keyNote + keyBend : (float)targetSemi;
  if (keyNow) hand = true;
  if (lastNote < 0 || (hand && fabsf(semi - lastNote) > 0.65f)) {
    lastNote = (int)roundf(semi);
    shownCents = (semi - lastNote) * 100.0f;  // new note: no sweep across the bar
  }
  uint32_t nowMs = millis();
  float a = 1.0f - expf(-(float)(nowMs - lastTuneMs) / 300.0f);
  lastTuneMs = nowMs;
  if (hand) shownCents += ((semi - lastNote) * 100.0f - shownCents) * constrain(a, 0.0f, 1.0f);
  frame.setTextDatum(textdatum_t::middle_center);
  frame.setFont(&fonts::FreeSansBold24pt7b);
  bool inTune = fabsf(shownCents) < 10;
  // Pictures (figures.ino): the monk keeps his place, every other one sits in the middle of the play area (above the
  // note row there is no room); with any of them the note and tuner go beside it
  int fig = figureId();
  bool monk = fig == 1, kalimba = fig > 0;  // kalimba = any picture: all sit in the middle of the play area
  float ring = fig ? monkOpen() : 0;
  int kalY = (G_T + G_B) / 2;
  if (monk) drawMonk(CX, kalY - 12, ring, params[P_FVOWEL]);  // head at cy - 29, robe cut at cy + 52: middle 12 px below the head
  else if (kalimba) drawFigure(fig, CX, kalY, ring);
  monk = kalimba;
  if (lastNote >= 0) {
    noteName(lastNote, line, sizeof(line));
    uint16_t col = hold ? C_AMBER : hand ? (scale || inTune ? C_TEXT : C_AMBER) : C_LINE;
    frame.setTextColor(col);
    if (monk) {  // the monk takes the centre: note and tuner small to his right, below the head (clear of him)
      frame.setFont(&fonts::FreeSansBold12pt7b);
      frame.drawString(line, monkSideX(CX), kalimba ? kalY - 8 : pg.noteY + 14);
      frame.setFont(&fonts::FreeSansBold24pt7b);
    } else {
      frame.drawString(line, CX, pg.noteY);
    }
  }
  if (hand && scale == 0) {
    int ty = pg.tuneY, tx = CX, half = 48;
    if (monk) {  // beside the monk, under his note
      tx = monkSideX(CX);
      ty = kalimba ? kalY + 16 : pg.noteY + 38;
      half = 26;
    }
    frame.fillRoundRect(tx - half, ty - 2, half * 2, 4, 2, C_LINE);
    frame.fillRect(tx - 1, ty - 8, 2, 16, C_MUTED);
    int cx = inTune ? tx : tx + (int)(constrain(shownCents, -50.0f, 50.0f) * half / 53.0f);
    frame.fillRoundRect(cx - 4, ty - 9, 8, 18, 4, inTune ? C_OK : C_AMBER);
  }
  }

  // Mod hand without any target: say so where its targets would be, and how to set one (menu knob press)
  bool modIdle = s2 && modNothingSet();
  if (modIdle) {
    frame.setTextDatum(textdatum_t::middle_center);
    bool side = pg.w == 320 && figureId() > 0;
    int hx = side ? pg.gxL + 18 : CX, hy = side ? pg.gT + 22 : pg.modY;
    if (side) frame.setTextDatum(textdatum_t::middle_left);
    frame.setFont(&fonts::Font0);
    frame.setTextColor(C_AMBER);
    frame.drawString("LEFT HAND:", hx, hy);
    frame.drawString(side ? "NO EFFECT" : "NO EFFECT SET", hx, hy + 11);
    frame.setTextColor(C_MUTED);
    frame.drawString(side ? "PRESS KNOB" : "PRESS THE KNOB TO CHOOSE", hx, hy + 24);
    if (side) frame.drawString("TO CHOOSE", hx, hy + 35);
    frame.setTextDatum(textdatum_t::middle_center);
  }
  // Mod hand: every target it drives (while the hand is there or its values are kept);
  // a target that only starts higher up shows where ("from 20%"); during pickup all are dimmed
  if ((s2 || held) && !modIdle) {
    frame.setFont(&fonts::Font2);
    frame.setTextDatum(textdatum_t::middle_center);
    int row = 0;
    bool sideCol = pg.w == 320 && figureId() > 0;  // 2.8" with a picture: the labels move off it
    int sideX = pg.gxL + 18;
    for (int i = 0; i < 3; i++) {
      int tg = slotTargetIndex(i);
      float f = modFrac[i];
      if (!tg || f == -1) continue;
      if (f >= 0) snprintf(line, sizeof(line), "%s %d%%", TARGET_NAMES[tg], (int)roundf(f * 100));
      else snprintf(line, sizeof(line), "%s from %d%%", TARGET_NAMES[tg], (int)roundf(slotStart(i) * 100));
      for (char *c = line; *c; c++) *c = toupper(*c);
      bool active = f >= 0 && !s2Pickup && s2;
      frame.setTextColor(active ? C_AMBER : C_MUTED);
      if (sideCol) {  // a picture fills the middle: name and value in the left column, beside the gauge, never on it
        char val[16];
        if (f >= 0) snprintf(val, sizeof(val), "%d%%", (int)roundf(f * 100));
        else snprintf(val, sizeof(val), "from %d%%", (int)roundf(slotStart(i) * 100));
        char *pct = strrchr(line, ' ');
        if (f >= 0 && pct) *pct = 0;               // the name alone (the value goes below)
        else if (f < 0) { char *fr = strstr(line, " FROM"); if (fr) *fr = 0; }
        int y = pg.gT + 22 + row * 34;
        frame.setTextDatum(textdatum_t::middle_left);
        frame.setFont(&fonts::Font0);
        frame.drawString(line, sideX, y);
        if (f >= 0) frame.setFont(&fonts::Font2);  // (a ?: of the two font types does not compile)
        frame.drawString(val, sideX, y + 13);
        frame.setTextDatum(textdatum_t::middle_center);
        row++;
        continue;
      }
      if (f >= 0) frame.setFont(&fonts::Font2);
      else frame.setFont(&fonts::Font0);  // waiting targets: smaller
      frame.drawString(line, CX, pg.modY + row * 16);
      row++;
    }
    if (s2 && s2Pickup && row < 3) {
      frame.setFont(&fonts::Font0);
      frame.setTextColor(0xFAC3);
      if (sideCol) {
        frame.setTextDatum(textdatum_t::middle_left);
        frame.drawString("MOVE TO", sideX, pg.gT + 22 + row * 34);
        frame.drawString("PICK UP", sideX, pg.gT + 32 + row * 34);
        frame.setTextDatum(textdatum_t::middle_center);
      } else frame.drawString("MOVE TO PICK UP", CX, pg.modY + row * 16);
    }
  }

  // Chips only for states that are on; metronome flashes on the beat. "MIDI ONLY": no internal sound.
  bool beatFlash = params[P_MET] > 0.5f && millis() - lastBeatMs < 120;
  // Looper: state as a chip, position as a thin line under the header
  int lpState = loopState;
  if (lpState >= LOOP_REC) {
    uint16_t lc = lpState == LOOP_PLAY ? (loopMuted ? C_LINE : C_OK) : 0xF206;
    frame.fillRect(pg.safeL, 52, (int)((pg.safeR - pg.safeL) * constrain((float)loopFrac, 0.0f, 1.0f)), 3, lc);
  }
  bool lpBlink = (millis() / 300) % 2;
  static char cpuText[12];  // processor load warning (audio.ino loadTick)
  snprintf(cpuText, sizeof(cpuText), "CPU %d%%", (int)cpuLoadPct);
  static char jamText[16];  // jam.ino: "JAM 3" = three Turemins together, "JAM ?" = joined but no leader heard
  int jamMode = (int)params[P_JAM];
  if (jamMode == 2 && !jamLocked) snprintf(jamText, sizeof(jamText), "JAM ?");
  else snprintf(jamText, sizeof(jamText), jamMode == 1 ? "JAM LEAD %d" : "JAM %d", (int)jamPeers);
  static char duoText[16];  // duo.ino: the left hand's note
  {
    int dn = (int)roundf(duoTarget);
    snprintf(duoText, sizeof(duoText), "LEFT %s%d", NOTE_NAMES[((dn % 12) + 12) % 12], dn / 12 - 1);
  }
  static char bkText[24];  // backing track (backing.ino): the chord now > the next one
  bool bkOn = params[P_BKON] > 0.5f && bkIdx >= 0;
  if (bkOn) {
    char a[10], b[10];
    backingChordName(bkIdx, a, sizeof(a));
    backingChordName(bkIdx + 1, b, sizeof(b));
    snprintf(bkText, sizeof(bkText), "%s > %s", a, b);
  }
  int ajs = (int)ajState;  // auto jam (jam_auto.ino): who plays now
  Chip all[14] = {{bkText, bkOn, C_OK},
                  {ajs == 1 ? "AUTO PLAYS" : ajs == 3 ? "YOUR TURN" : "AUTO LISTENS", ajs > 0,
                   (uint16_t)(ajs == 1 ? C_ACCENT : ajs == 3 ? C_OK : C_MUTED)},
                 {"KEYS", keyHeld, C_ACCENT},
                 {cpuText, cpuLoadState > 0, (uint16_t)(cpuLoadState == 2 ? 0xF206 : C_AMBER)},
                 {duoPresent ? duoText : "DUO", duoOn(), (uint16_t)(duoPresent ? C_ACCENT : C_MUTED)},
                 {jamText, jamMode > 0, (uint16_t)(jamMode == 2 && !jamLocked ? C_AMBER : C_OK)},
                 {lpState == LOOP_ARMED ? "LOOP WAIT" : lpState == LOOP_REC ? "REC" : lpState == LOOP_DUB ? "OVERDUB"
                                                      : loopMuted ? "LOOP OFF" : "LOOP",
                  lpState != LOOP_EMPTY, (uint16_t)(lpState == LOOP_PLAY ? (loopMuted ? C_MUTED : C_OK)
                                                    : lpState == LOOP_ARMED ? (lpBlink ? C_AMBER : C_MUTED) : 0xF206)},
                 {"DRUMS", drOn && !drSolo, 0xB3C6},
                 {"HOLD", hold, C_AMBER},
                 {"MUTE", params[P_MUTE] > 0.5f, 0xF206},
                 {"MIDI ONLY", params[P_LOCAL] < 0.5f, 0xF206},
                 {"ARP", params[P_ARP] > 0.5f, C_ACCENT},
                 {"MET", params[P_MET] > 0.5f, (uint16_t)(beatFlash ? C_TEXT : C_OK)},
                 {params[P_LSPEED] > 0.5f ? "FAST" : "SLOW", params[P_FXLESLIE] > 0.5f, 0xB3C6}};
  Chip on[14];
  int count = 0;
  for (auto &c : all)
    if (c.on) on[count++] = c;
  // Knob row: what knobs 1-4 turn, in their order left to right (only with knob hardware); the chips move up
  bool knobRow = knobHw != 0 || pg.w > 240;  // 2.8": the row is always there (reserved space, also without knob hardware)
  int chipY = knobRow ? (pg.w > 240 ? 194 : 229) : pg.chipY;
  frame.setTextDatum(textdatum_t::top_left);  // chipRow draws from the top-left corner
  if (count) chipRow(chipY, on, count);
  if (knobRow) drawKnobRowAt(pg.w > 240 ? 229 : 265, pg.w > 240 ? 16 : SAFE_L, pg.w > 240 ? pg.w - 16 : SAFE_R);

  // Preset browsing (hold the knob in the play view): previous, current (with its icon) and next preset
  if (presetBrowse) {
    const int T = G_T;  // box 188 x 150 under the header
    frame.fillRoundRect(CX - 94, T, 188, 150, 12, C_PANEL);
    frame.drawRoundRect(CX - 94, T, 188, 150, 12, C_ACCENT);
    frame.setTextDatum(textdatum_t::middle_center);
    frame.setFont(&fonts::Font0);
    frame.setTextColor(C_MUTED);
    int cur = presetBrowseSlot(0), n = presetUsedCount();
    int pos = cur >= 0 ? presetOrderIndex(cur) + 1 : 0, cat = presetCatOf(cur);
    snprintf(line, sizeof(line), "%s  %d / %d", cat ? CATEGORY_NAMES[cat] : "PRESET", pos, n);
    for (char *c = line; *c; c++) *c = toupper(*c);
    frame.drawString(line, CX, T + 12);
    frame.setFont(&fonts::Font2);
    int prev = presetBrowseSlot(-1), next = presetBrowseSlot(1);
    if (n > 1 && prev >= 0) frame.drawString(menuPresetName(prev), CX, T + 30);
    if (n > 2 && next >= 0) frame.drawString(menuPresetName(next), CX, T + 122);
    frame.fillTriangle(CX - 6, T + 39, CX + 6, T + 39, CX, T + 34, C_LINE);
    frame.fillTriangle(CX - 6, T + 113, CX + 6, T + 113, CX, T + 118, C_LINE);
    const char *name = cur >= 0 ? menuPresetName(cur) : presetName;
    frame.setFont(&fonts::FreeSansBold12pt7b);
    if (frame.textWidth(name) > 150) frame.setFont(&fonts::FreeSansBold9pt7b);
    int icon = cur >= 0 ? menuPresetIcon(cur) : soundIconFor((int)params[P_PICON], (int)params[P_WAVE]);
    if (icon > 0) drawSoundIcon(icon, CX - 11, T + 46, C_ACCENT, C_PANEL);
    frame.setTextColor(C_TEXT);
    frame.drawString(name, CX, T + 88);
    frame.setFont(&fonts::Font0);
    frame.setTextColor(C_MUTED);
    frame.drawString("turn: preset   press: done", CX, T + 140);
  }

  drawSass();  // the Turemin's comment (persona.ino)

  // Volume overlay after turning the encoder in the normal view
  if (millis() < volumeShownUntil) {
    frame.fillRoundRect(CX - 60, pg.noteY - 28, 120, 66, 12, C_PANEL);
    frame.drawRoundRect(CX - 60, pg.noteY - 28, 120, 66, 12, C_ACCENT);
    frame.setTextDatum(textdatum_t::middle_center);
    frame.setFont(&fonts::Font0);
    frame.setTextColor(C_MUTED);
    frame.drawString("VOLUME", CX, pg.noteY - 14);
    frame.setFont(&fonts::FreeSansBold18pt7b);
    frame.setTextColor(C_TEXT);
    snprintf(line, sizeof(line), "%d%%", (int)roundf(params[P_VOL] * 100));
    frame.drawString(line, CX, pg.noteY + 14);
  }
  frame.setTextDatum(textdatum_t::top_left);
}

// ---------- tutorial (logic in tutorial.ino) ----------
// One step per page: what to do, a live picture of the hands so the player sees it working, how far
// the task is, and where in the tour we are. Texts in lang_texts.h (tx() picks the language).
static void tutList(int y0, int rows, int count, int sel, const char *(*label)(int), int cx, int maxW) {
  int first = constrain(sel - rows / 2, 0, max(0, count - rows));
  frame.setFont(&fonts::Font2);
  for (int r = 0; r < rows && first + r < count; r++) {
    int i = first + r, y = y0 + r * 18;
    bool on = i == sel;
    if (on) frame.fillRoundRect(cx - maxW / 2, y - 1, maxW, 17, 4, C_PANEL);
    if (on) frame.drawRoundRect(cx - maxW / 2, y - 1, maxW, 17, 4, C_ACCENT);
    drawTx(label(i), cx, y, true, on ? C_TEXT : C_MUTED);
  }
}
static const char *tutLangLabel(int i) { return LANG_NAMES[i]; }
static const char *tutGenLabel(int i) { return tx(TX_GEN[i]); }
static const char *tutMusicLabel(int i) { return tx(TX_MUSIC[i]); }
static const char *tutJobLabel(int i) { return tx(TX_JOB[i]); }

// The row of the four knobs (play view, tutorial): page name above, per knob what it turns; green frame = its press
// switches something that is on
void drawKnobRowAt(int y, int x0, int x1) {
  {
    const int KP[4] = {P_K1TGT, P_K2TGT, P_K3TGT, P_K4TGT}, KB[4] = {P_K1BTN, P_K2BTN, P_K3BTN, P_K4BTN};
    frame.setFont(&fonts::Font0);
    frame.setTextDatum(textdatum_t::top_center);
    bool lastOn = false;
    int page = constrain((int)params[P_KPAGE], 0, KNOB_PAGE_COUNT - 1);
    frame.setTextColor(C_ACCENT);  // the page above the names (hold a knob: next page)
    frame.drawString(KNOB_PAGES[page], (x0 + x1) / 2, y - 11);
    for (int i = 0; i < 4; i++) {
      int t = constrain((int)params[KP[i]], 0, MOD_TARGET_LAST);
      bool hot = knobTurnedAt[i] && millis() - knobTurnedAt[i] < 1500;
      int cx = x0 + (x1 - x0) * (2 * i + 1) / 8;
      int ap = page ? -1 : actionParam((int)params[KB[i]]);
      bool on = ap >= 0 && params[ap] > 0.5f;  // FX page: the press switches something that is on: green frame
      const char *name = page ? knobParamShort(knobPageParam(page, i)) : t ? KNOB_SHORT[t] : "-";
      if (on) {
        int w = frame.textWidth(name) + 8;
        frame.drawRoundRect(cx - w / 2, y - 3, w, 13, 4, C_OK);
      }
      frame.setTextColor(on ? C_OK : hot ? C_TEXT : C_MUTED);
      if (hot && on) frame.setTextColor(C_TEXT);
      frame.drawString(name, cx, y);
      if (i && !on && !lastOn) frame.drawFastVLine(x0 + (x1 - x0) * i / 4, y, 8, C_LINE);  // not into a frame
      lastOn = on;
    }
    frame.setTextDatum(textdatum_t::top_left);
  }
}

// After a finished tour: the logo, blinking, and "Welcome, <name>. Now have fun!"
void drawTutWelcome() {
  uint32_t left = tutWelcomeUntil - millis();
  float open = (left / 700) % 6 == 0 ? 0.15f : 1.0f;  // a wink now and then
  drawBootLogo(open);
  char line[80];
  snprintf(line, sizeof(line), tx(TX_WELCOME_END), userName());
  frame.setFont(&fonts::FreeSansBold9pt7b);
  frame.setTextDatum(textdatum_t::middle_center);
  drawWrapTx(line, frame.width() / 2, frame.height() - 46, frame.width() - 24, true, 0xFAC3, 20);
  frame.setTextDatum(textdatum_t::top_left);
}

// The front row as seen from above (volume wheel on the left side, 4 small knobs, the big menu knob on the right): the knob
// meant by the footer blinks orange, knob 1 is amber with "back" under it (2026-11-15: "press the knob" - which one?).
// hot: bits 0-3 small knobs, 4 menu knob, 5 volume wheel. Case X -108..108 mm, knobs at -46.5/-15.5/15.5/46.5, menu +74.
void drawKnobMap(int x, int y, int w, uint8_t hot, bool back) {
  const float KX[5] = {-46.5f, -15.5f, 15.5f, 46.5f, 74.0f};
  int h = 16;
  bool blink = (millis() / 500) % 2;
  frame.drawRoundRect(x, y - h / 2, w, h, 4, C_LINE);
  for (int i = 0; i < 5; i++) {
    int kx = x + (int)((KX[i] + 108.0f) / 216.0f * w), r = i == 4 ? 5 : 3;
    bool on = hot & (1 << i), isBack = back && i == 0;
    if (on) {
      frame.fillCircle(kx, y, r, blink ? C_ACCENT : blend565(C_BG, C_ACCENT, 140));
      if (blink) frame.drawCircle(kx, y, r + 3, C_ACCENT);
    } else if (isBack) frame.fillCircle(kx, y, r, C_AMBER);
    else frame.drawCircle(kx, y, r, C_MUTED);
  }
  uint16_t wc = (hot & 32) ? (blink ? C_ACCENT : blend565(C_BG, C_ACCENT, 140)) : C_MUTED;  // the wheel sticks out on the left
  frame.fillRect(x - 3, y - 5, 3, 10, wc);
  if (back) {
    int kx = x + (int)((KX[0] + 108.0f) / 216.0f * w);
    frame.setFont(&fonts::Font0);
    frame.fillTriangle(kx - 9, y, kx - 5, y - 3, kx - 5, y + 3, C_AMBER);
    drawTx(tx(TX_BACK), kx, y + h / 2 + 2, true, C_AMBER);
  }
}

void drawTutorial() {
  int st = constrain((int)tutStep, 0, TUT2_END - 1);
  bool t2 = st >= TUT_STEPS;                       // tour 2 "More tricks"
  int first = t2 ? TUT_STEPS : 0, count = t2 ? TUT2_END - TUT_STEPS : TUT_STEPS;
  // landscape 320 x 240 (2.8")
  const bool L = frame.width() > frame.height();
  const int cx = frame.width() / 2, sl = L ? 12 : SAFE_L, sr = L ? frame.width() - 12 : SAFE_R;
  const int G_T = L ? 128 : 152, G_B = L ? 184 : 226, MID = (G_T + G_B) / 2 + 1;
  const int PROG_Y = L ? 194 : 232, DOTS_Y = L ? 206 : 246;
  bool pitchRight = params[P_SWAPSENS] > 0.5f;
  bool lesson = (st >= TUT_HAND && st <= TUT_DRUMS) || (st >= TUT2_HOLD && st <= TUT2_LOOP);
  frame.fillScreen(C_BG);
  char line[200];

  frame.setTextDatum(textdatum_t::top_center);
  frame.setFont(&fonts::Font0);
  frame.setTextColor(C_ACCENT);
  snprintf(line, sizeof(line), t2 ? "MORE TRICKS  %d / %d" : "TUTORIAL  %d / %d", st - first + 1, count);
  frame.drawString(line, cx, 12);
  frame.setFont(&fonts::FreeSansBold12pt7b);
  drawTx(tx(TX_TUT_TITLE[st]), cx, 26, true, C_TEXT);
  frame.drawFastHLine(sl, 54, sr - sl, C_LINE);

  // Text, wrapped to the safe width: %s = the sensor's side, or the nickname
  bool sideFirst = st == TUT_HAND || st == TUT_HUMAN;  // the pitch sensor; TUT_MOD: the other one
  const char *side = tx(sideFirst == pitchRight ? TX_SIDE_RIGHT : TX_SIDE_LEFT);
  bool wheel = st == TUT_VOLUME && params[P_VOLWHEEL] > 0.5f;  // board V2: the volume wheel, not the menu knob
  if (st == TUT_KNOBS)  // one task at a time: first turn (with a count), then hold for the next page
    snprintf(line, sizeof(line), tx(tutProgress < 0.5f ? TX_KNOBS_TURN : TX_KNOBS_HOLD), min(8, (int)(tutProgress * 16.0f + 0.01f)));
  else
    snprintf(line, sizeof(line), tx(wheel ? TX_VOL_WHEEL : TX_TUT_TEXT[st]), st == TUT_GEN || st == TUT_JOB || st == TUT_MUSIC ? userName() : side);
  frame.setFont(&fonts::Font2);
  int textEnd = drawWrapTx(line, cx, 62, sr - sl, true, C_TEXT, 17);

  // A reply to a choice (generation, job, the fake language, the scan): big in the middle
  if (tutReplyAt) {
    frame.setFont(&fonts::FreeSansBold9pt7b);
    int top = max(textEnd + 8, L ? 104 : 120);
    drawWrapTx(tutReply ? tutReply : "", cx, top, sr - sl - 8, true, st == TUT_LANG ? C_AMBER : C_ACCENT, 21);
  } else if (st == TUT_LANG) {
    tutList(max(textEnd + 6, 92), 4, 4, tutChoice, tutLangLabel, cx, 150);
  } else if (st == TUT_MUSIC) {
    tutList(max(textEnd + 10, 100), 2, 2, tutChoice, tutMusicLabel, cx, 190);
  } else if (st == TUT_GEN) {
    tutList(max(textEnd + 6, 100), 5, 6, tutChoice, tutGenLabel, cx, 170);
  } else if (st == TUT_JOB) {
    frame.setFont(&fonts::Font0);
    drawTx(tx(TX_JOB_GROUP[tutChoice < JOB_SERIOUS ? 0 : 1]), cx, max(textEnd + 2, 82), true, C_AMBER);
    tutList(max(textEnd + 14, 96), 5, 9, tutChoice, tutJobLabel, cx, 170);
  } else if (st == TUT_NICK) {  // the name so far, and the letter wheel
    frame.setFont(&fonts::FreeSansBold12pt7b);
    bool blink = (millis() / 450) % 2;
    snprintf(line, sizeof(line), "%s%s", userNick, blink && strlen(userNick) < 10 ? "_" : " ");
    drawTx(line, cx, textEnd + 6, true, C_ACCENT);
    int wy = textEnd + 50;
    for (int d = -3; d <= 3; d++) {
      int i = ((tutChoice + d) % (NICK_N) + NICK_N) % NICK_N;
      char c[4];
      if (i == NICK_DEL) strcpy(c, "<");
      else if (i == NICK_OK) strcpy(c, "OK");
      else { c[0] = NICK_WHEEL[i]; c[1] = 0; }
      frame.setFont(d ? &fonts::FreeSansBold9pt7b : &fonts::FreeSansBold18pt7b);
      uint16_t col = d ? blend565(C_BG, C_MUTED, 255 - abs(d) * 60) : i == NICK_OK ? C_OK : C_TEXT;
      frame.setTextColor(col);
      frame.setTextDatum(textdatum_t::middle_center);
      frame.drawString(c, cx + d * 36, wy);
    }
    frame.drawRoundRect(cx - 20, wy - 20, 40, 40, 6, C_ACCENT);
  } else if (st == TUT_MENU) {  // the menu's sections as a row of icons, the chosen one with what is in it
    int y = max(textEnd + 8, L ? 100 : 124), n = 7, step = (sr - sl) / n;
    for (int i = 0; i < n; i++) {
      int x = sl + step * i + step / 2;
      if (i == tutChoice) frame.fillRoundRect(x - 16, y - 4, 32, 30, 6, C_PANEL);
      drawIcon(sectionIcon(i), x - 11, y, i == tutChoice ? C_ACCENT : C_MUTED);
    }
    frame.setFont(&fonts::FreeSansBold9pt7b);
    drawTx(sectionLabel(tutChoice), cx, y + 32, true, C_TEXT);
    frame.setFont(&fonts::Font2);
    drawWrapTx(tx(TX_MENU_SEC[constrain(tutChoice, 0, 6)]), cx, y + 54, sr - sl, true, C_ACCENT, 17);
  } else if (st == TUT_HUMAN) {  // the scan: lines appear while the hand stays
    frame.setFont(&fonts::Font0);
    int lines = (int)(tutScan * 6.99f);
    for (int i = 0; i < lines && i < 6; i++)
      drawTx(tx(TX_SCAN[i]), cx, textEnd + 4 + i * 11, true, i == 5 ? C_OK : C_MUTED);
    if (tutScan > 0 && tutScan < 1) {  // a scan line sweeping over the hand bar
      int gx = pitchRight ? frame.width() - 44 : 32, yy = G_B - (int)((G_B - G_T) * fmodf(millis() / 600.0f, 1.0f));
      frame.drawFastHLine(gx - 14, yy, 40, C_OK);
    }
  }

  // Live picture: the hands on their sides, and in the middle what the step is about
  int gxP = pitchRight ? frame.width() - 44 : 32, gxM = pitchRight ? 32 : frame.width() - 44;
  bool hand = handPresent, mod = oscS2Hand && params[P_S2ON] > 0.5f;
  bool showPitch = (lesson && st != TUT_VOLUME && st != TUT_KNOBS) || st == TUT_HUMAN, showMod = st == TUT_MOD || st == TUT2_WHAMMY;
  if (showPitch) vgaugeSpan(gxP, G_T, G_B, constrain((float)handT, 0.0f, 1.0f), hand, C_ACCENT, 0x9FFD);
  if (showMod) vgaugeSpan(gxM, G_T, G_B, constrain((float)s2Dist, 0.0f, 1.0f), mod, C_AMBER, C_ACCENT);
  if ((st == TUT_HAND || (st == TUT_HUMAN && !tutReplyAt)) && !hand) {  // arrow to the sensor to use
    int ax = pitchRight ? cx + 30 : cx - 30, d = pitchRight ? 1 : -1;
    frame.fillRect(min(ax, ax - d * 40), MID - 4, 40, 8, C_ACCENT);
    frame.fillTriangle(ax, MID - 16, ax, MID + 16, ax + d * 20, MID, C_ACCENT);
  }
  if ((st == TUT_MOD || st == TUT2_WHAMMY) && !mod) {
    int ax = pitchRight ? cx - 30 : cx + 30, d = pitchRight ? -1 : 1;
    frame.fillRect(min(ax, ax - d * 40), MID - 4, 40, 8, C_AMBER);
    frame.fillTriangle(ax, MID - 16, ax, MID + 16, ax + d * 20, MID, C_AMBER);
  }
  frame.setTextDatum(textdatum_t::middle_center);
  if (tutDoneAt) {  // the task is done: something cheeky instead of "Nice!"
    const L3 *s = st == TUT_HAND ? &TX_SASS_HAND : st == TUT_PITCH ? &TX_SASS_PITCH : st == TUT_MOD ? &TX_SASS_MOD
                : st == TUT_VOLUME ? &TX_SASS_VOL : st == TUT_KNOBS ? &TX_SASS_KNOBS : st == TUT_SOUNDS ? &TX_SASS_SOUNDS[userJob >= JOB_SERIOUS ? 1 : 0]
                : st == TUT_SCALE ? &TX_SASS_SCALE : st == TUT_DRUMS ? &TX_SASS_DRUMS : &TX_NICE;
    snprintf(line, sizeof(line), tx(*s), userName());
    frame.setFont(&fonts::FreeSansBold9pt7b);
    drawWrapTx(line, cx, G_T - 4, sr - sl - 110, true, C_OK, 20);
  } else if ((st == TUT_HAND || st == TUT_PITCH || st == TUT_SCALE || st == TUT_DRUMS) && hand) {
    noteName((int)roundf(targetSemi), line, sizeof(line));
    frame.setFont(&fonts::FreeSansBold18pt7b);
    frame.setTextColor(C_TEXT);
    frame.drawString(line, cx, st == TUT_DRUMS ? MID - 10 : MID);
  } else if (st == TUT_MOD && mod) {
    frame.setFont(&fonts::FreeSansBold12pt7b);
    frame.setTextColor(C_AMBER);
    snprintf(line, sizeof(line), "Filter %d%%", (int)roundf((1.0f - s2Dist) * 100));
    frame.drawString(line, cx, MID);
  } else if (st == TUT_VOLUME) {
    frame.setFont(&fonts::FreeSansBold18pt7b);
    frame.setTextColor(C_TEXT);
    snprintf(line, sizeof(line), "%d%%", (int)roundf(params[P_VOL] * 100));
    frame.drawString(line, cx, MID);
    if (wheel) {  // an arrow to the wheel on the left side, nudging outwards
      int nud = (int)(4 * sinf(millis() / 160.0f));
      int ax = 18 + nud;
      frame.fillTriangle(ax, MID, ax + 18, MID - 13, ax + 18, MID + 13, C_ACCENT);
      frame.fillRect(ax + 18, MID - 4, 34, 8, C_ACCENT);
      frame.setFont(&fonts::Font0);
      frame.setTextDatum(textdatum_t::top_left);
      drawTx(tx(TX_WHEEL_LABEL), 14, MID + 18, false, C_ACCENT);
      frame.setTextDatum(textdatum_t::middle_center);
    }
  } else if (st == TUT2_HOLD || st == TUT2_FREEZE || st == TUT2_LOOP) {  // the state the press switches
    bool on = st == TUT2_HOLD ? params[P_HOLD] > 0.5f : st == TUT2_FREEZE ? params[P_FXFRZ] > 0.5f : loopState != LOOP_EMPTY;
    int ls = loopState;
    const char *what = st == TUT2_HOLD ? (on ? "HOLD" : "") : st == TUT2_FREEZE ? (on ? "FROZEN" : "")
                     : ls == LOOP_ARMED ? "WAIT FOR 1" : ls == LOOP_REC ? "REC" : ls == LOOP_PLAY ? "LOOP" : ls == LOOP_DUB ? "OVERDUB" : "";
    if (*what) {
      frame.setFont(&fonts::FreeSansBold12pt7b);
      int w = frame.textWidth(what) + 24;
      uint16_t col = ls == LOOP_REC || ls == LOOP_DUB ? 0xF206 : st == TUT2_FREEZE ? 0x9EDF : C_OK;
      frame.fillRoundRect(cx - w / 2, MID - 15, w, 30, 15, col);
      frame.setTextColor(C_BG);
      frame.drawString(what, cx, MID);
    } else if (hand) {
      noteName((int)roundf(targetSemi), line, sizeof(line));
      frame.setFont(&fonts::FreeSansBold18pt7b);
      frame.setTextColor(C_TEXT);
      frame.drawString(line, cx, MID);
    }
  } else if (st == TUT2_WHAMMY && mod) {
    frame.setFont(&fonts::FreeSansBold12pt7b);
    frame.setTextColor(C_AMBER);
    snprintf(line, sizeof(line), "%+d st", (int)roundf(params[P_WHSHIFT] * params[P_WHPOS]));
    frame.drawString(line, cx, MID);
  } else if (st == TUT_KNOBS) {  // what the knobs turn, right above them, with arrows down to each
    int x0 = 16, x1 = frame.width() - 16, ky = MID + 8;
    for (int i = 0; i < 4; i++) {
      int kx = x0 + (x1 - x0) * (2 * i + 1) / 8;
      int bob = (int)(3 * sinf(millis() / 200.0f + i));
      frame.fillTriangle(kx - 7, ky - 18 + bob, kx + 7, ky - 18 + bob, kx, ky - 9 + bob, C_ACCENT);
    }
    drawKnobRowAt(ky, x0, x1);
    frame.setTextDatum(textdatum_t::middle_center);
  } else if (st == TUT_SOUNDS && !hand) {  // the sound with its icon
    frame.setFont(&fonts::FreeSansBold9pt7b);
    if (frame.textWidth(presetName) > frame.width() - 134) frame.setFont(&fonts::Font2);  // long names: clear of the hand bar
    int tw = frame.textWidth(presetName), x = cx - (tw + 28) / 2;
    drawSoundIcon(soundIconFor((int)params[P_PICON], (int)params[P_WAVE]), x, MID - 11, C_ACCENT, C_BG);
    frame.setTextColor(C_ACCENT);
    frame.setTextDatum(textdatum_t::middle_left);
    frame.drawString(presetName, x + 28, MID);
    frame.setTextDatum(textdatum_t::middle_center);
  } else if (st == TUT_PHONE) {  // the WiFi QR code (as in Device > Connect phone, page 1) on the left; on the right: join by
    // hand, the address when the app does not open by itself, and how to keep it as an app (2026-11-27)
    String q = "WIFI:T:WPA;S:" + qrEscape(apSsid) + ";P:" + qrEscape(apPass.c_str()) + ";;";
    int qy = max(textEnd + 10, 96);
    int sz = constrain(DOTS_Y - 22 - qy, 56, 84);  // never into the text above or the dots below
    int qx = sl + 8;
    frame.fillRoundRect(qx - 6, qy - 6, sz + 12, sz + 12, 6, 0xFFFF);
    frame.qrcode(q.c_str(), qx, qy, sz, qrVersionFor(q.length()));
    int tx0 = qx + sz + 16, ty = qy - 4;
    frame.setFont(&fonts::Font0);
    char l2[64];
    snprintf(l2, sizeof(l2), "%s: %s", tx(TX_PH_WIFI), apSsid);
    drawTx(l2, tx0, ty, false, C_TEXT);
    snprintf(l2, sizeof(l2), "%s: %s", tx(TX_PH_PASS), apPass.c_str());
    drawTx(l2, tx0, ty + 11, false, C_TEXT);
    drawTx(tx(TX_PH_APP), tx0, ty + 28, false, C_MUTED);
    snprintf(l2, sizeof(l2), "192.168.4.1 %s turemin.local", tx(TX_PH_OR));
    drawTx(l2, tx0, ty + 39, false, C_ACCENT);
    drawTx(tx(TX_PH_KEEP), tx0, ty + 56, false, C_MUTED);
    drawTx(tx(TX_PH_IOS), tx0, ty + 67, false, C_TEXT);
    drawTx(tx(TX_PH_ANDROID), tx0, ty + 78, false, C_TEXT);
    frame.setTextDatum(textdatum_t::middle_center);
  } else if (st == TUT_DONE) {  // the user guide as a QR code (turemin.com/guide = the PDF in the club, no login)
    const char *g = "https://turemin.com/guide";
    int qy = max(textEnd + 8, L ? 104 : 128);
    int sz = constrain(DOTS_Y - 34 - qy, 48, L ? 70 : 96);
    frame.fillRoundRect(cx - sz / 2 - 5, qy - 5, sz + 10, sz + 10, 5, 0xFFFF);
    frame.qrcode(g, cx - sz / 2, qy, sz, qrVersionFor(strlen(g)));
    frame.setFont(&fonts::Font0);
    frame.setTextColor(C_ACCENT);
    frame.setTextDatum(textdatum_t::middle_center);
    frame.drawString("User guide: turemin.com/guide", cx, qy + sz + 13);
  }
  if (st == TUT_SOUNDS && hand && !tutDoneAt) {  // the sound's name stays visible while it is played
    frame.setFont(&fonts::Font0);
    frame.setTextColor(C_ACCENT);
    int tw = frame.textWidth(presetName), x = cx - (tw + 26) / 2;
    drawSoundIcon(soundIconFor((int)params[P_PICON], (int)params[P_WAVE]), x, MID + 17, C_ACCENT, C_BG);
    frame.setTextDatum(textdatum_t::middle_left);
    frame.drawString(presetName, x + 26, MID + 28);
    frame.setTextDatum(textdatum_t::middle_center);
  }
  if (st == TUT_DRUMS && !tutDoneAt) {
    frame.setFont(&fonts::Font0);
    bool on = params[P_DRUMS] > 0.5f;
    bool filt = on && muxPresent;  // second line: what the other hand does (above the progress bar)
    drawTx(tx(on ? TX_DRUMS_ON : TX_PRESS_KNOB), cx, MID + (filt ? 13 : 20), true, on ? C_OK : C_MUTED);
    if (filt) drawTx(tx(pitchRight ? TX_DRUMS_FILT_L : TX_DRUMS_FILT_R), cx, MID + 24, true, C_ACCENT);
  }

  // How far the task is
  if (lesson || st == TUT_HUMAN) {
    frame.fillRoundRect(cx - 60, PROG_Y, 120, 4, 2, C_LINE);
    int w = (int)(120 * constrain(tutDoneAt || (st == TUT_HUMAN && tutReplyAt) ? 1.0f : (float)tutProgress, 0.0f, 1.0f));
    if (w > 0) frame.fillRoundRect(cx - 60, PROG_Y, w, 4, 2, C_OK);
  }
  // Where in the tour
  const int dcx = L ? 98 + (frame.width() - 106) / 2 : cx;  // landscape: over the footer, clear of the knob map
  for (int i = 0; i < count; i++) {
    int x = dcx + (i * 2 - (count - 1)) * 5;
    if (i == st - first) frame.fillCircle(x, DOTS_Y, 3, C_ACCENT);
    else if (i < st - first) frame.fillCircle(x, DOTS_Y, 2, C_MUTED);
    else frame.drawCircle(x, DOTS_Y, 2, C_LINE);
  }
  const L3 &f = st == TUT_LANG || st == TUT_GEN || st == TUT_JOB || st == TUT_MUSIC ? TX_F_CHOOSE : st == TUT_NICK ? TX_F_NICK
              : st == TUT_HUMAN ? TX_F_HUMAN : st == TUT_WELCOME ? TX_F_START : st == TUT_DONE ? TX_F_FINISH
              : st == TUT_SOUNDS ? TX_F_SOUND : st == TUT_DRUMS && params[P_DRUMS] < 0.5f ? TX_F_DRUMS
              : st == TUT_MENU ? TX_F_MENU : st == TUT_PHONE || st == TUT2_PEDALS || st == TUT2_GAMES ? TX_F_NEXT
              : st == TUT2_HOLD || st == TUT2_FREEZE || st == TUT2_LOOP ? TX_F_TRY : st == TUT2_DONE ? TX_F_FINISH
              : tutHint ? TX_F_STUCK : TX_F_SKIP;
  frame.setFont(&fonts::Font0);
  if (L) {  // landscape (2.8"): the knob map on the left, the footer beside it
    bool wheel2 = st == TUT_VOLUME && params[P_VOLWHEEL] > 0.5f;
    uint8_t hot = st == TUT_KNOBS ? 0x0F : wheel2 ? 0x20 : 0x10;
    drawKnobMap(12, frame.height() - 24, 76, hot, tutCanGoBack());
    drawTx(tx(f), 98 + (frame.width() - 106) / 2, frame.height() - 22, true, C_MUTED);
  } else drawTx(tx(f), cx, frame.height() - 22, true, C_MUTED);
  frame.setTextDatum(textdatum_t::top_left);
}

// A cheap fingerprint of everything shown: redraw quickly only when it changes
// Range calibration (calib.ino): what to do and the seconds left, over the normal view
void drawCalibOverlay() {
  int s = calSensor, left = calibSecondsLeft();
  if (s < 0) return;
  uint16_t col = s == 0 ? C_ACCENT : C_AMBER;
  int w = frame.width() - 24;
  frame.fillRoundRect(12, 70, w, 140, 12, C_PANEL);
  frame.drawRoundRect(12, 70, w, 140, 12, col);
  frame.setTextDatum(textdatum_t::middle_center);
  frame.setTextColor(col);
  frame.setFont(&fonts::FreeSansBold9pt7b);
  bool onLeft = (s == 0) != (params[P_SWAPSENS] > 0.5f);  // swapsens 1: pitch sensor on the right
  frame.drawString(onLeft ? (s == 0 ? "CALIBRATE SL (PITCH)" : "CALIBRATE SL (MOD)")
                        : (s == 0 ? "CALIBRATE SR (PITCH)" : "CALIBRATE SR (MOD)"), frame.width() / 2, 92);
  frame.setTextColor(C_TEXT);
  frame.setFont(&fonts::FreeSans9pt7b);
  frame.drawString("Move slowly from", frame.width() / 2, 122);
  frame.drawString("closest to farthest", frame.width() / 2, 142);
  frame.setFont(&fonts::FreeSansBold18pt7b);
  frame.drawString(String(left), frame.width() / 2, 184);
}

uint32_t displayState() {
  uint32_t h = handPresent ? 1 : 0;
  h = h * 31 + (uint32_t)(targetSemi * 50) + (keyHeld ? (uint32_t)((keyNote + keyBend) * 50) * 7 + 3 : 0);
  h = h * 31 + (uint32_t)(handT * 200);
  h = h * 31 + (duoPresent ? (uint32_t)(duoTarget * 50) + 1 : 0) + (duoOn() ? 3 : 0);  // duo chip
  for (int p : {P_S2START, P_S2START2, P_S2START3, P_S2TGT2, P_S2TGT3, P_NEAR, P_FAR, P_SWAPSENS}) h = h * 31 + (uint32_t)(params[p] * 100);
  h = h * 31 + (uint32_t)(oscS2 * 100) + (uint32_t)(s2Dist * 1000) * 3 + (oscS2Hand ? 7 : 0);
  h = h * 31 + (uint32_t)((s2HeldDist + 2) * 500) + (s2Pickup ? 11 : 0);
  for (int i = 0; i < 3; i++) h = h * 31 + (uint32_t)((modFrac[i] + 3) * 200);
  for (int p : {P_WAVE, P_BPM, P_HOLD, P_MUTE, P_ARP, P_MET, P_S2TGT, P_S2ON, P_FXLESLIE, P_LSPEED, P_LO, P_OCT,
                P_INV, P_LOCAL, P_MCLKOUT, P_S2INV})
    h = h * 31 + (uint32_t)(params[p] * 100);
  for (const char *c = presetName; *c; c++) h = h * 31 + *c;
  h = h * 31 + (soundEdited ? 1 : 0) + (int)jamPeers * 3 + (jamLocked ? 5 : 0) + (int)ajState * 7 + (bkIdx + 2) * 977;
  for (int p : {P_K1TGT, P_K2TGT, P_K3TGT, P_K4TGT, P_KPAGE}) h = h * 31 + (uint32_t)params[p];
  for (int p : {P_K1BTN, P_K2BTN, P_K3BTN, P_K4BTN}) {
    int ap = actionParam((int)params[p]);
    h = h * 31 + (ap >= 0 && params[ap] > 0.5f ? 1 : 0);
  }
  for (int i = 0; i < 4; i++) h = h * 31 + (knobTurnedAt[i] && millis() - knobTurnedAt[i] < 1500 ? 1 : 0);
  h = h * 31 + knobHw;
  {
    int fig = figureId();  // pictures (figures.ino): they follow the level, and some move on their own
    if (fig) h = h * 31 + (uint32_t)(visOutRms * 400) + (handPresent ? 7 : 0) + fig * 1013 +
                 (fig > 1 && (visOutRms > 0.002f || figureMoves(fig)) ? millis() / 40 : 0);
  }
  h = h * 31 + (millis() - lastBeatMs < 120 ? 1 : 0);
  h = h * 31 + (menuOpen ? 1 : 0) + (menuEdit ? 2 : 0) + menuSel * 4 + menuPresetSlot * 1000 + (qrPage + 1) * 100000 + (standbyOn ? millis() / 100 : 0) + (pedalView ? 3 + pedalSel * 17 + millis() / 150 : 0) + (nearbyPromptOn() ? 11 + millis() / 450 : 0) + (jamSetupOn() ? 13 + millis() / 200 : 0) + (sassOn() ? 17 : 0) + menuNewWave * 7 + (whatsNewOpen ? 23 + whatsNewScroll * 7 : 0) + newSeenMask + (padViewOpen ? 29 + (padHitRecent() ? millis() / 60 : 0) : 0) + (pairPinOn() ? 31 + (pairPinUntil - millis()) / 1000 : 0);
  h = h * 31 + menuLevel * 7 + (menuSub + 1) * 7919 + menuSection * 131 + menuScroll * 977 + (millis() < menuToastUntil ? 3 : 0) + (menuHelpText() ? 5 : 0) +
      (updProgress + 2) * 31 + (otaActive ? 17 : 0) + (updAvailableNow() ? 29 : 0);
  static char ust[96];
  if (updSnapshot(ust, sizeof(ust), nullptr, 0))
    for (const char *c = ust; *c; c++) h = h * 31 + *c;
  h = h * 31 + cpuLoadState * 7 + (cpuLoadState ? cpuLoadPct : 0);
  h = h * 31 + (presetBrowse ? 3 : 0) + (uint32_t)(currentPreset + 1) * 17;
  h = h * 31 + (uint32_t)(battPct + 1) + wifiIconState() * 7919;
  h = h * 31 + (millis() < volumeShownUntil ? 1 : 0) + (uint32_t)(params[P_VOL] * 100) * 2;
  h = h * 31 + (uint32_t)(calibSecondsLeft() + 1) + calSensor * 7;
  h = h * 31 + (tutStep + 1) * 7 + tutChoice * 101 + (tutDoneAt ? 3 : 0) + (uint32_t)(tutProgress * 50) * 13 + (tutHint ? 1 : 0);
  h = h * 31 + loopState * 5 + (loopMuted ? 3 : 0) + (uint32_t)(loopFrac * 60) * 11 + (loopState == LOOP_ARMED ? (millis() / 300) % 2 : 0);
  for (int p : {P_DRUMS, P_DRMODE, P_DRSTYLE, P_DRSEC, P_FXEQ, P_DRLEFT, P_THEME, P_PCURVE, P_PICON}) h = h * 31 + (uint32_t)(params[p] * 100);
  h = h * 31 + (uint32_t)(params[P_DRDENS] * 100) + drumSeq.section * 7 + drumSeq.endState * 13 + (drumSeq.beatStep + 4) / 4 * 17;
  h = h * 31 + (drumHandPresent ? 1 : 0) + (drumLastHit + 1) * 3 + (drumZone + 1) * 23 + (millis() - drumLastHitMs < 250 ? 5 : 0);
  for (int p : {P_SCALE, P_FXDRIVE, P_FXOCT, P_FXFILT, P_FLFO, P_FXCHOR, P_FXECHO, P_FXREV, P_DISPBRI})
    h = h * 31 + (uint32_t)(params[p] * 100);
  return h;
}

// ---------- start logo (logo_bitmap.h, made by tools/make_logo_assets.py) ----------
// Eye opening over time since the first chime note (notes at 0, 110, 220, 330 ms): the eyes close
// with the first note, stay shut, and pop open with the last one - like the CSS blink in the app.
float eyeOpen(uint32_t t) {
  auto lerp = [](float a, float b, float x) { return a + (b - a) * constrain(x, 0.0f, 1.0f); };
  if (t < 110) return lerp(1.0f, 0.08f, t / 110.0f);
  if (t < 300) return 0.08f;
  if (t < 400) return lerp(0.08f, 1.12f, (t - 300) / 100.0f);
  return lerp(1.12f, 1.0f, (t - 400) / 90.0f);
}

// The logo is stored run-length coded (logo_bitmap.h, 6 KB instead of 47 KB of pixels, #28): unpacked once into PSRAM
const uint16_t *logoPixels() {
  static uint16_t *px = nullptr;
  if (px) return px;
  px = (uint16_t *)ps_malloc(LOGO_W * LOGO_H * sizeof(uint16_t));
  if (!px) return nullptr;
  int o = 0;
  for (size_t i = 0; i + 1 < sizeof(LOGO_RLE); i += 2) {
    uint16_t l = LOGO_RLE[i + 1], c = (uint16_t)(((l >> 1) << 11) | (l << 5) | (l >> 1));
    for (int k = 0; k < LOGO_RLE[i] && o < LOGO_W * LOGO_H; k++) px[o++] = c;
  }
  while (o < LOGO_W * LOGO_H) px[o++] = 0;
  return px;
}

void drawBootLogo(float open) {
  frame.fillScreen(TFT_BLACK);
  int x0 = (frame.width() - LOGO_W) / 2, y0 = (frame.height() - LOGO_H) / 2;
  if (const uint16_t *px = logoPixels()) frame.pushImage(x0, y0, LOGO_W, LOGO_H, (const lgfx::rgb565_t *)px);
  int ry = max(1, (int)roundf(LOGO_EYE_R * open));
  const uint16_t EYE = 0xFAC3;  // orange (#FF5A1F, the accent of the "TU//REMIN" logo)
  frame.fillEllipse(x0 + LOGO_EYE_LX, y0 + LOGO_EYE_LY, LOGO_EYE_R, ry, EYE);
  frame.fillEllipse(x0 + LOGO_EYE_RX, y0 + LOGO_EYE_RY, LOGO_EYE_R, ry, EYE);
}

// Shown from the start of the boot until 1.6 s after the chime started (8 s at most)
void showBootLogo() {
  uint32_t start = millis();
  tft.setBrightness((uint8_t)(params[P_DISPBRI] * 255));
  while (true) {
    uint32_t w = welcomeStartMs;
    uint32_t t = w ? millis() - w : 0;
    drawBootLogo(w ? eyeOpen(t) : 1.0f);
    frame.pushSprite(0, 0);
    bootLogoShown = true;
    if ((w && t > 1600) || millis() - start > 8000) return;
    vTaskDelay(pdMS_TO_TICKS(w && t < 600 ? 15 : 40));  // smooth during the blink
  }
}

void displayTask(void *) {
  // 2.8" ILI9341 only (2026-11-24, the 1.69" ST7789 is gone: on a reset setting it drove the 2.8" with the wrong
  // driver = white screen)
  const bool big = true;
  if (!tft.init()) {
    Serial.println("Display init FAILED");
    bootLogoShown = true;  // do not hold back the chime
    vTaskDelete(nullptr);
  }
  frame.setPsram(true);
  frame.setColorDepth(16);
  tft.setRotation(1);  // 320 x 240 landscape
  tft.fillScreen(TFT_BLACK);
  if (!frame.createSprite(320, 240)) {  // every page in landscape
    Serial.println("Display sprite alloc FAILED");
    bootLogoShown = true;
    vTaskDelete(nullptr);
  }
  Serial.println("Display ready");
  if (params[P_DISP] > 0.5f) showBootLogo();
  else bootLogoShown = true;
  uint32_t lastState = 0, lastDraw = 0;
  float lastBri = -1;
  while (true) {
    float bri = params[P_DISP] > 0.5f ? params[P_DISPBRI] : 0.0f;
    if (standbyOn && bri > 0.1f) bri = 0.1f;  // asleep: 10 % (standby.ino)
    if (bri != lastBri) {
      lastBri = bri;
      tft.setBrightness((uint8_t)(bri * 255));
    }
    uint32_t state = displayState();
    uint32_t period = bri > 0 ? visFramePeriod() : 0;  // moving visuals: redraw on a clock (visual.ino)
    visMode = period > 0 && !visNoCapture ? visWantMode() : 0;
    if (!displayFreeze && bri > 0 &&
        (gameId || webCompanionOn() || a1Attract || state != lastState || millis() - lastDraw > 250 || (period && millis() - lastDraw >= period))) {
      lastState = state;
      lastDraw = millis();
      applyTheme();
      pg = GEO_LANDSCAPE;
      if (otaActive) drawUpdatingL();
      else if (standbyOn) drawStandby();
      else if (whatsNewOpen) drawWhatsNew();  // after an update (whatsnew.ino)
      else if (padViewOpen) drawPadView();    // game controller map (padview.ino)
      else if (pedalView && big) drawPedals();
      else if (jamSetupOn() && !menuOpen) drawJamSetup();  // jam_setup.ino
      else if (nearbyPromptOn() && !menuOpen) drawNearby();
      else if (tutStep >= 0) drawTutorial();  // both formats
      else if (tutWelcomeUntil && (int32_t)(tutWelcomeUntil - millis()) > 0 && !menuOpen) drawTutWelcome();
      else if (qrPage >= 0) drawQrL();
      else if (gameId) drawGame();
      else if (webCompanionOn()) drawWebCompanion();  // the browser games' second screen (games_web.ino)
      else if (a1Attract && !menuOpen) drawAlles1Attract();  // Alles1: nobody plays (party_display.ino)
      else if (menuOpen) drawMenuL();
      else drawFrame();
      if (calSensor >= 0 && qrPage < 0 && !menuOpen && !otaActive && tutStep < 0) drawCalibOverlay();
      if (!otaActive) drawToast();
      if (pairPinOn()) drawPairPin();  // pairing code over everything (pair.ino)
      frame.pushSprite(0, 0);
      screenSnapTake();  // phone remote: a whole frame for /screen.bmp
    }
    uint32_t wait = 50;
    // games: as fast as core 0 allows. Since echo/reverb run on core 0 too (fxtail, ~30 %), 8 ms between frames left the
    // idle task no time with a busy game (Portal Runner) and the task watchdog restarted the board: 16 ms keep ~25 fps
    if (gameId) wait = 16;
    else if (period) {
      uint32_t since = millis() - lastDraw;
      wait = since >= period ? 8 : max(8UL, min(50UL, (unsigned long)(period - since)));  // >= 8 ms: core 0 needs air
    }
    vTaskDelay(pdMS_TO_TICKS(wait));
  }
}

// "shot" (USB only): the sprite as "SHOT <w> <h>", lines "SH <count>:<rgb565 hex> ...", "SHOT end".
// Diagnostics for screenshots of the display UI (tools/display_shot.py makes a PNG).
// The display as a BMP for the phone remote (app tab "Remote", GET /screen.bmp): 16-bit RGB565 straight from the sprite
// in PSRAM (stored byte-swapped for the panel), streamed in pieces, top-down. A frame drawn meanwhile may tear; fine.
// While the remote asked within the last 3 s, the display task copies every finished frame (154 KB, PSRAM to PSRAM)
// here; the request reads the copy, so the phone never gets a half-drawn picture.
static uint16_t *screenSnap = nullptr;
static volatile uint32_t screenAskedMs = 0;
static volatile bool screenSnapOk = false;
void screenSnapTake() {
  if (!screenAskedMs || millis() - screenAskedMs > 3000) return;
  size_t bytes = (size_t)frame.width() * frame.height() * 2;
  if (!screenSnap) screenSnap = (uint16_t *)ps_malloc(320 * 280 * 2);  // the larger of both displays
  if (!screenSnap || !frame.getBuffer()) return;
  memcpy(screenSnap, frame.getBuffer(), bytes);
  screenSnapOk = true;
}

void sendScreenBmp(AsyncWebServerRequest *request) {
  screenAskedMs = millis() | 1;
  const int w = frame.width(), h = frame.height();
  const size_t HDR = 14 + 40 + 12, total = HDR + (size_t)w * h * 2;
  AsyncWebServerResponse *res = request->beginResponse("image/bmp", total, [w, h, HDR, total](uint8_t *buf, size_t maxLen, size_t index) -> size_t {
    uint8_t hdr[HDR];
    if (index < HDR) {
      memset(hdr, 0, HDR);
      auto put32 = [&](int o, uint32_t v) { for (int i = 0; i < 4; i++) hdr[o + i] = v >> (8 * i); };
      hdr[0] = 'B'; hdr[1] = 'M';
      put32(2, total); put32(10, HDR); put32(14, 40); put32(18, w); put32(22, (uint32_t)(-h));  // negative = top-down
      hdr[26] = 1; hdr[28] = 16; put32(30, 3);  // planes, bits, BI_BITFIELDS
      put32(34, w * h * 2); put32(54, 0xF800); put32(58, 0x07E0); put32(62, 0x001F);
      size_t n = min(maxLen, HDR - index);
      memcpy(buf, hdr + index, n);
      return n;
    }
    const uint16_t *px = screenSnapOk ? screenSnap : (const uint16_t *)frame.getBuffer();  // first request: no copy yet
    if (!px) return 0;
    size_t off = index - HDR, n = min(maxLen, total - index);  // byte-wise: the server may offer an odd number of bytes
    for (size_t i = 0; i < n; i++) {
      uint16_t c = px[(off + i) >> 1];  // sprite: high byte first, BMP: low byte first
      buf[i] = ((off + i) & 1) ? (c & 0xFF) : (c >> 8);
    }
    return n;
  });
  res->addHeader("Cache-Control", "no-store");
  request->send(res);
}

void displayShot() {
  displayFreeze = true;
  serialBusy = true;  // no other lines in between (synth_wifi.ino emit)
  delay(150);  // let a frame in progress finish
  int w = frame.width(), h = frame.height();
  Serial.printf("SHOT %d %d\n", w, h);
  // each line goes out in one write, so lines of other tasks cannot land inside it
  char line[400];
  int len = snprintf(line, sizeof(line), "SH");
  uint16_t run = 0;
  uint32_t cnt = 0;
  auto flushRun = [&]() {
    len += snprintf(line + len, sizeof(line) - len, " %lu:%04X", (unsigned long)cnt, run);
    if (len > 300) {
      line[len++] = '\n';
      Serial.write((const uint8_t *)line, len);
      len = snprintf(line, sizeof(line), "SH");
    }
  };
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      uint16_t c = frame.readPixel(x, y);
      if (cnt && c == run) {
        cnt++;
        continue;
      }
      if (cnt) flushRun();
      run = c;
      cnt = 1;
    }
  }
  flushRun();
  line[len++] = '\n';
  Serial.write((const uint8_t *)line, len);
  Serial.println("SHOT end");
  serialBusy = false;
  displayFreeze = false;
}

// "demo <note> <hand 0..1> <mod 0..1|-> [ms] [kept 0..1]" (USB only): hands for screenshots, sensors paused
void displayDemo(char *args) {
  char *a = args ? strtok(args, " \t") : nullptr, *b = strtok(nullptr, " \t"), *c = strtok(nullptr, " \t"),
       *d = strtok(nullptr, " \t");
  if (!a || !b) {
    emit("ERR usage: demo <note> <hand 0..1> <mod 0..1|-> [ms]");
    return;
  }
  demoUntil = millis() + (d ? atoi(d) : 8000);
  targetSemi = atof(a);
  handT = constrain(atof(b), 0.0f, 1.0f);
  handPresent = true;
  pitchPos = params[P_INV] > 0.5f ? handT : 1.0f - handT;  // LED / particle colour
  bool mod = c && strcmp(c, "-");
  oscS2Hand = mod;
  oscS2 = mod ? constrain(atof(c), 0.0f, 1.0f) : 0;
  s2Dist = params[P_S2INV] > 0.5f ? oscS2 : 1.0f - oscS2;
  // optional 5th value: a kept mod position (hand height 0..1) -> pickup view
  char *e = strtok(nullptr, " \t");
  s2HeldDist = e ? constrain(atof(e), 0.0f, 1.0f) : -1;
  s2Pickup = e && mod;
  static const int TG[3] = {P_S2TGT, P_S2TGT2, P_S2TGT3}, ZS[3] = {P_S2START, P_S2START2, P_S2START3};
  for (int i = 0; i < 3; i++)
    modFrac[i] = params[TG[i]] < 0.5f ? -1 : (oscS2 < params[ZS[i]] ? -2 : (oscS2 - params[ZS[i]]) / (1 - params[ZS[i]]));
  emit("OK demo");
}

void startDisplay() {
  visAlloc();  // buffers for the visuals (visual.ino)
  xTaskCreatePinnedToCore(displayTask, "display", 4608,  // +512: the share QR (version 11-17) takes up to ~800 B
                          nullptr, 1, nullptr, 0);
}
