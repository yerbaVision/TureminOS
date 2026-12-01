// LED rings around the two sensors (2 x WS2812, 12 LEDs each, chained: ring 1 = left, ring 2 = right) on GPIO 47 via
// a 74AHCT125 level shifter (WIRING.md). The RMT peripheral sends the bits, so the timing does not depend on the CPU.
// Own task on core 0, 100 frames/s (with temporal dithering, so fades are smooth even at low brightness): the RMT refill interrupt runs on the core that started it, on core 1 it cost the
// audio task ~50 us per block. The RMT sends from DMA: the whole frame (576 symbols) lies in one buffer, no refill
// interrupt. Before (3 RMT blocks = 144 symbols, Arduino rmtWrite) the refill interrupt is not cache safe in this core
// (CONFIG_RMT_ISR_IRAM_SAFE off): during every flash write (autosave etc., which wait until nothing plays) it stalled,
// the frame broke off and the rings flickered "when nothing happens".
// Modes (ringmode, LIGHT_MODE_NAMES): 0 Hands (pitch ring in the note's colour with a pointer, mod ring fills with the
// mod value), 1 Glow (ringhue, brighter as the hand comes closer), 2 Rainbow (hue follows the hands), 3 Orbit (comets,
// faster with the hand), 4 Beat (pulse on the transport beat, bar position goes round), 5 Level (output meter),
// 6 Lamp (ringhue, steady), 7 Drums (every drum hit: kick = both rings flash in their colours, snare / clap = white
// flash, closed hat = a dot steps round, open hat / crash = a long shimmer, tom / perc = a spark; drums.h hitCount). Every tap of tap tempo flashes. Start: orange wipe, then orange breathing that answers
// the hands until the welcome chime is over, then a fade into the mode.
// Standby glow (ringidle): off = Hands, Glow, Rainbow and Orbit stay dark without hands (Beat, Level, Lamp unchanged).
// Volume thumbwheel (GPIO 7) at the end of this file.

extern volatile float oscS2;          // osc.ino: mod sensor position 0..1 (hand higher = more)
extern volatile bool oscS2Hand;       // osc.ino: a hand over the mod sensor

const int RING_PIN = 47;
const int LIGHT_LEDS = 2 * RING_LEDS;
const float RING_MAX_SUM = 255.0f * 3 * LIGHT_LEDS * 0.25f;  // all channels together: ~1/4 of full white, ~0.35 A
const float LIGHT_MIN = 3.0f;                                // lowest level of a lit LED (of 255)
const float ORANGE[3] = {1.0f, 0.28f, 0.03f};                // logo orange (#FF5A1F) as the LEDs show it

static rmt_data_t ringBits[LIGHT_LEDS * 24];
static rmt_channel_handle_t ringChan = nullptr;
static rmt_encoder_handle_t ringEnc = nullptr;
static const rmt_transmit_config_t RING_TX = {};
static bool lightsReady = false;
volatile uint32_t lightFrames = 0;
volatile uint32_t lightTestUntil = 0;   // "lights test": colour chase on every LED
static uint32_t lightsStartMs = 0;

static void hsvToRgb(float h, float s, float v, float *c) {
  h = (h - floorf(h)) * 6.0f;
  int i = (int)h;
  float f = h - i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
  const float tab[6][3] = {{v, t, p}, {q, v, p}, {p, v, t}, {p, q, v}, {t, p, v}, {v, p, q}};
  for (int k = 0; k < 3; k++) c[k] = tab[i % 6][k];
}

static void ringSet(float (*px)[3], int i, const float *c, float level) {
  for (int k = 0; k < 3; k++) px[i][k] = c[k] * level;
}

// Soft dot at position pos (0..1 round the ring, fractional), width in LEDs: adds onto the ring
static void ringDot(float (*px)[3], float pos, const float *c, float level, float width) {
  float centre = pos * RING_LEDS;
  for (int i = 0; i < RING_LEDS; i++) {
    float d = fabsf(i - centre);
    d = fminf(d, RING_LEDS - d);
    float w = 1.0f - d / width;
    if (w > 0)
      for (int k = 0; k < 3; k++) px[i][k] += c[k] * level * w;
  }
}

