// Jam: several Turemins play together in one WiFi network (home network, or the others joined to one Turemin's own
// network). Sound does not travel (too slow): every device plays its own speaker. What they share is the time and
// the harmony. "jam" 1 = lead: sends 20 times a second over UDP broadcast (port JAM_PORT) its tempo, its transport
// position in quarter notes, beats per bar, key, scale and transpose. "jam" 2 = join: follows the newest leader:
// tempo exactly, position with a soft phase lock in the audio task (jamFollow; jumps if more than 1/4 beat off),
// key / scale / transpose copied. Everyone announces itself once a second, so all see how many are playing.
// Without a leader for 1 s a follower keeps going at the last tempo (no standstill).
// WiFi broadcasts arrive late by 0..300 ms (access points hold them back for sleeping phones, measured 2026-11-09):
// the follower trusts only the least delayed packets. Each packet gives "leader position minus own clock"; the
// largest of these over the last 2.5 s is the one that waited least, so it is the estimate (like NTP).
// Changes on a follower (tempo, beats per bar, key, scale, transpose) go to the leader as "C" packets (every 100 ms
// for up to 1.5 s, until the leader sends them back); the leader takes them, so everyone follows. Meanwhile the
// follower keeps its own values instead of the leader's old ones. Two leaders (both took the "nearby" offer at once):
// the one with the higher id becomes a follower.
//   jam off|lead|join      same as "set jam 0|1|2"
//   jam                    status: JAM <mode> devices <n> leader <id> bpm <x> offset <ms>
#include <WiFiUdp.h>
#include <esp_mac.h>

const uint16_t JAM_PORT = 7410;
WiFiUDP jamUdp;
bool jamUdpOpen = false;
uint16_t jamId = 0;          // this device: last two bytes of the MAC
portMUX_TYPE jamMux = portMUX_INITIALIZER_UNLOCKED;
// leader state as last received (follower)
uint16_t jamLeader = 0;
double jamLeadOffset = 0;    // leader position in quarter notes = own clock (s) * bpm / 60 + this
float jamLeadBpm = 0;
int64_t jamRxUs = 0;
struct JamSample { double off; int64_t us; };
JamSample jamWin[64];        // recent packets (2.5 s at 20/s)
int jamWinN = 0, jamWinW = 0;
// the own transport as the audio task leaves it every block (leader sends this)
volatile double jamOwnQuarter = 0;
volatile int64_t jamOwnUs = 0;
volatile float jamOwnBpm = 120;
// follower: what was last taken from the leader (a difference = changed here) and how long to keep sending it
const int JAM_SHARED[6] = {P_BPM, P_MBEATS, P_KEY, P_SCALE, P_TRANSP, P_DRSTYLE};  // drum style = the music style
float jamApplied[6];
bool jamAppliedOk = false;
uint32_t jamLocalUntil = 0, jamLocalSent = 0;
struct JamPeer { uint16_t id; uint32_t seenMs; int8_t mode, aj, ajBars, role; };  // role: jrole (jam_setup.ino)  // aj: auto jam on (jam_auto.ino)
JamPeer jamPeerList[8];

void jamSetup() {
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);  // works before WiFi is up
  jamId = (uint16_t)(mac[4] << 8 | mac[5]);
  if (!jamId) jamId = 1;
}

static void jamSeen(uint16_t id, int mode, int aj, int ajBars, int role) {
  uint32_t now = millis();
  int freeSlot = -1;
  for (int i = 0; i < 8; i++) {
    if (jamPeerList[i].id == id) {
      if (now - jamPeerList[i].seenMs > 60000) nearbyHello(id, mode);  // back after a minute: like new
      else if (mode == 1 && jamPeerList[i].mode != 1) nearbyInvite(id);  // it just started leading: ask us to join
      jamPeerList[i].seenMs = now;
      if (mode >= 0) jamPeerList[i].mode = mode;
      if (aj >= 0) {
        jamPeerList[i].aj = aj;
        jamPeerList[i].ajBars = ajBars;
        jamPeerList[i].role = role;
      }
      return;
    }
    if (freeSlot < 0 && (!jamPeerList[i].id || now - jamPeerList[i].seenMs > 60000)) freeSlot = i;
  }
  if (freeSlot >= 0) {
    jamPeerList[freeSlot] = {id, now, (int8_t)(mode < 0 ? 0 : mode), (int8_t)(aj > 0 ? 1 : 0), (int8_t)ajBars, (int8_t)(role < 0 ? 0 : role)};
    nearbyHello(id, mode);
  }
}

