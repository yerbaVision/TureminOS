// Display visuals: a wave picture (oscilloscope) in the menu and four play view backgrounds
// ("vis": 1 wave, 2 particles, 3 spectrum, 4 stereo).
// The audio task copies only what the shown visual needs into one ring in internal RAM (synth_wifi.ino,
// visMode: 1 the voice after drive, filter and voice filter, before modulation effects, echo and reverb;
// 2 the output as mono; 3 the output left/right). Analysis and drawing run here, in the display task on
// core 0. Under high processor load the visuals slow down (visFramePeriod).

float *visWork = nullptr;  // PSRAM scratch: 4 x VIS_N floats (snapshots, FFT)
float visLevel = 0;        // RMS of the output, smoothed (particles, frame rate)

struct Spark {
  float x, y, vx, vy, life, maxLife;
  float pos;  // colour: pitch position like the board LED (pitchColor)
};
const int MAX_SPARKS = 200;
Spark *sparks = nullptr;  // PSRAM (internal RAM is for the network)
int sparkCount = 0;

void visAlloc() {
  visWork = (float *)ps_calloc(VIS_N * 4, sizeof(float));
  sparks = (Spark *)ps_calloc(MAX_SPARKS, sizeof(Spark));
  if (!visWork || !sparks) Serial.println("Visual buffers: no PSRAM");
}

// Which signal the shown visual needs (0 = none)
int visWantMode() {
  if (menuOpen) return menuScopeShown() ? 1 : 0;
  switch ((int)params[P_VIS]) {
    case 1: return 1;
    case 3: return 2;
    case 4: return 3;
    default: return 0;  // particles: only the level
  }
}

// Ready when the ring holds the wanted signal long enough (a mode change refills it in ~50 ms)
bool visReady(int mode) {
  static int lastMode = -1;
  static uint32_t since = 0;
  if (mode != lastMode) {
    lastMode = mode;
    since = millis();
  }
  return visMode == mode && millis() - since > 80;
}

// The newest n samples (oldest first) as -1..1. Modes 1/2: one signal; mode 3: left to dst, right to dst2.
void visSnap(float *dst, int n, float scale) {
  uint32_t wp = visWrite;
  for (int k = 0; k < n; k++) dst[k] = visRing[(wp - n + k) & (VIS_N - 1)] * scale;
}

void visSnapStereo(float *l, float *r, int n) {
  uint32_t wp = visWrite;
  for (int k = 0; k < n; k++) {
    int j = ((wp - n + k) & (VIS_N / 2 - 1)) * 2;
    l[k] = visRing[j] * (1.0f / 32000);
    r[k] = visRing[j + 1] * (1.0f / 32000);
  }
}

uint16_t mix565(uint16_t a, uint16_t b, float t) {  // t = 1: a, t = 0: b
  t = constrain(t, 0.0f, 1.0f);
  int r = ((a >> 11) * t + (b >> 11) * (1 - t)), g = (((a >> 5) & 63) * t + ((b >> 5) & 63) * (1 - t)),
      bl = ((a & 31) * t + (b & 31) * (1 - t));
  return (r << 11) | (g << 5) | bl;
}

// Output level (the audio task's last block), smoothed
void visMeasureLevel() {
  float rms = visOutRms;
  visLevel += (rms - visLevel) * (rms > visLevel ? 0.6f : 0.15f);
}

// ---------- wave picture ----------
// Live: two cycles of the played note (one for very low notes), started at a rising zero crossing. Of the
// crossings in the last cycle the one most like the previous picture wins, so the wave stands still and
// only changes its shape. Without sound: a preview of the synth waves (oscillator, pulse width, noise,
// drive, filter and voice filter at 220 Hz), otherwise the last live picture, dimmed.
bool visPreviewable(int wave) {
  return wave <= 4 || wave == W_WAVETABLE || wave == W_THEREMIN || wave == W_JUNO || wave == W_QUENA || wave == W_PANFLUTE || wave == W_SHEPARD;
}

