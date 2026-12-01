// grandMA3 remote over OSC: the two hands move executor faders on an MA3 console or MA3 onPC.
// Left sensor (SL) -> fader "ma3fl", right sensor (SR) -> fader "ma3fr" (sides follow "swapsens", like Hue).
// Higher hand = more (0..100 %); a hand that leaves keeps its fader where it was. Optional "ma3key": that
// executor's key is pressed while the pitch hand is there and released when it leaves (e.g. a flash).
//
// Message format from the grandMA3 manual (In & Out > OSC):  (/prefix)/Page<p>/Fader<n>  ,f 0..100
// (or ,i with "ma3int" 1),  keys: /Page<p>/Key<n> ,i 1|0.  "ma3page" 0 = the console's current page.
// On the console: Menu > In & Out > OSC: Enable Input, a line with the same port and prefix, Receive = Yes.
// Only single messages are sent (MA3 does not take OSC bundles).
//
// Commands: ma3                          status "MA3 <on|off> <ip|-> <port> <prefix|-> page <n>"
//           ma3 ip <a.b.c.d>             the console (or onPC computer)
//           ma3 prefix <text>|none       the console line's prefix (no slashes)
//           ma3 test                     both faders to 50 % once (to see that messages arrive)
// Uses the UDP socket of osc.ino; works in the home network and in the board's own WiFi.

extern volatile bool oscS2Hand;  // osc.ino: the mod hand is there
IPAddress ma3Ip;      // 0.0.0.0 = not set: broadcast
String ma3Prefix;     // "" = none

void ma3Setup() {
  prefs.begin("ma3", true);
  String ip = prefs.getString("ip", "");
  ma3Prefix = prefs.getString("prefix", "");
  prefs.end();
  if (!ma3Ip.fromString(ip)) ma3Ip = IPAddress((uint32_t)0);
}

void ma3Status() {
  emitf("MA3 %s %s %d %s page %d", params[P_MA3] > 0.5f ? "on" : "off", (uint32_t)ma3Ip ? ma3Ip.toString().c_str() : "-",
        (int)params[P_MA3PORT], ma3Prefix.length() ? ma3Prefix.c_str() : "-", (int)params[P_MA3PAGE]);
}

// ---------- MA3 address ----------
// "/prefix/Page1/Fader201" (page 0: "/prefix/Fader201")
void ma3Address(char *buf, size_t len, const char *what, int number) {
  int n = 0;
  if (ma3Prefix.length()) n += snprintf(buf + n, len - n, "/%s", ma3Prefix.c_str());
  int page = (int)params[P_MA3PAGE];
  if (page > 0) n += snprintf(buf + n, len - n, "/Page%d", page);
  snprintf(buf + n, len - n, "/%s%d", what, number);
}
// ---------- end of MA3 address ----------

void ma3SendFader(int exec, float pct) {
  if (exec <= 0) return;
  char addr[48];
  ma3Address(addr, sizeof(addr), "Fader", exec);
  IPAddress to = (uint32_t)ma3Ip ? ma3Ip : WiFi.status() == WL_CONNECTED ? WiFi.broadcastIP() : IPAddress(192, 168, 4, 255);
  if (params[P_MA3INT] > 0.5f) {
    oscSendTo(to, (uint16_t)params[P_MA3PORT], addr, 'i', (uint32_t)(int32_t)roundf(pct));
  } else {
    uint32_t bits;
    memcpy(&bits, &pct, 4);
    oscSendTo(to, (uint16_t)params[P_MA3PORT], addr, 'f', bits);
  }
}

void ma3SendKey(int exec, bool down) {
  if (exec <= 0) return;
  char addr[48];
  ma3Address(addr, sizeof(addr), "Key", exec);
  IPAddress to = (uint32_t)ma3Ip ? ma3Ip : WiFi.status() == WL_CONNECTED ? WiFi.broadcastIP() : IPAddress(192, 168, 4, 255);
  oscSendTo(to, (uint16_t)params[P_MA3PORT], addr, 'i', down ? 1 : 0);
}

void handleMa3Command(char *args) {
  char *sub = strtok(args, " \t");
  char *val = strtok(nullptr, " \t");
  if (sub && !strcmp(sub, "ip") && val) {
    IPAddress ip;
    if (!ip.fromString(val)) {
      emitf("ERR not an IP address: %s", val);
      return;
    }
    ma3Ip = ip;
    prefs.begin("ma3", false);
    prefs.putString("ip", ip.toString());
    prefs.end();
  } else if (sub && !strcmp(sub, "prefix") && val) {
    String p = !strcmp(val, "none") ? String("") : String(val);
    if (p.indexOf('/') >= 0 || p.length() > 16) {
      emit("ERR prefix: up to 16 characters, no slashes");
      return;
    }
    ma3Prefix = p;
    prefs.begin("ma3", false);
    prefs.putString("prefix", p);
    prefs.end();
  } else if (sub && !strcmp(sub, "test")) {
    ma3SendFader((int)params[P_MA3FL], 50);
    ma3SendFader((int)params[P_MA3FR], 50);
    emit("OK ma3 test: both faders 50 %");
  } else if (sub) {
    emit("ERR usage: ma3 | ma3 ip <a.b.c.d> | ma3 prefix <text>|none | ma3 test");
    return;
  }
  ma3Status();
}

// Called from loop(): at most ~25 messages per second per fader, only when a value moved
void ma3Tick() {
  static float sentL = -1, sentR = -1;
  static uint32_t lastL = 0, lastR = 0;
  static bool keyDown = false, wasOn = false;
  bool on = params[P_MA3] > 0.5f && !otaActive;
  if (!on) {
    if (wasOn && keyDown) ma3SendKey((int)params[P_MA3KEY], false);
    wasOn = keyDown = false;
    sentL = sentR = -1;
    return;
  }
  wasOn = true;
  uint32_t now = millis();
  bool pitchRight = params[P_SWAPSENS] > 0.5f;
  bool pHand = handPresent || drumHandPresent, mHand = oscS2Hand && params[P_S2ON] > 0.5f;
  bool slHand = pitchRight ? mHand : pHand, srHand = pitchRight ? pHand : mHand;
  float slT = pitchRight ? (float)s2Dist : (float)handT, srT = pitchRight ? (float)handT : (float)s2Dist;
  float step = params[P_MA3INT] > 0.5f ? 1.0f : 0.4f;  // ignore sensor noise
  if (slHand && now - lastL >= 40) {
    float v = roundf(constrain(slT, 0.0f, 1.0f) * 1000) / 10;  // higher hand = more
    if (sentL < 0 || fabsf(v - sentL) >= step) {
      ma3SendFader((int)params[P_MA3FL], v);
      sentL = v;
      lastL = now;
    }
  }
  if (srHand && now - lastR >= 40) {
    float v = roundf(constrain(srT, 0.0f, 1.0f) * 1000) / 10;
    if (sentR < 0 || fabsf(v - sentR) >= step) {
      ma3SendFader((int)params[P_MA3FR], v);
      sentR = v;
      lastR = now;
    }
  }
  if (pHand != keyDown) {
    keyDown = pHand;
    ma3SendKey((int)params[P_MA3KEY], keyDown);
  }
}
