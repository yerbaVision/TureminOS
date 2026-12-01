// Firmware updates from GitHub (public repo with release builds only, no source code):
//   https://github.com/yerbaVision/Turemin-firmware/releases/latest/download/version.json
//   {"version": "v1.2.3", "url": "https://github.com/.../turemin.bin", "size": 1844163, "sha256": "..."}
// Needs the home WiFi (internet). HTTPS with the built-in root certificates; the image is only
// activated if size and SHA-256 match. Rollback: a new image confirms itself after 15 s of running;
// if it crashes or is reset before that, the bootloader starts the previous firmware again.
//
// Commands: update | update check | update install
// Parameters: updchk (check after connecting to the home WiFi), updauto (then install on its own)
// Status lines: "VER <version>", "UPD checking|uptodate|available|dev|progress|done|error ..."
//   UPD uptodate <current> <latest>    UPD available <current> <latest>    UPD progress <percent>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <Update.h>
#include <ArduinoJson.h>
#include "mbedtls/sha256.h"
#include "mbedtls/pk.h"
#include "mbedtls/base64.h"
#include "signing_key.h"  // #47: releases are signed
#include "esp_ota_ops.h"
#include "mbedtls/platform.h"

const char *UPDATE_INDEX = "https://github.com/yerbaVision/Turemin-firmware/releases/latest/download/version.json";

TaskHandle_t updaterTaskHandle = nullptr;
volatile int updRequest = 0;  // 1 = check, 2 = install
String updLatest, updUrl, updSha, updNotes, updSig;  // sig: base64 DER signature of the image's SHA-256 (#47)  // notes: what is new in updLatest (CHANGELOG.md)
uint32_t updSize = 0;
String updState = "unknown";  // last state line without "UPD " (sent again on "get")
// For the display (other task): copies of state and notes behind a mutex, and the progress
SemaphoreHandle_t updLock = xSemaphoreCreateMutex();
char updStateC[96] = "unknown", *updNotesC = nullptr;  // notes: PSRAM (#87), made under updLock
static const int UPD_NOTES_MAX = 1600;
static void updNotesAlloc() {
  if (!updNotesC) updNotesC = (char *)heap_caps_calloc(UPD_NOTES_MAX, 1, MALLOC_CAP_SPIRAM);
}
volatile int updProgress = -1;     // 0..100 while installing
volatile bool updHasNew = false;   // a release newer than this firmware was found (orange dot)
volatile bool updDevOffer = false;  // dev build: any release can be installed, but it is not "newer"

bool updAvailableNow() {  // badge + "update ready": only a real newer version
  return updHasNew;
}

bool updInstallable() {  // the update page may install (also a release over a dev build)
  return updHasNew || updDevOffer;
}

// Display: copy of the state line and the notes (false if busy - try again next frame)
bool updSnapshot(char *state, int stateLen, char *notes, int notesLen) {
  if (!updLock || xSemaphoreTake(updLock, pdMS_TO_TICKS(5)) != pdTRUE) return false;
  strlcpy(state, updStateC, stateLen);
  updNotesAlloc();
  if (notes) strlcpy(notes, updNotesC ? updNotesC : "", notesLen);
  xSemaphoreGive(updLock);
  return true;
}

void updPublish() {  // updater task: refresh the copies
  if (!updLock || xSemaphoreTake(updLock, pdMS_TO_TICKS(50)) != pdTRUE) return;
  strlcpy(updStateC, updState.c_str(), sizeof(updStateC));
  updNotesAlloc();
  if (updNotesC) strlcpy(updNotesC, updNotes.c_str(), UPD_NOTES_MAX);
  xSemaphoreGive(updLock);
}

// The bootloader keeps a freshly installed image "pending" until it is confirmed (rollback).
bool verifyRollbackLater() {
  return true;  // confirmed in updaterTick() after 15 s instead of right at boot
}

// "v1.2.3" -> 1002003, "dev"/garbage -> 0
long versionNumber(const String &v) {
  int a = 0, b = 0, c = 0;
  if (sscanf(v.c_str(), "v%d.%d.%d", &a, &b, &c) != 3) return 0;
  return a * 1000000L + b * 1000L + c;
}

// "UPDNOTE <line>" for each line of the release notes, then "UPDNOTE end" (the app shows them)
void updSendNotes() {
  if (!updNotes.length()) return;
  batchBegin();
  int start = 0;
  while (start < (int)updNotes.length()) {
    int nl = updNotes.indexOf('\n', start);
    if (nl < 0) nl = updNotes.length();
    String l = updNotes.substring(start, min(nl, start + 140));
    if (l.length()) emitf("UPDNOTE %s", l.c_str());
    start = nl + 1;
  }
  emit("UPDNOTE end");
  batchEnd();
}

