// Bossa nova elevator music for the tutorial (#10): an own little loop, not a known tune. Eight bars of a plain
// ii-V-I cycle in G, the usual bossa comping (syncopated chord stabs), a bass on 1 and the "and" of 2, a rim click
// on the clave-like pattern and a soft shaker. Rendered in the audio task, mixed dry and quiet; it ducks while a hand
// plays. bossaTarget (0/1) is set by the tutorial, the audio task fades towards it.

static const float BOSSA_BPM = 132;
// chords as MIDI notes (voicings around middle C) and the bass root, one chord per bar
static const int8_t BOSSA_CHORDS[8][5] = {  // 4 chord notes, bass
  {57, 60, 64, 67, 45},  // Am7
  {57, 60, 62, 66, 38},  // D7 (9)
  {59, 62, 66, 69, 43},  // Gmaj7
  {59, 64, 67, 71, 48},  // Cmaj7
  {57, 60, 64, 66, 42},  // F#m7b5
  {57, 60, 63, 66, 47},  // B7 (b9)
  {59, 62, 64, 67, 40},  // Em7
  {56, 59, 62, 64, 40},  // E7
};
// 2 bars of 16ths: chord stabs, rim clicks
static const uint32_t BOSSA_COMP = 0b00100100100100010010010010010001u;  // bit = step (0 = first 16th)
static const uint32_t BOSSA_RIM = 0b00100100000100010000100000100100u;

DRAM_ATTR static float bsPh[4], bsInc[4], bsEnv = 0, bsBassPh = 0, bsBassInc = 0, bsBassEnv = 0, bsRimEnv = 0, bsRimPh = 0,
                       bsShEnv = 0, bsShLp = 0;
DRAM_ATTR static uint32_t bsSample = 0, bsRng = 22222;
DRAM_ATTR static int bsStep = -1;

static inline float bsHz(int note) { return 440.0f * exp2f((note - 69) * (1.0f / 12.0f)); }

void bossaBlock(float *out, int n) {  // IRAM: declared in synth_wifi.ino
  const uint32_t stepLen = (uint32_t)(SAMPLE_RATE * 60.0f / BOSSA_BPM / 4.0f);
  float target = bossaTarget * (handPresent ? 0.45f : 1.0f);  // softer under the player
  for (int i = 0; i < n; i++) {
    if (bsSample % stepLen == 0) {
      bsStep = (bsStep + 1) % 128;  // 8 bars
      int bar = bsStep / 16, s32 = bsStep % 32;
      const int8_t *ch = BOSSA_CHORDS[bar];
      if (BOSSA_COMP >> s32 & 1) {
        for (int k = 0; k < 4; k++) bsInc[k] = bsHz(ch[k]) * (1.0f / SAMPLE_RATE);
        bsEnv = 1;
      }
      int s16 = bsStep % 16;
      if (s16 == 0 || s16 == 6 || s16 == 8 || s16 == 14) {  // bass: root on 1, fifth on 2+, root on 3, fifth on 4+
        bsBassInc = bsHz(ch[4] + (s16 == 6 || s16 == 14 ? 7 : 0)) * (1.0f / SAMPLE_RATE);
        bsBassEnv = 1;
      }
      if (BOSSA_RIM >> s32 & 1) bsRimEnv = 1;
      if (s16 % 2 == 0) bsShEnv = s16 % 4 == 2 ? 1.0f : 0.55f;
    }
    bsSample++;
    float chord = 0;
    for (int k = 0; k < 4; k++) {  // soft e-piano-ish: sine plus a little second harmonic
      chord += sineAt(bsPh[k]) + 0.18f * sineAt(wrap01(bsPh[k] * 2));
      bsPh[k] += bsInc[k];
      if (bsPh[k] >= 1) bsPh[k] -= 1;
    }
    float bass = sineAt(bsBassPh);
    bsBassPh += bsBassInc;
    if (bsBassPh >= 1) bsBassPh -= 1;
    float rim = sineAt(bsRimPh) * bsRimEnv;
    bsRimPh += 1700.0f / SAMPLE_RATE;
    if (bsRimPh >= 1) bsRimPh -= 1;
    bsRng ^= bsRng << 13;
    bsRng ^= bsRng >> 17;
    bsRng ^= bsRng << 5;
    float nz = (int32_t)bsRng * (1.0f / 2147483648.0f);
    bsShLp += (nz - bsShLp) * 0.35f;
    float shaker = (nz - bsShLp) * bsShEnv;  // high-passed noise
    float v = chord * bsEnv * 0.11f + bass * bsBassEnv * 0.30f + rim * 0.10f + shaker * 0.05f;
    bsEnv *= 0.99988f;      // ~0.2 s
    bsBassEnv *= 0.99985f;  // ~0.15 s
    bsRimEnv *= 0.9975f;    // ~9 ms
    bsShEnv *= 0.9988f;     // ~19 ms
    bossaGain += (target - bossaGain) * 0.00005f;  // ~0.5 s fade
    out[i] = v * bossaGain * 0.35f;
  }
}
