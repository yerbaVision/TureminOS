// Highscore entry (hiscore.ino). In a header because the Arduino auto-prototypes need the type early.
#pragma once
#include <stdint.h>

struct HsEntry {
  char name[4];   // three letters + 0
  int32_t score;  // points, metres, ms or seconds (see HS_LOWER in hiscore.ino)
};
