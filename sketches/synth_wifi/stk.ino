// Physical-model instruments from the Synthesis ToolKit (STK) by Perry R. Cook and
// Gary P. Scavone, Arduino port by Phil Schatzmann (Arduino-STK, MIT-style license).
// Library copied to .arduino/libraries/Arduino-STK (not in the Arduino registry).
//
// wave 10..19. One monophonic STK instrument at a time, created/deleted in the audio
// task when the wave changes. Interface uses plain types only (Arduino auto-prototypes).
#include "Stk.h"
#include "Flute.h"
#include "Clarinet.h"
#include "Saxofony.h"
#include "Bowed.h"
#include "Sitar.h"
#include "Mandolin.h"
#include "Rhodey.h"
#include "BeeThree.h"
#include "FMVoices.h"
#include "Moog.h"

const int STK_FIRST = 10;
const int STK_COUNT = 10;
const float STK_LOWEST_HZ = 25.0f;  // sizes the delay lines of the waveguide models

// Per-model tuning, measured on the board with sketches/stk_range (level and pitch
// over A2..A6):
//   lo/hi   range in which the model sounds right; notes outside are folded by octaves
//           (e.g. the flute overblows below A3, the choir jumps octaves outside A3..C6)
//   shift   semitones added to every note (Rhodey sounds an octave high)
//   gain    output gain at A4
//   tilt    extra gain factor per octave above A4 (Moog gets quiet upwards and clips low)
struct StkTune {
  int8_t lo, hi, shift;
  float gain, tilt;
};
const StkTune STK_TUNE[STK_COUNT] = {
  {57, 96, 0, 1.6f, 1.0f},     // 10 flute
  {45, 96, 0, 1.2f, 1.0f},     // 11 clarinet
  {45, 84, 0, 0.9f, 1.15f},    // 12 saxophone
  {45, 96, 0, 3.0f, 1.0f},     // 13 violin (bowed)
  {45, 93, 0, 5.0f, 1.4f},     // 14 sitar
  {45, 88, 0, 10.0f, 1.6f},    // 15 mandolin
  {33, 96, -12, 2.0f, 1.0f},   // 16 rhodes
  {33, 96, 0, 2.0f, 1.0f},     // 17 hammond (BeeThree)
  {57, 84, 0, 1.8f, 1.0f},     // 18 choir (FMVoices)
  {33, 96, 0, 1.6f, 1.45f},    // 19 moog
};

stk::Instrmnt *stkInst = nullptr;
int stkType = -1;
bool stkSounding = false;
float stkGainNow = 1.0f;  // gain for the note currently playing
float stkHzNow = 0;       // last frequency handed to the model

void stkSetup() {
  stk::Stk::setSampleRate(SAMPLE_RATE);
  stk::StkLogLevel = stk::StkWarning;  // silence "Register file ..." info lines
}

bool stkIsWave(int wave) {
  return wave >= STK_FIRST && wave < STK_FIRST + STK_COUNT;
}

// Plucked/struck models get a new strike per note; the others glide continuously
bool stkIsPlucked(int wave) {
  return wave == 14 || wave == 15 || wave == 16;
}

// Switch to another model (or none with -1). Called from the audio task only.
void stkSelect(int wave) {
  if (wave == stkType) return;
  delete stkInst;
  stkInst = nullptr;
  stkSounding = false;
  stkType = wave;
  switch (wave) {
    case 10: stkInst = new stk::Flute(STK_LOWEST_HZ); break;
    case 11: stkInst = new stk::Clarinet(STK_LOWEST_HZ); break;
    case 12: stkInst = new stk::Saxofony(STK_LOWEST_HZ); break;
    case 13: stkInst = new stk::Bowed(STK_LOWEST_HZ); break;
    case 14: stkInst = new stk::Sitar(STK_LOWEST_HZ); break;
    case 15: stkInst = new stk::Mandolin(STK_LOWEST_HZ); break;
    case 16: stkInst = new stk::Rhodey(); break;
    case 17: stkInst = new stk::BeeThree(); break;
    case 18: stkInst = new stk::FMVoices(); break;
    case 19: stkInst = new stk::Moog(); break;
    default: stkType = -1;
  }
}

// Note (MIDI number, may be fractional) -> frequency the model should play, plus its gain
float stkPrepare(float note) {
  const StkTune &t = STK_TUNE[stkType - STK_FIRST];
  float n = note + t.shift;
  while (n < t.lo) n += 12;
  while (n > t.hi) n -= 12;
  stkGainNow = t.gain * powf(t.tilt, (n - t.shift - 69.0f) / 12.0f);
  return 440.0f * powf(2.0f, (n - 69.0f) / 12.0f);
}

void stkNoteOn(float note) {
  if (!stkInst) return;
  stkHzNow = stkPrepare(note);
  stkInst->noteOn(stkHzNow, 0.8f);
  stkSounding = true;
}

void stkNoteOff() {
  if (stkInst && stkSounding) stkInst->noteOff(0.5f);
  stkSounding = false;
}

bool stkIsSounding() {
  return stkSounding;
}

// Follow a gliding pitch; only touches the model when the frequency really changed
void stkSetNote(float note) {
  if (!stkInst) return;
  float hz = stkPrepare(note);
  if (fabsf(hz - stkHzNow) > stkHzNow * 0.0005f) {  // > ~1 cent
    stkInst->setFrequency(hz);
    stkHzNow = hz;
  }
}

float stkTick() {
  return stkInst ? stkInst->tick() * stkGainNow : 0.0f;
}