void updStatus(const String &s) {
  updState = s;
  updPublish();
  emitf("UPD %s", s.c_str());
}


// #47: true if sigB64 (base64 DER, ECDSA P-256) is a signature of hash (SHA-256) by the Turemin release key
static bool fwSignatureOk(const uint8_t *hash, const char *sigB64) {
  uint8_t sig[128];
  size_t sigLen = 0;
  if (!sigB64 || !*sigB64 ||
      mbedtls_base64_decode(sig, sizeof(sig), &sigLen, (const unsigned char *)sigB64, strlen(sigB64)) != 0)
    return false;
  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);
  bool ok = mbedtls_pk_parse_public_key(&pk, (const unsigned char *)FW_SIGNING_PUBKEY, sizeof(FW_SIGNING_PUBKEY)) == 0 &&
            mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, hash, 32, sig, sigLen) == 0;
  mbedtls_pk_free(&pk);
  return ok;
}

// "update keytest": the built-in test signature must verify, a changed message must not
static void fwSignatureSelfTest() {
  uint8_t h[32];
  mbedtls_sha256((const unsigned char *)FW_SIGNING_TEST_MSG, strlen(FW_SIGNING_TEST_MSG), h, 0);
  bool good = fwSignatureOk(h, FW_SIGNING_TEST_SIG);
  h[0] ^= 1;
  bool bad = fwSignatureOk(h, FW_SIGNING_TEST_SIG);
  emitf("UPD keytest %s (valid signature %s, changed image %s)", good && !bad ? "OK" : "FAILED",
        good ? "accepted" : "REJECTED", bad ? "ACCEPTED" : "rejected");
}

bool updCheck() {
  updStatus("checking " FW_VERSION);
  NetworkClientSecure tls;
  tls.useBuiltinCACertBundle();
  HTTPClient http;
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);  // GitHub redirects to its download host
  http.setTimeout(15000);
  if (!http.begin(tls, UPDATE_INDEX)) {
    updStatus("error no connection");
    return false;
  }
  int code = http.GET();
  if (code != 200) {
    String why = code < 0 ? http.errorToString(code) : String("HTTP ") + code;
    http.end();
    updStatus("error check failed (" + why + ", free RAM " + heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024 +
              " KB, largest block " + heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024 + " KB)");
    return false;
  }
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, http.getString());
  http.end();
  if (err || !doc["version"].is<const char *>() || !doc["url"].is<const char *>() || !doc["sha256"].is<const char *>()) {
    updStatus("error bad version.json");
    return false;
  }
  updLatest = doc["version"].as<String>();
  updNotes = doc["notes"] | "";
  if (updNotes.length() > 2000) updNotes = updNotes.substring(0, 2000);
  updUrl = doc["url"].as<String>();
  updSha = doc["sha256"].as<String>();
  updSig = doc["sig"] | "";
  updSize = doc["size"] | 0;
  long cur = versionNumber(FW_VERSION), latest = versionNumber(updLatest);
  updHasNew = cur && latest > cur;
  updDevOffer = !cur && latest > 0;
  if (!cur) updStatus(String("dev " FW_VERSION " ") + updLatest);  // local build: offer, never auto-install
  else if (latest > cur) updStatus(String("available " FW_VERSION " ") + updLatest);
  else updStatus(String("uptodate " FW_VERSION " ") + updLatest);
  updSendNotes();
  return latest > cur || !cur;
}

