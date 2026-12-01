// Sound presets: 16 named slots, one file each in the FFat partition (/presets/<n>.bin).
// Before, 8 slots lived in NVS (namespace "presets"); they are moved to files once and removed
// from NVS (it is only 20 KB and was nearly full). Without FFat: 8 slots in NVS as before.
// NVS "presets" keeps "init" (factory presets written) and "cur" (current slot).
// A preset stores only the sound (wave, effects, arpeggiator, modulation targets ...),
// not the setup: playing ranges, LED, MIDI, Hue, startup sound, sensor 2 on/off.
// On the first start the factory presets are written; later firmware adds new ones to free slots.
//
// Commands:
//   preset list           "PRESET <n> <name>" for used slots, "PRESET current <n>", "SOUNDNAME <name>[*]", "PRESET end"
//   preset load <n>       load slot n (0..15), then sends all parameters like "get"
//   preset save <n> <name>
//   preset delete <n>
//   preset init           clean sound: defaults for all sound params except the instrument
//   preset factory        writes every factory preset that is missing (by name) into a free slot
//   preset classic        panic: back to the classic theremin sound (factory preset 1, not saved)
// The BOOT button: short press = hold, long press = next preset (see loop()).

#include <FFat.h>
#include <esp_partition.h>
int PRESET_SLOTS = 8;      // 16 once FFat is mounted
bool presetFiles = false;  // presets stored as files (FFat), else NVS

// Name and icon of every slot in RAM. Reading them from flash on demand (preset list on every app connect,
// load and menu page) stalled the audio task ~125 ms each time (flash reads stop the cache that the audio
// task needs for its PSRAM buffers): 38 lost blocks, heard as a broken 4th note of the startup chime.
struct PresetInfo {
  bool used;
  int8_t icon;
  int8_t cat;  // CATEGORY_NAMES, never 0 once read (auto = from the instrument)
  char name[24];
};
PresetInfo presetInfo[PRESET_SLOTS_MAX];
bool presetInfoReady = false;
void presetInfoRead(int slot);
int currentPreset = -1;
const uint32_t PRESET_MAGIC = 0x31525054;  // "TPR1"

struct PresetHeader {
  uint32_t magic;
  uint16_t count;  // stored parameters (older files have fewer, params are only appended)
  char name[24];
};

// Setup parameters (fixed list): presets never store a meaning for them
bool isSetupParam(int i) {
  switch (i) {
    case P_NEAR: case P_FAR: case P_LED: case P_HOLD: case P_WELCOME:
    case P_HUE: case P_HUEBRI: case P_HUEDIM: case P_HUECOL: case P_HUEMODE: case P_HUEFIX:
    case P_MIDI: case P_MIDICH: case P_MIDINOTES: case P_MIDICC: case P_MIDIBEND: case P_LOCAL:
    case P_S2ON: case P_S2NEAR: case P_S2FAR: case P_S2CC:
    case P_MET: case P_MBEATS: case P_MDIV: case P_METVOL: case P_MACCENT: case P_MSOUND:
    case P_BTN1S: case P_BTN1L: case P_BTN2S: case P_BTN2L: case P_BTN3S: case P_BTN3L: case P_MUTE: case P_OSC: case P_OSCPORT: case P_MIDITRS: case P_SWAPSENS: case P_DISP: case P_DISPBRI: case P_MCLKOUT: case P_MCLKIN: case P_UPDCHK: case P_UPDAUTO: case P_VOLMAX: case P_SENSFAST:
    case P_FXEQ: case P_EQLO: case P_EQMID: case P_EQHI:
    case P_DRUMS: case P_DRMODE: case P_DRKIT: case P_DRSTYLE: case P_DRSEC: case P_DRDENS: case P_DRVOL:
    case P_DRSWING: case P_DRTONE: case P_DRFILL: case P_DRSTUT: case P_DRQUANT: case P_DRLEFT: case P_THEME: case P_TUNE: case P_TRANSP: case P_PCURVE: case P_WIDTH: case P_LOOPLEN: case P_LOOPVOL: case P_TUTSTART:
    case P_MA3: case P_MA3PORT: case P_MA3PAGE: case P_MA3FL: case P_MA3FR: case P_MA3KEY: case P_MA3INT:
    case P_VIS: case P_MSCOPE:
    case P_K1TGT: case P_K2TGT: case P_K3TGT: case P_K4TGT: case P_K1BTN: case P_K2BTN: case P_K3BTN: case P_K4BTN: case P_DISP28:
    case P_RINGS: case P_RINGMODE: case P_RINGBRI: case P_RINGHUE: case P_RINGROT: case P_VOLWHEEL: case P_KPAGE:
    case P_ALLES1: case P_PORTAL: case P_A1SOUND: case P_A1IDLE: case P_SCMODE: case P_RINGIDLE: case P_BATT: case P_I2S16: case P_I2S2: case P_SPKON: case P_SPKVOL: case P_LINEON: case P_LINEVOL: case P_MUXCH2: case P_MINMM: case P_MUXCH1: case P_SENSPWR: case P_INSTCL: case P_JAM: case P_SENSRANGE: case P_FXFRZ: case P_RINGHUE2: case P_WIFION: case P_MHOLD: case P_MIDIIN: case P_MIDIINCH: case P_BENDRNG: case P_USBHOST:
    case P_DUO: case P_DUOWAVE: case P_DUOOCT: case P_DUOVOL: case P_DUOREL: case P_DRVERB: case P_DRHUMAN: case P_DRPUMP:
    case P_DRPK: case P_DRPS: case P_DRPC: case P_DRPH: case P_DRPO: case P_DRPP: case P_DRPT: case P_UISND: case P_UIVOL: case P_STANDBY: case P_NEARBY: case P_LANG: case P_PERSONA: case P_GTEMPO: case P_GKEY: case P_HELP: case P_AUTOJAM: case P_AJBARS: case P_JROLE: case P_JGUIDE: case P_PKEEP:
    case P_BKON: case P_BKPROG: case P_BKBARS: case P_BKCHORD: case P_BKBASS: case P_BKVOL: case P_BKFOLLOW:
      return true;
  }
  return false;
}

// Parameters that presets and instrument changes leave alone: the setup, plus tempo / key + scale while
// "Global tempo" / "Global key" are on (#76). Preset files still store them (export, turning the switch off).
bool isGlobalParam(int i) {
  if (isSetupParam(i)) return true;
  if (i == P_BPM) return params[P_GTEMPO] > 0.5f;
  if (i == P_KEY || i == P_SCALE) return params[P_GKEY] > 0.5f;
  return false;
}

int paramIndex(const char *key) {
  for (int i = 0; i < P_COUNT; i++) {
    if (!strcmp(key, PARAM_DEFS[i].key)) return i;
  }
  return -1;
}

void presetKey(char *buf, char kind, int slot) {
  buf[0] = kind;
  buf[1] = '0' + slot;
  buf[2] = 0;
}

String presetPath(int slot) {
  return String("/presets/") + slot + ".bin";
}

// ---- storage: files (FFat) or NVS; count = parameters stored ----
bool presetWriteRaw(int slot, const char *name, const float *values, int count) {
  presetWriteMs = millis() | 1;  // the update check waits (updater.ino)
  usbHostPause(true);            // keyboard mode: the USB host tasks wait (usbhost.ino, crash 2026-11-24)
  bool ok = presetWriteRaw2(slot, name, values, count);
  usbHostPause(false);
  return ok;
}

static bool presetWriteRaw2(int slot, const char *name, const float *values, int count) {
  if (presetFiles) {
    PresetHeader h = {PRESET_MAGIC, (uint16_t)count, {0}};
    strlcpy(h.name, name, sizeof(h.name));
    String tmp = presetPath(slot) + ".tmp";
    File f = FFat.open(tmp, FILE_WRITE);
    if (!f) return false;
    bool ok = f.write((const uint8_t *)&h, sizeof(h)) == sizeof(h) &&
              f.write((const uint8_t *)values, count * sizeof(float)) == count * sizeof(float);
    f.close();
    if (ok) {  // replace in one step: a power cut never leaves half a preset
      FFat.remove(presetPath(slot));
      ok = FFat.rename(tmp, presetPath(slot));
    }
    presetInfoRead(slot);
    if (ok) presetGuardSet(slot, name);
    return ok;
  }
  char k[3];
  prefs.begin("presets", false);
  presetKey(k, 'n', slot);
  prefs.putString(k, name);
  presetKey(k, 'p', slot);
  bool ok = prefs.putBytes(k, values, count * sizeof(float)) == count * sizeof(float);
  prefs.end();
  presetInfoRead(slot);
  return ok;
}

