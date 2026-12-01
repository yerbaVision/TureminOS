// Backing track (2026-11-22): the Turemin plays bass + chords from a chord progression in the key, together with
// the drums, and the hand plays the melody on top. Own voices (not the hand's), rendered in the audio task like the
// tutorial's bossa nova, on the shared transport: in time with drums, arpeggio, looper and a jam (every Turemin with
// the same progression is on the same chord, the chord index comes from the bar number).
//   bkprog: 0 Pop I-V-vi-IV, 1 50s I-vi-IV-V, 2 Jazz ii-V-I, 3 Blues (12 bars), 4 Andalusian i-bVII-bVI-V,
//           5 Epic i-bVI-bIII-bVII, 6 Reggae I-IV-V-IV, 7 Minor i-iv-bVII-bIII, 8 Surprise (a new progression all the time)
//   bkchord: 0 pad, 1 stabs in the rhythm of the drum style, 2 arpeggio, 3 off; bkbass; bkbars 1/2, 1 or 2 bars per chord
//   bkfollow: the pitch hand snaps to the notes of the chord (sensors.ino)
// loop() (backingTick) keeps the table bkTab[] (root above the key + quality); "Surprise" writes each chord two ahead of
// the one that plays (Markov chain over the chords of the key), so the audio task never reads one that is being written.
//   backing [on|off|surprise]      backing = status: BACKING <on> <progression> <chord> > <next>

enum BkQual : uint8_t { BK_MAJ, BK_MIN, BK_DOM7, BK_MIN7, BK_MAJ7, BK_DIM };
struct BkChord { int8_t root; uint8_t q; };
static const int8_t BK_IV[6][4] = {{0, 4, 7, -1}, {0, 3, 7, -1}, {0, 4, 7, 10}, {0, 3, 7, 10}, {0, 4, 7, 11}, {0, 3, 6, -1}};
static const char *const BK_QNAME[6] = {"", "m", "7", "m7", "maj7", "dim"};
const char *const BK_PROG_NAMES[9] = {"Pop", "50s", "Jazz ii-V-I", "Blues", "Andalusian", "Epic", "Reggae", "Minor", "Surprise"};
const char *const BK_CHORD_NAMES[4] = {"pad", "stabs", "arpeggio", "off"};
const char *const BK_BARS_NAMES[3] = {"1/2 bar", "1 bar", "2 bars"};
static const BkChord BK_PROGS[8][12] = {
  {{0, BK_MAJ}, {7, BK_MAJ}, {9, BK_MIN}, {5, BK_MAJ}},
  {{0, BK_MAJ}, {9, BK_MIN}, {5, BK_MAJ}, {7, BK_MAJ}},
  {{2, BK_MIN7}, {7, BK_DOM7}, {0, BK_MAJ7}, {0, BK_MAJ7}},
  {{0, BK_DOM7}, {0, BK_DOM7}, {0, BK_DOM7}, {0, BK_DOM7}, {5, BK_DOM7}, {5, BK_DOM7}, {0, BK_DOM7}, {0, BK_DOM7},
   {7, BK_DOM7}, {5, BK_DOM7}, {0, BK_DOM7}, {7, BK_DOM7}},
  {{0, BK_MIN}, {10, BK_MAJ}, {8, BK_MAJ}, {7, BK_MAJ}},
  {{0, BK_MIN}, {8, BK_MAJ}, {3, BK_MAJ}, {10, BK_MAJ}},
  {{0, BK_MAJ}, {5, BK_MAJ}, {7, BK_MAJ}, {5, BK_MAJ}},
  {{0, BK_MIN}, {5, BK_MIN}, {10, BK_MAJ}, {3, BK_MAJ}},
};
static const uint8_t BK_LEN[8] = {4, 4, 4, 12, 4, 4, 4, 4};
static const bool BK_MINOR[9] = {false, false, false, true, true, true, false, true, false};  // fitting pentatonic

// Surprise: the chords of a major key plus a few borrowed ones; from each, where it likes to go (weights)
static const BkChord BK_SUR[9] = {{0, BK_MAJ}, {2, BK_MIN}, {4, BK_MIN}, {5, BK_MAJ}, {7, BK_MAJ}, {9, BK_MIN},
                                  {10, BK_MAJ}, {8, BK_MAJ}, {5, BK_MIN}};  // I ii iii IV V vi bVII bVI iv
