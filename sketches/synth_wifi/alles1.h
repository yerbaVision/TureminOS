// Public TureminOS: the Alles1 party mode (a private event mode) is not part of this build. This header and
// party_off.ino keep the names the rest of the firmware uses; the mode is always off.
#pragma once
#include <stdint.h>

#define RGB565(r, g, b) (uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))

struct PortalSound {
  const char *name, *text;
};

struct Portal {
  const char *name;
  uint16_t bg, panel, line, text, muted, accent, amber;
  float ringA[3], ringB[3];
  PortalSound sounds[4];
};

const int PORTAL_COUNT = 1;
static const Portal PORTALS[PORTAL_COUNT] = {
  {"-", RGB565(0, 0, 0), RGB565(0x1C, 0x1C, 0x1C), RGB565(0x33, 0x33, 0x33), RGB565(0xF0, 0xF0, 0xF0),
   RGB565(0x88, 0x88, 0x88), RGB565(0xFF, 0x7A, 0x3D), RGB565(0xFF, 0xB0, 0x3D), {1, 0.5f, 0.2f}, {0.2f, 0.5f, 1},
   {{"-", ""}, {"-", ""}, {"-", ""}, {"-", ""}}},
};

extern volatile bool a1Attract;  // defined in party_off.ino (display.ino reads it, and comes earlier)