// Arc from the top, frac 0..1 of the ring, the last LED partly lit
static void ringArc(float (*px)[3], float frac, const float *c, float level, float rest) {
  float n = constrain(frac, 0.0f, 1.0f) * RING_LEDS;
  for (int i = 0; i < RING_LEDS; i++) {
    float on = constrain(n - i, 0.0f, 1.0f);
    for (int k = 0; k < 3; k++) px[i][k] = c[k] * (rest + (level - rest) * on);
  }
}

// Comet: bright head at pos, tail behind it
static void ringComet(float (*px)[3], float pos, const float *c, float level) {
  for (int i = 0; i < RING_LEDS; i++) {
    float behind = pos * RING_LEDS - i;
    behind -= floorf(behind / RING_LEDS) * RING_LEDS;    // 0 = head, grows backwards
    float w = behind < 1 ? 1 - behind * 0.3f : expf(-(behind - 1) * 0.9f) * 0.7f;
    for (int k = 0; k < 3; k++) px[i][k] = c[k] * level * w;
  }
}

// One picture: px[0] = pitch ring, px[1] = mod ring; t = seconds
static void lightsPicture(float (*pp)[3], float (*pm)[3], float t, float pitchAmt, float modAmt) {
  static float levelSm = 0, phase[2] = {0, 0};
  int mode = constrain((int)params[P_RINGMODE], 0, LIGHT_MODE_COUNT - 1);
  // each ring its own colour (ringhue = pitch ring, ringhue2 = mod ring): its glow without hands and Glow/Orbit/Beat/Lamp
  float note[3], user[3], user2[3], mod[3] = {0.0f, 0.45f, 1.0f}, idleCol[3], idleCol2[3];
  pitchColor(pitchPos, note[0], note[1], note[2]);
  hsvToRgb(params[P_RINGHUE], 1, 1, user);
  hsvToRgb(params[P_RINGHUE2], 1, 1, user2);
  for (int k = 0; k < 3; k++) {
    idleCol[k] = user[k];
    idleCol2[k] = user2[k];
  }
  if (alles1On()) {  // Alles1 mode: the portal's two colours
    const Portal &p = PORTALS[portalIdx()];
    for (int k = 0; k < 3; k++) {
      idleCol[k] = idleCol2[k] = user[k] = user2[k] = p.ringA[k];
      mod[k] = p.ringB[k];
    }
  }
  float pitchNear = pitchAmt * (0.25f + 0.75f * pitchPos);           // hand near = high note = bright
  float modNear = modAmt * (0.25f + 0.75f * (1.0f - s2Dist));
  // steady glow without hands (breathing at this level stepped between 0 and 1 of 255: flicker); off = dark until a hand comes
  float idle = params[P_RINGIDLE] > 0.5f ? 0.1f : 0.0f;
  switch (mode) {
    case 0: {  // Hands
      // the idle orange glow and the hand's picture blend into each other with the hand's (smoothed) presence
      float base[3];
      for (int k = 0; k < 3; k++) base[k] = idleCol[k] * (1 - pitchAmt) + note[k] * pitchAmt;
      for (int i = 0; i < RING_LEDS; i++) ringSet(pp, i, base, idle * (1 - pitchAmt) + pitchNear * 0.3f);
      if (pitchAmt > 0.01f) ringDot(pp, pitchPos, note, pitchAmt, 1.6f);
      float arc[RING_LEDS][3];
      ringArc(arc, oscS2, mod, 0.15f + 0.85f * modAmt, 0.04f);
      for (int i = 0; i < RING_LEDS; i++)
        for (int k = 0; k < 3; k++) pm[i][k] = arc[i][k] * modAmt + (alles1On() ? mod[k] : idleCol2[k]) * idle * (1 - modAmt);
      break;
    }
    case 1:  // Glow
      for (int i = 0; i < RING_LEDS; i++) {
        ringSet(pp, i, user, idle + pitchNear * 0.9f);
        ringSet(pm, i, user2, idle + modNear * 0.9f);
      }
      break;
    case 2: {  // Rainbow: turns slowly by itself, the hands pick the colour
      for (int i = 0; i < RING_LEDS; i++) {
        float c[3];
        hsvToRgb(i / (float)RING_LEDS + t * 0.05f, 1, 1, c);
        ringSet(pp, i, c, idle * 1.2f * (1 - pitchAmt));
        ringSet(pm, i, c, idle * 1.2f * (1 - modAmt));
        if (pitchAmt > 0.01f) {
          hsvToRgb(0.66f * (1 - pitchPos) + (i - RING_LEDS / 2) * 0.01f, 1, 1, c);
          for (int k = 0; k < 3; k++) pp[i][k] += c[k] * pitchAmt * (0.3f + 0.7f * pitchPos);
        }
        if (modAmt > 0.01f) {
          hsvToRgb(oscS2 * 0.85f + (i - RING_LEDS / 2) * 0.01f, 1, 1, c);
          for (int k = 0; k < 3; k++) pm[i][k] += c[k] * modAmt * (0.3f + 0.7f * oscS2);
        }
      }
      break;
    }
    case 3: {  // Orbit: comets, faster as the hand comes closer
      static float last = 0;
      float dt = constrain(t - last, 0.0f, 0.1f);
      last = t;
      phase[0] += dt * (0.15f + 1.8f * pitchNear);
      phase[1] -= dt * (0.15f + 1.8f * modNear);                       // the mod ring turns the other way
      ringComet(pp, phase[0], pitchAmt > 0.01f ? note : user, idle * 2.5f + 0.75f * pitchAmt);
      ringComet(pm, phase[1], user2, idle * 2.5f + 0.75f * modAmt);
      break;
    }
    case 4: {  // Beat: flash on every beat (beat 1 white), a dot goes round once per bar
      int beats = max(1, (int)params[P_MBEATS]);
      float b = transportBeat, frac = b - floorf(b);
      bool one = ((int)floorf(b) % beats) == 0;
      float flash = expf(-frac * 7.0f);
      float white[3] = {1, 0.8f, 0.6f};
      const float *c = pitchAmt > 0.01f ? note : user;
      float bar = fmodf(b, (float)beats) / beats;
      for (int i = 0; i < RING_LEDS; i++) {
        ringSet(pp, i, one ? white : c, 0.04f + flash * (one ? 0.7f : 0.45f));
        ringSet(pm, i, one ? white : user2, 0.04f + flash * (one ? 0.7f : 0.45f));
      }
      ringDot(pp, bar, c, 0.8f, 1.3f);
      ringDot(pm, bar, user2, 0.8f, 1.3f);
      break;
    }
    case 5: {  // Level meter of the output (both rings)
      float rms = visOutRms;
      float lvl = rms > 1e-5f ? constrain((20.0f * log10f(rms) + 48.0f) / 48.0f, 0.0f, 1.0f) : 0;
      levelSm = lvl > levelSm ? lvl : levelSm * 0.96f + lvl * 0.04f;   // fast up, slow down
      for (int i = 0; i < RING_LEDS; i++) {
        float on = constrain(levelSm * RING_LEDS - i, 0.0f, 1.0f), f = (i + 0.5f) / RING_LEDS;
        float c[3] = {f < 0.6f ? 0.1f : 1.0f, f < 0.6f ? 1.0f : f < 0.85f ? 0.45f : 0.0f, 0.0f};
        ringSet(pp, i, c, 0.03f + 0.97f * on);
        ringSet(pm, i, c, 0.03f + 0.97f * on);
      }
      break;
    }
    case 7: {  // Drums: the rings play along with every hit
      static uint16_t seen[drums::NUM_DRUMS] = {};
      static float env[drums::NUM_DRUMS] = {}, hatPos = 0, sparkPos = 0;
      static float last = 0;
      float dt = constrain(t - last, 0.0f, 0.1f);
      last = t;
      for (int d = 0; d < drums::NUM_DRUMS; d++) {
        uint16_t c = drums::hitCount[d];
        if (c != seen[d]) {
          seen[d] = c;
          float v = fabsf(drums::hitVel[d]);
          env[d] = fmaxf(env[d], 0.35f + 0.65f * v);
          if (d == drums::CHH) hatPos = fmodf(hatPos + 2.0f / RING_LEDS, 1.0f);  // the hat dot steps two LEDs
          if (d == drums::TOM || d == drums::PERC) sparkPos = (esp_random() % RING_LEDS) / (float)RING_LEDS;
        }
      }
      // how fast each one fades: kick short and hard, open hat / crash long
      const float FALL[drums::NUM_DRUMS] = {9.0f, 7.0f, 14.0f, 2.5f, 7.0f, 8.0f, 6.0f};
      for (int d = 0; d < drums::NUM_DRUMS; d++) env[d] *= expf(-FALL[d] * dt);
      const float *c = pitchAmt > 0.01f ? note : user;
      float white[3] = {1, 0.85f, 0.7f};
      float kick = env[drums::KICK], snare = fmaxf(env[drums::SNARE], env[drums::CLAP]), open = env[drums::OHH];
      for (int i = 0; i < RING_LEDS; i++) {
        ringSet(pp, i, c, 0.03f + kick * 0.85f);
        ringSet(pm, i, user2, 0.03f + kick * 0.85f);
        for (int k = 0; k < 3; k++) {
          pp[i][k] += white[k] * snare * 0.55f + user2[k] * open * 0.3f;
          pm[i][k] += white[k] * snare * 0.55f + c[k] * open * 0.3f;
        }
      }
      ringDot(pp, hatPos, white, env[drums::CHH] * 0.9f, 1.2f);
      ringDot(pm, 1.0f - hatPos, white, env[drums::CHH] * 0.9f, 1.2f);
      float spark = fmaxf(env[drums::TOM], env[drums::PERC]);
      ringDot(pp, sparkPos, user2, spark, 1.5f);
      ringDot(pm, fmodf(sparkPos + 0.5f, 1.0f), c, spark, 1.5f);
      break;
    }
    default:  // Lamp
      for (int i = 0; i < RING_LEDS; i++) {
        ringSet(pp, i, user, 1);
        ringSet(pm, i, user2, 1);
      }
  }
}