static const uint8_t BK_NEXT[9][9] = {
  // I  ii iii IV V  vi bVII bVI iv
  {0, 3, 2, 5, 5, 5, 2, 1, 1},  // from I
  {1, 0, 1, 2, 6, 1, 0, 0, 0},  // ii
  {1, 1, 0, 3, 1, 4, 0, 0, 1},  // iii
  {4, 2, 1, 0, 5, 2, 1, 1, 3},  // IV
  {6, 1, 1, 2, 0, 4, 0, 1, 0},  // V
  {2, 3, 1, 5, 3, 0, 1, 1, 1},  // vi
  {4, 0, 0, 3, 1, 1, 0, 2, 1},  // bVII
  {2, 0, 0, 1, 1, 0, 4, 0, 1},  // bVI
  {5, 0, 0, 0, 2, 1, 1, 2, 0},  // iv
};

BkChord bkTab[12];
volatile int bkLen = 4, bkIdx = -1;  // table length; the chord that plays (audio task)
static int bkSurState[12];          // Surprise: which BK_SUR entry each slot holds (for the next step of the chain)

static int bkSurPick(int from) {
  int total = 0;
  for (int k = 0; k < 9; k++) total += BK_NEXT[from][k];
  int r = (int)(esp_random() % (uint32_t)total);
  for (int k = 0; k < 9; k++) {
    r -= BK_NEXT[from][k];
    if (r < 0) return k;
  }
  return 0;
}
static void bkSurSet(int slot, int state) {
  bkSurState[slot] = state;
  bkTab[slot] = BK_SUR[state];
}

// all slots new (on start / switching to Surprise / "surprise"): from I, never two times the same in a row
static void bkSurprise(int keep) {
  int prev = keep >= 0 ? bkSurState[keep] : 0;
  for (int i = 1; i <= 3; i++) {
    int slot = keep >= 0 ? (keep + i) % 4 : i;
    int nx = bkSurPick(prev);
    bkSurSet(slot, nx);
    prev = nx;
  }
  if (keep < 0) bkSurSet(0, 0);
}

