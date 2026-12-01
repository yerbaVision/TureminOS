// Pairing in the home network (#47 B, 2026-11-25). In a shared home or office WiFi anyone could open the Turemin's
// app page and change it. Now a browser or tool there is "view only" until it is paired once:
//   pair start      the Turemin shows a 4-digit code on its display for 60 s
//   pair <code>     right code: this client gets a random token ("PAIRED <token>", only to it), stored on the Turemin
//                   (NVS "pair", max. 8, the oldest goes); the page keeps it and connects with ws://…/ws?t=<token>
//   pair            state ("PAIR ok" / "PAIR need", n paired)
//   pair forget     forget all paired phones (paired clients, USB, Device > Forget paired phones)
//   pair token      USB only: a token for a script / Unity without the display code
// Clients in the Turemin's own WiFi (192.168.4.x, as jam guest 192.168.5.x) count as paired: its WiFi password already
// protects it. 5 wrong codes = 5 min pause. Unpaired clients may read and play the games (unpairedAllows, commands.ino).
#include <Preferences.h>

static const int PAIR_MAX = 8;
static char pairTokens[PAIR_MAX][17];
static uint8_t pairNext = 0;  // slot the next token goes to (round robin: the oldest is replaced)
static int pairFails = 0;
static uint32_t pairLockUntil = 0;

void pairSetup() {
  Preferences p;
  p.begin("pair", true);
  for (int i = 0; i < PAIR_MAX; i++) {
    char k[4] = {'t', (char)('0' + i), 0};
    String v = p.getString(k, "");
    strlcpy(pairTokens[i], v.c_str(), sizeof(pairTokens[i]));
  }
  pairNext = p.getUChar("next", 0) % PAIR_MAX;
  p.end();
}

int pairCount() {
  int n = 0;
  for (auto &t : pairTokens) n += t[0] != 0;
  return n;
}

#ifndef TUREMIN_RELEASE
// own builds only: a token derived from this device's OTA password (whoever has that can flash it anyway), for test
// scripts and Unity without the display code: tools/ota_pw.py --pair <ip>
#include "mbedtls/sha256.h"
static bool pairDevTokenOk(const char *t) {
  if (otaPass.length() < 8) return false;
  String src = otaPass + ":pair";
  uint8_t h[32];
  mbedtls_sha256((const unsigned char *)src.c_str(), src.length(), h, 0);
  char d[17];
  for (int i = 0; i < 8; i++) snprintf(d + i * 2, 3, "%02x", h[i]);
  uint8_t x = 0;
  for (int i = 0; i < 16; i++) x |= (uint8_t)(d[i] ^ t[i]);
  return !x;
}
#endif

bool pairTokenOk(const char *t) {
  if (!t || strlen(t) != 16) return false;
#ifndef TUREMIN_RELEASE
  if (pairDevTokenOk(t)) return true;
#endif
  for (auto &k : pairTokens) {
    if (!k[0]) continue;
    uint8_t d = 0;  // compare in constant time
    for (int i = 0; i < 16; i++) d |= (uint8_t)(k[i] ^ t[i]);
    if (!d) return true;
  }
  return false;
}

// the Turemin's own WiFi (its WiFi password protects it)
bool pairIpTrusted(IPAddress ip) {
  IPAddress ap = WiFi.softAPIP();
  return (ip[0] == ap[0] && ip[1] == ap[1] && ip[2] == ap[2]) || (ip[0] == 192 && ip[1] == 168 && (ip[2] == 4 || ip[2] == 5));
}

bool pairPinOn() { return pairPin[0] && (int32_t)(pairPinUntil - millis()) > 0; }

// an answer only for the client that sent the command (the token must not reach other clients)
static void pairReply(const char *msg) {
  if (cmdFromIp && cmdClientId) ws.text(cmdClientId, msg);
  else Serial.println(msg);
}

static void pairNewToken(char *out) {
  for (int i = 0; i < 8; i++) snprintf(out + i * 2, 3, "%02x", (unsigned)(esp_random() & 0xFF));
  Preferences p;
  p.begin("pair", false);
  char k[4] = {'t', (char)('0' + pairNext), 0};
  strlcpy(pairTokens[pairNext], out, sizeof(pairTokens[pairNext]));
  p.putString(k, out);
  pairNext = (pairNext + 1) % PAIR_MAX;
  p.putUChar("next", pairNext);
  p.end();
}

