// Plate reverb (rtype 1): the reverb of Mutable Instruments Rings by Emilie Gillet (MIT, src/rings/dsp/fx, LFOs set
// to 44.1 kHz): Griesinger topology from Dattorro's paper, four input diffusers and a loop of two allpass pairs with
// slowly modulated delays. Smoother and denser than the classic comb reverb (rtype 0). 16-bit delay memory, 64 KB in
// PSRAM. Called per sample from the audio task; the code stays in flash (internal RAM is short).

#include "src/rings/dsp/fx/reverb.h"

static rings::Reverb *plate = nullptr;

void plateSetup() {
  uint16_t *mem = (uint16_t *)ps_calloc(32768, sizeof(uint16_t));
  void *obj = ps_malloc(sizeof(rings::Reverb));
  if (!mem || !obj) {
    Serial.println("Plate reverb alloc FAILED");
    return;
  }
  rings::Reverb *r = new (obj) rings::Reverb;
  r->Init(mem);
  r->set_amount(1.0f);  // pure wet: the audio task mixes it in with rmix
  r->set_input_gain(0.2f);
  r->set_diffusion(0.625f);
  plate = r;
}

bool plateReady() {
  return plate != nullptr;
}

// size 0..1 = decay time, damp 0..1 = darker; in/out: one stereo sample, the wet signal comes back
void __attribute__((noinline)) plateProcess(float *l, float *r, float size, float damp) {
  plate->set_time(0.5f + size * 0.48f);
  plate->set_lp(0.85f - damp * 0.6f);
  plate->Process(l, r, 1);
}
