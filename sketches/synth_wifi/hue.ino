// Philips Hue: note -> color, hand -> brightness, via the bridge's local REST API (v1).
// Needs the board on the home network (same LAN as the bridge).
//
// Commands (Serial / WebSocket):
//   hue scan          find the bridge via mDNS (_hue._tcp)
//   hue ip <a.b.c.d>  set the bridge IP by hand
//   hue pair          press the bridge's link button, then send this (waits 30 s)
//   hue rooms         list rooms/zones as "HUEROOM <id> <name>", then "HUEROOM end"
//   hue room <id>     drive the lights of this room (or zone)
//   hue room all      drive all lights of the bridge (room -2: one group command for all, at most 1/s)
//   hue forget        drop bridge, key and room
//   hue status        "HUE <state> <ip> room <id> lights <n>"
// Driving is switched on/off with the synth parameter "hue" (set hue 1).
//
// All network work happens in hueTask (core 0); commands are queued to it.
#include <HTTPClient.h>
#include <ArduinoJson.h>

const uint32_t HUE_TICK_MS = 100;  // budget per light command = 10/s (Hue guideline)
const int HUE_MAX_LIGHTS = 16;
const int HUE_ALL = -2;               // "room" = every light of the bridge (group 0)
const uint32_t HUE_GROUP_MS = 1000;   // the bridge takes about one group command per second
extern volatile bool oscS2Hand;       // osc.ino: the mod hand is there

struct HueCommand {
  char cmd[8];
  char arg[40];
};
QueueHandle_t hueQueue;
static TaskHandle_t hueTaskHandle = nullptr;  // started on first use (hueEnsureTask)
Preferences huePrefs;  // own instance: loop() uses `prefs` at the same time

// Owned by hueTask
String hueIp, hueUser;
int hueRoom = -1;
int hueLights[HUE_MAX_LIGHTS];
int hueLightCount = 0;
const char *hueState = "none";  // none, found, pairing, paired, error

void hueSave() {
  huePrefs.begin("hue", false);
  huePrefs.putString("ip", hueIp);
  huePrefs.putString("user", hueUser);
  huePrefs.putInt("room", hueRoom);
  huePrefs.end();
}

void hueLoad() {
  huePrefs.begin("hue", true);
  hueIp = huePrefs.getString("ip", "");
  hueUser = huePrefs.getString("user", "");
  hueRoom = huePrefs.getInt("room", -1);
  huePrefs.end();
  hueState = hueUser.length() ? "paired" : hueIp.length() ? "found" : "none";
}

void huePrintStatus() {
  emitf("HUE %s %s room %d lights %d", hueState, hueIp.length() ? hueIp.c_str() : "-", hueRoom,
        hueLightCount);
}

// Queue a command for hueTask (called from loop)
void handleHueCommand(char *args) {
  HueCommand c = {};
  char *sub = strtok(args, " \t");
  char *arg = strtok(nullptr, "");
  if (!sub) sub = (char *)"status";
  strncpy(c.cmd, sub, sizeof(c.cmd) - 1);
  if (arg) strncpy(c.arg, arg, sizeof(c.arg) - 1);
  if (!hueTaskHandle && !strcmp(c.cmd, "status")) {  // the apps ask on every connect: no task needed for that
    huePrintStatus();
    return;
  }
  hueEnsureTask();
  if (xQueueSend(hueQueue, &c, 0) != pdTRUE) emit("ERR hue busy");
}

String hueUrl(const String &path) {
  return "http://" + hueIp + "/api" + path;
}

// HTTP request to the bridge; returns the response body, "" on failure
String hueRequest(const char *method, const String &path, const String &body) {
  if (!hueIp.length() || WiFi.status() != WL_CONNECTED) return "";
  HTTPClient http;
  http.setConnectTimeout(1000);
  http.setTimeout(1500);
  if (!http.begin(hueUrl(path))) return "";
  http.addHeader("Content-Type", "application/json");
  int code = http.sendRequest(method, body);
  String res = code > 0 ? http.getString() : "";
  http.end();
  return res;
}

void hueScan() {
  if (WiFi.status() != WL_CONNECTED) {
    emit("ERR hue needs the home network (WiFi card)");
    return;
  }
  emit("HUE searching");
  int n = MDNS.queryService("hue", "tcp");
  if (n <= 0) {
    hueState = "none";
    emit("ERR hue bridge not found - enter its IP by hand");
    return;
  }
  hueIp = MDNS.address(0).toString();
  hueUser = "";
  hueState = "found";
  hueSave();
  huePrintStatus();
}