void updInstall() {
  if (!updUrl.length() || !updSize || updSha.length() != 64) {
    updStatus("error check first");
    return;
  }
  otaActive = true;  // mute: flash writes stall the audio
  NetworkClientSecure tls;
  tls.useBuiltinCACertBundle();
  HTTPClient http;
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  http.setTimeout(20000);
  bool ok = false;
  String error = "download failed";
  uint8_t *buf = (uint8_t *)heap_caps_malloc(4096, MALLOC_CAP_SPIRAM);
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  if (buf && http.begin(tls, updUrl) && http.GET() == 200 && (uint32_t)http.getSize() == updSize &&
      Update.begin(updSize, U_FLASH)) {
    mbedtls_sha256_starts(&sha, 0);
    NetworkClient *stream = http.getStreamPtr();
    uint32_t done = 0, lastData = millis();
    int lastPct = -1;
    while (done < updSize && millis() - lastData < 20000) {
      size_t avail = stream->available();
      if (!avail) {
        if (!http.connected()) break;
        vTaskDelay(1);
        continue;
      }
      int n = stream->readBytes(buf, min(avail, (size_t)4096));
      if (n <= 0) continue;
      mbedtls_sha256_update(&sha, buf, n);
      if (Update.write(buf, n) != (size_t)n) {
        error = "flash write failed";
        break;
      }
      done += n;
      lastData = millis();
      int pct = done * 100 / updSize;
      updProgress = pct;
      if (pct / 5 != lastPct / 5) {
        lastPct = pct;
        emitf("UPD progress %d", pct);
      }
    }
    if (done == updSize) {
      uint8_t digest[32];
      mbedtls_sha256_finish(&sha, digest);
      char hex[65];
      for (int i = 0; i < 32; i++) sprintf(hex + 2 * i, "%02x", digest[i]);
      if (!updSha.equalsIgnoreCase(hex)) error = "checksum mismatch";
      else if (!fwSignatureOk(digest, updSig.c_str())) error = updSig.length() ? "signature invalid" : "not signed";  // #47
      else ok = Update.end(true);
    } else if (error == "download failed") {
      error = "download incomplete";
    }
    if (!ok) Update.abort();
  }
  mbedtls_sha256_free(&sha);
  if (buf) heap_caps_free(buf);
  http.end();
  if (!ok) {
    otaActive = false;
    updProgress = -1;
    updStatus("error " + error);
    return;
  }
  updStatus("done " + updLatest + " restarting");
  delay(800);  // let the status line reach the app
  ESP.restart();
}

// The task only lives while it has work: the boot check once after joining the home WiFi, and a check/install from
// the app or the device. Then it ends itself and gives its 8 KB stack back to the internal RAM, which WiFi needs
// (#43: with it running all the time only ~21 KB were free and the web server could hang).
volatile bool updBootCheckDone = false;
uint32_t updConnectedSince = 0;

void updaterTask(void *) {
  uint32_t idleSince = millis();
  while (true) {
    uint32_t note = 0;
    xTaskNotifyWait(0, 0, &note, pdMS_TO_TICKS(1000));
    bool online = WiFi.status() == WL_CONNECTED;
    int req = updRequest;
    updRequest = 0;
    if (req && !online) {
      updStatus("error no home WiFi (internet needed)");
      req = 0;
    }
    if (!req && !updBootCheckDone && online && updConnectedSince && millis() - updConnectedSince > 10000) {
      updBootCheckDone = true;  // once per boot, 10 s after joining the home WiFi
      if (params[P_UPDCHK] > 0.5f) {
        bool newer = updCheck();
        if (newer && params[P_UPDAUTO] > 0.5f && versionNumber(FW_VERSION)) updInstall();
      }
      idleSince = millis();
      continue;
    }
    if (req == 1) updCheck();
    if (req == 2) {
      if (!updUrl.length()) updCheck();
      updInstall();
    }
    if (req) idleSince = millis();
    bool waitingForBoot = !updBootCheckDone && params[P_UPDCHK] > 0.5f;
    if (!waitingForBoot && !updRequest && millis() - idleSince > 5000) break;  // nothing left to do
  }
  updaterTaskHandle = nullptr;
  vTaskDelete(nullptr);
}

void updaterStartTask() {
  if (!updaterTaskHandle)
    // priority 1 (#87, 2026-11-24): at 0 it starved behind display/fxtail/WiFi while playing, the TLS handshake took
    // minutes and GitHub closed it ("connection refused"). The watchdog watches core 1 only, so IDLE0 may wait.
    xTaskCreatePinnedToCore(updaterTask, "updater", 8192, nullptr, 1, &updaterTaskHandle, 0);
}