void visPreview(float *dst, int w) {
  int wave = constrain((int)params[P_WAVE], 0, WAVE_COUNT - 1);
  const float hz = 220.0f, dt = hz / SAMPLE_RATE;
  const int per = (int)(SAMPLE_RATE / hz), total = per * 8;
  float *buf = visWork + VIS_N * 2;
  float noiseMix = params[P_NOISE], oscMix = 1 - noiseMix;
  float drive = params[P_FXDRIVE] > 0.5f ? (float)params[P_DRIVE] : 0;
  int dmode = (int)params[P_DMODE];
  float odGain = 1 + drive * 20, odNorm = 1 / fx::fastTanh(odGain), distGain = 1 + drive * 40, fuzzGain = 1 + drive * 80;
  bool filtOn = params[P_FXFILT] > 0.5f;
  int ftype = filtOn ? (int)params[P_FTYPE] : 0;
  float fc = fminf(params[P_CUT] * powf(2.0f, params[P_KTRACK] * (57 - 60) / 12.0f), 16000.0f);
  float g = tanf(PI_F * fmaxf(fc, 30.0f) / SAMPLE_RATE), k = 1.4142f * (1 - (float)params[P_RES]) + 0.02f;
  float a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2, ic1 = 0, ic2 = 0, dcX = 0, dcY = 0;
  bool formOn = params[P_FXFORM] > 0.5f;
  static fx::Formant form;
  form.reset();
  if (formOn) form.setBlock(params[P_FVOWEL], (int)params[P_FVOICE]);
  float formMix = params[P_FMIX];
  static uint32_t rng = 22222;
  float ph = 0;
  for (int i = 0; i < total; i++) {
    float s = osc(wave, ph, dt);
    if (noiseMix > 0.001f) {
      rng ^= rng << 13;
      rng ^= rng >> 17;
      rng ^= rng << 5;
      s = s * oscMix + noiseMix * ((int32_t)rng * (1.0f / 2147483648.0f));
    }
    advance(ph, dt);
    if (drive > 0.01f) {
      if (dmode == 0) s = fx::fastTanh(s * odGain) * odNorm;
      else if (dmode == 1) {
        float x = constrain(s * distGain, -1.5f, 1.5f);
        s = x - x * x * x * (4.0f / 27.0f);
      } else s = constrain(s * fuzzGain + 0.25f * drive, -0.7f, 1.0f) * 0.7f;
    }
    float d = s - dcX + 0.995f * dcY;
    dcX = s;
    dcY = d;
    s = d;
    if (filtOn) {
      float v3 = s - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
      ic1 = 2 * v1 - ic1;
      ic2 = 2 * v2 - ic2;
      s = ftype == 0 ? v2 : ftype == 1 ? v1 : s - k * v1 - v2;
    }
    if (formOn) s += (form.process(s) * 2.5f - s) * formMix;
    buf[i] = s;
  }
  float peak = 0.05f;
  const float *src = buf + total - 2 * per;
  for (int x = 0; x < w; x++) {
    float pos = (float)x * (2 * per - 1) / (w - 1);
    int i0 = (int)pos;
    float fr = pos - i0;
    dst[x] = src[i0] + fr * (src[min(i0 + 1, 2 * per - 1)] - src[i0]);
    peak = fmaxf(peak, fabsf(dst[x]));
  }
  for (int x = 0; x < w; x++) dst[x] *= 0.9f / peak;
}

