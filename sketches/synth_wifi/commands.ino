// Text commands from Serial and WebSocket: the WebSocket handler, the command queue and handleCommand.
#include <esp_mac.h>

// WebSocket clients that are pages served by this Turemin (handshake with Origin = this host): only they, and the USB
// cable, may run commands that erase or cut off (#26). AsyncTCP runs handshake and connect event in one go.
static uint32_t appClients[8];
static uint32_t pairedClients[8];  // paired (pair.ino) or in the Turemin's own WiFi
static bool isPairedClient(uint32_t id) {
  for (uint32_t c : pairedClients) if (c == id) return true;
  return false;
}
void pairMarkClient(uint32_t id) {
  if (isPairedClient(id)) return;
  for (uint32_t &c : pairedClients) if (!c) { c = id; return; }
}
void pairClientsClear() {
  for (uint32_t &c : pairedClients) c = 0;
}
static bool isAppClient(uint32_t id) {
  for (uint32_t c : appClients) if (c == id) return true;
  return false;
}

void onWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type,
               void *arg, uint8_t *data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    for (uint32_t &c : appClients) if (c == client->id()) c = 0;
    if (wsNextIsApp) for (uint32_t &c : appClients) if (!c) { c = client->id(); break; }
    for (uint32_t &c : pairedClients) if (c == client->id()) c = 0;
    if (wsNextPaired) pairMarkClient(client->id());
    client->text(wsNextPaired ? "PAIR ok" : "PAIR need");  // the app shows "view only" + Pair
    wsNextIsApp = wsNextPaired = false;
    return;
  }
  if (type == WS_EVT_DISCONNECT) {
    for (uint32_t &c : appClients) if (c == client->id()) c = 0;
    for (uint32_t &c : pairedClients) if (c == client->id()) c = 0;
    return;
  }
  if (type != WS_EVT_DATA) return;
  AwsFrameInfo *info = (AwsFrameInfo *)arg;
  if (!info->final || info->index != 0 || info->len != len || info->opcode != WS_TEXT) return;
  // One message may contain several lines
  size_t start = 0;
  for (size_t i = 0; i <= len; i++) {
    if (i == len || data[i] == '\n') {
      size_t n = min(i - start, sizeof(CommandLine::text) - 1);
      if (n > 0) {
        CommandLine cmd;
        cmd.from = (uint32_t)client->remoteIP();
        cmd.app = isAppClient(client->id());
        cmd.paired = isPairedClient(client->id());
        cmd.client = client->id();
        memcpy(cmd.text, data + start, n);
        cmd.text[n] = 0;
        xQueueSend(commandQueue, &cmd, 0);
      }
      start = i + 1;
    }
  }
}

// All parameters, network and Hue status, then "P end" (UI resync)
void sendAllParams() {
  batchBegin();
  for (int i = 0; i < P_COUNT; i++) printParam(i);
  printNet();
  handleUpdateCommand(nullptr);  // "VER ..." and the last update state
  oscStatus();
  char status[] = "status";
  handleHueCommand(status);
  emit("P end");
  batchEnd();
}

// Alles1 mode: phones and browsers (WebSocket) may only play, not change the Turemin (guests in the Turemin WiFi).
// Allowed: get, the games' commands (hands, gamesound, gnote, hs list/check/save), mute, the display's second screen.
// Everything else: on the device (menu) or over the USB cable.
// Commands that erase something or cut the Turemin off (#26): over WiFi only from its own app, which asks first.
// Any other program in the network (or in the Turemin WiFi) may still play and change sounds.
static bool commandNeedsApp(const char *line) {
  static const char *const LIST[] = {"wifi\t", "wifioff", "bootloader", "defaults", "factoryreset", "update install", "preset delete",
                                     "preset save", "hs clear", "user clear", "hue forget"};
  for (const char *p : LIST) {
    size_t n = strlen(p);
    if (!strncmp(line, p, n) && (line[n] == 0 || line[n] == ' ' || p[n - 1] == '\t')) return true;
  }
  return false;
}

// Not paired in the home network (#47 B): read, play the games, pair. Everything that changes the Turemin needs pairing.
static bool unpairedAllows(const char *line) {
  static const char *const OK[] = {"get", "pair", "hands", "gamesound", "gnote", "set mute ", "hs check ", "hs save ",
                                   "preset list", "stats", "net", "batt", "mem", "version", "knobs", "padhit "};
  if (!strncmp(line, "knobs ", 6)) return false;  // knobs turn / press change things; plain "knobs" is the status
  for (const char *ok : OK) {
    size_t n = strlen(ok);
    if (!strncmp(line, ok, n) && (ok[n - 1] == ' ' || line[n] == 0 || line[n] == ' ')) return true;
  }
  if (!strncmp(line, "hs ", 3) && !strstr(line, "clear")) return true;  // hs <game>: the list
  return false;
}