// Reads up to P_COUNT values; returns how many were stored (0 = empty slot)
int presetReadRaw(int slot, float *values, char *name, size_t nameSize) {
  if (presetFiles) {
    File f = FFat.open(presetPath(slot), FILE_READ);
    if (!f) return 0;
    PresetHeader h;
    int n = 0;
    if (f.read((uint8_t *)&h, sizeof(h)) == sizeof(h) && h.magic == PRESET_MAGIC) {
      n = min((int)h.count, (int)P_COUNT);
      if (f.read((uint8_t *)values, n * sizeof(float)) != n * sizeof(float)) n = 0;
      if (name) strlcpy(name, h.name, nameSize);
    }
    f.close();
    return n;
  }
  char k[3];
  presetKey(k, 'p', slot);
  prefs.begin("presets", true);
  size_t len = prefs.getBytesLength(k);
  int n = min((int)(len / sizeof(float)), (int)P_COUNT);
  if (n <= 0 || prefs.getBytes(k, values, n * sizeof(float)) != n * sizeof(float)) n = 0;
  presetKey(k, 'n', slot);
  if (name) strlcpy(name, prefs.getString(k, "").c_str(), nameSize);
  prefs.end();
  return n;
}

void presetRemoveRaw(int slot) {
  if (presetFiles) {
    usbHostPause(true);
    FFat.remove(presetPath(slot));
    usbHostPause(false);
    presetInfoRead(slot);
    presetGuardSet(slot, "");
    return;
  }
  char k[3];
  prefs.begin("presets", false);
  presetKey(k, 'p', slot);
  prefs.remove(k);
  presetKey(k, 'n', slot);
  prefs.remove(k);
  prefs.end();
}

void presetWrite(int slot, const char *name, const float *values) {
  presetWriteRaw(slot, name, values, P_COUNT);
}

// Mount FFat (formats it on the very first start, ~1-2 s) and move NVS presets into files
// A board that is already set up never gets its file system formatted: FFat.begin(true) formats silently when the
// mount fails once, and on 2026-11-09 a breadboard Turemin came up with all 24 presets gone (NVS settings intact).
void presetStorageSetup() {
  prefs.begin("presets", true);
  bool setUp = prefs.isKey("init");
  prefs.end();
  bool mounted = FFat.begin(false);
  if (!mounted && !setUp) {
    mounted = FFat.begin(true);  // brand-new board: format once
    if (mounted) Serial.println("FFat formatted (first start)");
  }
  if (!mounted) {
    Serial.println("FFat mount FAILED - not formatting (presets may still be there), presets in NVS (8 slots)");
    emit("ERR file system not mounted - presets unavailable (not formatted)");
    return;
  }
  FFat.mkdir("/presets");
  presetFiles = true;
  PRESET_SLOTS = PRESET_SLOTS_MAX;
  int moved = 0;
  for (int slot = 0; slot < 8; slot++) {
    char k[3], name[24];
    presetKey(k, 'p', slot);
    prefs.begin("presets", true);
    bool inNvs = prefs.isKey(k);
    prefs.end();
    if (!inNvs) continue;
    float values[P_COUNT];
    presetFiles = false;  // read from NVS
    int n = presetReadRaw(slot, values, name, sizeof(name));
    presetFiles = true;
    if (n > 0 && presetWriteRaw(slot, name, values, n)) {
      File check = FFat.open(presetPath(slot), FILE_READ);  // only remove what is safely on file
      bool ok = check && check.size() == sizeof(PresetHeader) + n * sizeof(float);
      if (check) check.close();
      if (ok) {
        presetFiles = false;
        presetRemoveRaw(slot);
        presetFiles = true;
        moved++;
      }
    }
  }
  if (moved) Serial.printf("Presets: %d moved from NVS to files\n", moved);
}