// state: 0 nothing to show, 1 live, 2 preview, 3 last live picture
int visWaveTrace(float *dst, int w) {
  static float prev[32];  // the last live picture, coarse (to keep the next one in place)
  static float *last = (float *)heap_caps_calloc(240, sizeof(float), MALLOC_CAP_SPIRAM);  // PSRAM (#87)
  static int lastW = 0;
  static bool havePrev = false;
  static float gainSm = 1;
  const int N = VIS_N;
  float *buf = visWork + VIS_N * 3;
  bool ready = visReady(1);
  if (ready) visSnap(buf, N, 1.0f / 16000);
  float sq = 0;
  for (int i = N - 512; i < N; i++) sq += buf[i] * buf[i];
  if (ready && sqrtf(sq / 512) > 0.004f) {
    float dt = visDt;
    int P = dt > 0 ? (int)(1.0f / dt) : 256;
    P = constrain(P, 8, 900);
    int span = P > 450 ? P : 2 * P;
    int best = N - span, from = N - span - P;
    float bestErr = 1e9f;
    for (int s = max(1, from); s < N - span; s++) {
      if (!(buf[s - 1] < 0 && buf[s] >= 0)) continue;
      if (!havePrev) {
        best = s;  // newest crossing
        continue;
      }
      float err = 0;
      for (int j = 0; j < 32; j++) err += fabsf(buf[s + j * (span - 1) / 31] * gainSm - prev[j]);
      if (err < bestErr) {
        bestErr = err;
        best = s;
      }
    }
    float peak = 0.02f;
    for (int i = best; i < best + span; i++) peak = fmaxf(peak, fabsf(buf[i]));
    float want = 0.9f / peak;  // fills the box; follows quickly when louder, slowly when quieter
    gainSm += (want - gainSm) * (want < gainSm ? 0.5f : 0.12f);
    for (int x = 0; x < w; x++) {
      float pos = best + (float)x * (span - 1) / (w - 1);
      int i0 = (int)pos;
      float fr = pos - i0;
      dst[x] = constrain((buf[i0] + fr * (buf[i0 + 1] - buf[i0])) * gainSm, -1.1f, 1.1f);
    }
    for (int j = 0; j < 32; j++) prev[j] = buf[best + j * (span - 1) / 31] * gainSm;
    havePrev = true;
    lastW = min(w, 240);
    memcpy(last, dst, lastW * sizeof(float));
    return 1;
  }
  havePrev = false;
  if (visPreviewable((int)params[P_WAVE])) {
    visPreview(dst, w);
    return 2;
  }
  if (lastW == w) {
    memcpy(dst, last, w * sizeof(float));
    return 3;
  }
  return 0;
}

void visDrawTrace(const float *y, int w, int x0, int yc, float amp, uint16_t col, bool thick) {
  for (int x = 1; x < w; x++) {
    int ya = yc - (int)(y[x - 1] * amp), yb = yc - (int)(y[x] * amp);
    frame.drawLine(x0 + x - 1, ya, x0 + x, yb, col);
    if (thick) frame.drawLine(x0 + x - 1, ya + 1, x0 + x, yb + 1, col);
  }
}

// Menu: the box under the rows of Sound and Effects ("mscope")
bool menuScopeShown() {
  return menuOpen && menuLevel == L_SECTION && (menuSection == 0 || menuSection == 2) && params[P_MSCOPE] > 0.5f;
}

void drawMenuScope(int y, int h) {
  drawMenuScopeAt(SAFE_L - 6, y, SAFE_R - SAFE_L + 12, h);
}

void drawMenuScopeAt(int x, int y, int w, int h) {
  const int tw = min(w - 12, 200);
  frame.fillRoundRect(x, y, w, h, 8, C_PANEL);
  frame.drawFastHLine(x + 6, y + h / 2, tw, C_LINE);
  static float *tr = (float *)heap_caps_calloc(200, sizeof(float), MALLOC_CAP_SPIRAM);
  int st = visWaveTrace(tr, tw);
  frame.setFont(&fonts::Font0);
  frame.setTextDatum(textdatum_t::top_left);
  frame.setTextColor(C_MUTED);
  if (st == 0) {
    frame.setTextDatum(textdatum_t::middle_center);
    frame.drawString("play a note to see the wave", x + w / 2, y + h / 2);
    return;
  }
  visDrawTrace(tr, tw, x + 6, y + h / 2, (h / 2 - 5) / 1.1f, st == 1 ? C_ACCENT : st == 2 ? C_AMBER : C_MUTED, true);
  frame.drawString(st == 1 ? "LIVE" : st == 2 ? "PREVIEW" : "LAST NOTE", x + 8, y + 4);
}

