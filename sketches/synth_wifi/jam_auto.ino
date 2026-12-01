// Auto jam: call and answer (#78). Turemins take turns playing short phrases by themselves and answer each other.
//   autojam 0 off, 1 answer, 2 play along (each plays its role all the time: bass lines and chord rhythms per music
//           style over a shared chord progression, lead / voice / free new tunes), 3 swap (answer + a new instrument
//           every own turn); Sound / Drums+Loop -> Jam -> Auto jam; starts off after a restart, like the jam
// While it runs the drums vary per turn: verse / chorus, density, a fill in the last half bar (ajDrumSec/ajDrumDens).
//   ajbars  1..4: bars per phrase (in a jam everyone uses the value of the Turemin with the lowest id)
// Turns: the shared transport (jam.ino: same position on every Turemin in the jam) is cut into slots of ajbars bars.
// The Turemins with auto jam on (own hello "TJAM1 H <id> <mode> <aj> <bars>") are sorted by id; slot k belongs to
// number k % n. Alone (n = 1) it is "me, then you": the Turemin plays every other slot, the slot between is yours.
// Answering: whoever plays sends the phrase ("TJAM1 P <id> <slot> <step>:<note>:<len> ...", 16ths, MIDI notes without
// transpose): an auto phrase at the start of its slot, a phrase played by hand at the end of its slot. The next one
// builds its answer from the last phrase of the slot before: same rhythm mirrored, a sequence a step higher or lower,
// an echo of its end, or a new tune on its rhythm; always in the key and scale, ending on the root. No phrase heard:
// a new call. A hand over the sensor always wins: the human plays, the phrase is recorded and gets answered.
// The notes go in like a MIDI keyboard (audio.ino "keys"), so arpeggio, chords and effects work as usual.
//   autojam                status: AUTOJAM <off|on> players <n> me <i> bars <b> slot <k> <plays|listens|your turn>

// struct AjEv (one note: 16th step, length in 16ths, MIDI note) and AJ_MAX are in menu_types.h (auto prototypes)

// autoHeld / autoNote / autoStrikes / ajState / ajPlayers / ajMyIdx / ajBarsNow: synth_wifi.ino (audio.ino comes first)
extern const int8_t SCALES[][8];  // sensors.ino

// the last phrase heard (network or the own hand), for the answer
portMUX_TYPE ajMux = portMUX_INITIALIZER_UNLOCKED;
static AjEv ajCall[AJ_MAX];
static int ajCallN = 0;
static long ajCallSlot = -100;
// a phrase to send (audio task -> loop)
static AjEv ajOut[AJ_MAX];
static int ajOutN = 0;
static long ajOutSlot = 0;
static volatile bool ajOutPending = false;

static volatile long ajSlotNow = 0;   // for the status line
static volatile double ajQNow = 0;
static uint32_t ajRng = 0x9E3779B9u;
static uint32_t ajRand() {
  ajRng ^= ajRng << 13;
  ajRng ^= ajRng >> 17;
  ajRng ^= ajRng << 5;
  return ajRng;
}
static float ajRandF() { return (ajRand() & 0xFFFF) / 65536.0f; }

// Notes of the scale between the lowest note and the top of the range (continuous / chromatic: pentatonic major)
static int ajPool(uint8_t *pool) {
  int scale = (int)params[P_SCALE];
  if (scale < 2) scale = 5;
  int root = scaleRoot(), lo = (int)params[P_LO], hi = lo + (int)roundf(params[P_OCT] * 12.0f);
  hi = constrain(hi, lo + 7, 120);
  int n = 0;
  for (int m = lo; m <= hi && n < 64; m++) {
    int pc = ((m - root) % 12 + 12) % 12;
    for (int d = 0; d < 8 && SCALES[scale][d] >= 0; d++)
      if (SCALES[scale][d] == pc) {
        pool[n++] = (uint8_t)m;
        break;
      }
  }
  return n;
}