// Factory presets: defaults plus a few overrides ("key=value ..." pairs)
struct FactoryPreset {
  const char *name;
  const char *values;
};
const FactoryPreset FACTORY[] = {
  {"Classic Theremin", "wave=0 scale=0 vibd=0.25 vibr=5.5 glide=40 fade=60 rmix=0.35 rsize=0.8 picon=1 pcat=1"},
  {"Glass Bells", "wave=6 arp=1 chord=2 arpdiv=1 arpoct=2 bpm=110 decay=2.5 scale=2 rmix=0.5 rsize=0.85 dmix=0.25 dtime=360 picon=2 pcat=6"},
  {"Fuzz Lead", "wave=2 dmode=2 drive=0.6 sub1=0.5 cut=3000 res=0.4 dmix=0.3 dtime=300 dfb=0.4 scale=4 glide=30 picon=3 pcat=2"},
  {"Sub Drone", "wave=1 sub2=0.8 sub1=0.6 fade=400 rmix=0.5 rsize=0.9 cut=1500 glide=120 lo=33 picon=4 pcat=4"},
  {"Flute", "wave=10 scale=0 vibd=0.2 glide=60 rmix=0.4 rsize=0.8 picon=5 pcat=2"},
  {"Synthwave Arp", "wave=2 arp=3 chord=1 arpdiv=3 bpm=110 gate=0.4 cut=2000 res=0.5 dmix=0.3 dtime=270 dfb=0.45 rmix=0.3 scale=3 picon=6 pcat=9"},
  // Acid (303 style): saw/square into the resonant filter, a short envelope opens it per note,
  // glide = slide, 16-step patterns with rests; the mod hand is the cutoff knob (target 3)
  {"Acid Line", "wave=2 arp=1 chord=1 arpdiv=3 arpoct=2 bpm=128 gate=0.55 rpat=56173 rlen=16 rsync=1 cut=320 res=0.85 "
                "fenv=0.5 att=1 dec=160 sus=0.25 rel=40 glide=25 drive=0.35 scale=4 lo=36 oct=3 s2tgt=3 s2min=0.12 s2max=0.6 "
                "racc=18497 rslide=33288 picon=7 pcat=3"},
  {"Acid Square", "wave=3 arp=5 arpdiv=3 bpm=128 gate=0.8 rpat=46811 rlen=16 rsync=1 cut=260 res=0.9 fenv=0.6 att=1 "
                  "dec=220 sus=0.2 rel=40 glide=70 dmode=1 drive=0.5 dmix=0.25 dtime=351 dfb=0.4 scale=3 lo=36 oct=3 "
                  "s2tgt=3 s2min=0.1 s2max=0.6 racc=9233 rslide=8322 picon=7 pcat=3"},
  {"Acid Squelch", "wave=2 scale=4 glide=90 cut=400 res=0.9 fenv=0.35 att=1 dec=500 sus=0.4 rel=120 drive=0.4 rmix=0.15 "
                   "lo=36 oct=3 s2tgt=3 s2min=0.15 s2max=0.75 picon=7 pcat=3"},
  {"Acid Rave", "wave=2 arp=4 chord=3 arpdiv=3 arpoct=2 bpm=138 gate=0.5 dmode=2 drive=0.45 sub1=0.3 cut=500 res=0.8 "
                "fenv=0.4 att=1 dec=140 sus=0.15 rel=40 flfo=1 flsync=1 fldiv=1 flshape=1 fldepth=0.5 dmix=0.2 dtime=326 "
                "dfb=0.45 scale=3 lo=36 oct=3 s2tgt=3 s2min=0.15 s2max=0.6 picon=7 pcat=9"},
  // Set 4: sounds for unison, pulse width, noise, filter types and key tracking
  {"Singing Saw", "wave=0 scale=0 vibd=0.35 vibr=4.5 glide=120 att=80 rel=600 rmix=0.55 rsize=0.9 lo=60 oct=3 picon=1 pcat=1"},
  {"Tannerin", "wave=0 scale=0 glide=60 vibd=0.15 vibr=5.5 att=20 rel=120 dmix=0.15 dtime=180 dfb=0.2 rmix=0.25 lo=60 oct=2.5 picon=1 pcat=1"},
  {"Supersaw Lead", "wave=2 uni=0.55 cut=4500 res=0.15 ktrack=0.6 att=5 rel=250 glide=40 fxchor=1 chmix=0.35 dmix=0.25 "
                    "dtime=375 dfb=0.35 rmix=0.3 scale=3 s2tgt=3 s2min=0.35 s2max=0.9 picon=8 pcat=2"},
  {"PWM Strings", "wave=3 pw=0.3 uni=0.35 att=350 rel=900 sus=0.9 cut=2600 ktrack=0.5 fxchor=1 chdepth=0.7 rmix=0.45 "
                  "rsize=0.85 harm=1 scale=2 s2tgt=22 s2min=0.15 s2max=0.6 picon=9 pcat=4"},
  {"Reese Bass", "wave=2 uni=0.8 cut=500 res=0.3 fenv=0.25 ktrack=0.3 sub1=0.4 glide=60 drive=0.2 lo=28 oct=2 scale=3 "
                 "s2tgt=3 s2min=0.1 s2max=0.55 picon=10 pcat=3"},
  {"Wind", "wave=0 noise=1 ftype=1 cut=900 res=0.7 ktrack=1 att=400 rel=1200 rmix=0.4 rsize=0.85 scale=0 glide=150 "
           "s2tgt=4 s2min=0.3 s2max=0.9 picon=11 pcat=10"},
  {"Chiptune", "wave=3 pw=0.25 arp=1 chord=0 arpdiv=8 arpoct=2 bpm=140 gate=0.9 fxcrush=1 crbits=6 crrate=3 att=1 rel=30 "
               "scale=2 s2tgt=22 s2min=0.1 s2max=0.5 picon=12 pcat=2"},
  {"Sync Lead", "wave=20 wtbank=3 wtpos=0.3 glide=30 drive=0.2 dmix=0.25 dtime=320 rmix=0.2 scale=4 s2tgt=13 picon=18 pcat=2"},
  // Set 5: glassy and wide (octave up, highpass, shimmer reverb, ping-pong echo)
  {"Crystal", "wave=1 up1=0.6 att=2 dec=900 sus=0.25 rel=1500 ftype=2 cut=450 ktrack=0.5 fxchor=1 chmix=0.4 dmix=0.3 "
              "dtime=330 dfb=0.45 dpong=1 rmix=0.5 rsize=0.9 rdamp=0.15 shimmer=0.6 scale=5 lo=72 oct=2 glide=0 "
              "s2tgt=5 s2min=0.2 s2max=0.9 picon=13 pcat=6"},
  // Set 7: the theremin's own voice
  {"Etherwave", "wave=22 thbri=0.35 thwave=0.3 scale=0 glide=30 vibd=0.15 vibr=5.8 att=15 rel=180 rmix=0.3 rsize=0.8 "
                "lo=55 oct=3 s2tgt=24 s2min=0.1 s2max=0.8 picon=1 pcat=1"},
  {"Vox Theremin", "wave=22 thbri=0.75 thwave=0.4 fxform=1 fvowel=0 fmix=0.85 scale=0 glide=40 vibd=0.25 vibr=5.5 "
                   "att=40 rel=250 rmix=0.45 rsize=0.85 lo=55 oct=2.5 s2tgt=25 s2min=0 s2max=1 picon=17 pcat=8"},
  // Set 8: for fun. Narrow square low down, fuzz, a bit of noise, fast tremolo + vibrato = the flutter; the pitch
  // dives when the hand leaves (the "pfffft" at the end); the mod hand makes it narrower and wetter (pulse width)
  {"Fart", "wave=3 pw=0.12 noise=0.25 scale=0 lo=29 oct=1.5 glide=60 fxdrive=1 dmode=2 drive=0.55 fxfilt=1 cut=900 "
           "res=0.55 ktrack=0.6 fxtrem=1 trrate=13 trdepth=0.7 vibd=0.6 vibr=11 att=8 rel=180 dive=1 divetime=450 "
           "fxecho=0 fxrev=0 rmix=0 s2tgt=22 s2min=0.08 s2max=0.45 picon=19 pcat=10"},
  // Set 9: xylophone (wave 24), notes on the major scale, a small room; the mod hand adds reverb
  {"Xylophone", "wave=24 decay=1.6 scale=2 lo=60 oct=2.5 rmix=0.18 rsize=0.45 s2tgt=5 s2min=0.1 s2max=0.6 picon=14 pcat=6"},
  // Set 10: a deep singing monk. Saw through the bass vowels (fvoice 1: u o a e i), the mod hand sings "oo-oh-ah",
  // slow vibrato and glide like a voice, a long echo
  {"Singing Monk", "wave=2 fxform=1 fvoice=1 fvowel=0.1 fmix=1 noise=0.03 scale=0 lo=40 oct=2 glide=80 vibd=0.2 vibr=5 "
                   "att=70 rel=320 dmix=0.35 dtime=380 dfb=0.45 rmix=0.3 rsize=0.7 s2tgt=25 s2min=0 s2max=0.5 picon=17 pcat=8"},
  // Set 11: IUNO voice (wave 25; called JUNO internally, shown as IUNO since v1.15.0). Bass: saw + sub into the ladder with a short filter envelope,
  // chorus I; strings: narrow pulse with slow PWM, high-pass 240 Hz, chorus II. The mod hand opens the filter.
  {"IUNO Bass", "wave=25 jsaw=1 jpulse=0 jsub=0.8 fxfilt=1 cut=350 res=0.35 fenv=0.45 fesep=1 fatt=2 fdec=280 fsus=0.1 "
                "ktrack=0.4 att=2 rel=120 glide=30 fxchor=1 chtype=1 scale=2 lo=33 oct=2 rmix=0.1 s2tgt=3 s2min=0 s2max=0.6 picon=8 pcat=3"},
  {"IUNO Strings", "wave=25 jsaw=0 jpulse=1 pw=0.45 jpwm=0.7 jlrate=0.8 jsub=0 jhpf=2 fxfilt=1 cut=3200 res=0.1 ktrack=0.5 "
                   "att=380 rel=900 sus=0.9 fxchor=1 chtype=2 rmix=0.35 rsize=0.7 s2tgt=3 s2min=0 s2max=0.4 picon=12 pcat=4"},
  // Set 13: kalimba (wave 27) on the major pentatonic, a warm room; the mod hand adds reverb
  {"Kalimba", "wave=27 decay=2.6 scale=5 lo=60 oct=2 rmix=0.25 rsize=0.6 dmix=0.12 dtime=420 dfb=0.3 "
              "s2tgt=5 s2min=0.15 s2max=0.6 picon=16 pcat=6"},
  // Andes: quena (wave 28) and zampona / pan flute (wave 29) on the minor pentatonic in a big hall, slow vibrato like a
  // player's breath; the mod hand adds vibrato (quena) or more air (pan flute). Charango: the mandolin (STK) up high,
  // its doubled strings beat like a charango; chorus adds width, the mod hand reverb.
  {"Quena", "wave=28 scale=4 lo=62 oct=2 glide=25 vibd=0.12 vibr=5.2 att=45 rel=220 rmix=0.4 rsize=0.85 dmix=0.18 "
            "dtime=360 dfb=0.25 s2tgt=7 s2min=0 s2max=0.6 picon=5 pcat=2"},
  {"Zampona", "wave=29 scale=4 lo=55 oct=2 glide=15 vibd=0.06 vibr=4.5 att=30 rel=300 rmix=0.45 rsize=0.9 "
              "s2tgt=23 s2min=0 s2max=0.35 picon=11 pcat=2"},
  {"Charango", "wave=15 decay=1.4 scale=2 lo=64 oct=2 fxchor=1 chmix=0.35 rmix=0.2 rsize=0.5 "
               "s2tgt=5 s2min=0.1 s2max=0.6 picon=16 pcat=5"},
  // Set 14: cinematic. Braam: a huge low brass hit, saw + two octaves down, drive, the filter opens slowly over two
  // seconds; the mod hand tears it open. Abyss: sub drone with breathing filter and shimmer. Riser: noisy wide saw that
  // climbs with the hand, the mod hand opens filter and hall. Ostinato: 16ths on a minor chord, the mod hand is the
  // tension (dark and slow at the bottom, bright and full at the top). Accelerando: the same pulse, the mod hand
  // drives the tempo from ~70 to ~140. Countdown: a muted pulse that ticks louder and faster. Endless Rise: the
  // Shepard tone, the mod hand sets how fast it climbs.
  {"Braam", "wave=2 sub1=0.8 sub2=0.5 uni=0.5 drive=0.35 cut=260 res=0.3 fenv=0.65 fesep=1 fatt=1600 fdec=2500 fsus=0.55 "
            "att=40 dec=900 sus=0.85 rel=1800 rmix=0.45 rsize=0.95 scale=3 lo=33 oct=1.5 glide=0 "
            "s2tgt=3 s2min=0.35 s2max=1 picon=3 pcat=11"},
  {"Abyss", "wave=0 sub1=0.6 noise=0.12 cut=520 res=0.2 flfo=1 fldepth=0.35 flrate=0.07 shimmer=0.4 rmix=0.55 rsize=1 "
            "att=1500 rel=3000 scale=0 lo=28 oct=1 glide=200 s2tgt=3 s2min=0.25 s2max=0.8 s2tgt2=5 s2min2=0.4 s2max2=0.9 "
            "picon=4 pcat=11"},
  {"Riser", "wave=2 uni=0.6 noise=0.3 cut=400 res=0.4 ktrack=0.8 rmix=0.5 rsize=0.9 shimmer=0.3 dmix=0.3 dtime=375 "
            "dfb=0.5 scale=0 lo=36 oct=4 glide=300 att=200 rel=1200 s2tgt=3 s2min=0.2 s2max=1 s2tgt2=5 s2min2=0.2 "
            "s2max2=0.8 picon=11 pcat=11"},
  {"Ostinato", "wave=2 uni=0.3 arp=1 chord=1 arpdiv=3 arpoct=2 bpm=100 gate=0.35 cut=1800 res=0.35 fenv=0.3 att=2 dec=140 "
               "sus=0.3 rel=80 fxchor=1 chmix=0.3 rmix=0.3 rsize=0.85 scale=3 lo=40 oct=2 s2tgt=30 s2min=0 s2max=1 "
               "picon=9 pcat=11 pdrums=1 pdrstyle=6 pdrkit=3"},
  {"Accelerando", "wave=2 uni=0.3 arp=1 chord=1 arpdiv=3 arpoct=1 bpm=70 gate=0.4 cut=2200 res=0.3 fenv=0.25 att=2 "
                  "dec=150 sus=0.3 rel=80 rmix=0.3 rsize=0.85 scale=3 lo=40 oct=2 s2tgt=9 s2min=0.15 s2max=0.5 "
                  "s2tgt2=3 s2min2=0.5 s2max2=0.9 picon=6 pcat=11 pdrums=1 pdrstyle=6 pdrkit=3"},
  {"Countdown", "wave=3 pw=0.3 arp=5 arpdiv=2 bpm=96 gate=0.25 cut=700 res=0.45 fenv=0.4 att=1 dec=90 sus=0 rel=40 "
                "rpat=43690 rlen=16 racc=34952 dmix=0.25 dtime=312 dfb=0.35 rmix=0.25 scale=3 lo=33 oct=2 "
                "s2tgt=30 s2min=0 s2max=1 picon=6 pcat=11 pdrums=1 pdrstyle=8 pdrkit=3"},
  {"Endless Rise", "wave=30 shrate=0.15 rmix=0.5 rsize=0.95 shimmer=0.2 att=600 rel=2500 scale=0 lo=48 oct=2 glide=150 "
                   "s2tgt=31 s2min=0.55 s2max=0.9 picon=11 pcat=11"},
  // Set 15: horror. Stalker: a sequenced sub bass that creeps in 8ths, the mod hand opens it (tension). Nightmare
  // Acid: 16th notes up a diminished seventh, screaming resonance, dotted echo. Horror Theremin: the classic 50s
  // sci-fi wail, wide vibrato (the mod hand). Music Box: a kalimba music box playing a random minor melody by
  // itself, warped by a wobbling tape echo. Heartbeat: lub-dub, the mod hand makes it race. Whispers: breath through
  // the vowel filter, the mod hand shapes the words. Descent: the Shepard tone falling forever.
  {"Stalker", "wave=3 pw=0.4 arp=5 arpdiv=1 bpm=88 gate=0.45 rpat=56797 rlen=8 racc=4369 sub1=0.6 cut=180 res=0.5 "
              "fenv=0.35 att=1 dec=180 sus=0.15 rel=60 drive=0.25 dmix=0.2 dtime=511 dfb=0.3 rmix=0.25 rsize=0.8 "
              "scale=1 lo=28 oct=1.5 s2tgt=30 s2min=0 s2max=1 picon=10 pcat=11 pdrums=1 pdrstyle=7 pdrkit=4"},
  {"Nightmare Acid", "wave=2 arp=1 chord=9 arpdiv=3 arpoct=2 bpm=124 gate=0.5 cut=280 res=0.9 fenv=0.6 att=1 dec=150 "
                     "sus=0.2 rel=40 glide=20 drive=0.45 dmix=0.3 dtime=363 dfb=0.45 rmix=0.2 scale=1 lo=33 oct=2 "
                     "s2tgt=3 s2min=0.1 s2max=0.65 picon=7 pcat=11 pdrums=1 pdrstyle=1 pdrkit=1"},
  {"Horror Theremin", "wave=22 thbri=0.7 thwave=0.5 vibd=0.5 vibr=6.5 glide=140 att=60 rel=400 rmix=0.55 rsize=0.95 "
                      "dmix=0.25 dtime=420 dfb=0.45 scale=0 lo=60 oct=2.5 s2tgt=7 s2min=0.2 s2max=1 picon=1 pcat=11"},
  {"Music Box", "wave=27 decay=2.2 arp=4 chord=3 arpdiv=1 arpoct=2 bpm=72 gate=0.9 fxchor=1 chmix=0.5 dtype=1 dwow=0.9 "
                "dmix=0.35 dtime=440 dfb=0.35 rmix=0.45 rsize=0.9 scale=3 lo=72 oct=1 s2tgt=6 s2min=0.2 s2max=0.8 "
                "picon=16 pcat=11"},
  {"Heartbeat", "wave=0 sub1=0.6 arp=5 arpdiv=3 bpm=70 gate=0.5 rpat=3 rlen=4 cut=260 res=0.2 fenv=0.4 att=1 dec=120 "
                "sus=0 rel=80 drive=0.2 rmix=0.15 scale=0 lo=33 oct=0.5 s2tgt=9 s2min=0.15 s2max=0.45 picon=4 pcat=11"},
  {"Whispers", "wave=0 noise=0.92 fxform=1 fvowel=0.3 fmix=1 cut=4000 flfo=1 fldepth=0.25 flrate=0.15 att=300 rel=900 "
               "rmix=0.6 rsize=0.95 dmix=0.2 dtime=260 dfb=0.3 scale=0 lo=48 oct=2 s2tgt=25 s2min=0 s2max=1 picon=11 pcat=11"},
  {"Descent", "wave=30 shrate=-0.12 cut=1600 rmix=0.6 rsize=1 att=800 rel=3000 scale=0 lo=40 oct=2 glide=150 "
              "s2tgt=31 s2min=0.2 s2max=0.45 picon=4 pcat=11"},
  // #21 (club): a humming laser sword. Narrow range without a scale = moving the hand swings the hum like the blade;
  // the hand coming in ignites it (attack + filter sweep), leaving retracts it (dive). The mod hand is the clash.
  {"Plasma Blade", "wave=2 uni=0.35 sub1=0.5 drive=0.3 dmode=0 cut=900 res=0.35 fenv=0.55 att=140 dec=380 sus=0.85 "
                   "rel=380 vibr=11 vibd=0.06 dive=1 divetime=420 glide=45 rmix=0.18 rsize=0.6 scale=0 lo=40 oct=0.7 "
                   "s2tgt=3 s2min=0.35 s2max=1 picon=3 pcat=10"},
};
const int FACTORY_COUNT = sizeof(FACTORY) / sizeof(FACTORY[0]);
const int FACTORY_SET = 17;  // 17: Plasma Blade  // 16: drums with Ostinato, Accelerando, Countdown, Stalker, Nightmare Acid  // 15: horror (Stalker … Descent)  // 14: cinematic (Braam … Endless Rise)  // 13: Kalimba, Quena, Zampona, Charango  // 12: categories (pcat) written into unchanged factory presets  // 6: icons (picon) for the factory sounds, rewritten where unchanged  // raise when presets are added: boards already set up get the new ones (NVS "fset")
const int FACTORY_SINCE[] = {1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 4, 4, 4, 4, 5, 7, 7, 8, 9, 10, 11, 11, 13, 13, 13, 13, 14, 14, 14, 14, 14, 14, 14, 15, 15, 15, 15, 15, 15, 15, 17};  // the set each preset came with

