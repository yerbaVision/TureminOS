// Parameters: set/print, defaults, loading and storing in NVS, autosave. The table is in params.h.

// ---------- parameters ----------
void setParam(int id, float value) {
  if (!isfinite(value)) return;  // "set vol nan" would silence the synth for good (saved, poisons filter states)
  params[id] = constrain(value, PARAM_DEFS[id].min, PARAM_DEFS[id].max);
}

void printParam(int id) {
  emitf("P %s %g", PARAM_DEFS[id].key, (float)params[id]);
}

void loadDefaults() {
  for (int i = 0; i < P_COUNT; i++) params[i] = PARAM_DEFS[i].def;
}

// Settings saved before the ADSR existed: use their single "fade" as attack and release
void migrateFade(int storedCount) {
  if (storedCount > P_ATT) return;
  setParam(P_ATT, params[P_FADE]);
  setParam(P_REL, params[P_FADE]);
}

void loadSaved() {
  // Older firmware saved fewer params; params are only ever appended,
  // so the stored values map 1:1 onto the first entries.
  float stored[P_COUNT];
  prefs.begin("synth", true);
  size_t len = prefs.getBytesLength("p");
  int n = min((int)(len / sizeof(float)), (int)P_COUNT);
  bool ok = n > 0 && prefs.getBytes("p", stored, n * sizeof(float)) == n * sizeof(float);
  prefs.end();
  if (ok) {
    for (int i = 0; i < n; i++) setParam(i, stored[i]);
    migrateFade(n);
  }
  params[P_BKON] = 0;  // the backing track starts off (backing.ino)
  params[P_HOLD] = 0;  // never start in hold
  params[P_MUTE] = 0;  // or muted
  params[P_JAM] = 0;
  params[P_AUTOJAM] = 0;  // the auto jam never starts by itself after a restart
  params[P_FXFRZ] = 0;  // a frozen drone is never brought back   // or still in last night's jam: a jam is started on the device each time (nearby card, menu)
  params[P_DRFILL] = 0; params[P_DRSTUT] = 0;  // momentary
  Serial.println(ok ? "Loaded saved settings" : "Using default settings");
}

void storeParams() {
  float stored[P_COUNT];
  for (int i = 0; i < P_COUNT; i++) stored[i] = modBaseValue(i);
  prefs.begin("synth", false);
  prefs.putBytes("p", stored, sizeof(stored));
  // the name belongs to this sound, not to the preset pointer: after a restart the board showed "Horror Theremin" over
  // another sound (Moog + arpeggio, ~90 % CPU) because the pointer and the sound had been saved at different times.
  // NVS skips writes of unchanged values.
  prefs.putString("name", presetName);
  prefs.putBool("edit", soundEdited);
  prefs.end();
}

void saveParams() {
  storeParams();
  emit("OK saved");
}

void markDirty() {
  uint32_t now = millis();
  if (!paramsDirty) dirtyFirst = now;
  paramsDirty = true;
  dirtyLast = now;
}

// Flash writes stop the cache for both cores; the audio task needs PSRAM, so a write stalls the sound (measured: up to
// 35 ms = 10 lost blocks, 2026-10-26). All writes that can wait therefore wait until it is quiet: no hand, no test or
// game note and (almost) nothing at the output for 1.5 s; at the latest after 60 s.
static uint32_t quietSince = 0;
bool flashQuiet() {
  uint32_t now = millis();
  bool sound = handPresent || oscS2Hand || (testNoteUntil && (int32_t)(testNoteUntil - now) > 0) || visOutRms > 0.01f;
  if (sound) quietSince = now;
  return now - quietSince > 1500;
}

// Small NVS integers (best scores, preset pointer) written later, when quiet
struct NvsLater { char ns[12], key[12]; int value; bool used; };
static NvsLater nvsLater[8];
static uint32_t nvsLaterFirst = 0;
void nvsIntLater(const char *ns, const char *key, int value) {
  NvsLater *slot = nullptr;
  for (auto &e : nvsLater)
    if (e.used && !strcmp(e.ns, ns) && !strcmp(e.key, key)) slot = &e;  // newer value of the same key
  for (auto &e : nvsLater)
    if (!slot && !e.used) slot = &e;
  if (!slot) return;
  if (!slot->used) {
    strlcpy(slot->ns, ns, sizeof(slot->ns));
    strlcpy(slot->key, key, sizeof(slot->key));
  }
  slot->value = value;
  if (!nvsLaterFirst) nvsLaterFirst = millis() | 1;
  slot->used = true;
}

static void nvsLaterFlush() {
  for (auto &e : nvsLater) {
    if (!e.used) continue;
    Preferences p;
    p.begin(e.ns, false);
    p.putInt(e.key, e.value);
    p.end();
    e.used = false;
  }
  nvsLaterFirst = 0;
}

void autosaveTick() {
  uint32_t now = millis();
  bool quiet = flashQuiet();
  if (nvsLaterFirst && (quiet || now - nvsLaterFirst > 60000)) nvsLaterFlush();
  hsFlush(quiet);  // highscore tables (hiscore.ino)
  if (presetStoreAt && (int32_t)(now - presetStoreAt) >= 0) {  // a preset was loaded (presets.ino): store it now, quiet or
    presetStoreAt = 0;                                        // not; a short stall right after a sound change goes unheard
    if (autosaveOn && tutStep < 0 && !gameSoundOn()) {
      nvsLaterFlush();  // the preset pointer ("cur")
      storeParams();
      paramsDirty = false;
      return;
    }
  }
  if (!paramsDirty || !autosaveOn || tutStep >= 0 || gameSoundOn()) return;  // tutorial / game sounds are never stored
  if (now - dirtyLast < 2000 && now - dirtyFirst < 10000) return;
  if (!quiet && now - dirtyFirst < 60000) return;  // not while it plays
  paramsDirty = false;
  storeParams();
}
