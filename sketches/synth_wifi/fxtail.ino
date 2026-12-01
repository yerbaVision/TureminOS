// Echo, reverb and shimmer on core 0. They cost ~540 us of the 1451 us block budget (Crystal: hall 275, shimmer 140,
// echo 125); on the audio core that left heavy sounds at the limit. The audio task writes each block (after chorus,
// tremolo, Leslie) into a ring and takes the finished block FT_DELAY blocks later (5 x 1.45 ms = 7.3 ms latency);
// everything after the effects (looper, chime, click, drums, EQ, limiter) stays on the audio core, so the drums and
// the metronome run 7.3 ms ahead of the effected voice. Runs from flash like Plaits (internal RAM is short).

const int FT_RING = 8, FT_DELAY = 5;
static FtSlot *ftRing = nullptr;
static volatile uint32_t ftWrite = 0, ftDone = 0;  // blocks handed over / finished
static TaskHandle_t ftTask = nullptr;

// state of the effects: only this task touches it once the audio task runs
static int ftWritePos = 0;
static float ftTapeDelay = -1, ftTapeLp = 0, ftWetPrev = 0;

static void fxTailClear() {
  ftTapeLp = ftWetPrev = 0;
  for (int c = 0; c < 8; c++) {
    combStore[c] = 0;
    if (combBuf[c]) memset(combBuf[c], 0, COMB_LEN[c] * sizeof(float));
  }
  for (int a = 0; a < 4; a++) {
    if (apBuf[a]) memset(apBuf[a], 0, AP_LEN[a] * sizeof(float));
    if (apBufR[a]) memset(apBufR[a], 0, (AP_LEN[a] + AP_SPREAD) * sizeof(float));
  }
  if (delayBuf) memset(delayBuf, 0, DELAY_BUF * sizeof(float));
}

static void fxTailBlock(FtSlot &sl) {
  const FxTailParams &p = sl.p;
  if (p.reset) fxTailClear();
  if (ftTapeDelay < 0) ftTapeDelay = p.tapeTarget;
  float tapeStep = (p.tapeTarget - ftTapeDelay) / BLOCK;
  for (int i = 0; i < BLOCK; i++) {
    float l = sl.inL[i], r = sl.inR[i];
    // Echo keeps ringing after the hand leaves. One line; ping-pong hears it at the echo time on the
    // left and at twice that on the right, and feeds back from the later tap.
    if (delayBuf) {
      float in = 0.5f * (l + r), e1, e2;
      if (p.tape) {  // fractional, wobbling read; darker, saturated repeats
        ftTapeDelay += tapeStep;
        float rp = ftWritePos - ftTapeDelay;
        if (rp < 0) rp += DELAY_BUF;
        int i0 = (int)rp;
        int i1 = i0 + 1 >= DELAY_BUF ? 0 : i0 + 1;
        e1 = delayBuf[i0] + (rp - i0) * (delayBuf[i1] - delayBuf[i0]);
        e2 = e1;
        if (p.pong) {
          rp = ftWritePos - 2.0f * ftTapeDelay;
          if (rp < 0) rp += DELAY_BUF;
          i0 = (int)rp;
          i1 = i0 + 1 >= DELAY_BUF ? 0 : i0 + 1;
          e2 = delayBuf[i0] + (rp - i0) * (delayBuf[i1] - delayBuf[i0]);
        }
        ftTapeLp += (e2 - ftTapeLp) * 0.35f;  // ~3 kHz lowpass in the feedback path
        delayBuf[ftWritePos] = in + fx::fastTanh(ftTapeLp * 1.2f) * (p.dfb / 1.2f);
      } else {
        int readPos = ftWritePos - p.dSamples;
        if (readPos < 0) readPos += DELAY_BUF;
        e1 = delayBuf[readPos];
        e2 = e1;
        if (p.pong) {
          readPos = ftWritePos - 2 * p.dSamples;
          if (readPos < 0) readPos += DELAY_BUF;
          e2 = delayBuf[readPos];
        }
        delayBuf[ftWritePos] = in + e2 * p.dfb;
      }
      if (++ftWritePos >= DELAY_BUF) ftWritePos = 0;
      float dk = 1.0f - gsEchoDry * p.dmix;  // the echo takes part of the dry signal's place
      l = l * dk + e1 * p.dmix;
      r = r * dk + e2 * p.dmix;
    }

    // Reverb tail also rings on after the hand leaves. Stereo: four combs and their own allpasses per side.
    float drs = sl.dr[i];
    if (p.rmix > 0.001f && p.usePlate) {  // plate (Rings): shimmer feeds it the same way
      float shim = p.shimmer > 0.0001f ? fx::fastTanh(octaveUp.process(ftWetPrev) * p.shimmer) : 0.0f;
      float wl = l + shim + drs, wr = r + shim + drs;
      plateProcess(&wl, &wr, p.plateSize, p.plateDamp);
      ftWetPrev = 0.5f * (wl + wr);
      float rk = 1.0f - gsRevDry * p.rmix;
      l = l * rk + wl * 1.6f * p.rmix;
      r = r * rk + wr * 1.6f * p.rmix;
    } else if (p.rmix > 0.001f || p.drRev > 0.001f) {  // also for the drums alone (a sound without reverb)
      bool own = p.rmix > 0.001f;
      // Shimmer: the previous reverb output an octave up, fed back in (gain-limited)
      float shim = own && p.shimmer > 0.0001f ? fx::fastTanh(octaveUp.process(ftWetPrev) * p.shimmer) : 0.0f;
      float in = ((own ? 0.5f * (l + r) : 0.0f) + shim + drs) * 0.015f, wetL = 0, wetR = 0;
      for (int c = 0; c < 8; c += 2) {
        float o = combBuf[c][combIdx[c]];
        combStore[c] = o * p.damp2 + combStore[c] * p.damp1;
        combBuf[c][combIdx[c]] = in + combStore[c] * p.revFb;
        if (++combIdx[c] >= COMB_LEN[c]) combIdx[c] = 0;
        wetL += o;
        o = combBuf[c + 1][combIdx[c + 1]];
        combStore[c + 1] = o * p.damp2 + combStore[c + 1] * p.damp1;
        combBuf[c + 1][combIdx[c + 1]] = in + combStore[c + 1] * p.revFb;
        if (++combIdx[c + 1] >= COMB_LEN[c + 1]) combIdx[c + 1] = 0;
        wetR += o;
      }
      for (int a = 0; a < 4; a++) {
        float b = apBuf[a][apIdx[a]];
        apBuf[a][apIdx[a]] = wetL + b * 0.5f;
        if (++apIdx[a] >= AP_LEN[a]) apIdx[a] = 0;
        wetL = b - wetL;
        b = apBufR[a][apIdxR[a]];
        apBufR[a][apIdxR[a]] = wetR + b * 0.5f;
        if (++apIdxR[a] >= AP_LEN[a] + AP_SPREAD) apIdxR[a] = 0;
        wetR = b - wetR;
      }
      ftWetPrev = wetL + wetR;
      float rk = 1.0f - gsRevDry * p.rmix, rw = gsRevWet * (own ? p.rmix : p.drRev);
      l = l * rk + wetL * rw;
      r = r * rk + wetR * rw;
    }
    sl.outL[i] = l;
    sl.outR[i] = r;
  }
}