void factoryValues(int slot, float *values) {
  soundTextValues(FACTORY[slot].values, values);
}

// A sound from "key=value ..." text: defaults plus the overrides, pedals switched on as the values need them
// (factory presets, the games' signature sounds)
void soundTextValues(const char *text, float *values) {
  {
    for (int i = 0; i < P_COUNT; i++) values[i] = PARAM_DEFS[i].def;
    char buf[420];
    strncpy(buf, text, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = 0;
    for (char *tok = strtok(buf, " "); tok; tok = strtok(nullptr, " ")) {
      char *eq = strchr(tok, '=');
      if (!eq) continue;
      *eq = 0;
      int i = paramIndex(tok);
      if (i >= 0) values[i] = constrain(atof(eq + 1), PARAM_DEFS[i].min, PARAM_DEFS[i].max);
    }
    // Pedals start off (defaults); switch on the ones this sound uses
    values[P_FXDRIVE] = values[P_DRIVE] > 0;
    values[P_FXOCT] = values[P_SUB1] > 0 || values[P_SUB2] > 0 || values[P_UP1] > 0;
    values[P_FXVIB] = values[P_VIBD] > 0;
    values[P_FXFILT] = values[P_CUT] < PARAM_DEFS[P_CUT].max || values[P_RES] > 0;
    values[P_FXECHO] = values[P_DMIX] > 0;
    values[P_FXREV] = values[P_RMIX] > 0;
  }
}

static_assert(sizeof(FACTORY_SINCE) / sizeof(FACTORY_SINCE[0]) == FACTORY_COUNT, "FACTORY_SINCE needs one entry per preset");

void writeFactoryPresets() {
  for (int slot = 0; slot < FACTORY_COUNT && slot < PRESET_SLOTS; slot++) {
    float values[P_COUNT];
    factoryValues(slot, values);
    presetWrite(slot, FACTORY[slot].name, values);
  }
}

bool presetUsed(int slot);

// A board that was set up with an older firmware: put the factory presets added since then into
// free slots (the user's own presets stay where they are; without a free slot a preset is skipped)
void addNewFactoryPresets(int haveSet) {
  int added = 0, refreshed = 0;
  for (int f = 0; f < FACTORY_COUNT; f++) {
    float values[P_COUNT];
    factoryValues(f, values);
    if (FACTORY_SINCE[f] <= haveSet) {
      // Already there. A factory preset may use parameters that came later (only ever appended to
      // its values): rewrite it if it is still exactly as it was written, never one the user changed.
      for (int slot = 0; slot < PRESET_SLOTS; slot++) {
        float have[P_COUNT];
        char name[24];
        int n = presetReadRaw(slot, have, name, sizeof(name));
        if (n <= 0 || n >= P_COUNT || strcmp(name, FACTORY[f].name) || memcmp(have, values, n * sizeof(float))) continue;
        presetWrite(slot, name, values);
        refreshed++;
        break;
      }
      continue;
    }
    for (int slot = 0; slot < PRESET_SLOTS; slot++) {
      if (presetUsed(slot)) continue;
      presetWrite(slot, FACTORY[f].name, values);
      added++;
      break;
    }
  }
  if (added || refreshed) Serial.printf("Presets: %d factory presets added, %d refreshed\n", added, refreshed);
}

void presetsSetup() {
  presetStorageSetup();
  prefs.begin("presets", true);
  bool initialised = prefs.isKey("init");
  int haveSet = prefs.getInt("fset", 1);
  currentPreset = prefs.getInt("cur", -1);
  prefs.end();
  // name of the saved sound (params.ino storeParams); older firmware did not store it: then the pointer's name, marked
  // as edited ("Name*") when the saved sound differs from that preset
  prefs.begin("synth", true);
  bool haveName = prefs.isKey("name");
  if (haveName) {
    strlcpy(presetName, prefs.getString("name", "").c_str(), sizeof(presetName));
    soundEdited = prefs.getBool("edit", false);
  }
  prefs.end();
  if (!haveName && currentPreset >= 0) {
    float values[P_COUNT];
    int n = presetReadRaw(currentPreset, values, presetName, sizeof(presetName));
    if (n <= 0) presetName[0] = 0;
    for (int i = 0; i < n && i < P_COUNT; i++)
      if (!isGlobalParam(i) && i != P_VOL && i != P_HOLD && i != P_MUTE && fabsf(values[i] - params[i]) > 1e-4f) soundEdited = true;
  }
  if (!initialised) {
    firstBoot = true;  // brand-new device: the tutorial comes up by itself
    writeFactoryPresets();
    Serial.println("Factory presets written");
  } else if (haveSet < FACTORY_SET) {
    addNewFactoryPresets(haveSet);
  }
  if (!initialised || haveSet < FACTORY_SET) {
    prefs.begin("presets", false);
    prefs.putBool("init", true);
    prefs.putInt("fset", FACTORY_SET);
    prefs.end();
  }
  presetInfoAll();  // before the audio task runs: from now on names and icons come from RAM
  presetGuardCheck();  // a preset file lost since the last start (damaged directory): back from the flash
}

bool presetUsed(int slot) {
  if (presetInfoReady && slot >= 0 && slot < PRESET_SLOTS_MAX) return presetInfo[slot].used;
  if (presetFiles) return FFat.exists(presetPath(slot));
  char k[3];
  presetKey(k, 'p', slot);
  prefs.begin("presets", true);
  bool used = prefs.isKey(k);
  prefs.end();
  return used;
}

// Display icon of a used slot (by its "picon", or its instrument when 0); -1 = empty
int presetIconOf(int slot) {
  if (presetInfoReady && slot >= 0 && slot < PRESET_SLOTS_MAX) return presetInfo[slot].used ? presetInfo[slot].icon : -1;
  float values[P_COUNT];
  int n = presetReadRaw(slot, values, nullptr, 0);
  if (n <= 0) return -1;
  return soundIconFor(n > P_PICON ? (int)values[P_PICON] : 0, (int)values[P_WAVE]);
}

// Name of a used slot (false = empty); used by the encoder menu too
bool presetNameOf(int slot, char *name, size_t size) {
  if (presetInfoReady && slot >= 0 && slot < PRESET_SLOTS_MAX) {
    if (presetInfo[slot].used) strlcpy(name, presetInfo[slot].name, size);
    return presetInfo[slot].used;
  }
  float values[P_COUNT];
  return presetReadRaw(slot, values, name, size) > 0;
}

// (Re)reads one slot into the RAM cache; once at start for all slots, then after each write or delete
void presetInfoRead(int slot) {
  if (!presetInfoReady || slot < 0 || slot >= PRESET_SLOTS_MAX) return;
  float values[P_COUNT];
  PresetInfo &p = presetInfo[slot];
  int n = presetReadRaw(slot, values, p.name, sizeof(p.name));
  p.used = n > 0;
  p.icon = p.used ? soundIconFor(n > P_PICON ? (int)values[P_PICON] : 0, (int)values[P_WAVE]) : -1;
  int cat = n > P_PCAT ? (int)values[P_PCAT] : 0;
  p.cat = p.used ? (cat > 0 && cat < CATEGORY_COUNT ? cat : autoCategory((int)values[P_WAVE])) : 0;
  if (!p.used) p.name[0] = 0;
}

void presetInfoAll() {
  presetInfoReady = true;
  for (int slot = 0; slot < PRESET_SLOTS_MAX; slot++) presetInfoRead(slot);
}

void presetList() {
  emitf("PRESET slots %d", PRESET_SLOTS);
  for (int slot = 0; slot < PRESET_SLOTS; slot++) {
    char name[24];
    if (presetNameOf(slot, name, sizeof(name))) emitf("PRESET %d %s", slot, name);
  }
  for (int slot = 0; slot < PRESET_SLOTS; slot++) {  // after the names: older apps ignore these lines
    if (presetCatOf(slot)) emitf("PRESETCAT %d %d %s", slot, presetCatOf(slot), CATEGORY_NAMES[presetCatOf(slot)]);
  }
  emitf("PRESET current %d", currentPreset);
  emitf("SOUNDNAME %s%s", presetName, soundEdited ? "*" : "");  // name of the sound playing now ("*" = changed)
  emit("PRESET end");
}

// A pedal that is on but has nothing to do (amount 0) is switched off, so a loaded sound
// shows only the pedals it really uses. Never switches a pedal on. Older presets and the
// factory presets were stored with the first six pedals on.
void tidyPedals() {
  struct { int sw; bool idle; } pedals[] = {
    {P_FXDRIVE, params[P_DRIVE] <= 0.0f},
    {P_FXOCT, params[P_SUB1] <= 0.0f && params[P_SUB2] <= 0.0f && params[P_UP1] <= 0.0f},
    {P_FXVIB, params[P_VIBD] <= 0.0f},
    {P_FXFILT, params[P_CUT] >= PARAM_DEFS[P_CUT].max && params[P_RES] <= 0.0f && params[P_FENV] <= 0.0f && params[P_FTYPE] < 0.5f &&
                   params[P_FLFO] < 0.5f},
    {P_FXECHO, params[P_DMIX] <= 0.0f},
    {P_FXREV, params[P_RMIX] <= 0.0f},
    {P_FXCHOR, params[P_CHMIX] <= 0.0f},
    {P_FXTREM, params[P_TRDEPTH] <= 0.0f},
    {P_FXPHAS, params[P_PHDEPTH] <= 0.0f},
    {P_FXLESLIE, params[P_LDEPTH] <= 0.0f},
    {P_FXFORM, params[P_FMIX] <= 0.0f},
  };
  for (auto &p : pedals) {
    if (p.idle) setParam(p.sw, 0);
  }
}

void presetSetCurrent(int slot) {
  currentPreset = slot;
  // when quiet (params.ino): a flash write stalls the sound. Not with "autosave off": the pointer was stored but the
  // sound was not, and after a restart the board showed a preset's name over another sound (2026-11-10)
  if (autosaveOn) nvsIntLater("presets", "cur", slot);
}

bool presetLoad(int slot) {
  float values[P_COUNT];
  char name[24];
  // Older presets have fewer params (params are only appended)
  int n = presetReadRaw(slot, values, name, sizeof(name));
  if (n <= 0) return false;
  strlcpy(presetName, name, sizeof(presetName));
  soundEdited = false;
  presetSetCurrent(slot);
  modRelease();
  for (int i = 0; i < P_COUNT; i++) {
    if (isGlobalParam(i)) continue;
    setParam(i, i < n ? values[i] : PARAM_DEFS[i].def);
  }
  migrateFade(n);
  tidyPedals();
  // Store the new sound soon, not only when it is quiet (2026-11-04: switched off within the 60 s of a playing
  // Turemin, it came back with an older sound). 1.5 s after the last load, so browsing presets writes once.
  presetStoreAt = (millis() + 1500) | 1;
  return true;
}

// Preset names: printable ASCII without HTML/protocol characters, at most 20 characters
// (the display shows about that much; names also travel in "PRESET"/"PD" lines and into the apps)
void cleanPresetName(const char *in, char *out, size_t size) {
  // German umlauts (UTF-8) become ae/oe/ue/ss: the display font has no umlauts
  static const char *const UML[][2] = {{"\xc3\xa4", "ae"}, {"\xc3\xb6", "oe"}, {"\xc3\xbc", "ue"}, {"\xc3\x9f", "ss"},
                                       {"\xc3\x84", "Ae"}, {"\xc3\x96", "Oe"}, {"\xc3\x9c", "Ue"}};
  size_t n = 0, max = min(size - 1, (size_t)20);
  while (in && *in == ' ') in++;
  while (in && *in && n < max) {
    const char *rep = nullptr;
    for (auto &u : UML)
      if (!strncmp(in, u[0], 2)) rep = u[1];
    if (rep) {
      for (const char *r = rep; *r && n < max; r++) out[n++] = *r;
      in += 2;
      continue;
    }
    char c = *in++;
    if (c >= 0x20 && c < 0x7F && !strchr("<>&\"'`|\\", c)) out[n++] = c;
  }
  while (n && out[n - 1] == ' ') n--;
  out[n] = 0;
  if (!n) strlcpy(out, "Untitled", size);
}

void presetSave(int slot, const char *rawName) {
  char name[24];
  cleanPresetName(rawName, name, sizeof(name));
  float values[P_COUNT];
  for (int i = 0; i < P_COUNT; i++) values[i] = modBaseValue(i);
  presetWrite(slot, name, values);
  strlcpy(presetName, name, sizeof(presetName));
  soundEdited = false;
  presetSetCurrent(slot);
}

// Panic / "Classic sound": the classic theremin sound (factory preset 1) right now, without
// touching the saved presets or the setup; hold, arpeggio and modulation are let go.
void presetClassic() {
  float values[P_COUNT];
  factoryValues(0, values);
  modRelease();
  setParam(P_HOLD, 0);
  for (int i = 0; i < P_COUNT; i++) {
    if (!isGlobalParam(i) && i != P_VOL) setParam(i, values[i]);
  }
  tidyPedals();
  currentPreset = -1;
  strlcpy(presetName, FACTORY[0].name, sizeof(presetName));
  soundEdited = false;
  midiQueueEvent(MIDI_CC, 123, 0);  // all notes off for connected synths
  markDirty();
}

// "New sound": every sound parameter back to its default, only this instrument (Sound > New sound, "preset init", and
// choosing an instrument with "instcl" on). Setup, volume, drums and the stored presets stay. Named after the instrument.
void soundInit(int wave) {
  modRelease();
  for (int i = 0; i < P_COUNT; i++) {
    if (!isGlobalParam(i) && i != P_VOL) setParam(i, i == P_WAVE ? wave : PARAM_DEFS[i].def);
  }
  tidyPedals();
  currentPreset = -1;
  strlcpy(presetName, WAVE_NAMES[constrain(wave, 0, WAVE_COUNT - 1)], sizeof(presetName));
  soundEdited = false;
}

// Changed by hand (menu, knobs, buttons, "set" from the apps): the loaded sound is no longer the stored one. Setup
// parameters, the volume and the momentary switches do not count.
void soundEdit(int p) {
  if (!isGlobalParam(p) && p != P_VOL && p != P_HOLD && p != P_MUTE) soundEdited = true;
}

// A factory sound right now, without touching the stored presets, the setup or the volume (tutorial)
void applyFactorySound(int idx) {
  float values[P_COUNT];
  factoryValues(constrain(idx, 0, FACTORY_COUNT - 1), values);
  modRelease();
  for (int i = 0; i < P_COUNT; i++) {
    if (!isGlobalParam(i) && i != P_VOL) setParam(i, values[i]);
  }
  tidyPedals();
  currentPreset = -1;
  strlcpy(presetName, FACTORY[constrain(idx, 0, FACTORY_COUNT - 1)].name, sizeof(presetName));
  soundEdited = false;
}

// Long press on BOOT / push buttons: next (dir 1) or previous (dir -1) used slot
// Category of a sound without one (pcat 0): from its instrument
int autoCategory(int wave) {
  switch (wave) {
    case W_THEREMIN: return 1;
    case 4: case 17: case W_ORGAN: return 7;                         // organ, Hammond, drawbars
    case 7: case 16: case 5: case 14: case 15: return 5;            // e-piano, Rhodes, guitar, sitar, mandolin
    case 6: case 8: case I_XYLO: case I_KALIMBA: return 6;          // bell, marimba, xylophone, kalimba
    case 9: return 3;                                               // bass
    case 18: return 8;                                              // choir
    case W_WAVETABLE: case W_JUNO: case W_KR106: return 4;
    case W_PLAITS: return 10;
    case W_SHEPARD: return 11;
    default: return 2;                                              // synth waves, flute, clarinet, sax, violin, Moog
  }
}

int presetCatOf(int slot) {
  return presetInfoReady && slot >= 0 && slot < PRESET_SLOTS_MAX && presetInfo[slot].used ? presetInfo[slot].cat : 0;
}

// The used slots in browsing order: by category, then by slot. Returns how many; order[] gets the slots.
int presetOrder(int *order) {
  int n = 0;
  for (int s = 0; s < PRESET_SLOTS; s++) {
    if (!presetUsed(s)) continue;
    int key = presetCatOf(s) * 64 + s, i = n++;
    while (i > 0 && presetCatOf(order[i - 1]) * 64 + order[i - 1] > key) {
      order[i] = order[i - 1];
      i--;
    }
    order[i] = s;
  }
  return n;
}

// The slot `steps` places away from `slot` in browsing order (wraps); from no preset (-1) step 1 is the first
int presetOrderNeighbour(int slot, int steps) {
  int order[PRESET_SLOTS_MAX];
  int n = presetOrder(order);
  if (!n) return -1;
  int at = -1;
  for (int i = 0; i < n; i++) if (order[i] == slot) at = i;
  if (at < 0) at = steps > 0 ? -1 : 0;
  if (!steps) return at >= 0 ? order[at] : -1;
  return order[((at + steps) % n + n) % n];
}

int presetOrderIndex(int slot) {
  int order[PRESET_SLOTS_MAX];
  int n = presetOrder(order);
  for (int i = 0; i < n; i++) if (order[i] == slot) return i;
  return -1;
}

void presetStep(int dir) {
  int slot = presetOrderNeighbour(currentPreset, dir);
  if (slot >= 0 && presetLoad(slot)) {
    sendAllParams();
    presetList();
  }
}

void presetNext() {
  presetStep(1);
}


// ---- rescue (2026-11-24): a crash while writing a preset damaged the FAT directory, the files from slot 17 on were
// gone, their data still in the flash. "preset scan" looks for preset headers ("TPR1" + count + name) in the whole FFat
// partition (memory-mapped, read-only: no cache stop, the sound goes on), "preset rescue" writes every name that is
// not in a slot any more into a free slot. The same name can be there several times (older versions, .tmp copies): it
// takes the copy with the most parameters (written by the newest firmware), the first of those found.
static int presetScan(RescueHit *hits, int maxHits, bool print) {
  const esp_partition_t *part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, nullptr);
  if (!part) { emit("ERR no FFat partition"); return 0; }
  const uint32_t WIN = 64 * 1024, REC = sizeof(PresetHeader) + P_COUNT * sizeof(float);
  int n = 0;
  for (uint32_t base = 0; base < part->size; base += WIN) {
    uint32_t len = min(WIN + REC, part->size - base);
    const void *map;
    esp_partition_mmap_handle_t h;
    if (esp_partition_mmap(part, base, len, ESP_PARTITION_MMAP_DATA, &map, &h) != ESP_OK) continue;
    const uint8_t *m = (const uint8_t *)map;
    for (uint32_t o = 0; o + sizeof(PresetHeader) <= len && o < WIN; o += 4) {
      if (*(const uint32_t *)(m + o) != PRESET_MAGIC) continue;
      const PresetHeader *ph = (const PresetHeader *)(m + o);
      if (ph->count < 50 || ph->count > P_COUNT || o + sizeof(PresetHeader) + ph->count * 4 > len) continue;
      char nm[24];
      memcpy(nm, ph->name, sizeof(nm));
      nm[23] = 0;
      bool ok = nm[0] != 0;
      for (char *c = nm; *c && ok; c++) ok = *c >= 32 && *c < 127;
      if (!ok) continue;
      int k = 0;
      while (k < n && strcmp(hits[k].name, nm)) k++;
      if (k < n) {
        if (hits[k].copies < 255) hits[k].copies++;
        if (ph->count > hits[k].count) { hits[k].off = base + o; hits[k].count = ph->count; }
      } else if (n < maxHits) {
        strlcpy(hits[n].name, nm, sizeof(hits[n].name));
        hits[n].off = base + o;
        hits[n].count = ph->count;
        hits[n].copies = 1;
        n++;
      }
    }
    esp_partition_munmap(h);
    if ((base / WIN) % 16 == 15) delay(1);
  }
  if (print)
    for (int k = 0; k < n; k++) {
      char cur[24];
      bool have = false;
      for (int sl = 0; sl < PRESET_SLOTS && !have; sl++) have = presetNameOf(sl, cur, sizeof(cur)) && !strcmp(cur, hits[k].name);
      emitf("SCAN %s | %d params | %d copies | %s", hits[k].name, hits[k].count, hits[k].copies, have ? "in a slot" : "MISSING");
    }
  return n;
}