static int ajNearest(const uint8_t *pool, int n, int note) {
  int best = 0;
  for (int i = 1; i < n; i++)
    if (abs(pool[i] - note) < abs(pool[best] - note)) best = i;
  return best;
}

static int ajNearestRoot(const uint8_t *pool, int n, int idx) {
  int root = scaleRoot(), best = -1;
  for (int i = 0; i < n; i++)
    if (pool[i] % 12 == root && (best < 0 || abs(i - idx) < abs(best - idx))) best = i;
  return best < 0 ? idx : best;
}

// a melodic step: mostly next door, sometimes a skip, rarely a leap; pulled back towards the middle
static int ajWalk(int idx, int n) {
  float r = ajRandF();
  int d = r < 0.45f ? 1 : r < 0.7f ? 2 : r < 0.85f ? 0 : 3 + (int)(ajRand() % 2);
  int dir = (ajRand() & 1) ? 1 : -1;
  if (idx > n * 0.7f) dir = -1;
  else if (idx < n * 0.3f) dir = 1;
  return constrain(idx + d * dir, 0, n - 1);
}

// lengths: up to the next note (legato), now and then shorter; the last one rings a quarter
static void ajLengths(AjEv *ev, int n, int steps) {
  for (int i = 0; i < n; i++) {
    int room = (i + 1 < n ? ev[i + 1].step : steps) - ev[i].step;
    int len = i + 1 < n ? room : min(room, 4);
    if (i + 1 < n && room > 1 && ajRandF() < 0.3f) len = max(1, room / 2);
    ev[i].len = (uint8_t)max(1, len);
  }
}

// A new call: rhythm on the 16th grid over the first three quarters of the slot, a walking tune ending on the root
static int ajGenCall(AjEv *ev, int steps) {
  uint8_t pool[64];
  int pn = ajPool(pool);
  if (pn < 3) return 0;
  int play = max(4, steps * 3 / 4), n = 0, idx = pn / 2 + (int)(ajRand() % 3) - 1;
  for (int s = 0; s < play && n < AJ_MAX; s++) {
    float p = s == 0 ? 1.0f : s % 4 == 0 ? 0.65f : s % 2 == 0 ? 0.35f : 0.12f;
    if (ajRandF() >= p) continue;
    if (n) idx = ajWalk(idx, pn);
    ev[n++] = {(uint8_t)s, 1, pool[idx]};
  }
  if (n) ev[n - 1].note = pool[ajNearestRoot(pool, pn, ajNearest(pool, pn, ev[n - 1].note))];
  ajLengths(ev, n, steps);
  return n;
}

// The answer to a call: its rhythm, a related tune
static int ajGenAnswer(AjEv *ev, const AjEv *call, int cn, int steps) {
  uint8_t pool[64];
  int pn = ajPool(pool);
  if (pn < 3 || cn < 1) return ajGenCall(ev, steps);
  // now and then a contrast: an own rhythm, starting on the note where the call ended
  if (ajRandF() < 0.25f) {
    int n = ajGenCall(ev, steps);
    if (n) {
      int idx = ajNearest(pool, pn, call[cn - 1].note);
      for (int i = 0; i < n - 1; i++) {
        ev[i].note = pool[idx];
        idx = ajWalk(idx, pn);
      }
    }
    return n;
  }
  // the call's rhythm; long notes are sometimes split in two, so the answers do not get thinner and thinner
  AjEv rh[AJ_MAX];
  int rn = 0;
  for (int i = 0; i < cn && rn < AJ_MAX; i++) {
    rh[rn++] = call[i];
    if (call[i].len >= 4 && rn < AJ_MAX && ajRandF() < (cn < 5 ? 0.7f : 0.3f)) {
      int half = call[i].len / 2;
      rh[rn - 1].len = (uint8_t)half;
      rh[rn++] = {(uint8_t)(call[i].step + half), (uint8_t)(call[i].len - half), call[i].note};
    }
  }
  call = rh;
  cn = rn;
  int ci[AJ_MAX];
  for (int i = 0; i < cn; i++) ci[i] = ajNearest(pool, pn, call[i].note);
  int kind = ajRand() % 4, shift = ci[cn - 1] > pn / 2 ? -2 : 2, n = 0;
  int idx = ci[cn - 1];
  for (int i = 0; i < cn && n < AJ_MAX; i++) {
    int st = call[i].step;
    if (st >= steps - 1) break;
    if (cn > 5 && i && i < cn - 1 && ajRandF() < 0.12f) continue;  // leave a note out now and then
    int v;
    switch (kind) {
      case 0: v = 2 * ci[0] - ci[i] + (ci[cn - 1] - ci[0]); break;  // mirrored, starting where the call ended
      case 1: v = ci[i] + shift; break;                               // the same a step higher / lower
      case 2: v = i < cn / 2 ? ci[cn - 1 - i] : (idx = ajWalk(idx, pn)); break;  // echo of the end, then free
      default: v = n ? (idx = ajWalk(idx, pn)) : ci[cn - 1];         // new tune on the rhythm
    }
    ev[n++] = {(uint8_t)st, 1, pool[constrain(v, 0, pn - 1)]};
  }
  if (!n) return ajGenCall(ev, steps);
  ev[n - 1].note = pool[ajNearestRoot(pool, pn, ajNearest(pool, pn, ev[n - 1].note))];
  ajLengths(ev, n, steps);
  return n;
}