// Start: orange wipe round both rings (1.2 s), then orange breathing that grows with the hands
static void lightsBoot(float (*pp)[3], float (*pm)[3], float t, float pitchAmt, float modAmt) {
  for (int i = 0; i < RING_LEDS; i++) {
    float wipe = constrain(t / 1.2f * RING_LEDS - i, 0.0f, 1.0f);
    float breath = t < 1.2f ? 1.0f : 0.55f + 0.25f * cosf((t - 1.2f) * 3.0f);
    ringSet(pp, i, ORANGE, wipe * (breath + pitchAmt * 0.6f));
    ringSet(pm, i, ORANGE, wipe * (breath + modAmt * 0.6f));
  }
}

static bool lightsBootOver(uint32_t now) {
  if (now - lightsStartMs > 12000) return true;
  if (welcomeStartMs) return now - welcomeStartMs > 2500;            // after the chime
  return params[P_WELCOME] < 0.5f && now - lightsStartMs > 4000;     // no chime
}

// Soft start (2026-11-04): the breadboard Turemin browned out at power-up (WiFi + chime + rings + a hand's tone on a
// 5 V rail that sags to 4.5 V). The rings stay dark for the first 3 s, fade in over 2 s and run at half brightness
// until the start animation is over.
static const float RING_DARK_S = 3.0f, RING_FADE_S = 2.0f;
static float ringBootGain(uint32_t now) {
  static float cap = 0.5f;
  cap += ((lightsBootOver(now) ? 1.0f : 0.5f) - cap) * 0.02f;          // ~0.5 s from half to full at 100 fps
  float t = (now - lightsStartMs) * 0.001f - RING_DARK_S;
  float g = t <= 0 ? 0.0f : t >= RING_FADE_S ? 1.0f : t / RING_FADE_S;
  return g * g * (3 - 2 * g) * cap;
}