void pairForget() {
  Preferences p;
  p.begin("pair", false);
  p.clear();
  p.end();
  memset(pairTokens, 0, sizeof(pairTokens));
  pairNext = 0;
  pairClientsClear();  // connected clients lose it too (commands.ino)
  emit("PAIR forgot all paired phones");
}

void handlePairCommand(char *rest) {
  char *a = rest ? strtok(rest, " \t") : nullptr;
  char msg[64];
  if (!a) {
    snprintf(msg, sizeof(msg), "PAIR %s %d paired", (!cmdFromIp || cmdPaired) ? "ok" : "need", pairCount());
    pairReply(msg);
    return;
  }
  if (!strcmp(a, "start")) {
    if ((int32_t)(pairLockUntil - millis()) > 0) {
      snprintf(msg, sizeof(msg), "ERR pair: too many wrong codes, wait %lu s", (unsigned long)((pairLockUntil - millis()) / 1000 + 1));
      pairReply(msg);
      return;
    }
    snprintf(pairPin, sizeof(pairPin), "%04u", (unsigned)(esp_random() % 10000));
    pairPinUntil = millis() + 60000;
    menuOpen = false;  // the code shows over the play view
    emit("PAIR code on the display (60 s)");
    return;
  }
  if (!strcmp(a, "forget")) {
    if (cmdFromIp && !cmdPaired) { pairReply("ERR pair this phone first"); return; }
    pairForget();
    return;
  }
  if (!strcmp(a, "token")) {
    if (cmdFromIp) { pairReply("ERR pair token: only over the USB cable"); return; }
    char t[17];
    pairNewToken(t);
    snprintf(msg, sizeof(msg), "PAIRED %s", t);
    pairReply(msg);
    return;
  }
  // a code
  if ((int32_t)(pairLockUntil - millis()) > 0) { pairReply("ERR pair: too many wrong codes, wait a few minutes"); return; }
  if (!pairPinOn() || strlen(a) != 4 || strcmp(a, pairPin)) {
    if (++pairFails >= 5) {
      pairFails = 0;
      pairLockUntil = millis() + 5 * 60000;
      pairPin[0] = 0;
    }
    pairReply(pairPinOn() ? "PAIR wrong code" : "PAIR no code shown: press Pair again");
    return;
  }
  pairFails = 0;
  pairPin[0] = 0;
  pairPinUntil = 0;
  char t[17];
  pairNewToken(t);
  if (cmdFromIp) pairMarkClient(cmdClientId);
  snprintf(msg, sizeof(msg), "PAIRED %s", t);
  pairReply(msg);
  menuToast("Phone paired");
}

// the code over everything (display task)
void drawPairPin() {
  const int W = frame.width(), H = frame.height();
  int bw = 230, bh = 120, x = (W - bw) / 2, y = (H - bh) / 2;
  frame.fillRoundRect(x, y, bw, bh, 14, C_PANEL);
  frame.drawRoundRect(x, y, bw, bh, 14, C_ACCENT);
  frame.setTextDatum(textdatum_t::middle_center);
  frame.setFont(&fonts::Font2);
  frame.setTextColor(C_MUTED);
  frame.drawString("Pair code for your phone", W / 2, y + 20);
  frame.setFont(&fonts::FreeSansBold24pt7b);
  frame.setTextColor(C_ACCENT);
  char spaced[10];
  snprintf(spaced, sizeof(spaced), "%c %c %c %c", pairPin[0], pairPin[1], pairPin[2], pairPin[3]);
  frame.drawString(spaced, W / 2, y + 62);
  frame.setFont(&fonts::Font2);
  frame.setTextColor(C_MUTED);
  char s[24];
  snprintf(s, sizeof(s), "%lu s", (unsigned long)((pairPinUntil - millis()) / 1000 + 1));
  frame.drawString(s, W / 2, y + bh - 16);
}