// ---- play along (autojam 2): every Turemin plays its role all the time ----
// Chord progression per music style (drum style), semitones above the key's root, one chord per bar; the bar number
// comes from the shared transport, so everyone in the jam is on the same chord.
static int ajChordOffset(long bar) {
  static const int8_t BLUES[12] = {0, 0, 0, 0, 5, 5, 0, 0, 7, 5, 0, 7}, ROCK[4] = {0, 10, 5, 0}, PUNK[4] = {0, 0, 5, 7},
                      CUMBIA[4] = {0, 5, 7, 0}, JAZZ[4] = {2, 7, 0, 0}, DEF[4] = {0, 5, 0, 7};
  int st = (int)params[P_DRSTYLE];
  long b = bar < 0 ? 0 : bar;
  switch (st) {
    case 13: return BLUES[b % 12];
    case 3: return ROCK[b % 4];
    case 14: return PUNK[b % 4];
    case 11: return CUMBIA[b % 4];
    case 12: return JAZZ[b % 4];
  }
  return DEF[b % 4];
}

// the scale note closest to root + offset, in the octave starting at "from"
static uint8_t ajNoteNear(const uint8_t *pool, int pn, int from, int offset) {
  int target = from + (((scaleRoot() + offset - from) % 12) + 12) % 12;
  return pool[ajNearest(pool, pn, target)];
}

