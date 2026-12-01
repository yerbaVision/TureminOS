// OSC out over WiFi (UDP), e.g. for Resolume (default port 7000) or TouchDesigner.
// Target IP in NVS "osc" (empty = broadcast in the home network, or in the board's own
// network if there is no home network). Sent ~50x per second while on:
//   /turemin/s1      float 0..1   sensor 1 hand, near = 1 (smoothed, held at last value)
//   /turemin/pitch   float 0..1   sounding pitch within the playing range
//   /turemin/note    float        MIDI note number (fractional when not quantized)
//   /turemin/s2      float 0..1   sensor 2 hand position (1 = "max" end, as for modulation)
// On change and once per second:
//   /turemin/hand    int 0/1      sensor 1 hand present (or hold)
//   /turemin/s2hand  int 0/1
// On every metronome beat while the metronome is on (metvol 0 = silent clock):
//   /turemin/beat    int          beat within the bar, 1 = downbeat
//
// Commands: osc                    status "OSC <on|off> <ip|broadcast> <port>"
//           osc ip <a.b.c.d>|auto  target (auto = broadcast)
//           osc here               target = the device that sent this command (the app)
#include <WiFiUdp.h>

WiFiUDP oscUdp;
IPAddress oscIp;  // 0.0.0.0 = broadcast
volatile float oscS1 = 0, oscS2 = 0;
volatile bool oscS2Hand = false;

void oscSetup() {
  prefs.begin("osc", true);
  String ip = prefs.getString("ip", "");
  prefs.end();
  if (!oscIp.fromString(ip)) oscIp = IPAddress((uint32_t)0);
}

void oscStatus() {
  emitf("OSC %s %s %d", params[P_OSC] > 0.5f ? "on" : "off",
        (uint32_t)oscIp ? oscIp.toString().c_str() : "broadcast", (int)params[P_OSCPORT]);
}

void oscSetTarget(IPAddress ip) {
  oscIp = ip;
  prefs.begin("osc", false);
  prefs.putString("ip", (uint32_t)ip ? ip.toString() : String(""));
  prefs.end();
}

void handleOscCommand(char *args) {
  char *sub = strtok(args, " \t");
  char *val = strtok(nullptr, " \t");
  if (sub && !strcmp(sub, "here")) {
    if (!cmdFromIp) {
      emit("ERR osc here only works from the app over WiFi");
      return;
    }
    oscSetTarget(IPAddress(cmdFromIp));
  } else if (sub && !strcmp(sub, "ip") && val) {
    IPAddress ip;
    if (!strcmp(val, "auto")) {
      oscSetTarget(IPAddress((uint32_t)0));
    } else if (ip.fromString(val)) {
      oscSetTarget(ip);
    } else {
      emitf("ERR not an IP address: %s", val);
      return;
    }
  } else if (sub) {
    emit("ERR usage: osc | osc ip <a.b.c.d>|auto | osc here");
    return;
  }
  oscStatus();
}

// ---------- OSC packet ----------
// One message with one float or int argument: address padded to 4 bytes, ",f" / ",i", value big-endian.
// Returns the length (0 = address too long). buf needs 64 bytes.
size_t oscEncode(uint8_t *buf, const char *address, char type, uint32_t bits) {
  size_t n = strlen(address);
  if (n > 40) return 0;
  memcpy(buf, address, n);
  size_t len = (n + 4) & ~3;  // includes at least one 0
  memset(buf + n, 0, len - n);
  buf[len] = ',';
  buf[len + 1] = type;
  buf[len + 2] = 0;
  buf[len + 3] = 0;
  len += 4;
  buf[len++] = bits >> 24;
  buf[len++] = bits >> 16;
  buf[len++] = bits >> 8;
  buf[len++] = bits;
  return len;
}
// ---------- end of OSC packet ----------

void oscSendTo(IPAddress to, uint16_t port, const char *address, char type, uint32_t bits) {
  uint8_t buf[64];
  size_t len = oscEncode(buf, address, type, bits);
  if (!len) return;
  oscUdp.beginPacket(to, port);
  oscUdp.write(buf, len);
  oscUdp.endPacket();
}

void oscSend(const char *address, char type, uint32_t bits) {
  IPAddress to = oscIp;
  if (!(uint32_t)to) to = WiFi.status() == WL_CONNECTED ? WiFi.broadcastIP() : IPAddress(192, 168, 4, 255);
  oscSendTo(to, (uint16_t)params[P_OSCPORT], address, type, bits);
}

void oscFloat(const char *address, float v) {
  uint32_t bits;
  memcpy(&bits, &v, 4);
  oscSend(address, 'f', bits);
}

void oscInt(const char *address, int32_t v) {
  oscSend(address, 'i', (uint32_t)v);
}

// Sensor 2 reports its position here (sensor task)
void oscSensor2(bool present, float x) {
  oscS2Hand = present;
  if (present) oscS2 = x;
}

// Called from loop()
void oscTick() {
  static uint32_t lastSend = 0, lastFlags = 0;
  static bool lastHand = false, lastS2Hand = false;
  static uint32_t lastBeatSeq = 0;
  static float s1 = 0, s2 = 0;
  if (params[P_OSC] < 0.5f || otaActive) {
    lastBeatSeq = metroBeatSeq;
    return;
  }
  uint32_t now = millis();

  if (metroBeatSeq != lastBeatSeq) {
    lastBeatSeq = metroBeatSeq;
    oscInt("/turemin/beat", metroBeat + 1);
  }

  bool hand = handPresent, s2Hand = oscS2Hand;
  if (hand != lastHand || s2Hand != lastS2Hand || now - lastFlags >= 1000) {
    lastHand = hand;
    lastS2Hand = s2Hand;
    lastFlags = now;
    oscInt("/turemin/hand", hand);
    oscInt("/turemin/s2hand", s2Hand);
  }

  if (now - lastSend < 20) return;  // 50 Hz
  lastSend = now;
  // Sensors deliver ~21/s (S1) and ~10/s (S2); glide between readings for smooth visuals
  static bool handSeen = false;  // before the first hand: 0, not "fully near"
  if (hand) handSeen = true;
  float s1Target = handSeen ? 1.0f - handT : 0.0f;
  s1 += (s1Target - s1) * 0.35f;
  s2 += (oscS2 - s2) * 0.25f;
  float note = targetSemi;
  float span = fmaxf(params[P_OCT] * 12.0f, 1.0f);
  oscFloat("/turemin/s1", s1);
  oscFloat("/turemin/pitch", constrain((note - params[P_LO]) / span, 0.0f, 1.0f));
  oscFloat("/turemin/note", note);
  oscFloat("/turemin/s2", s2);
}