// TLS (mbedTLS) allocates ~40-50 KB per connection. The core puts it in internal RAM, which the
// reverb buffers mostly use (only ~38 KB free) -> the HTTPS connection failed. Same effect as
// ESP-IDF's CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC: TLS memory from PSRAM, internal RAM as fallback.
static void *tlsCalloc(size_t n, size_t size) {
  void *p = heap_caps_calloc(n, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
static void tlsFree(void *p) {
  heap_caps_free(p);
}

void startUpdater() {
  mbedtls_platform_set_calloc_free(tlsCalloc, tlsFree);
  // TLS needs a large stack; core 0 next to WiFi, lowest priority (audio and sensors run on core 1)
  // priority 0 = the idle task's: the TLS handshake of the check is seconds of pure CPU on core 0. At priority 1,
  // with the display drawing 20 fps beside it, IDLE0 got no time for 5 s -> task watchdog reset (2026-10-22)
  // the task starts later: from updaterTick (home WiFi joined) or with a request (updaterStartTask)
}

// From loop(): confirm a freshly installed image once it has run for 15 s
void updaterTick() {
  bool online = WiFi.status() == WL_CONNECTED;
  if (!online) updConnectedSince = 0;
  else if (!updConnectedSince) updConnectedSince = millis();
  // not while presets are being written (2026-11-24: a crash during a preset write while the check ran cost 28 presets)
  bool presetsQuiet = !presetWriteMs || millis() - presetWriteMs > 30000;
  if (online && !updBootCheckDone && params[P_UPDCHK] > 0.5f && millis() - updConnectedSince > 8000 && presetsQuiet) updaterStartTask();
  static bool confirmed = false;
  if (confirmed || millis() < 15000) return;
  confirmed = true;
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
      state == ESP_OTA_IMG_PENDING_VERIFY) {
    esp_ota_mark_app_valid_cancel_rollback();
    emit("UPD confirmed " FW_VERSION);
  }
}

void handleUpdateCommand(const char *arg) {
  if (!arg || !strcmp(arg, "status")) {
    emit("VER " FW_VERSION);
    emitf("UPD %s", updState.c_str());
    updSendNotes();
    return;
  }
  if (!strcmp(arg, "keytest")) {  // #47: the release key works on this device
    fwSignatureSelfTest();
    return;
  }
  if (!strcmp(arg, "check")) updRequest = 1;
  else if (!strcmp(arg, "install")) {
    if (paramsDirty && autosaveOn) {  // keep the last changes across the restart
      paramsDirty = false;
      storeParams();
    }
    updRequest = 2;
  } else {
    emit("ERR usage: update [check|install]");
    return;
  }
  if (updaterTaskHandle) xTaskNotify(updaterTaskHandle, 1, eSetBits);
  else updaterStartTask();
}

// ---------- passwords (NVS "secret", never in a release build) ----------
// Local builds take AP_PASSWORD / OTA_PASSWORD from config.h and store them, so a later release
// build (which contains no passwords) keeps working with the same ones. A board that never had a
// local build gets random passwords (AP password: on the display's "Connect phone" QR code).
String randomPassword(int len) {
  const char *abc = "abcdefghjkmnpqrstuvwxyz23456789";  // no 0/o, 1/l/i
  String s;
  for (int i = 0; i < len; i++) s += abc[esp_random() % 31];
  return s;
}

void loadSecrets() {  // after WiFi.mode(): the radio makes esp_random() truly random
  Preferences p;
  p.begin("secret", false);
  apPass = p.getString("ap", "");
  otaPass = p.getString("ota", "");
#ifndef TUREMIN_RELEASE
  if (strlen(AP_PASSWORD) >= 8 && strcmp(AP_PASSWORD, "change-me-please") && apPass != AP_PASSWORD) {
    apPass = AP_PASSWORD;
    p.putString("ap", apPass);
  }
  // OTA password per device (#47 C, 2026-11-25): SHA-256 of OTA_PASSWORD + ":" + the STA MAC (12 hex), first 20 hex
  // characters. One leaked device password no longer opens the others. tools/ota_pw.py computes it from the MAC
  // ("version" prints it) for arduino-cli upload.
  if (strlen(OTA_PASSWORD) >= 8 && strcmp(OTA_PASSWORD, "change-me-too")) {
    uint8_t mac[6], h[32];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    char src[96];
    int n = snprintf(src, sizeof(src), "%s:%02x%02x%02x%02x%02x%02x", OTA_PASSWORD, mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    mbedtls_sha256((const unsigned char *)src, n, h, 0);
    char pw[21];
    for (int i = 0; i < 10; i++) snprintf(pw + i * 2, 3, "%02x", h[i]);
    if (otaPass != pw) {
      otaPass = pw;
      p.putString("ota", otaPass);
    }
  }
#endif
  if (apPass.length() < 8) {
    apPass = randomPassword(10);
    p.putString("ap", apPass);
  }
  if (otaPass.length() < 8) {
    otaPass = randomPassword(12);
    p.putString("ota", otaPass);
  }
  p.end();
}

// "secrets" over the USB cable only (never over WiFi): show or set the passwords, active after a restart
void handleSecretsCommand(char *arg) {
  if (cmdFromIp) {
    emit("ERR secrets: only over the USB cable");
    return;
  }
  char *which = arg ? strtok(arg, " \t") : nullptr;
  char *value = which ? strtok(nullptr, " \t") : nullptr;
  if (!which) {
    Serial.printf("SECRET ap %s ota %s\n", apPass.c_str(), otaPass.c_str());
    return;
  }
  if ((strcmp(which, "ap") && strcmp(which, "ota")) || !value || strlen(value) < 8) {
    Serial.println("ERR usage: secrets [ap|ota <at least 8 characters>]");
    return;
  }
  Preferences p;
  p.begin("secret", false);
  p.putString(which, value);
  p.end();
  Serial.printf("OK %s password stored, active after a restart\n", which);
}