// Bass (role 3) and chords (role 2): one bar of 16 steps per chord, rhythms per style. {step, len, interval: 0 root,
// 7 fifth, 12 octave, 4 third, 2 / 9 passing}
static int ajGenRole(AjEv *ev, int role, long firstBar, int bars, int qPerBar) {
  uint8_t pool[64];
  int pn = ajPool(pool);
  if (pn < 3) return 0;
  int st = (int)params[P_DRSTYLE], n = 0, barSteps = qPerBar * 4;
  static const int8_t B_ROCK[][3] = {{0, 2, 0}, {2, 2, 0}, {4, 2, 0}, {6, 2, 0}, {8, 2, 0}, {10, 2, 0}, {12, 2, 0}, {14, 2, 7}};
  static const int8_t B_BLUES[][3] = {{0, 4, 0}, {4, 4, 4}, {8, 4, 7}, {12, 4, 9}};
  static const int8_t B_JAZZ[][3] = {{0, 4, 0}, {4, 4, 2}, {8, 4, 7}, {12, 4, 4}};
  static const int8_t B_CUMBIA[][3] = {{0, 3, 0}, {8, 3, 7}, {12, 2, 7}};
  static const int8_t B_DEF[][3] = {{0, 6, 0}, {8, 3, 0}, {11, 2, 12}, {14, 2, 7}};
  static const int8_t C_ROCK[][3] = {{0, 5, 0}, {6, 2, 0}, {8, 8, 0}};
  static const int8_t C_PUNK[][3] = {{0, 2, 0}, {2, 2, 0}, {4, 2, 0}, {6, 2, 0}, {8, 2, 0}, {10, 2, 0}, {12, 2, 0}, {14, 2, 0}};
  static const int8_t C_BLUES[][3] = {{0, 3, 0}, {4, 3, 0}, {8, 3, 0}, {12, 3, 0}};
  static const int8_t C_JAZZ[][3] = {{0, 3, 0}, {6, 2, 0}};
  static const int8_t C_CUMBIA[][3] = {{2, 1, 0}, {6, 1, 0}, {10, 1, 0}, {14, 1, 0}};
  static const int8_t C_DEF[][3] = {{0, 7, 0}, {8, 7, 0}};
  const int8_t(*pat)[3];
  int pc;
  if (role == 3) {
    if (st == 3 || st == 14) { pat = B_ROCK; pc = 8; }
    else if (st == 13) { pat = B_BLUES; pc = 4; }
    else if (st == 12) { pat = B_JAZZ; pc = 4; }
    else if (st == 11) { pat = B_CUMBIA; pc = 3; }
    else { pat = B_DEF; pc = 4; }
  } else {
    if (st == 3) { pat = C_ROCK; pc = 3; }
    else if (st == 14) { pat = C_PUNK; pc = 8; }
    else if (st == 13) { pat = C_BLUES; pc = 4; }
    else if (st == 12) { pat = C_JAZZ; pc = 2; }
    else if (st == 11) { pat = C_CUMBIA; pc = 4; }
    else { pat = C_DEF; pc = 2; }
  }
  int from = role == 3 ? (int)params[P_LO] : (int)params[P_LO] + 12;
  for (int b = 0; b < bars; b++) {
    int off = ajChordOffset(firstBar + b);
    for (int i = 0; i < pc && n < AJ_MAX; i++) {
      int s = b * barSteps + pat[i][0];
      if (pat[i][0] >= barSteps || s > 63) continue;
      ev[n++] = {(uint8_t)s, (uint8_t)pat[i][1], ajNoteNear(pool, pn, from, off + pat[i][2])};
    }
  }
  return n;
}

static void ajQueueSend(const AjEv *ev, int n, long slot) {
  if (ajOutPending) return;
  memcpy(ajOut, ev, n * sizeof(AjEv));
  ajOutN = n;
  ajOutSlot = slot;
  ajOutPending = true;
}