// ---------- play view backgrounds ----------
// Area between the hand gauges, under the header and above the chips. Drawn first, dimmed, so the
// note and the texts on top stay readable. Area from the play view geometry (pg, display.ino).

void visDrawWave() {
  static float *tr = (float *)heap_caps_calloc(240, sizeof(float), MALLOC_CAP_SPIRAM);
  int w = min(pg.vx1 - pg.vx0, 240), st = visWaveTrace(tr, w);
  if (!st) return;
  visDrawTrace(tr, w, pg.vx0, (pg.vy0 + pg.vy1) / 2, 62, mix565(st == 1 ? C_ACCENT : C_MUTED, C_BG, st == 1 ? 0.55f : 0.35f), true);
}

// Spectrum: 20 bars, log spaced 50 Hz .. 14 kHz, fast up and slow down, with falling peak dots
void visDrawSpectrum() {
  const int NFFT = 1024, BANDS = 20;
  static int edge[BANDS + 1];
  static float bar[BANDS], peak[BANDS];
  static bool init = false;
  if (!init) {
    int prev = 0;
    for (int b = 0; b <= BANDS; b++) {
      float f = 50.0f * powf(14000.0f / 50.0f, (float)b / BANDS);
      edge[b] = max(prev + 1, (int)(f * NFFT / SAMPLE_RATE));
      prev = edge[b];
    }
    init = true;
  }
  float *re = visWork, *im = visWork + VIS_N;
  float *hann = visWork + VIS_N * 2;  // window, made again each frame (the slot is shared with the preview)
  for (int i = 0; i < NFFT; i++) hann[i] = 0.5f - 0.5f * cosf(2 * PI_F * i / (NFFT - 1));
  bool ready = visReady(2);
  if (ready) visSnap(re, NFFT, 1.0f / 32000);
  for (int i = 0; i < NFFT; i++) {
    re[i] = ready ? re[i] * hann[i] : 0;
    im[i] = 0;
  }
  wt::fft(re, im, NFFT, false);
  const int VX0 = pg.vx0, VX1 = pg.vx1, VY0 = pg.vy0, VY1 = pg.vy1;
  const int bw = (VX1 - VX0) / BANDS;
  for (int b = 0; b < BANDS; b++) {
    float m = 0;
    for (int i = edge[b]; i < edge[b + 1] && i < NFFT / 2; i++) m = fmaxf(m, re[i] * re[i] + im[i] * im[i]);
    float db = 10 * log10f(m / (NFFT * NFFT / 16.0f) + 1e-12f);  // 0 dB = a full-scale sine
    float v = constrain((db + 60) / 60, 0.0f, 1.0f);
    bar[b] += (v - bar[b]) * (v > bar[b] ? 0.7f : 0.25f);
    peak[b] = fmaxf(peak[b] - 0.02f, bar[b]);
    int h = (int)(bar[b] * (VY1 - VY0 - 10)), x = VX0 + b * bw;
    float t = (float)b / (BANDS - 1);
    uint16_t c = mix565(mix565(C_AMBER, C_ACCENT, t), C_BG, 0.32f);
    if (h > 1) frame.fillRect(x + 1, VY1 - h, bw - 2, h, c);
    if (peak[b] > 0.02f) frame.drawFastHLine(x + 1, VY1 - (int)(peak[b] * (VY1 - VY0 - 10)) - 2, bw - 2, mix565(C_TEXT, C_BG, 0.35f));
  }
}