static void jamSend(const char *msg) {
  // home network and the own access point: a broadcast on each (one Turemin can host the others)
  IPAddress targets[2] = {WiFi.status() == WL_CONNECTED ? WiFi.broadcastIP() : IPAddress((uint32_t)0),
                          WiFi.softAPBroadcastIP()};  // 192.168.4.255 (as a jam guest 192.168.5.255, nearby.ino)
  for (auto &to : targets) {
    if (!(uint32_t)to || (&to == &targets[1] && to == targets[0])) continue;
    jamUdp.beginPacket(to, JAM_PORT);
    jamUdp.write((const uint8_t *)msg, strlen(msg));
    jamUdp.endPacket();
  }
}

// Audio task, once per block (audio.ino transport). Returns the leader's tempo (0 = none: own tempo) and sets quarter
// to where the leader is now (-1 = unknown). Records the own position for sending as a leader.
float jamFollow(double ownQuarter, float ownBpm, double &quarter) {
  int64_t now = esp_timer_get_time();
  jamOwnQuarter = ownQuarter;
  jamOwnUs = now;
  jamOwnBpm = ownBpm;
  quarter = -1;
  if ((int)params[P_JAM] != 2) return 0;
  portENTER_CRITICAL(&jamMux);
  double off = jamLeadOffset;
  float b = jamLeadBpm;
  int64_t rx = jamRxUs;
  portEXIT_CRITICAL(&jamMux);
  if (!rx || b <= 0 || now - rx > 1000000) return 0;  // no leader for 1 s: carry on alone
  quarter = (double)now * 1e-6 * b / 60.0 + off;
  return b;
}