static void lightsSend(float (*px)[3], int rot) {
  // brightness, gamma 2 (the eye), then the current limit over all channels
  static float sleepGain = 1;  // standby: the rings fade out in ~1 s and back in
  sleepGain += ((standbyOn ? 0.0f : 1.0f) - sleepGain) * 0.03f;
  float bri = params[P_RINGBRI] * ringBootGain(millis()) * sleepGain, sum = 0;
  static float out[LIGHT_LEDS][3];
  for (int i = 0; i < LIGHT_LEDS; i++)
    for (int k = 0; k < 3; k++) {
      float v = constrain(px[i][k], 0.0f, 1.0f);
      out[i][k] = v * v * bri * 255.0f;
      sum += out[i][k];
    }
  float scale = sum > RING_MAX_SUM ? RING_MAX_SUM / sum : 1.0f;
  // Floor per ring, not per LED: a dim ring is lifted as a whole until its brightest LED reaches LIGHT_MIN (the
  // picture keeps its proportions) and switches off as a whole (with hysteresis). Per LED, every LED snapped off at
  // its own moment while fading out, which looked random (2026-10-28)
  static bool ringLit[2] = {false, false};
  float lift[2];
  for (int r = 0; r < 2; r++) {
    float rm = 0;
    for (int i = r * RING_LEDS; i < (r + 1) * RING_LEDS; i++) rm = fmaxf(rm, fmaxf(out[i][0], fmaxf(out[i][1], out[i][2])));
    rm *= scale;
    ringLit[r] = rm > (ringLit[r] ? 0.35f : 0.5f);
    lift[r] = !ringLit[r] ? 0 : rm < LIGHT_MIN ? LIGHT_MIN / rm : 1.0f;
  }
  int n = 0;
  for (int led = 0; led < LIGHT_LEDS; led++) {
    int ring = led / RING_LEDS, idx = (led % RING_LEDS + RING_LEDS - rot) % RING_LEDS;
    float *c = out[ring * RING_LEDS + idx];
    // inside a lit ring an LED below 0.35 after the lift stays dark, one below LIGHT_MIN is raised to it (colour kept):
    // the ring's own pattern, so during a fade the same LEDs stay lit until the whole ring goes off
    float m = fmaxf(c[0], fmaxf(c[1], c[2])) * scale * lift[ring], f = scale * lift[ring];
    if (m < 0.35f) f = 0;
    else if (m < LIGHT_MIN) f *= LIGHT_MIN / m;
    bool lifted = lift[ring] > 1.0f;  // at the floor nothing fades: no dithering, it only flickers the weak channels
    // Temporal dithering (error diffusion per channel, 100 frames/s): a fade between two of the few levels left at
    // low brightness alternates them so fast that the eye sees the value in between - fades stop stepping
    static float err[LIGHT_LEDS][3];
    float *e = err[led];
    const int ORDER[3] = {1, 0, 2};  // the LEDs take green, red, blue
    uint8_t grb[3];
    for (int k = 0; k < 3; k++) {
      int ch = ORDER[k];
      float v = c[ch] * f + (lifted ? 0 : e[ch]);
      int q = f > 0 ? constrain((int)floorf(v + 0.5f), 0, 255) : 0;
      e[ch] = f > 0 && !lifted ? constrain(v - q, -1.0f, 1.0f) : 0;
      grb[k] = (uint8_t)q;
    }
    for (int k = 0; k < 3; k++)
      for (int bit = 7; bit >= 0; bit--) {
        bool one = grb[k] & (1 << bit);
        ringBits[n].level0 = 1;
        ringBits[n].duration0 = one ? 8 : 4;   // 10 MHz: 0.8 / 0.4 us high
        ringBits[n].level1 = 0;
        ringBits[n].duration1 = one ? 4 : 8;
        n++;
      }
  }
  rmt_transmit(ringChan, ringEnc, ringBits, n * sizeof(rmt_data_t), &RING_TX);
  rmt_tx_wait_all_done(ringChan, 50);  // ringBits is rewritten in the next frame
}