void backingChordName(int idx, char *buf, int len) {
  int n = bkLen;
  if (idx < 0 || n <= 0) { snprintf(buf, len, "-"); return; }
  const BkChord &c = bkTab[idx % n];
  static const char *N[12] = {"C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
  snprintf(buf, len, "%s%s", N[(scaleRoot() + c.root + (int)params[P_TRANSP] + 120) % 12], BK_QNAME[c.q]);
}

// Notes of the chord that plays (pitch classes, before transpose like the hand's note): "Follow chords" (sensors.ino)
int backingTones(int *pc) {
  int i = bkIdx;
  if (params[P_BKON] < 0.5f || i < 0) return 0;
  const BkChord &c = bkTab[i % bkLen];
  int n = 0;
  for (int k = 0; k < 4; k++)
    if (BK_IV[c.q][k] >= 0) pc[n++] = (scaleRoot() + c.root + BK_IV[c.q][k]) % 12;
  return n;
}

// loop(): the table, switching the drums on, the scale that fits, Surprise two chords ahead
void backingTick() {
  static int lastProg = -1, lastIdx = -1;
  static bool wasOn = false, drumsByUs = false;
  bool on = params[P_BKON] > 0.5f;
  int prog = (int)params[P_BKPROG];
  if (on && (!wasOn || prog != lastProg)) {
    if (prog < 8) {
      for (int i = 0; i < BK_LEN[prog]; i++) bkTab[i] = BK_PROGS[prog][i];
      bkLen = BK_LEN[prog];
    } else {
      bkLen = 4;
      bkSurprise(-1);
    }
    int sc = BK_MINOR[prog] ? 4 : 5;  // pentatonic minor / major: every note fits over the progression
    if ((int)params[P_SCALE] != sc) changeParam(P_SCALE, sc);
    lastIdx = -1;
  }
  if (on && !wasOn) {
    drumsByUs = params[P_DRUMS] < 0.5f;
    if (drumsByUs) changeParam(P_DRUMS, 1);
    menuToast("Backing track on");
    emitf("BACKING on %s", BK_PROG_NAMES[constrain(prog, 0, 8)]);
  } else if (!on && wasOn) {
    if (drumsByUs && params[P_DRUMS] > 0.5f) changeParam(P_DRUMS, 0);
    drumsByUs = false;
    bkIdx = -1;
    emit("BACKING off");
  }
  wasOn = on;
  lastProg = prog;
  int idx = bkIdx;
  if (on && prog == 8 && idx >= 0 && idx != lastIdx) {  // Surprise: the chord two ahead, chained from the one before it
    int slot = (idx + 2) % 4, before = (idx + 1) % 4;
    bkSurSet(slot, bkSurPick(bkSurState[before]));
  }
  lastIdx = idx;
}

void backingCommand(char *rest) {
  char *a = rest ? strtok(rest, " \t") : nullptr;
  if (a && !strcmp(a, "on")) changeParam(P_BKON, 1);
  else if (a && !strcmp(a, "off")) changeParam(P_BKON, 0);
  else if (a && !strcmp(a, "surprise")) {
    if ((int)params[P_BKPROG] != 8) changeParam(P_BKPROG, 8);
    else bkSurprise(bkIdx >= 0 ? bkIdx % 4 : -1);
    if (params[P_BKON] < 0.5f) changeParam(P_BKON, 1);
    menuToast("Surprise!");
  }
  char now[12], next[12];
  backingChordName(bkIdx, now, sizeof(now));
  backingChordName(bkIdx >= 0 ? bkIdx + 1 : -1, next, sizeof(next));
  emitf("BACKING %s %s %s > %s", params[P_BKON] > 0.5f ? "on" : "off", BK_PROG_NAMES[constrain((int)params[P_BKPROG], 0, 8)],
        now, next);
}

// ---- audio task (IRAM): one block; q = transport position in quarters at the block start, qps = quarters per sample
DRAM_ATTR static float bkPh[4], bkInc[4], bkEnv = 0, bkEnvTarget = 0, bkBassPh = 0, bkBassInc = 0, bkBassEnv = 0;
DRAM_ATTR static float bkGain = 0, bkBassLp = 0;
DRAM_ATTR static long bkLastStep = -1;
DRAM_ATTR static int bkArp = 0;

static inline IRAM_ATTR float bkInc4(int note) { return 440.0f * fmExp2((note - 69) * (1.0f / 12.0f)) * (1.0f / SAMPLE_RATE); }

void backingBlock(float *out, int n, double q, double qps) {  // IRAM: declared in synth_wifi.ino
  bool on = params[P_BKON] > 0.5f;
  float target = on ? params[P_BKVOL] : 0.0f;
  if (!on && bkGain < 0.0005f) {
    for (int i = 0; i < n; i++) out[i] = 0;
    bkLastStep = -1;
    return;
  }
  int prog = (int)params[P_BKPROG], style = (int)params[P_DRSTYLE], chordMode = (int)params[P_BKCHORD];
  bool bass = params[P_BKBASS] > 0.5f;
  float qPerBar = params[P_MBEATS] * (params[P_MDIV] > 0.5f ? 0.5f : 1.0f);
  if (qPerBar < 1) qPerBar = 1;
  float barsPerChord = prog == 3 ? 1.0f : (int)params[P_BKBARS] == 0 ? 0.5f : (int)params[P_BKBARS] == 2 ? 2.0f : 1.0f;
  int root = (scaleRoot() + (int)params[P_TRANSP] + 120) % 12, len = bkLen;  // transpose moves the backing with the hand
  // rhythms (16th steps of a bar): stabs and bass by drum style family
  uint16_t stab, bassMask;
  bool walk = false;
  if (style == 3 || style == 14) { stab = 0b0001000100010001; bassMask = 0b0101010101010101; }      // rock / punk: 8ths
  else if (style == 12 || style == 13) { stab = 0b0100010001000100; bassMask = 0b0001000100010001; walk = true; }  // jazz / blues
  else if (style == 11) { stab = 0b0100010001000100; bassMask = 0b0001000100000001; }                // cumbia
  else if (style == 2) { stab = 0b0100100100100100; bassMask = 0b0100100000000001; }                  // bossa
  else { stab = 0b0010010000100100; bassMask = 0b0100100100000001; }                                  // pop / house / default
  // 16th steps: double math only here, once per block (the S3 has no double FPU: per sample it cost ~400 us/block)
  double p16 = q * 4.0;
  long step = (long)fmFloor(p16);
  float inc16 = (float)(qps * 4.0), nextAt = inc16 > 0 ? (1.0f - (float)(p16 - (double)step)) / inc16 : 1e9f;
  float stepsPerChord = qPerBar * 4.0f * barsPerChord;
  bool due = step != bkLastStep;
  for (int i = 0; i < n; i++) {
    if ((float)i >= nextAt) {
      step++;
      nextAt += 1.0f / inc16;
      due = true;
    }
    if (due && on) {
      due = false;
      bkLastStep = step;
      long chordNo = (long)((float)step / stepsPerChord);
      int idx = (int)(((chordNo % len) + len) % len);
      bool newChord = idx != bkIdx;
      bkIdx = idx;
      const BkChord &c = bkTab[idx];
      int s16 = (int)(((step % 16) + 16) % 16);
      int crt = (root + c.root) % 12;
      // chord voicing around E3..G4: every chord tone in that octave
      int notes[4], nn = 0;
      for (int k = 0; k < 4; k++)
        if (BK_IV[c.q][k] >= 0) notes[nn++] = 52 + (((crt + BK_IV[c.q][k] - 52) % 12) + 12) % 12;
      bool hit = false;
      if (chordMode == 0) hit = newChord || s16 == 0;                               // pad: on every chord / bar
      else if (chordMode == 1) hit = (stab >> s16) & 1;
      else if (chordMode == 2) hit = true;
      if (hit) {
        if (chordMode == 2) {  // arpeggio: one note per 16th, up and down
          int k = bkArp % (2 * nn - 2 > 0 ? 2 * nn - 2 : 1);
          if (k >= nn) k = 2 * nn - 2 - k;
          bkInc[0] = bkInc4(notes[k] + 12);
          bkInc[1] = bkInc[2] = bkInc[3] = 0;
          bkArp++;
        } else {
          for (int k = 0; k < 4; k++) bkInc[k] = k < nn ? bkInc4(notes[k]) : 0;
        }
        bkEnv = chordMode == 0 ? bkEnv : 1.0f;
        bkEnvTarget = 1.0f;
      }
      if (bass && ((bassMask >> s16) & 1)) {
        int iv = 0;
        if (walk) iv = s16 == 4 ? (c.q == BK_MIN || c.q == BK_MIN7 ? 3 : 4) : s16 == 8 ? 7 : s16 == 12 ? 9 : 0;
        else if (s16 == 14 || s16 == 11) iv = 7;
        bkBassInc = bkInc4(33 + (((crt - 33) % 12) + 12) % 12 + iv);
        bkBassEnv = 1.0f;
      }
    }
    // voices: chords = soft e-piano-ish sines (like the bossa), bass = sine + a bit of 2nd harmonic, softened
    // (a parabola per half wave instead of the sine table: two table reads per voice cost ~330 us per block;
    // the octave above comes from y^2, no second oscillator)
    float ch = 0;
    for (int k = 0; k < 4; k++) {
      if (bkInc[k] <= 0) continue;
      float x = 2.0f * bkPh[k] - 1.0f, y = 4.0f * x * (1.0f - (x < 0 ? -x : x));
      ch += y + 0.2f * (2.0f * y * y - 1.0f);
      bkPh[k] += bkInc[k];
      if (bkPh[k] >= 1) bkPh[k] -= 1;
    }
    float bx = 2.0f * bkBassPh - 1.0f, by = 4.0f * bx * (1.0f - (bx < 0 ? -bx : bx));
    float bs = by + 0.35f * (2.0f * by * by - 1.0f);
    bkBassPh += bkBassInc;
    if (bkBassPh >= 1) bkBassPh -= 1;
    bkBassLp += (bs - bkBassLp) * 0.25f;
    if (chordMode == 0) {  // pad: slow swell to 0.7, stays
      bkEnv += ((bkEnvTarget > 0 ? 0.7f : 0.0f) - bkEnv) * 0.00012f;
    } else {
      bkEnv *= chordMode == 2 ? 0.99975f : 0.99988f;  // arpeggio ~90 ms, stabs ~0.2 s
    }
    if (chordMode == 3) bkEnv = 0;
    bkBassEnv *= 0.99992f;  // ~0.3 s
    bkGain += (target - bkGain) * 0.00008f;  // ~0.3 s fade
    float v = ch * bkEnv * (chordMode == 2 ? 0.16f : 0.085f) + bkBassLp * bkBassEnv * 0.32f;
    out[i] = v * bkGain * 0.5f;
  }
  if (!on) bkEnvTarget = 0;
}
