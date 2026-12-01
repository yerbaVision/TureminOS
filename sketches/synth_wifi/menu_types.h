// Menu types (encoder.ino). In a header so the Arduino auto-prototypes, which are placed
// above the .ino code, already know them (same reason as voice.h).
#pragma once
#include <stdint.h>
enum MenuType : uint8_t { M_PRESET, M_LIST, M_PCT, M_NUM, M_MS, M_NOTE, M_RANGE, M_TOGGLE, M_ACTION, M_BACK, M_DB, M_HZ, M_SUB, M_NEWSND, M_HUE, M_SAVE };
enum MenuAction { A_CLASSIC, A_CAL_L, A_CAL_R, A_QR, A_UPDATE, A_ABOUT, A_FX_OFF, A_DRFILL, A_DICE, A_DICE_PAT, A_LOOP_REC, A_LOOP_STOP, A_LOOP_CLEAR, A_TUTORIAL, A_PONG, A_FLAPPY, A_DUEL, A_SKI, A_ROCKET, A_BANDITOS, A_BEER, A_TICK, A_TOUCH, A_FORM, A_A1_ENTER, A_A1_EXIT, A_RUNNER, A_POLICE, A_DISCO, A_DIVA, A_MANDALA, A_SCANNER, A_SOON, A_SHARE, A_PEDALS, A_PACKS, A_TOUR2, A_JAMSETUP, A_PADVIEW, A_BKSURP, A_PAIRFORGET, A_RESETSET, A_FACTORY };
enum MenuLevel { L_ROOT, L_SECTION, L_UPDATE, L_ABOUT, L_CONFIRM };
struct MenuItem {
  const char *label;
  MenuType type;
  int param;   // parameter, the action for M_ACTION, or the submenu (SUBMENUS index) for M_SUB
  float step;  // per detent (value items)
};
struct MenuSection {
  const char *label;
  const MenuItem *items;
  int count;
};

// Play view geometry (display.ino drawFrame, visual.ino): 240 x 280 portrait on the 1.69", 320 x 240 landscape on
// the 2.8" (disp28). Here for the same reason as the menu types.
struct PlayGeo {
  int w, h, cx;          // screen size, centre x
  int gT, gB, gxL, gxR;  // hand gauges: top/bottom y, left x of the left and the right bar (12 wide)
  int noteY, tuneY, modY, chipY;
  int vx0, vx1, vy0, vy1;  // background visual area
  int safeL, safeR;        // header width (the 1.69" glass has round corners)
};
// A stomp box of the pedal board (pedals.ino): switch, colour, four values with labels
struct Pedal { const char *name; int sw; uint16_t col; int16_t p[4]; const char *lab[4]; };

// Auto jam (jam_auto.ino): one note of a phrase: start and length in 16ths from the start of the turn, MIDI note
struct AjEv { uint8_t step, len, note; };
const int AJ_MAX = 16;

// Own start melody (startmel.ino): one hit = 16th step, length in 16ths, up to three MIDI notes (0 = none)
struct StartEv { uint16_t step; uint8_t len; uint8_t n[3]; };
const int START_EV_MAX = 64;

// preset rescue (presets.ino "preset scan|rescue"): one preset name found in the raw FFat partition
struct RescueHit { char name[24]; uint32_t off; uint16_t count; uint8_t copies; };
