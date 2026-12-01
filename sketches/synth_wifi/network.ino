// Output lines (Serial + WebSocket), WiFi: access point, home network (with rest when it is out of reach),
// network search, diagnostics, web server setup. Globals in synth_wifi.ino.

void batchBegin() {
  if (batchDepth++ == 0) {
    batchOwner = xTaskGetCurrentTaskHandle();
    wsBatch = "";
    wsBatch.reserve(4096);
  }
}

void batchEnd() {
  if (batchDepth == 0 || --batchDepth > 0) return;
  batchOwner = nullptr;
  if (ws.count() > 0 && wsBatch.length()) ws.textAll(wsBatch);
  wsBatch = "";
}

void emit(const char *line) {
  devlogAdd(line);  // for problem reports (devlog.ino)
  if (!serialBusy) {
    char out[200];
    size_t n = strlen(line);
    if (n < sizeof(out) - 2) {
      memcpy(out, line, n);
      out[n] = '\r';
      out[n + 1] = '\n';
      Serial.write((const uint8_t *)out, n + 2);
    } else {
      Serial.println(line);
    }
  }
  if (batchDepth > 0 && batchOwner == xTaskGetCurrentTaskHandle()) {
    wsBatch += line;
    wsBatch += '\n';
    return;
  }
  if (ws.count() > 0) ws.textAll(line);
}

void emitf(const char *fmt, ...) {
  char buf[160];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);
  emit(buf);
}

void printNet() {
  if (radioOff) {
    emit("NET off (WiFi switched off: Device > WiFi)");
    return;
  }
  bool staUp = WiFi.status() == WL_CONNECTED;
  emitf("NET ap %s %s sta %s %s %s", apSsid, WiFi.softAPIP().toString().c_str(),
        staSsid.length() ? staSsid.c_str() : "-",
        staSsid.length() ? (staUp ? "connected" : staResting ? "resting" : "connecting") : "off",
        staUp ? WiFi.localIP().toString().c_str() : "-");
  wifi_config_t ap;
  esp_wifi_get_config(WIFI_IF_AP, &ap);
  emitf("NETAP channel %d phones %d max %d auth %d", WiFi.channel(), WiFi.softAPgetStationNum(),
        (int)ap.ap.max_connection, (int)ap.ap.authmode);
}

String staBootSsid, staBootPass;  // stored home network, joined after the startup chime
bool staBootPending = false;

void onWifiEvent(arduino_event_id_t event, arduino_event_info_t info) {
  if (event == ARDUINO_EVENT_WIFI_AP_STACONNECTED) apJoins = apJoins + 1;
  else if (event == ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) apLeaves = apLeaves + 1;
  else if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    staDrops = staDrops + 1;
    staDropReason = info.wifi_sta_disconnected.reason;
  }
}

void startSta(const String &ssid, const String &pass) {
  staSsid = ssid;
  staTryStart = millis();
  staResting = false;
  WiFi.setAutoReconnect(true);
  WiFi.disconnect(false);
  if (ssid.length()) WiFi.begin(ssid.c_str(), pass.c_str());
}

void wifiScanStart() {
  if (wifiScanPending) return;
  if (staSsid.length() && WiFi.status() != WL_CONNECTED) {
    WiFi.disconnect(false);
    wifiScanResume = true;
  }
  WiFi.scanDelete();
  if (WiFi.scanNetworks(true) == WIFI_SCAN_FAILED) {
    emit("WIFISCAN failed");
    return;
  }
  wifiScanPending = true;
  emit("WIFISCAN start");
}