static void presetRescue() {
  static RescueHit hits[96];
  int n = presetScan(hits, 96, false), added = 0;
  const esp_partition_t *part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, nullptr);
  for (int k = 0; k < n && part; k++) {
    char cur[24];
    bool have = false;
    for (int sl = 0; sl < PRESET_SLOTS && !have; sl++) have = presetNameOf(sl, cur, sizeof(cur)) && !strcmp(cur, hits[k].name);
    if (have) continue;
    int slot = -1;
    for (int sl = 0; sl < PRESET_SLOTS && slot < 0; sl++) if (!presetUsed(sl)) slot = sl;
    if (slot < 0) { emit("RESCUE no free slot left"); break; }
    static float values[P_COUNT];
    for (int i = 0; i < P_COUNT; i++) values[i] = PARAM_DEFS[i].def;
    if (esp_partition_read(part, hits[k].off + sizeof(PresetHeader), values, hits[k].count * sizeof(float)) != ESP_OK) continue;
    bool sane = true;
    for (int i = 0; i < hits[k].count && sane; i++) sane = values[i] == values[i];  // no NaN
    if (!sane) { emitf("RESCUE %s skipped (damaged)", hits[k].name); continue; }
    for (int i = 0; i < hits[k].count; i++) values[i] = constrain(values[i], PARAM_DEFS[i].min, PARAM_DEFS[i].max);
    if (presetWriteRaw(slot, hits[k].name, values, hits[k].count)) {
      emitf("RESCUE %s -> slot %d", hits[k].name, slot + 1);
      added++;
    }
    delay(30);  // loop() above the idle task of core 1
  }
  emitf("OK %d presets rescued", added);
}