// loop(): open the port, send (leader: state 20x/s; everyone: hello 1x/s), read what arrives
void jamTick() {
  int mode = (int)params[P_JAM];
  static int lastMode = 0;  // a jam just started (menu, app, nearby card): the guided session setup (jam_setup.ino)
  if (mode && !lastMode && params[P_JGUIDE] > 0.5f) jamSetupStart(mode == 1);
  if (!mode && lastMode) jamSetupClose();
  lastMode = mode;
  bool net = WiFi.status() == WL_CONNECTED || WiFi.softAPgetStationNum() > 0 || (WiFi.getMode() & WIFI_AP);
  // the hello also goes out with jam off (every 2 s, "nearby" on): other Turemins see us and can offer a jam
  bool hello = mode || params[P_NEARBY] > 0.5f;
  if (!hello || !net) {
    if (jamUdpOpen) { jamUdp.stop(); jamUdpOpen = false; }
    jamPeers = 0;
    jamLocked = false;
    jamAppliedOk = false;
    return;
  }
  if (mode != 2) jamAppliedOk = false;
  if (!jamUdpOpen) jamUdpOpen = jamUdp.begin(JAM_PORT);
  if (!jamUdpOpen) return;
  static uint32_t lastState = 0, lastHello = 0;
  uint32_t ms = millis();
  if (mode == 1 && ms - lastState >= 50) {
    lastState = ms;
    double q = jamOwnQuarter + (double)(esp_timer_get_time() - jamOwnUs) * jamOwnBpm / 60e6;
    char msg[96];
    snprintf(msg, sizeof(msg), "TJAM1 L %u %.3f %.6f %d %d %d %d %d", jamId, (float)jamOwnBpm, q, (int)params[P_MBEATS],
             (int)params[P_KEY], (int)params[P_SCALE], (int)params[P_TRANSP], (int)params[P_DRSTYLE]);
    jamSend(msg);
  }
  if (ms - lastHello >= (mode ? 1000u : 2000u)) {
    lastHello = ms;
    char msg[48];
    snprintf(msg, sizeof(msg), "TJAM1 H %u %d %d %d %d", jamId, mode, params[P_AUTOJAM] > 0.5f ? 1 : 0,
             (int)params[P_AJBARS], (int)params[P_JROLE]);
    jamSend(msg);
  }
  // follower: a change made here goes to the leader
  if (mode == 2 && jamAppliedOk) {
    bool changed = false;
    for (int i = 0; i < 6; i++) changed |= fabsf(params[JAM_SHARED[i]] - jamApplied[i]) > 0.001f;
    if (changed) {
      for (int i = 0; i < 6; i++) jamApplied[i] = params[JAM_SHARED[i]];
      jamLocalUntil = ms + 1500;
      jamLocalSent = 0;
    }
    if ((int32_t)(jamLocalUntil - ms) > 0 && ms - jamLocalSent >= 100) {
      jamLocalSent = ms;
      char msg[80];
      snprintf(msg, sizeof(msg), "TJAM1 C %u %d %d %d %d %d %d", jamId, (int)params[P_BPM], (int)params[P_MBEATS],
               (int)params[P_KEY], (int)params[P_SCALE], (int)params[P_TRANSP], (int)params[P_DRSTYLE]);
      jamSend(msg);
    }
  }
  // read everything that arrived
  for (int guard = 0; guard < 16; guard++) {
    int len = jamUdp.parsePacket();
    if (len <= 0) break;
    char buf[256];
    int n = jamUdp.read(buf, sizeof(buf) - 1);
    if (n <= 0) continue;
    buf[n] = 0;
    char kind;
    unsigned id;
    if (sscanf(buf, "TJAM1 %c %u", &kind, &id) != 2 || id == jamId) continue;  // not ours / our own broadcast
    int peerMode = -1, peerAj = -1, peerBars = 2, peerRole = 0;
    if (kind == 'H') {
      int got = sscanf(buf, "TJAM1 H %u %d %d %d %d", &id, &peerMode, &peerAj, &peerBars, &peerRole);
      if (got < 3) peerAj = 0;  // older firmware: no auto jam, no role
    } else if (kind == 'L') peerMode = 1;
    jamSeen((uint16_t)id, peerMode, peerAj, peerBars, peerRole);
    if (kind == 'P') {  // a phrase for the auto jam (jam_auto.ino)
      if (mode) autoJamHeard(buf);
      continue;
    }
    if (kind == 'C' && mode == 1) {  // a follower changed tempo / bar / key: take it, it comes back to all
      int v[6];
      int got = sscanf(buf, "TJAM1 C %u %d %d %d %d %d %d", &id, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]);
      if (got < 6) continue;
      if (got < 7) v[5] = (int)params[P_DRSTYLE];  // older firmware: no style
      bool any = false;
      for (int i = 0; i < 6; i++) {
        if ((int)params[JAM_SHARED[i]] != v[i]) {
          setParam(JAM_SHARED[i], v[i]);
          printParam(JAM_SHARED[i]);
          any = true;
        }
      }
      if (any) {
        markDirty();
        if (v[0] != (int)jamOwnBpm) menuToast("Jam: new tempo");
      }
      continue;
    }
    if (kind == 'L' && mode == 1 && id < jamId) {  // two leaders (both pressed "jam" at once): the higher id follows
      setParam(P_JAM, 2);
      printParam(P_JAM);
      emitf("JAM two leaders: now following %04x", id);
      menuToast("Jam: following");
      mode = 2;
    }
    if (kind != 'L' || mode != 2) continue;
    float bpm;
    double q;
    int beats, key, scale, transp, style = (int)params[P_DRSTYLE];
    if (sscanf(buf, "TJAM1 L %u %f %lf %d %d %d %d %d", &id, &bpm, &q, &beats, &key, &scale, &transp, &style) < 7) continue;
    // a second leader: stay with the one we have until it is gone for 1 s
    if (jamLeader && jamLeader != id && esp_timer_get_time() - jamRxUs < 1000000) continue;
    int64_t rxUs = esp_timer_get_time();
    bpm = constrain(bpm, 20.0f, 300.0f);
    if (jamLeader != id || fabsf(bpm - jamLeadBpm) > 0.001f) jamWinN = 0;  // new leader or tempo: start over
    double off = q - (double)rxUs * 1e-6 * bpm / 60.0;
    jamWin[jamWinW] = {off, rxUs};
    jamWinW = (jamWinW + 1) % 64;
    if (jamWinN < 64) jamWinN++;
    double best = off;
    for (int i = 0; i < jamWinN; i++) {
      const JamSample &s = jamWin[(jamWinW - 1 - i + 128) % 64];
      if (rxUs - s.us > 2500000) break;
      if (s.off > best) best = s.off;
    }
    portENTER_CRITICAL(&jamMux);
    jamLeader = (uint16_t)id;
    jamLeadOffset = best;
    jamLeadBpm = bpm;
    jamRxUs = rxUs;
    portEXIT_CRITICAL(&jamMux);
    // the harmony, the bar and the shown tempo (display, apps; not saved by itself): like the leader, unless a
    // change made here is still on its way to the leader
    const int V[6] = {(int)roundf(bpm), beats, key, scale, transp, style};
    if ((int32_t)(jamLocalUntil - (uint32_t)millis()) > 0) {
      bool back = true;
      for (int i = 0; i < 6; i++) back &= (int)params[JAM_SHARED[i]] == V[i];
      if (back) jamLocalUntil = 0;  // the leader has it
      continue;
    }
    for (int i = 0; i < 6; i++) {
      if (fabsf(params[JAM_SHARED[i]] - V[i]) >= 0.5f) {
        setParam(JAM_SHARED[i], V[i]);
        printParam(JAM_SHARED[i]);
      }
      jamApplied[i] = params[JAM_SHARED[i]];
    }
    jamAppliedOk = true;
  }
  int n = 1;
  for (auto &p : jamPeerList) n += p.id && ms - p.seenMs < 3000 && p.mode ? 1 : 0;  // in the jam: lead or join
  jamPeers = mode ? n : 0;
  // one drummer for everyone: a role other than Free / Drums switches its drums off when another one plays drums
  int role = (int)params[P_JROLE];
  if (mode && role != 0 && role != 5 && params[P_DRUMS] > 0.5f) {
    for (auto &p : jamPeerList)
      if (p.id && p.mode && p.role == 5 && ms - p.seenMs < 3000) {
        changeParam(P_DRUMS, 0);
        menuToast("Drums: the drummer plays them");
        break;
      }
  }
  jamLocked = mode == 2 && jamRxUs && esp_timer_get_time() - jamRxUs < 1000000;
}

void jamStatus() {
  int mode = (int)params[P_JAM];
  emitf("JAM %s devices %d id %04x leader %04x bpm %.1f offset %.1f ms%s", mode == 1 ? "lead" : mode == 2 ? "join" : "off",
        (int)jamPeers, jamId, mode == 2 ? jamLeader : jamId, mode == 2 ? jamLeadBpm : (float)jamOwnBpm, (float)jamOffsetMs,
        mode == 2 && !jamLocked ? " (no leader)" : "");
}

void handleJamCommand(const char *arg) {
  if (arg && *arg) {
    int m = !strcmp(arg, "lead") ? 1 : !strcmp(arg, "join") ? 2 : !strcmp(arg, "off") ? 0 : -1;
    if (m < 0) {
      emit("ERR usage: jam [off|lead|join]");
      return;
    }
    setParam(P_JAM, m);
    printParam(P_JAM);
    markDirty();
  }
  jamStatus();
}