// Stereo: left/right as a figure (goniometer). Mono = a vertical line, wide sound = a wide cloud.
void visDrawStereo() {
  const int n = 640, cx = pg.cx, cy = (pg.vy0 + pg.vy1) / 2, rad = min(70, (pg.vy1 - pg.vy0) / 2 - 4);
  float *l = visWork, *r = visWork + VIS_N;
  if (!visReady(3)) return;
  visSnapStereo(l, r, n);
  static float gainSm = 1;
  float peak = 0.03f;
  for (int i = 0; i < n; i++) peak = fmaxf(peak, fmaxf(fabsf(l[i]), fabsf(r[i])));
  float want = 0.75f / peak;
  gainSm += (want - gainSm) * (want < gainSm ? 0.5f : 0.08f);
  uint16_t axis = mix565(C_LINE, C_BG, 0.6f);
  frame.drawLine(cx - rad, cy - rad, cx + rad, cy + rad, axis);  // L axis
  frame.drawLine(cx + rad, cy - rad, cx - rad, cy + rad, axis);  // R axis
  int px = 0, py = 0;
  for (int i = 0; i < n; i++) {
    float mid = (l[i] + r[i]) * 0.7071f * gainSm, side = (l[i] - r[i]) * 0.7071f * gainSm;
    int x = cx + (int)(constrain(side, -1.0f, 1.0f) * rad), y = cy - (int)(constrain(mid, -1.0f, 1.0f) * rad);
    if (i) frame.drawLine(px, py, x, y, mix565(C_ACCENT, C_BG, 0.15f + 0.4f * i / n));  // newest brightest
    px = x;
    py = y;
  }
}

// Particles: sparks fly from the pitch hand into the middle, coloured by the note (low warm, high cool),
// more and faster the louder it plays. The mod hand swirls them, new notes and beats burst from the
// note. No hand: a few slow embers.

void sparkAdd(float x, float y, float vx, float vy, float life, float pos) {
  if (!sparks || sparkCount >= MAX_SPARKS) return;
  sparks[sparkCount++] = {x, y, vx, vy, life, life, constrain(pos, 0.0f, 1.0f)};
}

float visRnd(float a, float b) {
  return a + (b - a) * (esp_random() & 0xFFFF) * (1.0f / 65535.0f);
}