// one hit of presetScan -> slot (values the firmware does not know stay at their defaults)
static bool presetRestoreHit(const RescueHit &hit, int slot) {
  const esp_partition_t *part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, nullptr);
  if (!part) return false;
  static float values[P_COUNT];
  for (int i = 0; i < P_COUNT; i++) values[i] = PARAM_DEFS[i].def;
  if (esp_partition_read(part, hit.off + sizeof(PresetHeader), values, hit.count * sizeof(float)) != ESP_OK) return false;
  for (int i = 0; i < hit.count; i++) {
    if (values[i] != values[i]) return false;  // NaN: damaged
    values[i] = constrain(values[i], PARAM_DEFS[i].min, PARAM_DEFS[i].max);
  }
  return presetWriteRaw(slot, hit.name, values, hit.count);
}

// ---- guard (2026-11-24): the names of all slots also live in NVS ("presets"/"guard"). NVS survives a crash in the middle of a
// write, the FAT directory may not (that is how 28 presets went missing). At start: a slot that NVS knows but FFat lost is
// searched in the flash (presetScan) and written back into the same slot. Updated on every save / delete.
static char (*guardNames)[24] = nullptr;
static bool guardLoaded = false;

static void presetGuardStore() {
  if (!guardNames) return;
  prefs.begin("presets", false);
  prefs.putBytes("guard", guardNames, PRESET_SLOTS_MAX * 24);
  prefs.end();
}