static bool alles1Allows(const char *line) {
  static const char *const OK[] = {"get", "hands", "gamesound", "gnote", "set mute ", "hs check ", "hs save ", "preset list",
                                   "stats", "net", "batt", "mem", "knobs"};
  for (const char *ok : OK) {
    size_t n = strlen(ok);
    if (!strncmp(line, ok, n) && (ok[n - 1] == ' ' || line[n] == 0 || line[n] == ' ')) return true;
  }
  if (!strncmp(line, "hs ", 3) && !strstr(line, "clear") && !strstr(line, "try")) return true;  // hs <game>: the list
  return false;
}

void handleCommand(char *line) {
  size_t len = strlen(line);
  if (len && line[len - 1] == '\r') line[len - 1] = 0;
  if (cmdFromIp && !cmdPaired && !unpairedAllows(line)) {
    ws.text(cmdClientId, "ERR view only: pair this phone first (app: Pair)");
    return;
  }
  if (cmdFromIp && !cmdFromApp && commandNeedsApp(line)) {
    emit("ERR only from the Turemin app (or the USB cable): this command erases or disconnects");
    return;
  }
  if (cmdFromIp && alles1On() && !alles1Allows(line)) {
    emit("ERR locked in Alles1 mode (use the Turemin's menu)");
    return;
  }

  // wifi<TAB>ssid<TAB>password (tabs, because SSIDs may contain spaces)
  if (!strncmp(line, "wifi\t", 5)) {
    char *ssid = line + 5;
    char *tab = strchr(ssid, '\t');
    String pass = "";
    if (tab) {
      *tab = 0;
      pass = tab + 1;
    }
    prefs.begin("wifi", false);
    prefs.putString("ssid", ssid);
    prefs.putString("pass", pass);
    prefs.end();
    startSta(ssid, pass);
    emitf("OK wifi %s", ssid);
    printNet();
    return;
  }

  char *cmd = strtok(line, " \t");
  if (!cmd) return;
  // Test/diagnostic commands only over the USB cable: over WiFi they could switch off the radio,
  // the laser, autosave, or play notes on someone else's board
  if (cmdFromIp && (!strcmp(cmd, "radiooff") || !strcmp(cmd, "sensor1") || !strcmp(cmd, "autosave") ||
                    !strcmp(cmd, "play") || !strcmp(cmd, "meter") || !strcmp(cmd, "secrets") ||
                    !strcmp(cmd, "shot") || !strcmp(cmd, "demo") || !strcmp(cmd, "gs") || !strcmp(cmd, "duo") ||
                    !strcmp(cmd, "fake"))) {
    emitf("ERR %s: only over the USB cable", cmd);
    return;
  }
  if (!strcmp(cmd, "set")) {
    char *key = strtok(nullptr, " \t");
    char *val = strtok(nullptr, " \t");
    if (!key || !val) {
      emit("ERR usage: set <key> <value>");
      return;
    }
    for (int i = 0; i < P_COUNT; i++) {
      if (!strcmp(key, PARAM_DEFS[i].key)) {
        if (i == P_WAVE && params[P_INSTCL] > 0.5f) {  // "Instrument change: clean" (presets.ino soundInit)
          soundInit((int)atof(val));
          batchBegin();
          sendAllParams();
          presetList();
          batchEnd();
          markDirty();
          return;
        }
        setParam(i, atof(val));
        printParam(i);
        soundEdit(i);
        if (i != P_HOLD && i != P_MUTE) markDirty();  // never restored anyway
        return;
      }
    }
    emitf("ERR unknown key %s", key);
  } else if (!strcmp(cmd, "get")) {
    sendAllParams();
  } else if (!strcmp(cmd, "bootloader")) {
    // Restart into the chip's own loader on the USB-C port ("USB JTAG/serial"), for flashing without the BOOT button
    // (main board V2: BOOT/RESET are hand-soldered parts). Also from the app over WiFi. Leaves it by flashing or RESET.
    emit("OK restarting into the USB loader: flash now (arduino-cli / Turemin Tool), then it restarts");
    delay(200);
    usb_persist_restart(RESTART_BOOTLOADER);
  } else if (!strcmp(cmd, "kr106")) {
    kr106Command(strtok(nullptr, ""));
  } else if (!strcmp(cmd, "version")) {  // for the flash page (web/flash): firmware, board and chip in one line
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    emitf("VERSION %s board %s chip %s rev %d cores %d flash %u MB psram %u KB built %s %s idf %s mac %02x%02x%02x%02x%02x%02x",
          FW_VERSION, boardV2 ? "V2" : "DevKit", ESP.getChipModel(), ESP.getChipRevision(), ESP.getChipCores(),
          (unsigned)(ESP.getFlashChipSize() >> 20), (unsigned)(ESP.getPsramSize() >> 10), __DATE__, __TIME__,
          esp_get_idf_version(), mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  } else if (!strcmp(cmd, "preset")) {
    char *rest = strtok(nullptr, "");
    char list[] = "list";
    batchBegin();  // load = all params + preset list in one message
    handlePresetCommand(rest ? rest : list);
    batchEnd();
    markDirty();
  } else if (!strcmp(cmd, "hue")) {
    char *rest = strtok(nullptr, "");
    char status[] = "status";
    handleHueCommand(rest ? rest : status);
  } else if (!strcmp(cmd, "visfps")) {  // diagnostics: frame rate of the moving visuals, "nocap" = no signal copy
    char *a = strtok(nullptr, " \t"), *b = strtok(nullptr, " \t");
    if (a) visFps = constrain(atoi(a), 1, 40);
    visNoCapture = b && !strcmp(b, "nocap");
    emitf("VISFPS %d%s", visFps, visNoCapture ? " nocap" : "");
  } else if (!strcmp(cmd, "sensdiag")) {  // sensdiag [n]: signal/ambient per sensor (sensors.ino)
    char *a = strtok(nullptr, " \t");
    sensorDiag(a ? atoi(a) : 10);
  } else if (!strcmp(cmd, "i2c")) {  // i2c scan: every address that answers on the main bus (mux channel as it is)
    char list[600] = "";
    int n = 0, codes[6] = {0};
    char *khz = strtok(nullptr, " \t");  // "i2c 100": scan at 100 kHz (slow edges show up as false answers at 400)
    if (khz && !strcmp(khz, "ch")) {  // "i2c ch <0-7>": switch the mux to that channel and list what answers behind it
      char *c = strtok(nullptr, " \t");
      int ch = c ? atoi(c) : 0;
      char *k = strtok(nullptr, " \t");  // "i2c ch <n> <kHz>": slower clock (long cables)
      char found[200] = "";
      int fn = 0;
      uint8_t sel;
      int back;
      {
        I2cLock lock;
        if (k) Wire.setClock(atoi(k) * 1000);
        Wire.beginTransmission(0x70);
        Wire.write((uint8_t)(1 << (ch & 7)));
        sel = Wire.endTransmission();
        back = Wire.requestFrom((uint8_t)0x70, (uint8_t)1) == 1 ? Wire.read() : -1;  // the mux tells which channels are on
        for (uint8_t a = 1; a < 127; a++) {
          if (a == 0x70) continue;
          Wire.beginTransmission(a);
          Wire.write(0);
          if (Wire.endTransmission() == 0) fn += snprintf(found + fn, sizeof(found) - fn, " 0x%02X", a);
        }
        if (k) Wire.setClock(400000);
        muxChannel = -1;  // the sensors switch the mux back themselves (without this they read the wrong channel until a restart)
      }
      emitf("I2C mux channel %d (select %u, mux reads back 0x%02X, expected 0x%02X): found%s", ch, sel, back & 0xFF,
            1 << (ch & 7), fn ? found : " nothing");
      return;
    }
    if (khz && !strcmp(khz, "probe")) {  // "i2c probe <hex>": one write of two bytes (like the seesaw probe), its error code
      char *h = strtok(nullptr, " \t");
      uint8_t ad = h ? (uint8_t)strtol(h, nullptr, 16) : 0x49, e;
      char *k = strtok(nullptr, " \t");  // optional clock in kHz for this one probe
      {
        I2cLock lock;
        if (k) Wire.setClock(atoi(k) * 1000);
        Wire.beginTransmission(ad);
        Wire.write(0);
        Wire.write(1);
        e = Wire.endTransmission();
        if (k) Wire.setClock(400000);
      }
      emitf("I2C probe 0x%02X: %u (0 ok, 2 address not answered, 4 other error, 5 timeout)", ad, e);
      return;
    }
    {
      I2cLock lock;
      if (khz) Wire.setClock(atoi(khz) * 1000);
      for (uint8_t a = 1; a < 127; a++) {
        Wire.beginTransmission(a);
        Wire.write(0);  // one byte: an empty write ("probe") answered at random addresses with this driver (2026-10-28)
        uint8_t e = Wire.endTransmission();
        codes[e < 5 ? e : 5]++;
        if (e == 0) n += snprintf(list + n, sizeof(list) - n, " 0x%02X", a);
      }
      if (khz) Wire.setClock(400000);
    }
    emitf("I2C found:%s", n ? list : " nothing");
    emitf("I2C codes: ok %d, too long %d, addr nack %d, data nack %d, no answer %d, timeout %d", codes[0], codes[1], codes[2],
          codes[3], codes[4], codes[5]);
  } else if (!strcmp(cmd, "batt")) {  // battery gauge (battery.ino)
    batteryStatus();
  } else if (!strcmp(cmd, "mem")) {  // free memory: internal RAM (WiFi and the web server need it) and PSRAM
    emitf("MEM internal free %u KB, largest block %u KB, lowest ever %u KB; PSRAM free %u KB",
          (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
          (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
          (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024),
          (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
    char *sub = strtok(nullptr, " \t");
    if (sub && !strcmp(sub, "tasks")) {  // "mem tasks": internal heap size and every task's unused stack
      emitf("MEM internal heap total %u KB", (unsigned)(heap_caps_get_total_size(MALLOC_CAP_INTERNAL) / 1024));
      TaskStatus_t *st = (TaskStatus_t *)malloc(32 * sizeof(TaskStatus_t));  // only while asked
      if (!st) return;
      UBaseType_t n = uxTaskGetSystemState(st, 32, nullptr);
      for (UBaseType_t i = 0; i < n; i++)
        emitf("TASK %s core %d prio %u stack-unused %u B %s", st[i].pcTaskName, st[i].xCoreID == tskNO_AFFINITY ? -1 : (int)st[i].xCoreID,
              (unsigned)st[i].uxCurrentPriority, (unsigned)st[i].usStackHighWaterMark,
              esp_ptr_external_ram(st[i].pxStackBase) ? "psram" : "internal");
      free(st);
    }
  } else if (!strcmp(cmd, "stats")) {
    // avg = mean over all blocks since the last "stats"; slow = blocks above 1100 us
    // realtime = audio produced / time passed (100 % = keeps up; below = the DAC got silence in between)
    static uint32_t lastStatsMs = 0, lastReads[2] = {0, 0};
    float secs = (millis() - lastStatsMs) / 1000.0f;
    emitf("STATS last reset: %s, up %lu s, board %s", resetReasonText(), millis() / 1000, boardV2 ? "V2" : "DevKit");
    emitf("STATS render avg %lu us, max %lu us, slow %lu/%lu, budget %lu us, realtime %.0f %%, underruns %lu, ws clients %u, state resets %lu",
          renderBlocks ? renderUsSum / renderBlocks : 0, renderUsMax, renderSlow, renderBlocks, (uint32_t)(1000000ULL * BLOCK / SAMPLE_RATE),
          secs > 0.5f ? 100.0f * renderBlocks * BLOCK / SAMPLE_RATE / secs : 100.0f, i2sUnderruns, (unsigned)ws.count(), audioStateResets);
    emitf("STATS control part avg %.1f us per block (before the sample loop)", renderBlocks ? (float)(ctrlCycSum / renderBlocks) / (getCpuFrequencyMhz()) : 0.0f);
    ctrlCycSum = 0;
    if (plaitsLate || plaitsBlocks) emitf("STATS plaits core 0: %lu blocks, %lu late, avg %lu us", plaitsBlocks, plaitsLate,
                                          plaitsBlocks ? plaitsUsSum / plaitsBlocks : 0);
    plaitsBlocks = 0; plaitsLate = 0; plaitsUsSum = 0;
    if (krLate || krBlocks) emitf("STATS kr106 core 0: %lu blocks, %lu late, avg %lu us", krBlocks, krLate,
                                  krBlocks ? krUsSum / krBlocks : 0);
    krBlocks = 0; krLate = 0; krUsSum = 0;
    emitf("STATS effects core 0 (echo, reverb): %lu blocks, %lu late, avg %lu us", ftBlocks, ftLate,
          ftBlocks ? ftUsSum / ftBlocks : 0);
    ftBlocks = 0; ftLate = 0; ftUsSum = 0;
    emitf("STATS sensors s1 %.1f/s s2 %.1f/s (%s)", (sensorReads[0] - lastReads[0]) / secs,
          (sensorReads[1] - lastReads[1]) / secs, params[P_SENSFAST] > 0.5f ? "fast" : "normal");
    if (senTimed)
      emitf("STATS sensor phases: start %lu us, until done %lu us, read %lu us (per reading)",
            senStartUs / senTimed, senWaitUs / senTimed, senReadUs / senTimed);
    senStartUs = 0; senWaitUs = 0; senReadUs = 0; senTimed = 0;
    lastStatsMs = millis();
    lastReads[0] = sensorReads[0];
    lastReads[1] = sensorReads[1];
    if (battPct >= 0) emitf("STATS battery %.2f V %d %%", battMv / 1000.0f, (int)battPct);
    nvs_stats_t nvs;
    if (nvs_get_stats(nullptr, &nvs) == ESP_OK)
      emitf("STATS nvs entries used %u free %u total %u", (unsigned)nvs.used_entries, (unsigned)nvs.free_entries,
            (unsigned)nvs.total_entries);
    renderUsMax = 0;
    renderUsSum = 0; renderBlocks = 0; renderSlow = 0;
    i2sUnderruns = 0;
  } else if (!strcmp(cmd, "calib")) {
    handleCalibCommand(strtok(nullptr, " \t"));
  } else if (!strcmp(cmd, "panic")) {  // all notes off, back to the classic theremin sound
    batchBegin();
    presetClassic();
    sendAllParams();
    presetList();
    batchEnd();
  } else if (!strcmp(cmd, "update")) {
    handleUpdateCommand(strtok(nullptr, " \t"));
  } else if (!strcmp(cmd, "secrets")) {
    handleSecretsCommand(strtok(nullptr, ""));
  } else if (!strcmp(cmd, "midi")) {  // "midi test": a short scale out of USB-MIDI and the jack
    char *a = strtok(nullptr, " \t");
    if (a && !strcmp(a, "test")) midiTest();
    else emit("ERR usage: midi test");
  } else if (!strcmp(cmd, "jam")) {  // jam [off|lead|join] (jam.ino)
    handleJamCommand(strtok(nullptr, " \t"));
  } else if (!strcmp(cmd, "crash")) {  // the last crash dump: task, address, backtrace (devlog.ino)
    devCrashSummary("CRASH");
  } else if (!strcmp(cmd, "report")) {  // problem report for the app: info, settings, log (devlog.ino)
    devReport();
  } else if (!strcmp(cmd, "backing")) {  // backing [on|off|surprise] (backing.ino)
    backingCommand(strtok(nullptr, ""));
  } else if (!strcmp(cmd, "padview")) {  // game controller page (padview.ino)
    padViewCommand(strtok(nullptr, ""));
  } else if (!strcmp(cmd, "padhit")) {
    padHitCommand(strtok(nullptr, " \t"));
  } else if (!strcmp(cmd, "padgyro")) {
    padGyroCommand(strtok(nullptr, ""));
  } else if (!strcmp(cmd, "whatsnew")) {  // whatsnew [reset]: the What's new page / new-entry dots (whatsnew.ino)
    handleWhatsNewCommand(strtok(nullptr, ""));
  } else if (!strcmp(cmd, "startmel")) {  // own start melody (startmel.ino)
    handleStartMelCommand(strtok(nullptr, ""));
  } else if (!strcmp(cmd, "autojam")) {  // autojam [on|off]: call and answer (jam_auto.ino)
    char *a = strtok(nullptr, " \t");
    if (a && *a) {
      setParam(P_AUTOJAM, !strcmp(a, "play") || !strcmp(a, "2") ? 2 : !strcmp(a, "swap") || !strcmp(a, "3") ? 3
                          : !strcmp(a, "on") || !strcmp(a, "answer") || !strcmp(a, "1") ? 1 : 0);
      printParam(P_AUTOJAM);
    }
    autoJamStatus();
  } else if (!strcmp(cmd, "usbhost")) {  // USB host mode (usbhost.ino): status
    usbHostStatus();
  } else if (!strcmp(cmd, "clock")) {
    midiClockStatus();
  } else if (!strcmp(cmd, "save")) {
    saveParams();
  } else if (!strcmp(cmd, "tutorial")) {  // tutorial start | stop | next | (status)
    char *what = strtok(nullptr, " \t");
    handleTutorialCommand(what);
  } else if (!strcmp(cmd, "loop")) {  // loop rec | stop | clear | (status)
    char *what = strtok(nullptr, " \t");
    handleLoopCommand(what);
  } else if (!strcmp(cmd, "dice")) {  // dice sound | dice pattern
    char *what = strtok(nullptr, " \t");
    handleDiceCommand(what);
  } else if (!strcmp(cmd, "drum")) {  // drum hit <0-6> [velocity 0..1] | drum fill | drum copy
    char *rest = strtok(nullptr, "");
    char none[] = "";
    handleDrumCommand(rest ? rest : none);
  } else if (!strcmp(cmd, "gs")) {  // gain staging while measuring: gs [revwet|revdry|echodry|rescomp|compt|comprel|comp] [value]
    char *n = strtok(nullptr, " \t");
    char *v = strtok(nullptr, " \t");
    if (n && v) {
      float x = atof(v);
      if (!strcmp(n, "revwet")) gsRevWet = x;
      else if (!strcmp(n, "revdry")) gsRevDry = x;
      else if (!strcmp(n, "echodry")) gsEchoDry = x;
      else if (!strcmp(n, "rescomp")) gsResComp = x;
      else if (!strcmp(n, "compt")) gsCompT = x;
      else if (!strcmp(n, "comprel")) gsCompRel = x;
      else if (!strcmp(n, "comp")) gsCompOn = x > 0.5f;
      else if (!strcmp(n, "lim")) gsLimT = x < 0.2f ? 0.2f : x;
    }
    emitf("GS revwet %.3f revdry %.3f echodry %.3f rescomp %.3f compt %.3f comprel %.4f comp %d lim %.2f", (float)gsRevWet,
          (float)gsRevDry, (float)gsEchoDry, (float)gsResComp, (float)gsCompT, (float)gsCompRel, (int)gsCompOn, (float)gsLimT);
  } else if (!strcmp(cmd, "play")) {  // play <midi note> [ms]
    char *n = strtok(nullptr, " \t");
    char *ms = strtok(nullptr, " \t");
    if (!n) {
      emit("ERR usage: play <note> [ms]");
      return;
    }
    testNote = constrain(atof(n), 24.0f, 108.0f);
    testNoteUntil = millis() + (ms ? constrain(atoi(ms), 10, 30000) : 1000);
    emitf("OK play %.2f", (float)testNote);
  } else if (!strcmp(cmd, "ma3")) {
    char *rest = strtok(nullptr, "");
    char none[] = "";
    handleMa3Command(rest ? rest : none);
  } else if (!strcmp(cmd, "osc")) {
    char *rest = strtok(nullptr, "");
    char none[] = "";
    handleOscCommand(rest ? rest : none);
  } else if (!strcmp(cmd, "persona")) {  // persona | persona say <text>
    personaCommand(strtok(nullptr, ""));
  } else if (!strcmp(cmd, "user")) {  // user [clear]: what the tutorial learned (nickname, generation, job)
    char *a = strtok(nullptr, " \t");
    if (a && !strcmp(a, "clear")) {
      userNick[0] = 0;
      userGen = userJob = -1;
      userStore();
    }
    emitf("USER nick \"%s\" gen %d job %d lang %d", userNick, userGen, userJob, (int)params[P_LANG]);
  } else if (!strcmp(cmd, "nearby")) {  // nearby [scan|test|testwifi] (nearby.ino)
    nearbyCommand(strtok(nullptr, " \t"));
  } else if (!strcmp(cmd, "pedals")) {  // pedals [n|off]: the pedal board (pedals.ino), n = pedal 1-16
    char *a = strtok(nullptr, " \t");
    if (a && !strcmp(a, "off")) pedalView = false;
    else { if (a) pedalSel = constrain(atoi(a) - 1, 0, PEDAL_COUNT - 1); pedalsOpen(); }
    emitf("PEDALS %s %d", pedalView ? "on" : "off", pedalSel + 1);
  } else if (!strcmp(cmd, "standby")) {  // standby [on|off|poop] (standby.ino)
    standbyCommand(strtok(nullptr, " \t"));
  } else if (!strcmp(cmd, "qr")) {  // qr [0|1|2|off]: "Connect phone" QR codes on the display
    char *a = strtok(nullptr, " \t");
    char *b = strtok(nullptr, " \t");
    if (a && !strcmp(a, "share")) qrPage = QR_SHARE;
    else if (a && !strcmp(a, "packs")) qrPage = QR_PACKS;  // qr share | qr soon <0-3>: the cards from the menu
    else if (a && !strcmp(a, "soon")) { soonIdx = b ? constrain(atoi(b), 0, 2) : 0; qrPage = QR_SOON; }
    else qrPage = a && !strcmp(a, "off") ? -1 : a ? constrain(atoi(a), 0, qrPageCount() - 1) : 0;
    emitf("OK qr %d", (int)qrPage);
  } else if (!strcmp(cmd, "enc")) {  // enc | enc turn <n> | enc press | enc hold (simulated encoder)
    char *a = strtok(nullptr, " \t"), *b = strtok(nullptr, " \t");
    // also over WiFi: the app's "Remote" tab turns and presses the encoder from the phone
    if (a && !strcmp(a, "turn")) {
      int n = b ? atoi(b) : 1;
      for (int i = 0; i < abs(n); i++) menuTurn(n > 0 ? 1 : -1);
    } else if (a && !strcmp(a, "press")) menuPress();
    else if (a && !strcmp(a, "hold")) menuLongPress();
    encoderStatus();
  } else if (!strcmp(cmd, "pong") || !strcmp(cmd, "game")) {  // pong [off] | game pong|flappy|duel|off
    char *a = strtok(nullptr, " \t");
    if (!strcmp(cmd, "pong")) a = a && !strcmp(a, "off") ? a : (char *)"pong";
    if (!a || !strcmp(a, "off")) gameStop();
    else if (!strcmp(a, "pong")) pongStart();
    else if (!strcmp(a, "flappy")) flappyStart();
    else if (!strcmp(a, "duel")) duelStart();
    else if (!strcmp(a, "ski")) skiStart();
    else if (!strcmp(a, "rocket")) rocketStart();
    else if (!strcmp(a, "banditos")) banditosStart();
    else if (!strcmp(a, "beer")) beerStart();
    else if (!strcmp(a, "tick")) tickStart();
    else if (!strcmp(a, "touch")) touchStart();
    else if (!strcmp(a, "form")) formStart();
    else if (!strcmp(a, "runner")) runnerStart();
    else if (!strcmp(a, "police")) policeStart();
    else if (!strcmp(a, "disco")) discoStart();
    else if (!strcmp(a, "diva")) divaStart();
    else if (!strcmp(a, "mandala")) mandalaStart();
    else if (!strcmp(a, "scanner")) scannerStart();
    else emit("ERR usage: game pong|flappy|duel|ski|rocket|banditos|beer|tick|touch|form|runner|police|disco|diva|mandala|off");
  } else if (!strcmp(cmd, "alles1")) {  // alles1 on|off|idle: the party mode (alles1.ino)
    alles1Command(strtok(nullptr, " \t"));
  } else if (!strcmp(cmd, "scanner")) {  // scanner test 0|1|2: simulated hands (party_scanner.ino), USB only
    char *a = strtok(nullptr, " \t"), *b = strtok(nullptr, " \t");
    if (!cmdFromIp && a && !strcmp(a, "test")) scannerTest(b ? atoi(b) : 1);
  } else if (!strcmp(cmd, "hs")) {  // highscores (hiscore.ino)
    hsCommand(strtok(nullptr, ""));
  } else if (!strcmp(cmd, "gamesound")) {  // gamesound <game>|off: the signature sound of a browser game
    gameSoundCommand(strtok(nullptr, " \t"));
  } else if (!strcmp(cmd, "gnote")) {  // gnote <midi note> <ms>: a note on the game sound (browser games)
    char *n = strtok(nullptr, " \t"), *ms = strtok(nullptr, " \t");
    if (n && gameSoundOn()) gameNote(atof(n), ms ? constrain(atoi(ms), 20, 3000) : 200);
  } else if (!strcmp(cmd, "hands")) {  // hands on|off: stream both hand heights (ui/pong.html)
    handsCommand(strtok(nullptr, " \t"));
  } else if (!strcmp(cmd, "lights")) {  // lights | lights test (colour chase over all LEDs)
    lightsCommand(strtok(nullptr, " \t"));
  } else if (!strcmp(cmd, "knobs")) {  // knobs | knobs turn <1-4> <n> | knobs press <1-4> (simulated knobs)
    char *a = strtok(nullptr, " \t"), *b = strtok(nullptr, " \t"), *c = strtok(nullptr, " \t");  // also over WiFi (Remote tab)
    if (a && b && !strcmp(a, "turn")) knobsSimulate(atoi(b), c ? atoi(c) : 1, false);
    else if (a && b && !strcmp(a, "press")) knobsSimulate(atoi(b), 0, true);
    knobsStatus();
  } else if (!strcmp(cmd, "sound")) {  // sound <n=Name&key=value&…>: load a shared sound | sound share: print the link
    char *rest = strtok(nullptr, "");
    if (rest && !strcmp(rest, "share")) {  // in pieces: a line holds ~150 characters (emitf), the link is longer
      String u = shareUrl();
      int parts = (u.length() + 139) / 140;
      for (int i = 0; i < parts; i++) emitf("SHARE %d/%d %s", i + 1, parts, u.substring(i * 140, i * 140 + 140).c_str());
    }
    // a command line holds 112 characters, a sound up to ~600: "sound + <piece>" collects, "sound end" loads
    else if (rest && rest[0] == '+' && rest[1] == ' ') {
      if (!shareBuf) shareBuf = (char *)ps_calloc(1024, 1);
      if (shareBuf && strlen(shareBuf) + strlen(rest + 2) < 1023) strcat(shareBuf, rest + 2);
    } else if (rest && !strcmp(rest, "end")) {
      if (shareBuf && *shareBuf) { batchBegin(); shareLoad(shareBuf); batchEnd(); shareBuf[0] = 0; }
    } else if (rest && *rest) { batchBegin(); shareLoad(rest); batchEnd(); }
    else emit("ERR usage: sound share | sound n=Name&key=value&...");
  } else if (!strcmp(cmd, "duo")) {  // duo <note> | duo off: fake left hand for the second voice (tests, screenshots)
    char *a = strtok(nullptr, " ");
    if (!a || !strcmp(a, "off")) duoPresent = false;
    else { duoTarget = atof(a); duoPresent = true; }
    emitf("DUO test %s", duoPresent ? "on" : "off");
  } else if (!strcmp(cmd, "fake")) {  // fake <mm1|-> <mm2|-> [ms]: pretend hands at these distances (demos), "fake off"
    char *a = strtok(nullptr, " \t"), *b = strtok(nullptr, " \t"), *c = strtok(nullptr, " \t");
    if (!a || !strcmp(a, "off")) {
      if (fakeUntil) fakeUntil = millis() | 1;  // ends at the next sensor step (hands leave)
      emit("OK fake off");
      return;
    }
    fakeMm[0] = strcmp(a, "-") ? constrain(atoi(a), 30, 2000) : NO_RANGE;
    fakeMm[1] = b && strcmp(b, "-") ? constrain(atoi(b), 30, 2000) : NO_RANGE;
    fakeUntil = (millis() + (c ? constrain(atoi(c), 50, 600000) : 2000)) | 1;
  } else if (!strcmp(cmd, "demo")) {  // demo <note> <hand 0..1> <mod 0..1|-> [ms]: fake hands (UI tests)
    displayDemo(strtok(nullptr, ""));
  } else if (!strcmp(cmd, "shot")) {  // display content as run-length encoded RGB565 (tools/display_shot.py)
    displayShot();
  } else if (!strcmp(cmd, "btn")) {
    char *rest = strtok(nullptr, "");
    char none[] = "";
    handleButtonCommand(rest ? rest : none);
  } else if (!strcmp(cmd, "autosave")) {
    char *arg = strtok(nullptr, " \t");
    autosaveOn = !(arg && !strcmp(arg, "off"));
    if (!autosaveOn) paramsDirty = false;
    emit(autosaveOn ? "OK autosave on" : "OK autosave off until reboot");
  } else if (!strcmp(cmd, "defaults")) {
    settingsReset();
  } else if (!strcmp(cmd, "factoryreset")) {  // erase everything, like new (app only, it asks first)
    factoryReset();
  } else if (!strcmp(cmd, "radiooff")) {  // noise test: WiFi off until the next reboot
    emit("OK WiFi radio off until reboot");
    ws.closeAll();
    delay(100);
    WiFi.mode(WIFI_OFF);
  } else if (!strcmp(cmd, "sensor1")) {  // noise test: stop/start sensor 1's laser
    char *arg = strtok(nullptr, " \t");
    bool off = arg && !strcmp(arg, "off");
    s1Paused = off;  // the scheduler in loop() simply stops starting measurements
    emit(off ? "OK sensor 1 laser stopped" : "OK sensor 1 laser running");
  } else if (!strcmp(cmd, "meter")) {  // diagnostics: "LVL <rms> <dbfs>" 10x per second
    char *arg = strtok(nullptr, " \t");
    meterOn = !(arg && !strcmp(arg, "off"));
    emit(meterOn ? "OK meter on" : "OK meter off");
  } else if (!strcmp(cmd, "pair")) {
    handlePairCommand(strtok(nullptr, ""));
  } else if (!strcmp(cmd, "net")) {
    printNet();
  } else if (!strcmp(cmd, "wifiscan")) {
    wifiScanStart();
  } else if (!strcmp(cmd, "wifioff")) {
    prefs.begin("wifi", false);
    prefs.clear();
    prefs.end();
    startSta("", "");
    emit("OK wifioff");
    printNet();
  } else {
    emitf("ERR unknown command %s", cmd);
  }
}

void processCommands() {
  static char buf[112];
  static int len = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      buf[len] = 0;
      cmdFromIp = 0;
      cmdFromApp = false;
      cmdPaired = true;  // the USB cable
      cmdClientId = 0;
      handleCommand(buf);
      len = 0;
    } else if (len < (int)sizeof(buf) - 1) {
      buf[len++] = c;
    }
  }
  CommandLine cmd;
  while (xQueueReceive(commandQueue, &cmd, 0) == pdTRUE) {
    cmdFromIp = cmd.from;
    cmdFromApp = cmd.app;
    cmdPaired = cmd.paired;
    cmdClientId = cmd.client;
    handleCommand(cmd.text);
  }
}