void wifiScanTick() {
  if (!wifiScanPending) return;
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return;
  wifiScanPending = false;
  batchBegin();
  if (n < 0) {
    emit("WIFISCAN failed");
  } else {
    int sent = 0;
    for (int i = 0; i < n && sent < 20; i++) {  // the list comes sorted by signal strength
      String name = WiFi.SSID(i);
      if (!name.length()) continue;  // hidden network
      bool dup = false;  // several access points of one network: once
      for (int k = 0; k < i && !dup; k++) dup = WiFi.SSID(k) == name;
      if (dup) continue;
      name.replace("\n", " ");
      name.replace("\r", " ");
      emitf("WIFISCAN %d %d %s", (int)WiFi.RSSI(i), WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? 0 : 1, name.c_str());
      sent++;
    }
    emit("WIFISCAN end");
  }
  batchEnd();
  WiFi.scanDelete();
  if (wifiScanResume) {  // go on trying the stored network
    wifiScanResume = false;
    prefs.begin("wifi", true);
    String ssid = prefs.getString("ssid", ""), pass = prefs.getString("pass", "");
    prefs.end();
    startSta(ssid, pass);
  }
}

// WiFi radio on/off ("wifi", Device ▸ WiFi): off = no access point, no home network, the radio is powered down
// (nothing on the air, a little less current). The setting is kept; switched on again the Turemin opens its WiFi and
// rejoins the stored home network.
void radioApply(bool on) {
  if (!on && !radioOff) {
    emit("WIFI off (Device > WiFi turns it on again)");
    ws.closeAll();
    delay(50);
    dnsServer.stop();
    WiFi.disconnect(true);
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    radioOff = true;
  } else if (on && radioOff) {
    radioOff = false;
    WiFi.mode(WIFI_AP_STA);
    WiFi.setSleep(false);
    WiFi.softAP(apSsid, apPass.c_str());
    dnsServer.start(53, "*", WiFi.softAPIP());
    prefs.begin("wifi", true);
    String ssid = prefs.getString("ssid", ""), pass = prefs.getString("pass", "");
    prefs.end();
    startSta(ssid, pass);
    emitf("WIFI on (%s)", apSsid);
  }
}

void wifiTick() {
  static uint32_t lastJoins = 0, lastLeaves = 0, lastDrops = 0;
  bool wantOn = params[P_WIFION] > 0.5f;
  if (wantOn == radioOff) radioApply(wantOn);
  if (radioOff) {
    staBootPending = false;  // (switched on again later: radioApply joins the home network)
    return;
  }
  if (staGuest) return;  // in another Turemin's WiFi (nearby.ino looks after it)
  if (staBootPending && ((welcomeStartMs && millis() - welcomeStartMs > 1500) || millis() > 12000)) {
    staBootPending = false;
    startSta(staBootSsid, staBootPass);
    staBootPass = "";
  }
  if (apJoins != lastJoins || apLeaves != lastLeaves) {
    lastJoins = apJoins;
    lastLeaves = apLeaves;
    emitf("WIFI ap phones %d (joined %lu, left %lu)", WiFi.softAPgetStationNum(), (unsigned long)apJoins, (unsigned long)apLeaves);
  }
  if (staDrops != lastDrops) {
    lastDrops = staDrops;
    static uint32_t lastPrint = 0;
    if (millis() - lastPrint > 10000) {  // a failing network drops every few seconds: once per 10 s is enough
      lastPrint = millis();
      emitf("WIFI home network not reached (reason %d, %lu tries)", staDropReason, (unsigned long)staDrops);
    }
  }
  if (!staSsid.length() || WiFi.status() == WL_CONNECTED) {
    staTryStart = millis();
    return;
  }
  uint32_t now = millis();
  if (!staResting && now - staTryStart > STA_TRY_MS) {  // give the access point its channel back
    staResting = true;
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(false);
    emit("WIFI home network not found: next try in 5 min (the Turemin WiFi stays free)");
  } else if (staResting && now - staTryStart > STA_TRY_MS + STA_REST_MS && WiFi.softAPgetStationNum() == 0) {
    prefs.begin("wifi", true);
    String ssid = prefs.getString("ssid", ""), pass = prefs.getString("pass", "");
    prefs.end();
    startSta(ssid, pass);
  }
}