static void lightsTask(void *) {
  rmt_tx_channel_config_t cfg = {};
  cfg.gpio_num = (gpio_num_t)RING_PIN;
  cfg.clk_src = RMT_CLK_SRC_DEFAULT;
  cfg.resolution_hz = 10000000;
  cfg.mem_block_symbols = LIGHT_LEDS * 24 + 8;  // with DMA: the buffer size, one whole frame
  cfg.trans_queue_depth = 1;
  cfg.flags.with_dma = 1;
  rmt_copy_encoder_config_t ecfg = {};
  if (rmt_new_tx_channel(&cfg, &ringChan) != ESP_OK || rmt_new_copy_encoder(&ecfg, &ringEnc) != ESP_OK ||
      rmt_enable(ringChan) != ESP_OK) {
    emit("ERR lights: RMT init failed");
    vTaskDelete(nullptr);
  }
  lightsReady = true;
  float px[LIGHT_LEDS][3];
  float pitchAmt = 0, modAmt = 0, mix = 0;
  bool wasOn = true;
  TickType_t wake = xTaskGetTickCount();
  for (;;) {
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(10));  // 100 frames/s: smooth fades (dithering below)
    uint32_t now = millis();
    bool on = params[P_RINGS] > 0.5f && !otaActive;
    if (!on) {
      if (wasOn) {  // dark once, then nothing to send
        memset(px, 0, sizeof(px));
        lightsSend(px, 0);
      }
      wasOn = false;
      continue;
    }
    wasOn = true;
    // hands: fast in, slow out
    float pa = handPresent ? 1.0f : 0.0f, ma = oscS2Hand ? 1.0f : 0.0f;
    // hands come in over ~0.3 s and leave over ~1 s (per 20 ms frame), eased: nothing switches on or off
    pitchAmt += (pa - pitchAmt) * (pa > pitchAmt ? 0.036f : 0.0126f);  // per 10 ms frame
    modAmt += (ma - modAmt) * (ma > modAmt ? 0.036f : 0.0126f);
    float pitchEase = pitchAmt * pitchAmt * (3 - 2 * pitchAmt), modEase = modAmt * modAmt * (3 - 2 * modAmt);
    bool pitchRight = params[P_SWAPSENS] > 0.5f;
    float (*pp)[3] = px + (pitchRight ? RING_LEDS : 0), (*pm)[3] = px + (pitchRight ? 0 : RING_LEDS);
    float t = (now - lightsStartMs) * 0.001f;
    if (now < lightTestUntil) {  // test: one colour chases over all 24 LEDs
      memset(px, 0, sizeof(px));
      int head = (now / 80) % LIGHT_LEDS;
      for (int i = 0; i < LIGHT_LEDS; i++) {
        int d = (head - i + LIGHT_LEDS) % LIGHT_LEDS;
        if (d < 4) hsvToRgb(i / (float)LIGHT_LEDS, 1, 1, px[i]);
        for (int k = 0; k < 3; k++) px[i][k] *= d < 4 ? 1.0f - d * 0.25f : 0;
      }
    } else if (gameId) {
      gameLights(px);  // the game's picture (games.ino)
    } else {
      bool boot = !lightsBootOver(now);
      mix = boot ? 0 : fminf(1, mix + 0.0175f);                        // ~0.6 s from the start colour to the mode
      float bootPx[LIGHT_LEDS][3];
      lightsPicture(pp, pm, t, pitchEase, modEase);
      if (mix < 1) {
        lightsBoot(bootPx + (pp - px), bootPx + (pm - px), fmaxf(0.0f, t - RING_DARK_S), pitchEase, modEase);  // wipe after the dark start
        for (int i = 0; i < LIGHT_LEDS; i++)
          for (int k = 0; k < 3; k++) px[i][k] = px[i][k] * mix + bootPx[i][k] * (1 - mix);
      }
      if (lastTapMs && now - lastTapMs < 160) {                        // tap tempo: white flash
        float f = 0.7f * (1.0f - (now - lastTapMs) / 160.0f);
        for (int i = 0; i < LIGHT_LEDS; i++)
          for (int k = 0; k < 3; k++) px[i][k] += f;
      }
    }
    // every LED follows its target softly: quick-ish up (~80 ms), slow down (~600 ms) like embers
    static float shown[LIGHT_LEDS][3];
    for (int i = 0; i < LIGHT_LEDS; i++)
      for (int k = 0; k < 3; k++)
        shown[i][k] = gameId == GAME_SCANNER ? px[i][k]  // the scanner's dot and bar need to be crisp
                      : shown[i][k] + (px[i][k] - shown[i][k]) * (px[i][k] > shown[i][k] ? 0.118f : 0.0165f);
    lightsSend(shown, (int)params[P_RINGROT]);
    lightFrames = lightFrames + 1;
  }
}

