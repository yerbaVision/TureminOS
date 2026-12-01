// Instrument voice state. Kept in a header so the Arduino build's
// auto-generated function prototypes can see the type.
#pragma once
#include <stdint.h>

enum { I_GUITAR = 5, I_BELL = 6, I_EPIANO = 7, I_MARIMBA = 8, I_BASS = 9, I_XYLO = 24, I_KALIMBA = 27 };  // appended waves
const int NUM_VOICES = 4;
const int KS_MAX = 2048;  // Karplus-Strong line, enough down to ~22 Hz

struct Voice {
  bool active;
  int type;
  float semi, dt;
  float amp, ampDecay;  // amplitude envelope
  float mod, modDecay;  // FM index / upper partials envelope
  float ph[3];
  uint32_t life;        // samples until the voice is freed
  float *ks;            // Karplus-Strong delay line
  int ksW;
  float ksD, ksPrev, ksLoss;
  float fLow, fBand;    // bass: per-voice resonant lowpass state; xylophone, kalimba: click level / noise state
  bool dry;             // bypasses all effects (startup chime)
  float last;           // last output sample
  float tail;           // declick: level of a stolen note, fades out in ~4 ms
};