// DNS rebinding (#24): a foreign website can point its own domain at the Turemin's home IP; the browser then sends
// Origin = Host = that domain and an "Origin equals Host" check passes. So the Host header must name this device:
// its access point (192.168.4.1, or 192.168.5.1 as a jam guest), its home-network IP, or turemin.local.
bool hostIsMe(AsyncWebServerRequest *request) {
  String h = request->host();
  int colon = h.indexOf(':');
  if (colon >= 0) h = h.substring(0, colon);  // "192.168.4.1:80"
  h.toLowerCase();
  if (h == WiFi.softAPIP().toString() || h == "192.168.4.1" || h == String(HOSTNAME) + ".local" || h == HOSTNAME) return true;
  return WiFi.status() == WL_CONNECTED && h == WiFi.localIP().toString();
}

void setupNetwork() {
  WiFi.onEvent(onWifiEvent);
  // The driver would write AP/station configs to flash on every start/connect; a flash write stops the cache,
  // and the audio task (PSRAM buffers) stalls ~50 ms. The home network lives in our own NVS "net" anyway.
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleep(false);  // lower latency for the controls
  loadSecrets();
  snprintf(apSsid, sizeof(apSsid), "%s-%04X", AP_SSID, jamId);  // several Turemins in one room: each its own name
  WiFi.softAP(apSsid, apPass.c_str());
  // Captive portal: phones that join the Turemin WiFi ask a known address whether there is
  // internet; every DNS answer is the board, so they open the app by themselves (hotel WiFi style)
  dnsServer.start(53, "*", WiFi.softAPIP());

  // The home network is joined only after the startup chime: connecting moves the access point to the router's
  // channel, and that stalled the audio task for ~120 ms (36 lost blocks = a broken 4th chime note, 2026-10-25)
  prefs.begin("wifi", true);
  staBootSsid = prefs.getString("ssid", "");
  staBootPass = prefs.getString("pass", "");
  prefs.end();
  staSsid = staBootSsid;
  staBootPending = staBootSsid.length() > 0;

  MDNS.begin(HOSTNAME);
  MDNS.addService("http", "tcp", 80);

#ifndef TUREMIN_RELEASE  // release builds update from GitHub only (updater.ino), no open OTA port
  // Firmware updates over WiFi; arduino-cli finds the board via the _arduino mDNS service
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(otaPass.c_str());
  ArduinoOTA.setMdnsEnabled(false);  // mDNS already runs, see enableArduino below
  ArduinoOTA.onStart([]() {
    otaActive = true;
    if (paramsDirty && autosaveOn) {  // keep the last changes across the update's restart
      paramsDirty = false;
      storeParams();
    }
    emit("OTA update started");
  });
  ArduinoOTA.onEnd([]() { emit("OTA update done - restarting"); });
  ArduinoOTA.onError([](ota_error_t e) {
    otaActive = false;
    emitf("ERR OTA update failed (%d)", (int)e);
  });
  ArduinoOTA.begin();
  MDNS.enableArduino(3232, true);
#endif

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    AsyncWebServerResponse *res = request->beginResponse(200, "text/html", UI_HTML_GZ, UI_HTML_GZ_LEN);
    res->addHeader("Content-Encoding", "gzip");
    request->send(res);
  });
  // Home screen: web app manifest + icons ("Add to Home Screen")
  server.on("/manifest.json", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "application/manifest+json",
                  "{\"name\":\"Turemin\",\"short_name\":\"Turemin\",\"start_url\":\"/\",\"display\":\"standalone\","
                  "\"background_color\":\"#000000\",\"theme_color\":\"#000000\",\"icons\":["
                  "{\"src\":\"/icon-192.png\",\"sizes\":\"192x192\",\"type\":\"image/png\"},"
                  "{\"src\":\"/icon-512.png\",\"sizes\":\"512x512\",\"type\":\"image/png\"}]}");
  });
  server.on("/icon-180.png", HTTP_GET, [](AsyncWebServerRequest *r) { r->send(200, "image/png", ICON_180, sizeof(ICON_180)); });
  server.on("/icon-192.png", HTTP_GET, [](AsyncWebServerRequest *r) { r->send(200, "image/png", ICON_192, sizeof(ICON_192)); });
  server.on("/icon-512.png", HTTP_GET, [](AsyncWebServerRequest *r) { r->send(200, "image/png", ICON_512, sizeof(ICON_512)); });
  // Captive portal: the "is there internet?" probes of Android, iOS/macOS and Windows, and any
  // other unknown page asked for under a foreign name, get sent to the app
  server.onNotFound([](AsyncWebServerRequest *request) {
    String app = "http://" + WiFi.softAPIP().toString() + "/";
    if (request->host() != WiFi.softAPIP().toString() && request->client()->localIP() == WiFi.softAPIP())
      request->redirect(app);
    else
      request->send(404, "text/plain", "not found");
  });
  for (const char *path : {"/games", "/pong"}) {  // the page starts Pong itself when opened as /pong
    server.on(path, HTTP_GET, [](AsyncWebServerRequest *request) {
      AsyncWebServerResponse *res = request->beginResponse(200, "text/html", GAMES_HTML_GZ, GAMES_HTML_GZ_LEN);
      res->addHeader("Content-Encoding", "gzip");
      request->send(res);
    });
  }
  server.on("/screen.bmp", HTTP_GET, [](AsyncWebServerRequest *request) {  // phone remote
    if (!hostIsMe(request)) { request->send(403, "text/plain", "forbidden"); return; }  // the screen can show the WiFi QR
    // the screen can show the WiFi QR or the pairing code: only for paired clients (#47 C)
    if (!pairIpTrusted(request->client()->remoteIP()) &&
        !(request->hasParam("k") && pairTokenOk(request->getParam("k")->value().c_str()))) {
      request->send(403, "text/plain", "pair first");
      return;
    }
    sendScreenBmp(request);
  });
