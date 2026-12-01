// Echo + reverb (+ shimmer) on core 0: the block data the audio task hands over (fxtail.ino).
// In a header because the Arduino auto-prototypes need the types before any function.
#pragma once

struct FxTailParams {
  int dSamples;           // echo time in samples (digital echo)
  float dfb, dmix;        // echo feedback and level
  bool tape, pong;        // tape echo, ping-pong
  float tapeTarget;       // tape echo: wobbling delay time to glide to over the block
  float rmix, revFb, damp1, damp2, shimmer;
  bool usePlate;          // plate reverb (Rings) instead of the classic one
  float plateSize, plateDamp;
  bool reset;             // clear all buffers first (NaN/inf seen at the output)
  float drRev;            // reverb level for the drum send when the sound itself has no reverb
};

struct FtSlot {
  float inL[64], inR[64];    // after chorus / tremolo / Leslie
  float dr[64];              // drums into the reverb only (no kick); they are mixed in dry on the audio core
  float outL[64], outR[64];  // with echo and reverb
  FxTailParams p;
};