void huePair() {
  if (!hueIp.length()) {
    emit("ERR hue no bridge - scan or set IP first");
    return;
  }
  hueState = "pairing";
  huePrintStatus();
  for (int i = 0; i < 30; i++) {
    String res = hueRequest("POST", "", "{\"devicetype\":\"turemin#esp32s3\"}");
    JsonDocument doc;
    if (!deserializeJson(doc, res)) {
      const char *user = doc[0]["success"]["username"];
      if (user) {
        hueUser = user;
        hueState = "paired";
        hueSave();
        huePrintStatus();
        return;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(1000));  // error 101 = button not pressed yet
  }
  hueState = hueUser.length() ? "paired" : "found";
  emit("ERR hue pairing timed out - press the bridge button, then Pair");
  huePrintStatus();
}

// Fetches the groups; lists rooms/zones and/or loads the lights of hueRoom
void hueGroups(bool list) {
  if (!hueUser.length()) {
    if (list) emit("ERR hue not paired");
    return;
  }
  String res = hueRequest("GET", "/" + hueUser + "/groups", "");
  JsonDocument filter;
  filter["*"]["name"] = true;
  filter["*"]["type"] = true;
  filter["*"]["lights"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, res, DeserializationOption::Filter(filter)) || !doc.is<JsonObject>()) {
    hueState = "error";
    emit("ERR hue could not read rooms");
    return;
  }
  hueLightCount = 0;
  if (list) emitf("HUEROOM %d All lights", HUE_ALL);
  for (JsonPair g : doc.as<JsonObject>()) {
    const char *type = g.value()["type"] | "";
    if (strcmp(type, "Room") && strcmp(type, "Zone")) continue;
    int id = atoi(g.key().c_str());
    if (list) emitf("HUEROOM %d %s", id, g.value()["name"] | "?");
    if (id == hueRoom) {
      JsonArray lights = g.value()["lights"].as<JsonArray>();
      for (JsonVariant l : lights) {
        if (hueLightCount < HUE_MAX_LIGHTS) hueLights[hueLightCount++] = atoi(l.as<const char *>());
      }
    }
  }
  if (list) emit("HUEROOM end");
  if (hueRoom == HUE_ALL) {  // count the bridge's lights (for the status line); group 0 drives them all
    JsonDocument lf;
    lf["*"]["type"] = true;
    JsonDocument lights;
    if (!deserializeJson(lights, hueRequest("GET", "/" + hueUser + "/lights", ""), DeserializationOption::Filter(lf)))
      hueLightCount = lights.as<JsonObject>().size();
  }
  hueState = "paired";
}

void hueRunCommand(const char *cmd, const char *arg) {
  if (!strcmp(cmd, "scan")) {
    hueScan();
  } else if (!strcmp(cmd, "ip")) {
    IPAddress ip;
    if (!ip.fromString(arg)) {
      emit("ERR hue invalid IP");
      return;
    }
    hueIp = ip.toString();
    hueUser = "";
    hueState = "found";
    hueSave();
    huePrintStatus();
  } else if (!strcmp(cmd, "pair")) {
    huePair();
  } else if (!strcmp(cmd, "rooms")) {
    hueGroups(true);
    huePrintStatus();
  } else if (!strcmp(cmd, "room")) {
    hueRoom = !strcmp(arg, "all") ? HUE_ALL : atoi(arg);
    hueSave();
    hueGroups(false);
    huePrintStatus();
  } else if (!strcmp(cmd, "forget")) {
    hueIp = hueUser = "";
    hueRoom = -1;
    hueLightCount = 0;
    hueState = "none";
    hueSave();
    huePrintStatus();
  } else {
    huePrintStatus();
  }
}

// Distance between two hue angles on the 0..65535 color wheel
int32_t hueDistance(int32_t a, int32_t b) {
  int32_t d = abs(a - b) % 65536;
  return min(d, 65536 - d);
}