#ifndef TUREMIN_RELEASE
  server.on("/lab", HTTP_GET, [](AsyncWebServerRequest *request) {
    AsyncWebServerResponse *res = request->beginResponse(200, "text/html", LAB_HTML_GZ, LAB_HTML_GZ_LEN);
    res->addHeader("Content-Encoding", "gzip");
    request->send(res);
  });
#else
  // release builds leave the Design Lab out (#28: flash); the app hides its link when /lab is missing
  server.on("/lab", HTTP_GET, [](AsyncWebServerRequest *request) { request->send(404, "text/plain", "no design lab in this firmware"); });
#endif
  // Only pages served by this board may control it: browsers allow any website to open
  // ws://turemin.local/ws in the background, but they always send its Origin. Tools send none.
  ws.handleHandshake([](AsyncWebServerRequest *request) {
    if (!hostIsMe(request)) {  // DNS rebinding, see hostIsMe (also tools: they connect by IP or turemin.local)
      emitf("ERR blocked control connection for host %s", request->host().c_str());
      return false;
    }
    wsNextIsApp = false;
    // paired (#47 B): the Turemin's own WiFi, or a token from "pair" in ?t=
    wsNextPaired = pairIpTrusted(request->client()->remoteIP()) ||
                   (request->hasParam("t") && pairTokenOk(request->getParam("t")->value().c_str()));
    if (!request->hasHeader("Origin")) return true;  // a tool (no browser): may play, not erase (#26)
    String origin = request->header("Origin");
    int p = origin.indexOf("://");
    bool same = origin.substring(p < 0 ? 0 : p + 3).equalsIgnoreCase(request->host());
    if (!same) emitf("ERR blocked control connection from %s", origin.c_str());
    wsNextIsApp = same;
    return same;
  });
  ws.onEvent(onWsEvent);
  server.addHandler(&ws);
  server.begin();
}