// Audio task, every block, before the note source is chosen (audio.ino). q = transport position in quarters.
void autoJamBlock(double q) {
  static long curSlot = -1;
  static AjEv mine[AJ_MAX], rec[AJ_MAX];
  static int mineN = 0, recN = 0, playIdx = -1, recLastStep = -100;
  static bool isMine = false, recSent = false;
  int mode = (int)params[P_AUTOJAM];
  if (mode < 1) {
    autoHeld = false;
    ajState = 0;
    curSlot = -1;
    return;
  }
  float qPerBar = max(1.0f, params[P_MBEATS] * (params[P_MDIV] > 0.5f ? 0.5f : 1.0f));
  double slotQ = ajBarsNow * qPerBar;
  int steps = min(64, max(4, (int)(slotQ * 4 + 0.5)));
  long slot = (long)floor(q / slotQ);
  int stepNow = constrain((int)((q - slot * slotQ) * 4.0), 0, steps - 1);
  int players = max(2, (int)ajPlayers);
  ajSlotNow = slot;
  ajQNow = q;
  bool hand = handPresent || keyHeld;

  if (slot != curSlot) {
    curSlot = slot;
    isMine = mode == 2 || (int)(((slot % players) + players) % players) == ajMyIdx;
    recN = 0;
    recSent = false;
    recLastStep = -100;
    playIdx = -1;
    mineN = 0;
    int role = (int)params[P_JROLE];
    if (mode == 2) {  // play along: everyone all the time, by role
      long firstBar = (long)floor(slot * slotQ / qPerBar + 0.5);
      if (role == 2 || role == 3) mineN = ajGenRole(mine, role, firstBar, ajBarsNow, (int)qPerBar);
      else if (role != 5) mineN = ajGenCall(mine, steps);  // lead, voice, free: a new tune each turn; drums: the beat
    } else if (isMine) {
      AjEv call[AJ_MAX];
      int cn = 0;
      portENTER_CRITICAL(&ajMux);
      if (ajCallSlot == slot - 1) {
        cn = ajCallN;
        memcpy(call, ajCall, cn * sizeof(AjEv));
      }
      portEXIT_CRITICAL(&ajMux);
      mineN = cn ? ajGenAnswer(mine, call, cn, steps) : ajGenCall(mine, steps);
      ajQueueSend(mine, mineN, slot);
    }
  }

  // the hand plays: record what it plays (16ths), hand it on at the end of the slot
  if (hand) {
    int note = (int)roundf((keyHeld ? keyNote : targetSemi) - roundf(params[P_TRANSP]));
    note = constrain(note, 0, 127);
    if (recN && rec[recN - 1].note == note && recLastStep >= stepNow - 1) {
      rec[recN - 1].len = (uint8_t)(stepNow - rec[recN - 1].step + 1);
    } else if (recN < AJ_MAX && stepNow != recLastStep) {
      rec[recN++] = {(uint8_t)stepNow, 1, (uint8_t)note};
    }
    recLastStep = stepNow;
  }
  if (!recSent && stepNow >= steps - 1 && recN >= 2) {
    recSent = true;
    portENTER_CRITICAL(&ajMux);
    memcpy(ajCall, rec, recN * sizeof(AjEv));
    ajCallN = recN;
    ajCallSlot = slot;
    portEXIT_CRITICAL(&ajMux);
    ajQueueSend(rec, recN, slot);
  }

  // play the own phrase while it is our turn and no hand is there
  int idx = -1;
  if (isMine && !hand)
    for (int i = 0; i < mineN; i++)
      if (stepNow >= mine[i].step && stepNow < mine[i].step + mine[i].len) idx = i;
  if (idx >= 0) {
    if (idx != playIdx) {
      autoNote = mine[idx].note + roundf(params[P_TRANSP]);
      autoStrikes = autoStrikes + 1;
    }
    autoHeld = true;
  } else {
    autoHeld = false;
  }
  playIdx = idx;
  ajState = isMine ? 1 : (ajPlayers <= 1 ? 3 : 2);
}

// A phrase from another Turemin (jam.ino, "TJAM1 P ...")
void autoJamHeard(const char *buf) {
  unsigned id;
  long slot;
  int off = 0;
  if (sscanf(buf, "TJAM1 P %u %ld%n", &id, &slot, &off) != 2) return;
  AjEv ev[AJ_MAX];
  int n = 0;
  const char *p = buf + off;
  int st, note, len, used;
  while (n < AJ_MAX && sscanf(p, " %d:%d:%d%n", &st, &note, &len, &used) == 3) {
    ev[n++] = {(uint8_t)constrain(st, 0, 63), (uint8_t)constrain(len, 1, 64), (uint8_t)constrain(note, 0, 127)};
    p += used;
  }
  if (n < 1) return;
  portENTER_CRITICAL(&ajMux);
  memcpy(ajCall, ev, n * sizeof(AjEv));
  ajCallN = n;
  ajCallSlot = slot;
  portEXIT_CRITICAL(&ajMux);
}

