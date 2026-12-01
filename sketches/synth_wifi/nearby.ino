// "I sense other Turemins nearby…" (#15). Two ways to notice another Turemin:
//  - the jam hello over UDP (jam.ino sends it every 2 s even with jam off): it is in the same network (home WiFi, or
//    one Turemin's own WiFi) -> a card offers a jam; press = jam (join its jam if it leads, else lead).
//  - a WiFi scan every 3 min for names "Turemin-XXXX" (only when no phone is connected and nothing sounds; a scan
//    leaves the channel for ~2 s): without a home network the card offers to join its WiFi. That works when both
//    have the same WiFi password (devices built from the same config.h); release builds have random ones -> "locked".
// Setup parameter "nearby" (Sound -> Jam -> Find Turemins, app: next to Jam) switches it all off.
//   nearby            status          nearby scan    scan now          nearby test    show the card (simulated)
//   nearby nohome     (test) leave the home network until the next restart, then scan

struct NearbyAp { char ssid[20]; int8_t rssi; uint32_t seenMs; bool offered; };
static NearbyAp nearbyAps[4];
static bool nearbyScanPending = false;
static uint32_t nearbyLastScan = 0, guestStartMs = 0;
static int nearbyKind = 0;            // the card: 1 = in the same network (jam), 2 = WiFi seen (join it), 3 = locked,
                                      // 4 = it started a jam and invites us
static uint16_t nearbyPeer = 0;       // kind 1: the other's jam id
static int nearbyPeerMode = 0;        //         and its jam mode (1 = it leads)
static char nearbyName[20] = "";      // what the card shows
static int8_t nearbyRssi = 0;

static void nearbyShow(int kind, const char *name, int rssi) {
  if (standbyOn || gameId || tutStep >= 0 || otaActive || qrPage >= 0) return;  // never into the middle of something
  nearbyKind = kind;
  strlcpy(nearbyName, name, sizeof(nearbyName));
  nearbyRssi = rssi;
  nearbyPromptUntil = millis() + 12000;
  emitf("NEARBY %s %s", kind == 1 ? "jam" : kind == 2 ? "wifi" : kind == 4 ? "invite" : "locked", name);
}

// jam.ino: a Turemin said hello for the first time (or after a minute away)
void nearbyHello(uint16_t id, int mode) {
  if (params[P_NEARBY] < 0.5f) return;
  char name[20];
  snprintf(name, sizeof(name), "%s-%04X", AP_SSID, id);
  emitf("NEARBY hello %s jam %d", name, mode);
  if ((int)params[P_JAM] != 0) return;  // already jamming: it joins by itself
  nearbyPeer = id;
  nearbyPeerMode = mode;
  nearbyShow(1, name, 0);
}

// Another Turemin started leading a jam (someone pressed "jam" on its card): invite this one to follow
void nearbyInvite(uint16_t id) {
  if (params[P_NEARBY] < 0.5f || (int)params[P_JAM] != 0) return;
  char name[20];
  snprintf(name, sizeof(name), "%s-%04X", AP_SSID, id);
  nearbyPeer = id;
  nearbyPeerMode = 1;
  nearbyShow(4, name, 0);
}

bool nearbyPromptOn() { return nearbyPromptUntil && (int32_t)(nearbyPromptUntil - millis()) > 0; }

void nearbyDismiss() { nearbyPromptUntil = 0; }

// Both Turemins' own WiFi is 192.168.4.0/24: as a guest the own access point moves to 192.168.5.1, otherwise the
// guest has two interfaces in one subnet and its broadcasts leave through its own AP (the host never hears it)
static void ownApSubnet(int third) {
  IPAddress ip(192, 168, third, 1);
  WiFi.softAPConfig(ip, ip, IPAddress(255, 255, 255, 0));
}

static void nearbyJoinWifi(const char *ssid) {
  ownApSubnet(5);
  staGuest = true;
  guestStartMs = millis();
  WiFi.setAutoReconnect(false);
  WiFi.disconnect(false);
  WiFi.begin(ssid, apPass.c_str());  // the own password: the same on devices built from one config.h
  emitf("NEARBY joining %s", ssid);
}

// The menu knob pressed while the card shows
void nearbyAccept() {
  nearbyPromptUntil = 0;
  if (nearbyKind == 1 || nearbyKind == 4) {  // same network: join its jam when it leads, else lead (it can join us)
    int m = nearbyPeerMode == 1 ? 2 : 1;
    setParam(P_JAM, m);
    printParam(P_JAM);
    markDirty();
    menuToast(m == 2 ? "Jam: following" : "Jam: you lead");
  } else if (nearbyKind == 2) nearbyJoinWifi(nearbyName);
}