void presetGuardSet(int slot, const char *name) {
  if (!guardLoaded || !guardNames || slot < 0 || slot >= PRESET_SLOTS_MAX) return;
  if (!strncmp(guardNames[slot], name, 23)) return;
  strlcpy(guardNames[slot], name, 24);
  presetGuardStore();
}

void presetGuardCheck() {
  if (!presetFiles) return;
  if (!guardNames) guardNames = (char(*)[24])heap_caps_calloc(PRESET_SLOTS_MAX, 24, MALLOC_CAP_SPIRAM);
  if (!guardNames) return;
  prefs.begin("presets", true);
  size_t len = prefs.getBytesLength("guard");
  bool have = len == (size_t)PRESET_SLOTS_MAX * 24 && prefs.getBytes("guard", guardNames, len) == len;
  prefs.end();
  guardLoaded = true;
  int missing = 0;
  if (have)
    for (int s = 0; s < PRESET_SLOTS; s++) missing += guardNames[s][0] && !presetUsed(s);
  if (missing) {
    emitf("PRESET guard: %d preset file(s) lost, searching the flash", missing);
    static RescueHit hits[96];
    int n = presetScan(hits, 96, false), back = 0;
    for (int s = 0; s < PRESET_SLOTS; s++) {
      if (!guardNames[s][0] || presetUsed(s)) continue;
      int k = 0;
      while (k < n && strcmp(hits[k].name, guardNames[s])) k++;
      if (k < n && presetRestoreHit(hits[k], s)) {
        emitf("PRESET guard: %s back in slot %d", guardNames[s], s + 1);
        back++;
      } else {
        emitf("PRESET guard: %s not found", guardNames[s]);
      }
    }
    if (back) emitf("PRESET guard: %d of %d presets restored", back, missing);
  }
  bool changed = !have;
  for (int s = 0; s < PRESET_SLOTS_MAX; s++) {  // the list = what is there now (stored only when it changed)
    char nm[24] = "";
    if (s < PRESET_SLOTS && presetUsed(s)) presetNameOf(s, nm, sizeof(nm));
    if (strncmp(guardNames[s], nm, 24)) changed = true;
    memset(guardNames[s], 0, 24);
    strlcpy(guardNames[s], nm, 24);
  }
  if (changed) presetGuardStore();
}