// Lights are driven in "frames": one snapshot of color + brightness is sent to
// every light of the room back to back, so all lights show the same state.
// After a frame of N lights the task waits N * 100 ms, which keeps the average
// at ~10 commands/s; transitiontime fades smoothly into the next frame.
void hueTask(void *) {
  hueLoad();
  int32_t sentHue = -1, sentBri = -1;  // last frame; -1 = resend
  bool roomLoaded = false;

  while (true) {
    uint32_t t0 = millis();
    uint32_t wait = HUE_TICK_MS;
    HueCommand c;
    if (xQueueReceive(hueQueue, &c, 0) == pdTRUE) {
      hueRunCommand(c.cmd, c.arg);
      sentHue = sentBri = -1;  // resend everything
      roomLoaded = hueLightCount > 0;
    }

    bool online = WiFi.status() == WL_CONNECTED && hueUser.length() && (hueRoom >= 0 || hueRoom == HUE_ALL);
    if (online && !roomLoaded) {  // after boot: load the saved room's lights
      hueGroups(false);
      roomLoaded = true;
    }

    if (online && params[P_HUE] > 0.5f && (hueLightCount > 0 || hueRoom == HUE_ALL)) {
      int mode = (int)params[P_HUEMODE];  // 0 note color, 1 color, 2 brightness, 3 both, 4 SL color + SR brightness
      bool present = handPresent;
      float t = handT;  // 0 = near limit, 1 = far limit

      float hueF;  // position on the color wheel, 0..1
      if (mode == 0) {
        int pc = ((int)roundf(targetSemi) % 12 + 12) % 12;
        int idx = params[P_HUECOL] > 0.5f ? (pc * 7) % 12 : pc;  // circle of fifths
        hueF = idx / 12.0f;
      } else if (mode == 2) {
        hueF = params[P_HUEFIX];
      } else {
        hueF = t * 0.75f;  // near red -> green -> blue -> far violet
      }

      float level;
      if (!present) level = params[P_HUEDIM];
      else if (mode >= 2) level = params[P_HUEBRI] * (1.0f - 0.9f * t);  // near = bright
      else level = params[P_HUEBRI];

      // Mode 4: both hands are dimmers - the left sensor (SL) turns the color wheel, the right one (SR)
      // sets the brightness (higher hand = brighter, up to "huebri"). The sides follow "swapsens".
      // A hand that leaves keeps its value, like a dimmer that stays where it was set.
      static float holdHue = -1, holdLevel = -1;
      if (mode == 4) {
        bool pitchRight = params[P_SWAPSENS] > 0.5f;
        bool pHand = handPresent || drumHandPresent, mHand = oscS2Hand && params[P_S2ON] > 0.5f;
        bool slHand = pitchRight ? mHand : pHand, srHand = pitchRight ? pHand : mHand;
        float slT = pitchRight ? (float)s2Dist : (float)handT, srT = pitchRight ? (float)handT : (float)s2Dist;
        if (holdHue < 0) holdHue = params[P_HUEFIX];
        if (holdLevel < 0) holdLevel = params[P_HUEBRI];
        if (slHand) holdHue = constrain(slT, 0.0f, 1.0f) * 0.85f;  // red .. yellow .. green .. blue .. violet
        if (srHand) holdLevel = params[P_HUEBRI] * constrain(srT, 0.0f, 1.0f);
        hueF = holdHue;
        level = holdLevel;
      }

      int32_t hue = (int32_t)(hueF * 65535);
      int32_t bri = level < 0.01f ? 0 : 1 + (int)(level * 253);
      // Thresholds keep sensor noise from causing a stream of tiny updates
      bool changed = sentBri < 0 || (bri == 0) != (sentBri == 0) || abs(bri - sentBri) > 3 ||
                     (bri > 0 && hueDistance(hue, sentHue) > 400);

      if (changed && hueRoom == HUE_ALL) {  // all lights: one group command, at most one per second
        String body = bri == 0 ? String("{\"on\":false,\"transitiontime\":4}")
                               : "{\"on\":true,\"hue\":" + String(hue) + ",\"sat\":254,\"bri\":" +
                                   String(bri) + ",\"transitiontime\":" + String(mode == 0 ? 2 : 10) + "}";
        hueRequest("PUT", "/" + hueUser + "/groups/0/action", body);
        sentHue = hue;
        sentBri = bri;
        wait = HUE_GROUP_MS;
      } else if (changed) {
        uint32_t frameMs = HUE_TICK_MS * hueLightCount;
        int tt = mode == 0 ? 1 : max(1, (int)(frameMs / 100));  // continuous modes glide
        String body = bri == 0 ? String("{\"on\":false,\"transitiontime\":4}")
                               : "{\"on\":true,\"hue\":" + String(hue) + ",\"sat\":254,\"bri\":" +
                                   String(bri) + ",\"transitiontime\":" + String(tt) + "}";
        for (int i = 0; i < hueLightCount; i++) {
          hueRequest("PUT", "/" + hueUser + "/lights/" + String(hueLights[i]) + "/state", body);
        }
        sentHue = hue;
        sentBri = bri;
        wait = frameMs;
      }
    }

    uint32_t spent = millis() - t0;
    vTaskDelay(pdMS_TO_TICKS(spent < wait ? wait - spent : 1));
  }
}

// The task (8 KB stack in internal RAM) starts only when Hue is used: switched on or a hue command (2026-10-24: the
// games pushed the free internal RAM down to 30 KB; with Hue off its stack was 7 KB unused)
void hueEnsureTask() {
  if (!hueTaskHandle) xTaskCreatePinnedToCore(hueTask, "hue", 8192, nullptr, 2, &hueTaskHandle, 0);
}

void hueTick() {  // loop(): Hue switched on later (app, menu)
  if (params[P_HUE] > 0.5f) hueEnsureTask();
}

void startHue() {
  hueQueue = xQueueCreate(4, sizeof(HueCommand));
  hueLoad();  // saved bridge and room: the status is right before the task runs
  hueTick();
}