// loop(): who plays (own setting + Turemins in the jam with auto jam on), and send a waiting phrase
void autoJamTick() {
  bool on = params[P_AUTOJAM] > 0.5f;
  int ids[9], n = 0, bars = constrain((int)params[P_AJBARS], 1, 4), lowest = jamId;
  if (on) ids[n++] = jamId;
  if (on && (int)params[P_JAM] != 0) {
    uint32_t ms = millis();
    for (auto &p : jamPeerList)
      if (p.id && p.aj && ms - p.seenMs < 3000 && p.mode) {
        ids[n++] = p.id;
        if (p.id < lowest) {
          lowest = p.id;
          bars = constrain((int)p.ajBars, 1, 4);
        }
      }
  }
  int me = 0;
  for (int i = 0; i < n; i++)
    if (ids[i] < (int)jamId) me++;
  ajPlayers = max(1, n);
  ajMyIdx = me;
  ajBarsNow = bars;
  // Swap instruments (autojam 3): a new instrument on each own turn; the old one comes back when the mode ends
  static int swapFrom = -1, swapIdx = 0;
  static long swapSlot = -1;
  int mode = (int)params[P_AUTOJAM];
  if (mode == 3 && ajState == 1 && ajSlotNow != swapSlot) {
    static const uint8_t SWAP[] = {I_GUITAR, I_EPIANO, 12, 10, I_MARIMBA, I_KALIMBA, 18, 2, 13, 28};
    if (swapFrom < 0) swapFrom = (int)params[P_WAVE];
    swapSlot = ajSlotNow;
    swapIdx = (swapIdx + 1) % (int)sizeof(SWAP);
    setParam(P_WAVE, SWAP[swapIdx]);  // not saved: the instrument you had comes back
    printParam(P_WAVE);
  }
  if (mode != 3 && swapFrom >= 0) {
    setParam(P_WAVE, swapFrom);
    printParam(P_WAVE);
    swapFrom = -1;
  }
  // Drums with more life while auto jam runs: verse / chorus and density change per turn, fills before a new turn
  static long drumSlot = -1;
  static bool filled = false;
  if (on && params[P_DRUMS] > 0.5f) {
    float qPerBar = max(1.0f, params[P_MBEATS] * (params[P_MDIV] > 0.5f ? 0.5f : 1.0f));
    double slotQ = ajBarsNow * qPerBar, inSlot = ajQNow - ajSlotNow * slotQ;
    if (ajSlotNow != drumSlot) {
      drumSlot = ajSlotNow;
      filled = false;
      ajDrumSec = (ajSlotNow % 4 >= 2 && ajRandF() < 0.8f) || ajRandF() < 0.15f ? drums::SEC_CHORUS : drums::SEC_VERSE;
      ajDrumDens = -0.1f + 0.3f * ajRandF();
    }
    if (!filled && inSlot >= slotQ - qPerBar * 0.5) {  // the last half bar of the turn
      filled = true;
      if (ajRandF() < 0.6f) drumFillOnce();
    }
  } else {
    ajDrumSec = -1;
    ajDrumDens = 0;
  }
  if (ajOutPending) {
    if (on && (int)params[P_JAM] != 0) {
      char msg[240];
      int k = snprintf(msg, sizeof(msg), "TJAM1 P %u %ld", jamId, ajOutSlot);
      for (int i = 0; i < ajOutN && k < (int)sizeof(msg) - 16; i++)
        k += snprintf(msg + k, sizeof(msg) - k, " %d:%d:%d", ajOut[i].step, ajOut[i].note, ajOut[i].len);
      jamSend(msg);
    }
    ajOutPending = false;
  }
}

void autoJamStatus() {
  static const char *ST[4] = {"off", "plays", "listens", "your turn"};
  static const char *MODES[4] = {"off", "answer", "play", "swap"};
  emitf("AUTOJAM %s players %d me %d bars %d slot %ld q %.2f %s", MODES[constrain((int)params[P_AUTOJAM], 0, 3)], (int)ajPlayers,
        (int)ajMyIdx, (int)ajBarsNow, (long)ajSlotNow, (double)ajQNow, ST[constrain((int)ajState, 0, 3)]);
}