void handlePresetCommand(char *args) {
  char *sub = strtok(args, " \t");
  char *slotStr = strtok(nullptr, " \t");
  char *name = strtok(nullptr, "");
  int slot = slotStr ? atoi(slotStr) : -1;
  bool validSlot = slotStr && slot >= 0 && slot < PRESET_SLOTS;
  if (!sub || !strcmp(sub, "list")) {
    presetList();
  } else if (!strcmp(sub, "next") || !strcmp(sub, "prev")) {  // like the buttons (game controller in the app)
    emitf("INPUT app: %s preset", sub);
    presetStep(!strcmp(sub, "next") ? 1 : -1);
    sendAllParams();
    presetList();
  } else if (!strcmp(sub, "load") && validSlot) {
    if (presetLoad(slot)) {
      sendAllParams();
      presetList();
    } else {
      emitf("ERR preset %d is empty", slot);
    }
  } else if (!strcmp(sub, "save") && validSlot) {
    presetSave(slot, name);
    emitf("OK preset %d saved", slot);
    presetList();
  } else if (!strcmp(sub, "classic")) {
    presetClassic();
    sendAllParams();
    presetList();
  } else if (!strcmp(sub, "init")) {  // clean sound: defaults for everything but the instrument
    soundInit((int)params[P_WAVE]);
    sendAllParams();
    presetList();
  } else if (!strcmp(sub, "dump") && validSlot) {  // export: "PD <slot> <key> <value>" lines, "PD end"
    float values[P_COUNT];
    char pname[24];
    int n = presetReadRaw(slot, values, pname, sizeof(pname));
    if (n > 0) {
      emitf("PD %d name %s", slot, pname);
      for (int i = 0; i < n; i++) {
        if (!isSetupParam(i)) emitf("PD %d %s %g", slot, PARAM_DEFS[i].key, values[i]);
      }
    }
    emitf("PD %d end", slot);
  } else if (!strcmp(sub, "scan")) {  // read-only: preset data still in the flash (lost directory entries)
    static RescueHit hits[96];
    int n = presetScan(hits, 96, true);
    emitf("SCAN end, %d different presets found", n);
  } else if (!strcmp(sub, "rescue")) {  // the missing ones of "scan" into free slots
    presetRescue();
    presetList();
  } else if (!strcmp(sub, "factory")) {  // missing factory presets back, by name, into free slots
    int added = 0;
    for (int f = 0; f < FACTORY_COUNT; f++) {
      bool have = false;
      char name[24];
      for (int s = 0; s < PRESET_SLOTS && !have; s++) have = presetNameOf(s, name, sizeof(name)) && !strcmp(name, FACTORY[f].name);
      if (have) continue;
      float values[P_COUNT];
      factoryValues(f, values);
      for (int s = 0; s < PRESET_SLOTS; s++) {
        if (presetUsed(s)) continue;
        presetWrite(s, FACTORY[f].name, values);
        added++;
        delay(20);  // loop() runs above the idle task of core 1: 26 file writes in a row tripped the task watchdog
        break;
      }
    }
    emitf("OK %d factory presets restored", added);
    presetList();
  } else if (!strcmp(sub, "delete") && validSlot) {
    presetRemoveRaw(slot);
    if (currentPreset == slot) {
      presetName[0] = 0;
      presetSetCurrent(-1);
    }
    presetList();
  } else {
    emitf("ERR usage: preset list | load <n> | save <n> <name> | delete <n> | classic | init | factory (n = 0-%d)",
          PRESET_SLOTS - 1);
  }
}

// Drums that come with a sound (pdrums / pdrstyle / pdrkit, sound parameters): applied whenever they change, i.e. when a
// preset is loaded or the app changes them. "On" sets the device's drums (setup parameters) to this style and kit in Loop
// mode; a sound with "Leave" after one that switched them on switches them off again (they belonged to that sound).
void presetDrumsTick() {
  static int lastMode = -1, lastStyle = -1, lastKit = -1;
  static bool ours = false;  // the drums running now were switched on by a sound
  int mode = (int)params[P_PDRUMS], style = (int)params[P_PDRSTYLE], kit = (int)params[P_PDRKIT];
  if (mode == lastMode && style == lastStyle && kit == lastKit) return;
  bool first = lastMode < 0;
  lastMode = mode; lastStyle = style; lastKit = kit;
  if (mode == 1) {
    setParam(P_DRSTYLE, style);
    setParam(P_DRKIT, kit);
    setParam(P_DRMODE, 0);
    setParam(P_DRUMS, 1);
    ours = true;
  } else if (mode == 2 || (mode == 0 && ours && !first)) {
    setParam(P_DRUMS, 0);
    ours = false;
  }
  for (int p : {P_DRUMS, P_DRSTYLE, P_DRKIT, P_DRMODE}) printParam(p);  // apps and display follow
}

// ---------- share a sound (#16) ----------
// The sound as text for a link: n=<name>&key=value&… with only the values that differ from the defaults (the base values,
// not what the mod hand is doing right now). turemin.com/s#<text> shows it; the app on the Turemin loads it ("sound <text>").
static String pctEncode(const char *s) {
  String out;
  for (; *s; s++) {
    char c = *s;
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.') out += c;
    else { char b[4]; snprintf(b, sizeof(b), "%%%02X", (unsigned char)c); out += b; }
  }
  return out;
}

String shareText() {
  String s = "n=" + pctEncode(presetName[0] ? presetName : "Shared sound");
  for (int i = 0; i < P_COUNT; i++) {
    if (isGlobalParam(i) || i == P_VOL) continue;
    float v = modBaseValue(i);
    if (fabsf(v - PARAM_DEFS[i].def) < 1e-4f) continue;
    char b[40];
    if (v == (float)(long)v) snprintf(b, sizeof(b), "&%s=%ld", PARAM_DEFS[i].key, (long)v);  // whole numbers exact (patterns: 16-bit masks)
    else snprintf(b, sizeof(b), "&%s=%.5g", PARAM_DEFS[i].key, v);
    s += b;
  }
  return s;
}

String shareUrl() {
  return "https://turemin.com/s#" + shareText();
}

// "sound n=Name&key=value&…": load a shared sound like a preset (defaults + the given values; not saved, the slot stays
// free until "preset save"). Unknown keys are skipped (a newer Turemin may share parameters this one does not have).
void shareLoad(char *text) {
  float values[P_COUNT];
  for (int i = 0; i < P_COUNT; i++) values[i] = PARAM_DEFS[i].def;
  char name[24] = "Shared sound";
  for (char *tok = strtok(text, "&"); tok; tok = strtok(nullptr, "&")) {
    char *eq = strchr(tok, '=');
    if (!eq) continue;
    *eq = 0;
    const char *val = eq + 1;
    if (!strcmp(tok, "n")) {  // %-decode the name, then the usual clean-up
      char raw[64];
      int o = 0;
      for (const char *p = val; *p && o < (int)sizeof(raw) - 1; p++) {
        if (*p == '%' && isxdigit((unsigned char)p[1]) && isxdigit((unsigned char)p[2])) {
          char h[3] = {p[1], p[2], 0};
          raw[o++] = (char)strtol(h, nullptr, 16);
          p += 2;
        } else raw[o++] = *p == '+' ? ' ' : *p;
      }
      raw[o] = 0;
      cleanPresetName(raw, name, sizeof(name));
      continue;
    }
    int i = paramIndex(tok);
    if (i >= 0 && !isGlobalParam(i) && i != P_VOL) values[i] = constrain(atof(val), PARAM_DEFS[i].min, PARAM_DEFS[i].max);
  }
  modRelease();
  for (int i = 0; i < P_COUNT; i++)
    if (!isGlobalParam(i) && i != P_VOL) setParam(i, values[i]);
  tidyPedals();
  currentPreset = -1;
  strlcpy(presetName, name, sizeof(presetName));
  soundEdited = true;  // not in a slot yet: the star says "save me"
  sendAllParams();
  emitf("SOUND loaded %s", presetName);
}