void visDrawParticles() {
  static uint32_t lastMs = 0, lastBeatSeen = 0;
  static int lastNote = -1000, lastStep = -1;
  static float spawnAcc = 0;
  uint32_t now = millis();
  float dt = lastMs ? constrain((now - lastMs) * 0.001f, 0.0f, 0.1f) : 0.04f;
  lastMs = now;

  bool drSolo = drumSolo();
  bool hand = drSolo ? (bool)drumHandPresent : (bool)handPresent;
  bool pitchRight = params[P_SWAPSENS] > 0.5f;
  float col = pitchPos;  // same colour as the board LED: low blue, middle green, high red
  const int VX0 = pg.vx0, VX1 = pg.vx1, VY0 = pg.vy0, VY1 = pg.vy1;
  int handY = pg.gB - (int)((pg.gB - pg.gT) * constrain((float)handT, 0.0f, 1.0f));
  bool mod = params[P_S2ON] > 0.5f && oscS2Hand;
  float swirl = mod ? (0.6f + 2.4f * oscS2) * (pitchRight ? 1 : -1) : 0;  // rad/s

  // Spawning
  float lvl = visLevel;
  float rate = hand ? 45 + lvl * 600 : lvl > 0.01f ? lvl * 300 : 5;
  spawnAcc += rate * dt;
  while (spawnAcc >= 1) {
    spawnAcc -= 1;
    if (hand && !drSolo) {
      float dir = pitchRight ? -1 : 1, sp = visRnd(45, 110) * (0.7f + lvl * 3);
      sparkAdd(pitchRight ? VX1 - 2 : VX0 + 2, handY + visRnd(-5, 5), dir * sp, visRnd(-30, 30), visRnd(1.0f, 2.2f), col + visRnd(-0.04f, 0.04f));
    } else {
      sparkAdd(visRnd(VX0, VX1), VY1 - 2, visRnd(-8, 8), -visRnd(12, 30), visRnd(2.0f, 3.5f), col + visRnd(-0.06f, 0.06f));
    }
  }
  // Bursts: a new note, a beat (metronome, drums)
  int nn = (int)roundf((float)targetSemi);
  bool burst = false;
  if (hand && !drSolo && nn != lastNote) burst = lastNote > -1000;
  if (hand) lastNote = nn;
  if (lastBeatMs != lastBeatSeen) {
    burst |= lastBeatSeen != 0 && now - lastBeatMs < 200;
    lastBeatSeen = lastBeatMs;
  }
  int step = drumSeq.beatStep;
  if (params[P_DRUMS] > 0.5f && step >= 0 && step / 4 != lastStep / 4 && step % 4 == 0) burst = true;
  lastStep = step;
  if (drSolo && now - drumLastHitMs < 60) burst = true;
  if (burst) {
    int n = 10 + (int)(lvl * 40);
    for (int i = 0; i < n; i++) {
      float a = visRnd(0, 2 * PI_F), sp = visRnd(50, 130);
      sparkAdd(pg.cx, pg.noteY, cosf(a) * sp, sinf(a) * sp, visRnd(0.5f, 1.0f), col + visRnd(-0.08f, 0.08f));
    }
  }

  // Motion and drawing
  float drag = 1 - 0.7f * dt, cs = cosf(swirl * dt), sn = sinf(swirl * dt);
  frame.setClipRect(VX0 - 4, VY0, VX1 - VX0 + 8, VY1 - VY0);
  int keep = 0;
  for (int i = 0; i < sparkCount; i++) {
    Spark p = sparks[i];
    p.life -= dt;
    if (p.life <= 0) continue;
    if (swirl != 0) {  // turn the velocity: the sparks curl around
      float vx = p.vx * cs - p.vy * sn;
      p.vy = p.vx * sn + p.vy * cs;
      p.vx = vx;
    }
    p.vx *= drag;
    p.vy = p.vy * drag - 14 * dt;  // embers rise
    p.x += p.vx * dt;
    p.y += p.vy * dt;
    if (p.x < VX0 - 6 || p.x > VX1 + 6 || p.y < VY0 - 6 || p.y > VY1 + 6) continue;
    float a = p.life / p.maxLife;
    float cr, cg, cb;
    pitchColor(p.pos, cr, cg, cb);
    float mx = fmaxf(cr, fmaxf(cg, cb));  // full brightness, same hue as the LED
    uint16_t c = mix565(frame.color565(cr / mx * 255, cg / mx * 255, cb / mx * 255), C_BG, 0.2f + 0.7f * a);
    int sz = a > 0.7f ? 3 : a > 0.35f ? 2 : 1;  // young sparks are bigger
    frame.fillRect((int)p.x - sz / 2, (int)p.y - sz / 2, sz, sz, c);
    sparks[keep++] = p;
  }
  sparkCount = keep;
  frame.clearClipRect();
}

void drawPlayVisual() {
  if (!visWork || (int)params[P_VIS] <= 0) return;
  visMeasureLevel();
  if (figureId()) return;  // a picture of the sound (figures.ino) takes the middle: no background visual
  switch ((int)params[P_VIS]) {
    case 1: visDrawWave(); break;
    case 2: visDrawParticles(); break;
    case 3: visDrawSpectrum(); break;
    case 4: visDrawStereo(); break;
    default: break;
  }
}

// Time between frames while something moves (ms), 0 = draw only on changes. ~25 fps while playing,
// slower when nothing sounds (the embers, a fading reverb tail).
uint32_t visFramePeriod() {
  if (params[P_DISP] < 0.5f || !visWork || otaActive || tutStep >= 0 || qrPage >= 0) return 0;
  // Drawing costs the audio core a little too (shared memory): under load fewer frames
  int fps = cpuLoadPct >= 90 ? 4 : cpuLoadPct >= 80 ? 8 : visFps;
  // Plaits renders on core 0 next to the display: 12 fps leave it room (at 20 fps it came late now and then)
  if ((int)params[P_WAVE] == W_PLAITS || (int)params[P_WAVE] == W_KR106) fps = min(fps, 12);
  if (menuOpen) return menuScopeShown() ? 1000 / fps : 0;
  if ((int)params[P_VIS] <= 0) return 0;
  bool busy = handPresent || drumHandPresent || oscS2Hand || visLevel > 0.003f;
  return busy ? 1000 / fps : max(90, 1000 / fps);
}