void lightsSetup() {
  lightsStartMs = millis();
  xTaskCreatePinnedToCore(lightsTask, "lights", 2816, nullptr, 2, nullptr, 0);
}

// "lights": status; "lights test": 6 s colour chase over all LEDs (wiring check)
void lightsCommand(const char *arg) {
  if (arg && !strcmp(arg, "test")) lightTestUntil = millis() + 6000;
  emitf("LIGHTS %s mode %s bri %.2f pin %d frames %u", !lightsReady ? "error" : params[P_RINGS] > 0.5f ? "on" : "off",
        LIGHT_MODE_NAMES[constrain((int)params[P_RINGMODE], 0, LIGHT_MODE_COUNT - 1)], (float)params[P_RINGBRI], RING_PIN,
        (unsigned)lightFrames);
}

// ---------- volume thumbwheel ----------
// Potentiometer on GPIO 7 (ADC1, works with WiFi). Only when it moves does it set vol, so the app and the encoder
// keep working; the ends snap to 0 and 1. volwheel 0 = pin not read (an open pin would wander).
// 2026-10-29: one reading every 20 ms with a light filter wandered 1-3 % (ADC noise, worse with WiFi) and the 2 %
// threshold let it through: the volume overlay kept popping up. Now 16 readings averaged, a slower filter, 3 %
// before it moves, whole percent steps, and the ends only snap when the value is not there yet.
const int VOLWHEEL_PIN = 7;

void volWheelTick() {
  static uint32_t last = 0;
  static float smooth = -1, applied = -1;
  uint32_t now = millis();
  if (params[P_VOLWHEEL] < 0.5f) {
    smooth = applied = -1;
    return;
  }
  if (now - last < 20) return;
  last = now;
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) sum += analogRead(VOLWHEEL_PIN);
  float x = sum * (1.0f / (16 * 4095.0f));
  smooth = smooth < 0 ? x : smooth + (x - smooth) * 0.15f;
  float v = smooth < 0.015f ? 0.0f : smooth > 0.985f ? 1.0f : roundf((smooth - 0.015f) / 0.97f * 100.0f) * 0.01f;
  if (applied < 0) {  // first reading after start: remember it, do not jump the saved volume
    applied = v;
    return;
  }
  bool toEnd = (v == 0.0f || v == 1.0f) && v != applied;
  if (fabsf(v - applied) >= 0.03f || toEnd) {
    applied = v;
    changeParam(P_VOL, v);
    volumeShownUntil = now + 1500;
  }
}