void nearbyTick() {
  uint32_t now = millis();
  if (radioOff) return;
  if (staGuest) {  // in another Turemin's WiFi: jam as soon as we are in, give up after 20 s
    if (WiFi.status() == WL_CONNECTED) {
      if ((int)params[P_JAM] == 0) {
        setParam(P_JAM, 2);  // the host is on its own; it gets our hello and offers to lead
        printParam(P_JAM);
        emitf("NEARBY joined %s, jam: following", WiFi.SSID().c_str());
        menuToast("Joined - jam: following");
      }
    } else if (now - guestStartMs > 20000) {
      staGuest = false;
      WiFi.disconnect(false);
      ownApSubnet(4);
      emitf("NEARBY could not join %s (other password?)", nearbyName);
      nearbyShow(3, nearbyName, nearbyRssi);
      prefs.begin("wifi", true);  // back to the home network, if there is one
      String ssid = prefs.getString("ssid", ""), pass = prefs.getString("pass", "");
      prefs.end();
      startSta(ssid, pass);
    }
    return;
  }
  if (params[P_NEARBY] < 0.5f) return;
  if (nearbyScanPending) {
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return;
    nearbyScanPending = false;
    for (int i = 0; i < n; i++) {
      String s = WiFi.SSID(i);
      if (!s.startsWith(String(AP_SSID) + "-") || s == apSsid || s.length() >= 20) continue;
      int slot = -1;
      for (int k = 0; k < 4; k++) if (!strcmp(nearbyAps[k].ssid, s.c_str())) slot = k;
      for (int k = 0; k < 4 && slot < 0; k++) if (!nearbyAps[k].ssid[0] || now - nearbyAps[k].seenMs > 900000) {
        slot = k;
        nearbyAps[k] = {};
        strlcpy(nearbyAps[k].ssid, s.c_str(), sizeof(nearbyAps[k].ssid));
      }
      if (slot < 0) continue;
      nearbyAps[slot].rssi = WiFi.RSSI(i);
      nearbyAps[slot].seenMs = now;
      emitf("NEARBY wifi %s %d dBm", nearbyAps[slot].ssid, (int)nearbyAps[slot].rssi);
      // offer once: only when we have no network to meet in and the other is not already heard over UDP
      bool home = WiFi.status() == WL_CONNECTED;
      if (!nearbyAps[slot].offered && !home && (int)params[P_JAM] == 0) {
        nearbyAps[slot].offered = true;
        nearbyShow(2, nearbyAps[slot].ssid, nearbyAps[slot].rssi);
      }
    }
    WiFi.scanDelete();
    emitf("NEARBY scan done: %d networks", n);
    return;
  }
  // scan every 3 min (first after 40 s): no phone in our WiFi, no app scan, not while the home network connects, quiet
  bool staBusy = staSsid.length() && !staResting && WiFi.status() != WL_CONNECTED;
  if (now - nearbyLastScan > 180000 && now > 40000 && WiFi.softAPgetStationNum() == 0 && !wifiScanPending && !staBusy &&
      flashQuiet() && !standbyOn && !otaActive) {
    nearbyLastScan = now;
    if (WiFi.scanNetworks(true) != WIFI_SCAN_FAILED) nearbyScanPending = true;
  }
}

void nearbyCommand(const char *a) {
  if (a && !strcmp(a, "scan")) nearbyLastScan = millis() - 180001;  // when the conditions allow
  else if (a && !strcmp(a, "test")) { nearbyPeer = 0xAB12; nearbyPeerMode = 0; nearbyShow(1, "Turemin-AB12", 0); }
  else if (a && !strcmp(a, "testwifi")) nearbyShow(2, "Turemin-AB12", -48);
  else if (a && !strcmp(a, "testinvite")) { nearbyPeer = 0xAB12; nearbyPeerMode = 1; nearbyShow(4, "Turemin-AB12", 0); }
  else if (a && !strcmp(a, "nohome")) {  // test: leave the home network until the next restart (the stored one stays)
    if (cmdFromIp) { emit("ERR nearby nohome: only over the USB cable"); return; }  // would cut the WiFi it came over
    startSta("", "");
    nearbyLastScan = millis() - 180001;
  }
  emitf("NEARBY %s, me %s, guest %d", params[P_NEARBY] > 0.5f ? "on" : "off", apSsid, (int)staGuest);
  for (auto &pe : jamPeerList)  // heard over UDP (jam.ino)
    if (pe.id) emitf("NEARBY heard %s-%04X jam %d, %lu s ago", AP_SSID, pe.id, (int)pe.mode, (unsigned long)((millis() - pe.seenMs) / 1000));
  for (auto &ap : nearbyAps)
    if (ap.ssid[0]) emitf("NEARBY wifi %s %d dBm, %lu s ago", ap.ssid, (int)ap.rssi, (unsigned long)((millis() - ap.seenMs) / 1000));
}

// The card: the face looks to the side, the other Turemin's name, what pressing does
void drawNearby() {
  int w = frame.width(), cx = w / 2;
  frame.fillScreen(C_BG);
  uint32_t t = millis();
  int look = (t / 900) % 2 ? 6 : -6;  // the eyes glance left and right
  drawFace(cx, 62, 4, C_TEXT, 255, look, 0);
  frame.setTextDatum(textdatum_t::middle_center);
  frame.setFont(&fonts::FreeSansBold9pt7b);
  frame.setTextColor(C_TEXT);
  frame.drawString(nearbyKind == 4 ? nearbyName : nearbyKind == 3 ? "Another Turemin is near," : "I sense another Turemin", cx, 112);
  frame.drawString(nearbyKind == 4 ? "invites you to jam!" : nearbyKind == 3 ? "but its WiFi is locked." : "nearby...", cx, 134);
  frame.setFont(&fonts::Font2);
  frame.setTextColor(C_ACCENT);
  char line[48];
  const char *dist = !nearbyRssi ? "in this network" : nearbyRssi > -50 ? "very close" : nearbyRssi > -70 ? "close" : "far away";
  snprintf(line, sizeof(line), "%s - %s", nearbyName, dist);
  frame.drawString(line, cx, 160);
  frame.setTextColor(C_MUTED);
  if (nearbyKind == 4) frame.drawString("Follow its tempo and key?", cx, 182);
  else if (nearbyKind == 1) frame.drawString(nearbyPeerMode == 1 ? "It is leading a jam." : "Play together in time and key?", cx, 182);
  else if (nearbyKind == 2) frame.drawString("Join its WiFi and play together?", cx, 182);
  else frame.drawString("Join one WiFi on both to jam.", cx, 182);
  frame.setTextDatum(textdatum_t::top_left);
  if (w == 320) drawWheelHints("not now", nearbyKind == 3 ? "ok" : nearbyKind == 2 || nearbyKind == 4 ? "join" : "jam", nullptr);
}