static void fxTailTaskFn(void *) {
  for (;;) {
    while (ftDone != ftWrite) {
      uint32_t t0 = micros();
      fxTailBlock(ftRing[ftDone % FT_RING]);
      ftUsSum += micros() - t0;
      ftBlocks = ftBlocks + 1;
      ftDone = ftDone + 1;
    }
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(5));
  }
}

bool fxTailSetup() {
  ftRing = (FtSlot *)ps_calloc(FT_RING, sizeof(FtSlot));
  if (!ftRing) return false;
  // above Plaits (20): both work three blocks ahead, but the effects cannot render early
  xTaskCreatePinnedToCore(fxTailTaskFn, "fxtail", 2048, nullptr, 21, &ftTask, 0);
  return ftTask != nullptr;
}

// Audio task: the slot to write this block's input into
FtSlot *fxTailIn() {
  return &ftRing[ftWrite % FT_RING];
}

// Audio task, after the input is written: hand it over and get the block from FT_DELAY blocks ago. When core 0
// fell behind (WiFi joining a network holds it ~40 ms), that block goes out without echo/reverb instead of waiting:
// the tail drops out for a moment, the note goes on (waiting stalled the audio core into underruns).
// here = true (Plaits sounds: core 0 is busy with its voice): the effects run right here on the audio core, without
// delay, as soon as core 0 has finished what it had. Plaits + effects + display on core 0 was more than the core could
// do: the idle task starved and the task watchdog restarted the board (2026-10-26).
static int ftRefill = 0;  // blocks after "here" until the pipeline is full again: those go out dry
void fxTailExchange(const FxTailParams &p, float *outL, float *outR, bool here) {
  FtSlot &in = ftRing[ftWrite % FT_RING];
  in.p = p;
  if (here && ftDone == ftWrite) {  // core 0 holds nothing of ours: same state, same code, this core
    fxTailBlock(in);
    memcpy(outL, in.outL, sizeof(in.outL));
    memcpy(outR, in.outR, sizeof(in.outR));
    ftRefill = FT_DELAY;
    return;
  }
  uint32_t n = ftWrite;
  ftWrite = n + 1;
  xTaskNotifyGive(ftTask);
  if (n < FT_DELAY || ftRefill > 0) {  // the pipeline fills: this block dry (its input), no stale blocks
    if (ftRefill > 0) ftRefill--;
    memcpy(outL, in.inL, sizeof(in.inL));
    memcpy(outR, in.inR, sizeof(in.inR));
    return;
  }
  FtSlot &o = ftRing[(n - FT_DELAY) % FT_RING];
  bool done = ftDone > n - FT_DELAY;
  memcpy(outL, done ? o.outL : o.inL, sizeof(o.outL));
  memcpy(outR, done ? o.outR : o.inR, sizeof(o.outR));
  if (!done) ftLate = ftLate + 1;
}
