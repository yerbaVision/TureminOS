// Rotary encoder KY-040 (CLK GPIO 38, DT 39, SW 40, powered from 3V3) + display menu.
// Rotation is counted by the PCNT hardware (quadrature x4, glitch filter), so fast turns
// never get lost and the audio task pays nothing. 4 counts = one detent.
//
// Normal view: turn = volume, press = open the menu.
// Menu: turn = move, press = open / toggle / edit / confirm, long press (0.6 s) = back.
// The display (display.ino) draws it with menuCount()/menuLabel()/menuValue()/menuKind() below.
#include "driver/pulse_cnt.h"

extern int currentPreset;  // presets.ino
extern int PRESET_SLOTS;

const int ENC_CLK = 38, ENC_DT = 39, ENC_SW = 40;
pcnt_unit_handle_t encUnit = nullptr;

// ---------- menu model: sections like the app (Sound, Drums+Loop, Effects, Modulation, Output) + Games + Device ----------
// Level 0: sections (icon + short state), level 1: rows of a section ("< Back" first), a row "▸" (M_SUB) opens one
// submenu below it (rows of SUBMENUS, "< Back" first; one level deep is enough), level 2: software update page,
// 3: about page, 4: confirm install. Reorganised 2026-10-28 (docs/reports/menu-review-2026-10-28.md): at most ~9 rows per level.
enum SubMenu { S_NOTES, S_SYNTH, S_PLAITS, S_ARP, S_SURPRISE, S_FEEL, S_LOOPER, S_DRIVE, S_FILTER, S_MOVE, S_SPACE,
               S_T1, S_T2, S_T3, S_CYCLE, S_TONE, S_MIDI, S_NET, S_SASS, S_LIGHT, S_DISPLAY, S_KNOBS, S_SENSORS, S_HELP,
               S_A1_CLASSICS, S_A1_DL, S_SPKLINE, S_SOON, S_JAM, S_SWEEP, S_BACKING, S_RESET };
const MenuItem SEC_SOUND[] = {
  {"< Back", M_BACK, -1, 0},
  {"New sound", M_NEWSND, -1, 1},  // press, pick an instrument, press: a clean sound with it (presets.ino soundInit)
  {"Preset", M_PRESET, -1, 1},
  {"Save sound", M_SAVE, -1, 1},  // press, turn to a slot (the current one first), press: stored there
  {"Instrument", M_LIST, P_WAVE, 1},
  {"Instrument change", M_LIST, P_INSTCL, 1},
  {"Scale", M_LIST, P_SCALE, 1},
  {"Key", M_LIST, P_KEY, 1},
  {"Global key", M_TOGGLE, P_GKEY, 0},  // on: key + scale stay when the preset or instrument changes (#76)
  {"Chords", M_LIST, P_HARM, 1},
  {"Glide", M_MS, P_GLIDE, 10},
  {"Notes", M_SUB, S_NOTES, 0},
  {"Synth", M_SUB, S_SYNTH, 0},
  {"Plaits", M_SUB, S_PLAITS, 0},
  {"Arp & tempo", M_SUB, S_ARP, 0},
  {"Pitch sweep", M_SUB, S_SWEEP, 0},  // an LFO through the whole range (#86)
  {"Backing track", M_SUB, S_BACKING, 0},  // also under Drums+Loop
  {"Jam", M_SUB, S_JAM, 0},  // play together with other Turemins (jam.ino); also under Drums+Loop
  {"Surprise", M_SUB, S_SURPRISE, 0},
  {"Share this sound", M_ACTION, A_SHARE, 0},  // QR with the sound (turemin.com/s#...)
  {"Sound packs", M_ACTION, A_PACKS, 0},       // QR to turemin.com/packs: the app installs them into free slots
};
const MenuItem SUB_NOTES[] = {
  {"< Back", M_BACK, -1, 0},
  {"Lowest note", M_NOTE, P_LO, 1},
  {"Range", M_RANGE, P_OCT, 1.0f / 12},
  {"Pitch curve", M_LIST, P_PCURVE, 1},
  {"Transpose", M_NUM, P_TRANSP, 1},
  {"Fine tune (cent)", M_NUM, P_TUNE, 1},
  {"Pitch hand leaves", M_LIST, P_PKEEP, 1},  // stop the note / keep it until the hand comes back (#85)
};
const MenuItem SUB_SYNTH[] = {
  {"< Back", M_BACK, -1, 0},
  {"Unison", M_PCT, P_UNI, 0.05f},
  {"Pulse width", M_PCT, P_PW, 0.05f},
  {"Noise", M_PCT, P_NOISE, 0.05f},
};
const MenuItem SUB_PLAITS[] = {
  {"< Back", M_BACK, -1, 0},
  {"Plaits engine", M_LIST, P_PLMODEL, 1},
  {"Plaits harmonics", M_PCT, P_PLHARM, 0.02f},
  {"Plaits timbre", M_PCT, P_PLTIMB, 0.02f},
  {"Plaits morph", M_PCT, P_PLMORPH, 0.02f},
  {"Plaits decay", M_PCT, P_PLDECAY, 0.05f},
};
const MenuItem SUB_ARP[] = {
  {"< Back", M_BACK, -1, 0},
  {"Arpeggio", M_LIST, P_ARP, 1},
  {"Tempo", M_NUM, P_BPM, 1},
  {"Global tempo", M_TOGGLE, P_GTEMPO, 0},  // on: the tempo stays when the preset or instrument changes (#76)
  {"Metronome", M_TOGGLE, P_MET, 0},
};
const MenuItem SUB_JAM[] = {  // Sound -> Jam and Drums+Loop -> Jam
  {"< Back", M_BACK, -1, 0},
  {"Jam", M_LIST, P_JAM, 1},  // play together over WiFi: off (= leave) / lead / join (jam.ino)
  {"Session setup", M_ACTION, A_JAMSETUP, 0},  // the guided setup: role, style, tempo, instrument ... (jam_setup.ino)
  {"Auto jam", M_LIST, P_AUTOJAM, 1},  // off / answer / play along / swap (jam_auto.ino)
  {"Phrase length", M_NUM, P_AJBARS, 1},
  {"Role", M_LIST, P_JROLE, 1},
  {"Guided start", M_TOGGLE, P_JGUIDE, 0},
  {"Tempo", M_NUM, P_BPM, 1},  // in a jam: changed on any Turemin, all follow (jam.ino "C")
  {"Find Turemins", M_TOGGLE, P_NEARBY, 0},  // "I sense another Turemin nearby" (nearby.ino)
};
const MenuItem SUB_SWEEP[] = {  // Sound -> Pitch sweep (#86): the pitch runs through the range by itself
  {"< Back", M_BACK, -1, 0},
  {"Sweep amount", M_PCT, P_SWDEP, 0.05f},  // 0 off, 100 % = the whole range, the hand only plays
  {"Sweep speed", M_HZ, P_SWRATE, 1.0f / 6},
  {"Sweep shape", M_LIST, P_SWSHAPE, 1},
  {"Sweep sync", M_TOGGLE, P_SWSYNC, 0},
  {"Sweep length", M_LIST, P_SWDIV, 1},
  {"Snap to scale", M_TOGGLE, P_SWSNAP, 0},
};
const MenuItem SUB_RESET[] = {  // Device -> Reset: both ask with a second press (menuResetArm)
  {"< Back", M_BACK, -1, 0},
  {"Reset settings", M_ACTION, A_RESETSET, 0},  // settings back to the defaults; sounds, WiFi and paired phones stay
  {"Factory reset", M_ACTION, A_FACTORY, 0},    // everything erased, like a new Turemin (factoryReset)
};
const MenuItem SUB_BACKING[] = {  // Drums+Loop / Sound -> Backing track (backing.ino)
  {"< Back", M_BACK, -1, 0},
  {"Backing on", M_TOGGLE, P_BKON, 0},
  {"Progression", M_LIST, P_BKPROG, 1},
  {"Surprise me", M_ACTION, A_BKSURP, 0},  // a new progression right away
  {"Chord sound", M_LIST, P_BKCHORD, 1},
  {"Chord length", M_LIST, P_BKBARS, 1},
  {"Backing bass", M_TOGGLE, P_BKBASS, 0},
  {"Backing volume", M_PCT, P_BKVOL, 0.05f},
  {"Follow chords", M_TOGGLE, P_BKFOLLOW, 0},  // the pitch hand snaps to the notes of the chord
  {"Style", M_LIST, P_DRSTYLE, 1},
  {"Key", M_LIST, P_KEY, 1},
  {"Tempo", M_NUM, P_BPM, 1},
};
const MenuItem SUB_SURPRISE[] = {
  {"< Back", M_BACK, -1, 0},
  {"Dice sound", M_ACTION, A_DICE, 0},
  {"Dice pattern", M_ACTION, A_DICE_PAT, 0},
  {"Classic sound", M_ACTION, A_CLASSIC, 0},
};
const MenuItem SEC_DRUMS[] = {
  {"< Back", M_BACK, -1, 0},
  {"Drums", M_TOGGLE, P_DRUMS, 0},
  {"Play mode", M_LIST, P_DRMODE, 1},
  {"Style", M_LIST, P_DRSTYLE, 1},
  {"Kit", M_LIST, P_DRKIT, 1},
  {"Tempo", M_NUM, P_BPM, 1},
  {"Global tempo", M_TOGGLE, P_GTEMPO, 0},
  {"Fill now", M_ACTION, A_DRFILL, 0},
  {"Backing track", M_SUB, S_BACKING, 0},  // bass + chords from a progression (backing.ino)
  {"Jam", M_SUB, S_JAM, 0},
  {"Feel", M_SUB, S_FEEL, 0},
  {"Looper", M_SUB, S_LOOPER, 0},
};
const MenuItem SUB_FEEL[] = {
  {"< Back", M_BACK, -1, 0},
  {"Density", M_PCT, P_DRDENS, 0.05f},
  {"Swing", M_PCT, P_DRSWING, 0.05f},
  {"Tone", M_PCT, P_DRTONE, 0.05f},
  {"Section", M_LIST, P_DRSEC, 1},
  {"Mod hand", M_LIST, P_DRLEFT, 1},
  {"Snap hits to beat", M_TOGGLE, P_DRQUANT, 0},
  {"Drum volume", M_PCT, P_DRVOL, 0.05f},
  {"Drum reverb", M_PCT, P_DRVERB, 0.05f},
  {"Humanize", M_PCT, P_DRHUMAN, 0.05f},
  {"Pump", M_PCT, P_DRPUMP, 0.05f},
};
const MenuItem SUB_LOOPER[] = {
  {"< Back", M_BACK, -1, 0},
  {"Loop: record / overdub", M_ACTION, A_LOOP_REC, 0},
  {"Loop: play / stop", M_ACTION, A_LOOP_STOP, 0},
  {"Loop: clear", M_ACTION, A_LOOP_CLEAR, 0},
  {"Loop length", M_LIST, P_LOOPLEN, 1},
  {"Loop volume", M_PCT, P_LOOPVOL, 0.05f},
};
const MenuItem SEC_EFFECTS[] = {
  {"< Back", M_BACK, -1, 0},
  {"Pedal board", M_ACTION, A_PEDALS, 0},  // stomp boxes, knobs 1-4 = the pedal's values (pedals.ino)
  {"Drive", M_SUB, S_DRIVE, 0},
  {"Filter", M_SUB, S_FILTER, 0},
  {"Movement", M_SUB, S_MOVE, 0},
  {"Space", M_SUB, S_SPACE, 0},
  {"Octaver", M_TOGGLE, P_FXOCT, 0},
  {"All effects off", M_ACTION, A_FX_OFF, 0},
};
const MenuItem SUB_DRIVE[] = {
  {"< Back", M_BACK, -1, 0},
  {"Drive", M_TOGGLE, P_FXDRIVE, 0},
  {"Drive amount", M_PCT, P_DRIVE, 0.05f},
  {"Amp", M_TOGGLE, P_FXAMP, 0},
  {"Amp gain", M_PCT, P_AMPGAIN, 0.05f},
  {"Amp tone", M_PCT, P_AMPTONE, 0.05f},
  {"Amp high gain", M_TOGGLE, P_AMPMODE, 0},
  {"Crusher", M_TOGGLE, P_FXCRUSH, 0},
};
const MenuItem SUB_FILTER[] = {
  {"< Back", M_BACK, -1, 0},
  {"Filter", M_TOGGLE, P_FXFILT, 0},
  {"Filter type", M_LIST, P_FTYPE, 1},
  {"Cutoff", M_HZ, P_CUT, 1.0f / 6},
  {"Resonance", M_PCT, P_RES, 0.05f},
  {"Filter LFO", M_TOGGLE, P_FLFO, 0},
  {"Auto-wah", M_TOGGLE, P_FXWAH, 0},
  {"Voice (formant)", M_TOGGLE, P_FXFORM, 0},
  {"Whammy", M_TOGGLE, P_FXWHAM, 0},
  {"Whammy shift", M_NUM, P_WHSHIFT, 1},
  {"Ring modulator", M_TOGGLE, P_FXRING, 0},
  {"Ring frequency", M_HZ, P_RMFREQ, 1.0f / 6},
};
const MenuItem SUB_MOVE[] = {
  {"< Back", M_BACK, -1, 0},
  {"Chorus", M_TOGGLE, P_FXCHOR, 0},
  {"Phaser", M_TOGGLE, P_FXPHAS, 0},
  {"Tremolo", M_TOGGLE, P_FXTREM, 0},
  {"Vibrato", M_TOGGLE, P_FXVIB, 0},
  {"Leslie", M_TOGGLE, P_FXLESLIE, 0},
  {"Leslie fast", M_TOGGLE, P_LSPEED, 0},
};
const MenuItem SUB_SPACE[] = {
  {"< Back", M_BACK, -1, 0},
  {"Echo", M_TOGGLE, P_FXECHO, 0},
  {"Echo ping-pong", M_TOGGLE, P_DPONG, 0},
  {"Reverb", M_TOGGLE, P_FXREV, 0},
  {"Reverb type", M_LIST, P_RTYPE, 1},
  {"Freeze", M_TOGGLE, P_FXFRZ, 0},
  {"Freeze level", M_PCT, P_FZLVL, 0.05f},
};
// the effect switches (Effects summary "n on", "All effects off"); Leslie fast is a speed, not an effect
const int FX_SWITCHES[] = {P_FXDRIVE, P_FXAMP, P_FXCRUSH, P_FXFILT, P_FLFO, P_FXWAH, P_FXFORM, P_FXWHAM, P_FXRING,
                           P_FXCHOR, P_FXPHAS, P_FXTREM, P_FXVIB, P_FXLESLIE, P_FXFRZ, P_FXECHO, P_DPONG, P_FXREV, P_FXOCT};
const MenuItem SEC_MOD[] = {
  {"< Back", M_BACK, -1, 0},
  {"Mod hand", M_TOGGLE, P_S2ON, 0},
  {"Hand leaves", M_LIST, P_S2REST, 1},
  {"Return time", M_MS, P_S2FADE, 50},
  {"Target 1", M_SUB, S_T1, 0},
  {"Target 2", M_SUB, S_T2, 0},
  {"Target 3", M_SUB, S_T3, 0},
  {"Cycling env", M_SUB, S_CYCLE, 0},
};
const MenuItem SUB_T1[] = {
  {"< Back", M_BACK, -1, 0},
  {"Target 1", M_LIST, P_S2TGT, 1},
  {"1 starts at", M_PCT, P_S2START, 0.05f},
  {"1 curve", M_LIST, P_S2CURVE, 1},
};
const MenuItem SUB_T2[] = {
  {"< Back", M_BACK, -1, 0},
  {"Target 2", M_LIST, P_S2TGT2, 1},
  {"2 starts at", M_PCT, P_S2START2, 0.05f},
  {"2 curve", M_LIST, P_S2CURVE2, 1},
};
const MenuItem SUB_T3[] = {
  {"< Back", M_BACK, -1, 0},
  {"Target 3", M_LIST, P_S2TGT3, 1},
  {"3 starts at", M_PCT, P_S2START3, 0.05f},
  {"3 curve", M_LIST, P_S2CURVE3, 1},
};
const MenuItem SUB_CYCLE[] = {
  {"< Back", M_BACK, -1, 0},
  {"Cycling env", M_PCT, P_CAMT, 0.05f},
  {"Cycle target", M_LIST, P_CTGT, 1},
  {"Cycle rise", M_MS, P_CRISE, 25},
  {"Cycle hold", M_MS, P_CHOLD, 25},
  {"Cycle fall", M_MS, P_CFALL, 25},
};
const MenuItem SEC_OUTPUT[] = {
  {"< Back", M_BACK, -1, 0},
  {"Volume", M_PCT, P_VOL, 0.01f},
  {"Volume limit", M_PCT, P_VOLMAX, 0.05f},
  {"Volume wheel", M_TOGGLE, P_VOLWHEEL, 0},
  {"Speaker & phones", M_SUB, S_SPKLINE, 0},
  {"Tone", M_SUB, S_TONE, 0},
  {"MIDI", M_SUB, S_MIDI, 0},
};
const MenuItem SUB_SPKLINE[] = {
  {"< Back", M_BACK, -1, 0},
  {"Speaker", M_TOGGLE, P_SPKON, 0},
  {"Speaker volume", M_PCT, P_SPKVOL, 0.05f},
  {"Headphones / line", M_TOGGLE, P_LINEON, 0},
  {"Headphones volume", M_PCT, P_LINEVOL, 0.05f},
};
const MenuItem SUB_TONE[] = {
  {"< Back", M_BACK, -1, 0},
  {"Stereo width", M_PCT, P_WIDTH, 0.05f},
  {"Equalizer", M_TOGGLE, P_FXEQ, 0},
  {"EQ low", M_DB, P_EQLO, 1},
  {"EQ mid", M_DB, P_EQMID, 1},
  {"EQ high", M_DB, P_EQHI, 1},
};
const MenuItem SUB_MIDI[] = {
  {"< Back", M_BACK, -1, 0},
  {"Internal sound", M_TOGGLE, P_LOCAL, 0},
  {"USB-MIDI", M_TOGGLE, P_MIDI, 0},
  {"MIDI jack", M_TOGGLE, P_MIDITRS, 0},
  {"MIDI clock out", M_TOGGLE, P_MCLKOUT, 0},
  {"Follow clock", M_TOGGLE, P_MCLKIN, 0},
  {"MIDI in (keyboard)", M_TOGGLE, P_MIDIIN, 0},
  {"MIDI in channel", M_NUM, P_MIDIINCH, 1},
  {"Bend range", M_NUM, P_BENDRNG, 1},
  {"USB port", M_LIST, P_USBHOST, 1},
};
const MenuItem SUB_NET[] = {
  {"< Back", M_BACK, -1, 0},
  {"OSC", M_TOGGLE, P_OSC, 0},
  {"grandMA3 (OSC)", M_TOGGLE, P_MA3, 0},
};
const MenuItem SEC_GAMES[] = {
  {"< Back", M_BACK, -1, 0},
  {"Pong (two hands)", M_ACTION, A_PONG, 0},
  {"Flappy Hand", M_ACTION, A_FLAPPY, 0},
  {"Hand duel", M_ACTION, A_DUEL, 0},
  {"Ski (beware the yeti)", M_ACTION, A_SKI, 0},
  {"Rocket landing", M_ACTION, A_ROCKET, 0},
  {"Space Banditos", M_ACTION, A_BANDITOS, 0},
  {"Cold Beer", M_ACTION, A_BEER, 0},
  {"Sarcastic", M_SUB, S_SASS, 0},
};
const MenuItem SUB_SASS[] = {
  {"< Back", M_BACK, -1, 0},
  {"Tick (the metronome)", M_ACTION, A_TICK, 0},
  {"Do Not Touch", M_ACTION, A_TOUCH, 0},
  {"Form 27b", M_ACTION, A_FORM, 0},
};
const MenuItem SEC_DEVICE[] = {
  {"< Back", M_BACK, -1, 0},
  {"Light", M_SUB, S_LIGHT, 0},
  {"Display", M_SUB, S_DISPLAY, 0},
  {"Knobs", M_SUB, S_KNOBS, 0},
  {"Sensors", M_SUB, S_SENSORS, 0},
  {"Language", M_LIST, P_LANG, 1},  // also under Display; here so it is found at once
  {"WiFi", M_TOGGLE, P_WIFION, 0},
  {"Connect phone", M_ACTION, A_QR, 0},
  {"Forget paired phones", M_ACTION, A_PAIRFORGET, 0},  // phones in the home network must pair again (pair.ino)
  {"Reset", M_SUB, S_RESET, 0},  // reset settings / factory reset
  {"Software update", M_ACTION, A_UPDATE, 0},
  {"Experimental", M_SUB, S_NET, 0},  // OSC, grandMA3 (Alles1 mode: command "alles1 on", archived 2026-11-11)
  {"Coming soon", M_SUB, S_SOON, 0},  // roadmap features: a QR card instead (#12)
  {"Help", M_SUB, S_HELP, 0},
};
// Features on the roadmap that are not built yet (SOON_NAMES in display.ino, same order): pressing one says so (#12)
const MenuItem SUB_SOON[] = {
  {"< Back", M_BACK, -1, 0},
  {"Vocoder (microphone)", M_ACTION, A_SOON, 0},
  {"Sampler", M_ACTION, A_SOON, 0},
  {"Bluetooth MIDI", M_ACTION, A_SOON, 0},
};
const MenuItem SUB_LIGHT[] = {
  {"< Back", M_BACK, -1, 0},
  {"Light rings", M_TOGGLE, P_RINGS, 0},
  {"Light mode", M_LIST, P_RINGMODE, 1},
  {"Light brightness", M_PCT, P_RINGBRI, 0.05f},
  {"Pitch ring colour", M_HUE, P_RINGHUE, 1.0f / 36},
  {"Mod ring colour", M_HUE, P_RINGHUE2, 1.0f / 36},
  {"Standby glow", M_TOGGLE, P_RINGIDLE, 0},
  {"Top LED", M_NUM, P_RINGROT, 1},
  {"Philips Hue", M_TOGGLE, P_HUE, 0},  // out of Experimental (2026-11-11)
};
const MenuItem SUB_DISPLAY[] = {
  {"< Back", M_BACK, -1, 0},
  {"Display brightness", M_PCT, P_DISPBRI, 0.05f},
  {"Appearance", M_LIST, P_THEME, 1},
  {"Play view", M_LIST, P_VIS, 1},
  {"Wave in menu", M_TOGGLE, P_MSCOPE, 0},
  {"Click sounds", M_TOGGLE, P_UISND, 0},
  {"Click volume", M_PCT, P_UIVOL, 0.05f},
  {"Standby", M_NUM, P_STANDBY, 1},
  {"Personality", M_LIST, P_PERSONA, 1},
  {"Language", M_LIST, P_LANG, 1},
  {"Start sound", M_LIST, P_WELCOME, 1},  // none / chime / hero (audio.ino, at the next start)
  {"Help tips", M_TOGGLE, P_HELP, 0},  // a line about the entry the cursor stays on (#75)
};
const MenuItem SUB_KNOBS[] = {
  {"< Back", M_BACK, -1, 0},
  {"Knob page", M_LIST, P_KPAGE, 1},
  {"Knob 1 turns", M_LIST, P_K1TGT, 1},
  {"Knob 1 press", M_LIST, P_K1BTN, 1},
  {"Knob 2 turns", M_LIST, P_K2TGT, 1},
  {"Knob 2 press", M_LIST, P_K2BTN, 1},
  {"Knob 3 turns", M_LIST, P_K3TGT, 1},
  {"Knob 3 press", M_LIST, P_K3BTN, 1},
  {"Knob 4 turns", M_LIST, P_K4TGT, 1},
  {"Knob 4 press", M_LIST, P_K4BTN, 1},
  {"Menu knob hold", M_LIST, P_MHOLD, 1},
};
const MenuItem SUB_SENSORS[] = {
  {"< Back", M_BACK, -1, 0},
  {"Pitch hand", M_LIST, P_SWAPSENS, 1},
  {"Sensor speed", M_LIST, P_SENSFAST, 1},
  {"Sensitivity", M_LIST, P_SENSRANGE, 1},
  {"Ignore below (mm)", M_NUM, P_MINMM, 10},
  {"Calibrate left", M_ACTION, A_CAL_L, 0},
  {"Calibrate right", M_ACTION, A_CAL_R, 0},
  {"Battery gauge", M_TOGGLE, P_BATT, 0},
};
const MenuItem SUB_HELP[] = {
  {"< Back", M_BACK, -1, 0},
  {"Tutorial", M_ACTION, A_TUTORIAL, 0},
  {"More tricks (tour 2)", M_ACTION, A_TOUR2, 0},
  {"Game controller", M_ACTION, A_PADVIEW, 0},  // what the buttons of a paired controller do (padview.ino)
  {"Tutorial on next start", M_TOGGLE, P_TUTSTART, 0},
  {"About", M_ACTION, A_ABOUT, 0},
};
#define SECTION(name, arr) {name, arr, (int)(sizeof(arr) / sizeof(arr[0]))}
const MenuSection SECTIONS_NORMAL[] = {SECTION("Sound", SEC_SOUND), SECTION("Drums+Loop", SEC_DRUMS), SECTION("Effects", SEC_EFFECTS),
                                       SECTION("Modulation", SEC_MOD), SECTION("Output", SEC_OUTPUT),
                                       SECTION("Games", SEC_GAMES), SECTION("Device", SEC_DEVICE)};
// Alles1 mode (alles1.ino): only the party's own menu
const MenuItem SEC_A1_PORTAL[] = {
  {"< Back", M_BACK, -1, 0},
  {"Portal", M_LIST, P_PORTAL, 1},
  {"Sound", M_LIST, P_A1SOUND, 1},
  {"Volume", M_PCT, P_VOL, 0.02f},
};
const MenuItem SEC_A1_GAMES[] = {
  {"< Back", M_BACK, -1, 0},
  {"Portal Scanner", M_ACTION, A_SCANNER, 0},
  {"Portal Runner", M_ACTION, A_RUNNER, 0},
  {"Check-in (Form 27b)", M_ACTION, A_FORM, 0},
  {"Police vs Banditos", M_ACTION, A_POLICE, 0},
  {"Disco Floor", M_ACTION, A_DISCO, 0},
  {"Diva Mode", M_ACTION, A_DIVA, 0},
  {"Mandala", M_ACTION, A_MANDALA, 0},
  {"Classics", M_SUB, S_A1_CLASSICS, 0},
};
const MenuItem SUB_A1_CLASSICS[] = {
  {"< Back", M_BACK, -1, 0},
  {"Space Banditos", M_ACTION, A_BANDITOS, 0},
  {"Cold Beer", M_ACTION, A_BEER, 0},
  {"Tick (the metronome)", M_ACTION, A_TICK, 0},
  {"Do Not Touch", M_ACTION, A_TOUCH, 0},
  {"Flappy Hand", M_ACTION, A_FLAPPY, 0},
  {"Hand duel", M_ACTION, A_DUEL, 0},
};
const MenuItem SEC_A1_PARTY[] = {
  {"< Back", M_BACK, -1, 0},
  {"Scanner", M_LIST, P_SCMODE, 1},
  {"Attract screen", M_TOGGLE, P_A1IDLE, 0},
  {"Max volume", M_PCT, P_VOLMAX, 0.05f},
  {"Speaker & phones", M_SUB, S_SPKLINE, 0},
  {"Display & light", M_SUB, S_A1_DL, 0},
  {"Connect phone", M_ACTION, A_QR, 0},
  {"Leave Alles1", M_ACTION, A_A1_EXIT, 0},
};
const MenuItem SUB_A1_DL[] = {
  {"< Back", M_BACK, -1, 0},
  {"Display brightness", M_PCT, P_DISPBRI, 0.05f},
  {"Light brightness", M_PCT, P_RINGBRI, 0.05f},
  {"Standby glow", M_TOGGLE, P_RINGIDLE, 0},
};
const MenuSection SECTIONS_A1[] = {SECTION("Portal", SEC_A1_PORTAL), SECTION("Games", SEC_A1_GAMES), SECTION("Party", SEC_A1_PARTY)};
// in the order of SubMenu
const MenuSection SUBMENUS[] = {SECTION("Notes", SUB_NOTES), SECTION("Synth", SUB_SYNTH), SECTION("Plaits", SUB_PLAITS),
                                SECTION("Arp & tempo", SUB_ARP), SECTION("Surprise", SUB_SURPRISE), SECTION("Feel", SUB_FEEL),
                                SECTION("Looper", SUB_LOOPER), SECTION("Drive", SUB_DRIVE), SECTION("Filter", SUB_FILTER),
                                SECTION("Movement", SUB_MOVE), SECTION("Space", SUB_SPACE), SECTION("Target 1", SUB_T1),
                                SECTION("Target 2", SUB_T2), SECTION("Target 3", SUB_T3), SECTION("Cycling env", SUB_CYCLE),
                                SECTION("Tone", SUB_TONE), SECTION("MIDI", SUB_MIDI), SECTION("Experimental", SUB_NET),
                                SECTION("Sarcastic", SUB_SASS), SECTION("Light", SUB_LIGHT), SECTION("Display", SUB_DISPLAY),
                                SECTION("Knobs", SUB_KNOBS), SECTION("Sensors", SUB_SENSORS), SECTION("Help", SUB_HELP),
                                SECTION("Classics", SUB_A1_CLASSICS), SECTION("Display & light", SUB_A1_DL),
                                SECTION("Speaker & phones", SUB_SPKLINE), SECTION("Coming soon", SUB_SOON),
                                SECTION("Jam", SUB_JAM), SECTION("Pitch sweep", SUB_SWEEP), SECTION("Backing track", SUB_BACKING), SECTION("Reset", SUB_RESET)};
const int SUBMENU_COUNT = sizeof(SUBMENUS) / sizeof(SUBMENUS[0]);
const MenuSection *menuSections() { return alles1On() ? SECTIONS_A1 : SECTIONS_NORMAL; }
int sectionCount() { return alles1On() ? 3 : 7; }  // root rows: the sections, then "Close" (icons: sectionIcon in display.ino)
#define SECTIONS menuSections()
#define SECTION_COUNT sectionCount()
const char *const KEY_NAMES[13] = {"Lowest note", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
const char *const VIS_NAMES[5] = {"Off", "Wave", "Particles", "Spectrum", "Stereo"};
const char *const HARM_NAMES[4] = {"Off", "Triad", "Seventh", "Fixed type"};
const char *const SCALE_NAMES[6] = {"Continuous", "Chromatic", "Major", "Minor", "Pent. minor", "Pent. major"};
const char *const ARP_NAMES[6] = {"Off", "Up", "Down", "Up-down", "Random", "Repeat"};
// Button actions (ButtonAction in buttons.ino, BUTTON_ACTIONS in ui/index.html), short for the display
const char *const ACTION_NAMES[28] = {"nothing", "Hold", "Tap tempo", "Mute", "Next preset", "Previous preset",
                                      "Octave up", "Octave down", "Arp on/off", "Metronome", "Mod hand on/off",
                                      "Drive on/off", "Echo on/off", "Reverb on/off", "Leslie speed", "Classic sound",
                                      "Drums on/off", "Drum fill", "Dice sound", "Dice pattern", "Loop rec/dub",
                                      "Loop play/stop", "Loop clear", "Light mode", "Filter on/off", "Freeze",
                                      "Pedal board", "Preset browser"};

char menuPresets[PRESET_SLOTS_MAX][24];
int8_t menuPresetIcons[PRESET_SLOTS_MAX];  // their display icons  // preset names, read when the menu opens ("" = empty slot)
int menuPresetSlot = 0;   // slot shown while editing "Preset"
int menuNewWave = 0;     // instrument shown while editing "New sound"
int menuSaveArm = -1;
int menuResetArm = -1;   // Device > Reset: the action that waits for its second press
uint32_t menuResetArmMs = 0;    // "Save sound": a used slot that is not the loaded preset needs a second press
volatile int menuLevel = L_ROOT, menuSection = 0, menuScroll = 0;
volatile int menuSub = -1, menuSubFrom = 1;  // open submenu (SubMenu, -1 = the section's own rows) and the row it was opened from
volatile bool presetBrowse = false;  // play view: turning steps through the presets
uint32_t menuLastInput = 0;
char menuToastText[32] = "";
volatile uint32_t menuToastUntil = 0;

void menuToast(const char *text) {
  strlcpy(menuToastText, text, sizeof(menuToastText));
  menuToastUntil = millis() + 1600;
}

// Help tips (#75): the sentence for a menu label in the chosen language (HELP_TX sorted: binary search)
const char *helpFor(const char *en) {
  int lo = 0, hi = HELP_TX_COUNT - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2, c = strcmp(en, HELP_TX[mid].label);
    if (!c) {
      int l = (int)params[P_LANG];
      return l == 1 ? HELP_TX[mid].de : l == 2 ? HELP_TX[mid].es : HELP_TX[mid].en;
    }
    if (c < 0) hi = mid - 1;
    else lo = mid + 1;
  }
  return nullptr;
}

const MenuSection &curList();
const uint32_t HELP_DELAY_MS = 1200;
// The tip for the entry under the cursor, once it stayed there HELP_DELAY_MS (nullptr: none / not yet / switched off)
const char *menuHelpText() {
  if (params[P_HELP] < 0.5f || !menuOpen || menuEdit || alles1On() || millis() - menuLastInput < HELP_DELAY_MS) return nullptr;
  int i = menuSel;
  if (menuLevel == L_ROOT) return helpFor(i < SECTION_COUNT ? SECTIONS[i].label : "Close menu");
  if (menuLevel != L_SECTION) return nullptr;
  const MenuSection &sec = curList();
  if (i < 0 || i >= sec.count) return nullptr;
  const MenuItem &m = sec.items[i];
  if (m.type == M_SUB) {  // a submenu named like a parameter ("Tone"): its own text under "<label>/"
    char k[40];
    snprintf(k, sizeof(k), "%s/", m.label);
    if (const char *t = helpFor(k)) return t;
  }
  if (m.type != M_SUB && m.param == P_DRLEFT) return helpFor("Mod hand (drums)");  // same label as Modulation > Mod hand
  return helpFor(m.label);
}

// the list the rows come from: the open submenu or the section
const MenuSection &curList() {
  if (menuSub >= 0) return SUBMENUS[constrain((int)menuSub, 0, SUBMENU_COUNT - 1)];
  return SECTIONS[constrain((int)menuSection, 0, SECTION_COUNT - 1)];
}

const MenuItem &curItem(int i) {
  const MenuSection &sec = curList();
  return sec.items[constrain(i, 0, sec.count - 1)];
}

// ---- what the display asks for (plain types: display.ino is compiled before this file) ----
int menuCount() {
  return menuLevel == L_ROOT ? SECTION_COUNT + 1 : curList().count;
}

// Icon next to a row's value (-1 = none): the preset row shows the sound's icon
int menuRowIcon(int i) {
  if (menuLevel == L_SECTION && curItem(i).type == M_NEWSND)
    return menuEdit && i == menuSel ? soundIconFor(0, menuNewWave) : -1;
  if (menuLevel != L_SECTION || curItem(i).type != M_PRESET) return -1;
  int slot = menuEdit && i == menuSel ? menuPresetSlot : currentPreset;
  if (slot < 0) return soundIconFor((int)params[P_PICON], (int)params[P_WAVE]);
  return menuPresetIcons[slot];
}

const char *menuLabel(int i) {
  if (menuLevel == L_ROOT) return menuTx(i < SECTION_COUNT ? SECTIONS[i].label : "Close menu");
  return menuTx(curItem(i).label);
}

const char *menuTitle() {
  return menuTx(menuLevel == L_ROOT ? "Menu" : curList().label);
}

// the section above an open submenu (breadcrumb "MENU > DEVICE > LIGHT"), nullptr without one
const char *menuParentTitle() {
  return menuLevel != L_ROOT && menuSub >= 0 ? menuTx(SECTIONS[constrain((int)menuSection, 0, SECTION_COUNT - 1)].label) : nullptr;
}

// Row kind for drawing: 0 value, 1 switch, 2 opens something (chevron), 3 back, 4 action
int menuKind(int i) {
  if (menuLevel == L_ROOT) return i < SECTION_COUNT ? 2 : 3;
  return itemKind(curItem(i));
}

bool menuSwitchOn(int i) {
  const MenuItem &m = curItem(i);
  return m.type == M_TOGGLE && params[m.param] > 0.5f;
}

// Short state of a section on the root page
void sectionSummary(int s, char *buf, int len) {
  switch (s) {
    case 0:
      snprintf(buf, len, "%s - %s", WAVE_NAMES[constrain((int)params[P_WAVE], 0, WAVE_COUNT - 1)],
               presetName[0] ? presetName : "no preset");
      break;
    case 1:
      if (params[P_DRUMS] < 0.5f) snprintf(buf, len, "off");
      else snprintf(buf, len, "%s - %s", drums::styleName((int)params[P_DRSTYLE]),
                    DRUM_MODES[constrain((int)params[P_DRMODE], 0, 3)]);
      break;
    case 2: {
      int on = 0;
      for (int p : FX_SWITCHES) on += params[p] > 0.5f ? 1 : 0;
      snprintf(buf, len, on ? "%d on" : "all off", on);
      break;
    }
    case 3: {
      int t = constrain((int)params[P_S2TGT], 0, MOD_TARGET_LAST);
      if (params[P_S2ON] < 0.5f) snprintf(buf, len, "mod hand off");
      else snprintf(buf, len, "%s", t ? TARGET_NAMES[t] : "no target");
      break;
    }
    case 4:
      snprintf(buf, len, "Volume %d %%%s", (int)roundf(params[P_VOL] * 100), params[P_MIDI] > 0.5f ? " - MIDI" : "");
      break;
    case 5: snprintf(buf, len, "%d games", (int)(sizeof(SEC_GAMES) / sizeof(SEC_GAMES[0])) - 2 + 3); break;  // + Sarcastic
    case 6: snprintf(buf, len, "%s%s", FW_VERSION, updAvailableNow() ? " - update ready" : ""); break;
    default: buf[0] = 0;
  }
}

// Value text of row i ("" for rows without a value)
void menuValue(int i, char *buf, int len) {
  buf[0] = 0;
  if (menuLevel == L_ROOT) {
    if (i < SECTION_COUNT) sectionSummary(i, buf, len);
    return;
  }
  const MenuItem &m = curItem(i);
  float v = m.param >= 0 && m.type != M_ACTION && m.type != M_SUB ? (float)params[m.param] : 0;
  if (m.type == M_NEWSND) v = menuEdit && i == menuSel ? menuNewWave : -1;
  if (m.type == M_SAVE) v = menuEdit && i == menuSel ? 0 : -1;
  itemValue(m, v, menuEdit && i == menuSel ? menuPresetSlot : currentPreset, buf, len);  // slot: only the edited row
}

// Value text of item m for value v (preset rows: slot)
void itemValue(const MenuItem &m, float v, int slot, char *buf, int len) {
  buf[0] = 0;
  switch (m.type) {
    case M_SUB: subSummary(m.param, buf, len); break;
    case M_NEWSND:  // v = the instrument while picking, -1 otherwise
      snprintf(buf, len, "%s", v < 0 ? "pick" : WAVE_NAMES[constrain((int)v, 0, WAVE_COUNT - 1)]);
      break;
    case M_SAVE:  // v < 0: not editing (state of the sound), else slot = where it would go
      if (v < 0) snprintf(buf, len, "%s", currentPreset >= 0 && !soundEdited ? "saved" : "not saved");
      else if (!menuPresets[slot][0]) snprintf(buf, len, "%d (empty)", slot + 1);
      else snprintf(buf, len, "%d %s%s", slot + 1, slot == currentPreset ? "" : "replace ", menuPresets[slot]);
      break;
    case M_PRESET: {
      if (slot < 0) snprintf(buf, len, "-");
      else snprintf(buf, len, "%d %s", slot + 1, menuPresets[slot][0] ? menuPresets[slot] : "(empty)");
      break;
    }
    case M_LIST:
      if (m.param == P_WAVE) snprintf(buf, len, "%s", WAVE_NAMES[constrain((int)v, 0, WAVE_COUNT - 1)]);
      else if (m.param == P_RTYPE) snprintf(buf, len, "%s", v > 0.5f ? "plate" : "classic");
      else if (m.param == P_INSTCL) snprintf(buf, len, "%s", v > 0.5f ? "clean" : "keep");
      else if (m.param == P_JAM) snprintf(buf, len, "%s", v > 1.5f ? "join" : v > 0.5f ? "lead" : "off");
      else if (m.param == P_AUTOJAM) snprintf(buf, len, "%s", v > 2.5f ? "swap" : v > 1.5f ? "play along" : v > 0.5f ? "answer" : "off");
      else if (m.param == P_JROLE) snprintf(buf, len, "%s", JS_ROLES_EXT[constrain((int)v, 0, 5)]);
      else if (m.param == P_WELCOME) snprintf(buf, len, "%s", v > 2.5f ? "own" : v > 1.5f ? "hero" : v > 0.5f ? "chime" : "none");
      else if (m.param == P_SCMODE) snprintf(buf, len, "%s", v > 0.5f ? "boarding" : "classic");
      else if (m.param == P_PORTAL) snprintf(buf, len, "%s", PORTALS[constrain((int)v, 0, PORTAL_COUNT - 1)].name);
      else if (m.param == P_A1SOUND) snprintf(buf, len, "%s", portalSoundName(portalIdx(), (int)v));
      else if (m.param == P_PLMODEL) snprintf(buf, len, "%s", PLAITS_NAMES[constrain((int)v, 0, 23)]);
      else if (m.param == P_SCALE) snprintf(buf, len, "%s", SCALE_NAMES[constrain((int)v, 0, 5)]);
      else if (m.param == P_KEY) snprintf(buf, len, "%s", KEY_NAMES[constrain((int)v, 0, 12)]);
      else if (m.param == P_HARM) snprintf(buf, len, "%s", HARM_NAMES[constrain((int)v, 0, 3)]);
      else if (m.param == P_DRMODE) snprintf(buf, len, "%s", DRUM_MODES[constrain((int)v, 0, 3)]);
      else if (m.param == P_DRSTYLE) snprintf(buf, len, "%s", drums::styleName((int)v));
      else if (m.param == P_DRKIT) snprintf(buf, len, "%s", DRUM_KITS[constrain((int)v, 0, drums::NUM_KITS - 1)]);
      else if (m.param == P_DRLEFT) snprintf(buf, len, "%s", DRUM_LEFT[constrain((int)v, 0, 7)]);
      else if (m.param == P_DRSEC) snprintf(buf, len, "%s", DRUM_SECTIONS[constrain((int)v, 0, 3)]);
      else if (m.param == P_ARP) snprintf(buf, len, "%s", ARP_NAMES[constrain((int)v, 0, 5)]);
      else if (m.param == P_S2REST) snprintf(buf, len, "%s", v > 0.5f ? "back to base" : "keep value");
      else if (m.param == P_BKPROG) snprintf(buf, len, "%s", BK_PROG_NAMES[constrain((int)v, 0, 8)]);
      else if (m.param == P_BKCHORD) snprintf(buf, len, "%s", BK_CHORD_NAMES[constrain((int)v, 0, 3)]);
      else if (m.param == P_BKBARS) snprintf(buf, len, "%s", BK_BARS_NAMES[constrain((int)v, 0, 2)]);
      else if (m.param == P_PKEEP) snprintf(buf, len, "%s", v > 0.5f ? "keep note" : "stop note");
      else if (m.param == P_SWSHAPE) snprintf(buf, len, "%s", SWEEP_SHAPES[constrain((int)v, 0, 4)]);
      else if (m.param == P_SWDIV) snprintf(buf, len, "%s", SWEEP_DIVS[constrain((int)v, 0, 6)]);
      else if (m.param == P_SWAPSENS) snprintf(buf, len, "%s", v > 0.5f ? "right" : "left");
      else if (m.param == P_S2CURVE || m.param == P_S2CURVE2 || m.param == P_S2CURVE3)
        snprintf(buf, len, "%s", (int)v == 0 ? "linear" : (int)v == 1 ? "slow start" : "fast start");
      else if (m.param == P_LOOPLEN) snprintf(buf, len, "%d bar%s", 1 << (int)v, (int)v ? "s" : "");
      else if (m.param == P_PCURVE) snprintf(buf, len, "%s", (int)v == 0 ? "linear" : (int)v == 1 ? "wide low" : "wide high");
      else if (m.param == P_FTYPE) snprintf(buf, len, "%s", (int)v == 0 ? "lowpass" : (int)v == 1 ? "bandpass" : "highpass");
      else if (m.param == P_THEME) snprintf(buf, len, "%s", v > 0.5f ? "light" : "dark");
      else if (m.param == P_LANG) snprintf(buf, len, "%s", (int)v == 1 ? "Deutsch" : (int)v == 2 ? "Espanol" : "English");
      else if (m.param == P_PERSONA) snprintf(buf, len, "%s", TX_PERSONA_NAMES[constrain((int)v, 0, 2)].en);
      else if (m.param == P_VIS) snprintf(buf, len, "%s", VIS_NAMES[constrain((int)v, 0, 4)]);
      else if (m.param == P_SENSFAST) snprintf(buf, len, "%s", v > 0.5f ? "fast" : "normal");
      else if (m.param == P_SENSRANGE) snprintf(buf, len, "%s", v < 0.5f ? "low" : v < 1.5f ? "mid" : "high");
      else if (m.param == P_K1BTN || m.param == P_K2BTN || m.param == P_K3BTN || m.param == P_K4BTN || m.param == P_MHOLD)
        snprintf(buf, len, "%s", ACTION_NAMES[constrain((int)v, 0, 27)]);
      else if (m.param == P_USBHOST) snprintf(buf, len, "%s", v > 0.5f ? "keyboard" : "computer");
      else if (m.param == P_KPAGE) snprintf(buf, len, "%s", KNOB_PAGES[constrain((int)v, 0, KNOB_PAGE_COUNT - 1)]);
      else if (m.param == P_CTGT) snprintf(buf, len, "%s", (int)v == 0 ? "cutoff" : (int)v == 1 ? "pitch" : "volume");
      else if (m.param == P_RINGMODE) snprintf(buf, len, "%s", LIGHT_MODE_NAMES[constrain((int)v, 0, LIGHT_MODE_COUNT - 1)]);
      else snprintf(buf, len, "%s", (int)v == 0 ? "none" : TARGET_NAMES[constrain((int)v, 0, MOD_TARGET_LAST)]);
      break;
    case M_PCT: snprintf(buf, len, "%d %%", (int)roundf(v * 100)); break;
    case M_HUE: snprintf(buf, len, "%s", hueName(v)); break;
    case M_DB: snprintf(buf, len, "%+d dB", (int)roundf(v)); break;
    case M_NUM:
      if (m.param == P_STANDBY) snprintf(buf, len, v < 0.5f ? "never" : "%d min", (int)roundf(v));
      else if (m.param == P_AJBARS) snprintf(buf, len, (int)roundf(v) == 1 ? "%d bar" : "%d bars", (int)roundf(v));
      else snprintf(buf, len, "%d", (int)roundf(v));
      break;
    case M_MS: snprintf(buf, len, "%d ms", (int)roundf(v)); break;
    case M_HZ:
      if (m.param == P_SWRATE) snprintf(buf, len, v < 1 ? "%.2f Hz" : "%.1f Hz", v);
      else if (v >= 1000) snprintf(buf, len, "%.1f kHz", v / 1000);
      else snprintf(buf, len, "%d Hz", (int)roundf(v));
      break;
    case M_NOTE: {
      static const char *N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
      int n = (int)roundf(v);
      snprintf(buf, len, "%s%d", N[n % 12], n / 12 - 1);
      break;
    }
    case M_RANGE: {
      int st = (int)roundf(v * 12);
      if (st % 12 == 0) snprintf(buf, len, "%d oct", st / 12);
      else snprintf(buf, len, "%d st", st);
      break;
    }
    default: break;
  }
}

// Short state of a submenu, shown next to its arrow ("" = none): effect groups count their switches, the targets
// name their goal, Light tells the mode
void subSummary(int sub, char *buf, int len) {
  buf[0] = 0;
  switch (sub) {
    case S_DRIVE: case S_FILTER: case S_MOVE: case S_SPACE: {
      const MenuSection &l = SUBMENUS[sub];
      int on = 0;
      for (int i = 0; i < l.count; i++)
        if (l.items[i].type == M_TOGGLE && l.items[i].param != P_LSPEED && params[l.items[i].param] > 0.5f) on++;
      if (on) snprintf(buf, len, "%d on", on);
      break;
    }
    case S_T1: case S_T2: case S_T3: {
      int t = constrain((int)params[sub == S_T1 ? P_S2TGT : sub == S_T2 ? P_S2TGT2 : P_S2TGT3], 0, MOD_TARGET_LAST);
      snprintf(buf, len, "%s", t ? TARGET_NAMES[t] : "none");
      break;
    }
    case S_CYCLE: if (params[P_CAMT] > 0.001f) snprintf(buf, len, "on"); break;
    case S_BACKING: if (params[P_BKON] > 0.5f) backingChordName(bkIdx, buf, len); break;
    case S_SWEEP: if (params[P_SWDEP] > 0.001f) snprintf(buf, len, "%d %%", (int)roundf(params[P_SWDEP] * 100)); break;
    case S_LIGHT:
      snprintf(buf, len, "%s", params[P_RINGS] < 0.5f ? "off" : LIGHT_MODE_NAMES[constrain((int)params[P_RINGMODE], 0, LIGHT_MODE_COUNT - 1)]);
      break;
    case S_SPKLINE:
      snprintf(buf, len, "%s", params[P_SPKON] < 0.5f ? (params[P_LINEON] < 0.5f ? "both off" : "speaker off")
                                : params[P_LINEON] < 0.5f ? "phones off" : "");
      break;
    case S_LOOPER: if (loopState != LOOP_EMPTY) snprintf(buf, len, "%s", loopState == LOOP_PLAY ? "plays" : "busy"); break;
  }
}

// ---- the 2.8" landscape menu (display.ino drawMenuL): any section's rows, for the preview on the root page ----
const char *sectionLabel(int s) {
  return menuTx(s < SECTION_COUNT ? SECTIONS[s].label : "Close");
}

int sectionRows(int s) {
  return SECTIONS[constrain(s, 0, SECTION_COUNT - 1)].count;
}

const MenuItem &sectionItem(int s, int i) {
  const MenuSection &sec = SECTIONS[constrain(s, 0, SECTION_COUNT - 1)];
  return sec.items[constrain(i, 0, sec.count - 1)];
}

// Row kind like menuKind: 0 value, 1 switch, 2 opens something, 3 back, 4 action
// Name of a hue (0..1) for the colour rows: what the wheel shows in words
const char *hueName(float h) {
  static const char *const N[12] = {"Red", "Orange", "Yellow", "Lime", "Green", "Mint", "Cyan", "Sky", "Blue",
                                    "Violet", "Magenta", "Pink"};
  h -= floorf(h);
  return N[(int)(h * 12 + 0.5f) % 12];
}

int itemKind(const MenuItem &m) {
  if (m.type == M_BACK) return 3;
  if (m.type == M_SUB) return 2;
  if (m.type == M_TOGGLE) return 1;
  if (m.type == M_ACTION) return m.param == A_UPDATE || m.param == A_ABOUT || m.param == A_QR || m.param == A_TUTORIAL || m.param == A_TOUR2 || m.param == A_SOON || m.param == A_SHARE || m.param == A_PEDALS || m.param == A_PACKS || m.param == A_JAMSETUP ? 2 : 4;
  return 0;
}

void sectionRowValue(int s, int i, char *buf, int len) {
  const MenuItem &m = sectionItem(s, i);
  if (m.type == M_NEWSND || m.type == M_SAVE) return itemValue(m, -1, currentPreset, buf, len);
  itemValue(m, m.param >= 0 && m.type != M_ACTION && m.type != M_SUB ? (float)params[m.param] : 0, currentPreset, buf, len);
}

// While row i is edited: the value one step down (dir -1) or up (+1) of a list, false for other kinds
bool menuEditNeighbour(int i, int dir, char *buf, int len) {
  const MenuItem &m = curItem(i);
  if (m.type == M_NEWSND) {
    itemValue(m, waveStep(menuNewWave, dir), -1, buf, len);
    return true;
  }
  if (m.type == M_SAVE) {  // every slot, used or empty
    itemValue(m, 0, ((menuPresetSlot + dir) % PRESET_SLOTS + PRESET_SLOTS) % PRESET_SLOTS, buf, len);
    return true;
  }
  if (m.type == M_PRESET) {
    for (int k = 1; k <= PRESET_SLOTS; k++) {  // next used slot, like menuTurnValue
      int sl = ((menuPresetSlot + dir * k) % PRESET_SLOTS + PRESET_SLOTS) % PRESET_SLOTS;
      if (menuPresets[sl][0]) {
        if (sl == menuPresetSlot) return false;
        itemValue(m, 0, sl, buf, len);
        return true;
      }
    }
    return false;
  }
  if (m.type != M_LIST) return false;
  const ParamDef &d = PARAM_DEFS[m.param];
  int n = (int)(d.max - d.min) + 1;
  float v = d.min + ((int)(params[m.param] - d.min + dir) % n + n) % n;
  if (m.param == P_WAVE) v = waveStep((int)params[P_WAVE], dir);
  itemValue(m, v, -1, buf, len);
  return true;
}

// While row i is edited: where the value sits in its range 0..1 (cutoff on a log scale), -1 = no bar (lists)
float menuEditFrac(int i) {
  const MenuItem &m = curItem(i);
  if (m.type == M_LIST || m.type == M_PRESET || m.type == M_NEWSND || m.type == M_SAVE || m.type == M_TOGGLE || m.param < 0) return -1;
  const ParamDef &d = PARAM_DEFS[m.param];
  if (d.max <= d.min) return -1;
  float v = params[m.param];
  if (m.type == M_HZ && d.min > 0) return logf(v / d.min) / logf(d.max / d.min);
  return (v - d.min) / (d.max - d.min);
}

void loadMenuPresets() {
  for (int s = 0; s < PRESET_SLOTS; s++) {
    if (!presetNameOf(s, menuPresets[s], sizeof(menuPresets[s]))) menuPresets[s][0] = 0;
    menuPresetIcons[s] = menuPresets[s][0] ? presetIconOf(s) : -1;
  }
}

void changeParam(int p, float v) {
  if (p == P_WAVE && params[P_INSTCL] > 0.5f) {  // "Instrument change: clean": a fresh sound with this instrument
    soundInit((int)v);
    batchBegin();
    sendAllParams();
    presetList();
    batchEnd();
    markDirty();
    return;
  }
  setParam(p, v);
  printParam(p);
  soundEdit(p);
  markDirty();
}

// One detent while editing row i (dir +1 / -1)
void menuTurnValue(int i, int dir) {
  const MenuItem &m = curItem(i);
  if (m.type == M_NEWSND) {
    menuNewWave = waveStep(menuNewWave, dir);
    return;
  }
  if (m.type == M_SAVE) {
    menuPresetSlot = ((menuPresetSlot + dir) % PRESET_SLOTS + PRESET_SLOTS) % PRESET_SLOTS;
    menuSaveArm = -1;
    return;
  }
  if (m.type == M_PRESET) {
    for (int k = 1; k <= PRESET_SLOTS; k++) {  // next used slot
      int s = ((menuPresetSlot + dir * k) % PRESET_SLOTS + PRESET_SLOTS) % PRESET_SLOTS;
      if (menuPresets[s][0]) {
        menuPresetSlot = s;
        break;
      }
    }
    return;
  }
  const ParamDef &d = PARAM_DEFS[m.param];
  float v = params[m.param] + dir * m.step;
  if (m.type == M_HZ) v = params[m.param] * powf(2.0f, dir * m.step);  // step in octaves
  if (m.type == M_HUE) {  // a colour goes round the wheel: past red comes red again
    v -= floorf(v);
    changeParam(m.param, v);
    return;
  }
  if (m.type == M_LIST) {  // wrap around
    int n = (int)(d.max - d.min) + 1;
    v = d.min + ((int)(params[m.param] - d.min + dir) % n + n) % n;
    if (m.param == P_WAVE) v = waveStep((int)params[P_WAVE], dir);  // by family (WAVE_ORDER)
  }
  changeParam(m.param, constrain(v, d.min, d.max));
  if (m.param == P_USBHOST) menuToast("Restart to apply");
}

void menuOpenAt(int level, int section, int sel) {
  if (level == L_ROOT || level == L_SECTION) menuSub = -1;  // the update / about pages return into the open submenu
  menuLevel = level;
  menuSection = section;
  menuSel = sel;
  menuEdit = false;
  menuScroll = 0;
}

void runMenuAction(int action) {
  switch (action) {
    case A_CLASSIC:
      batchBegin();
      presetClassic();
      sendAllParams();
      presetList();
      batchEnd();
      menuToast("Classic sound");
      break;
    case A_FX_OFF:
      for (int p : FX_SWITCHES)
        if (params[p] > 0.5f) changeParam(p, 0);
      if (params[P_LSPEED] > 0.5f) changeParam(P_LSPEED, 0);
      menuToast("Effects off");
      break;
    case A_CAL_L:
    case A_CAL_R: {
      // SL / SR = the physical sensor; which role (pitch 0 / mod 1) it has depends on "swapsens"
      bool left = action == A_CAL_L, pitchRight = params[P_SWAPSENS] > 0.5f;
      menuOpen = false;
      calibStart(left == pitchRight ? 1 : 0);
      break;
    }
    case A_QR:
      menuOpen = false;
      qrPage = 0;
      break;
    case A_SOON:  // "Sorry, that feature doesn't exist yet" + QR (display.ino drawQrCard)
      soonIdx = menuSel - 1;
      menuOpen = false;
      qrPage = QR_SOON;
      break;
    case A_PEDALS:
      pedalsOpen();
      break;
    case A_PACKS:
      menuOpen = false;
      qrPage = QR_PACKS;
      break;
    case A_SHARE:  // the sound as a QR code
      menuOpen = false;
      qrPage = QR_SHARE;
      break;
    case A_UPDATE:
      menuOpenAt(L_UPDATE, menuSection, menuSel);
      handleUpdateCommand("check");  // the page shows "checking ...", then the result
      break;
    case A_ABOUT: menuOpenAt(L_ABOUT, menuSection, menuSel); break;
    case A_DICE:
      handleDiceCommand("sound");
      menuToast("New sound");
      break;
    case A_DICE_PAT:
      handleDiceCommand("pattern");
      menuToast("New pattern");
      break;
    case A_TUTORIAL: tutorialStart(); break;
    case A_TOUR2: tutorialStartAt(TUT2_HOLD); break;
    case A_PADVIEW: menuOpen = false; padViewOpen = true; break;
    case A_PAIRFORGET: pairForget(); menuToast("Paired phones forgotten"); break;
    case A_RESETSET:
    case A_FACTORY:  // dangerous: the first press only asks
      if (menuResetArm != action || millis() - menuResetArmMs > 4000) {
        menuResetArm = action;
        menuResetArmMs = millis();
        menuToast(action == A_FACTORY ? "Erases everything! Press again" : "Press again to reset");
        break;
      }
      menuResetArm = -1;
      if (action == A_FACTORY) factoryReset();
      else {
        settingsReset();
        menuToast("Settings reset");
      }
      break;
    case A_BKSURP: { char a[] = "surprise"; backingCommand(a); } break;
    case A_JAMSETUP: jamSetupStart((int)params[P_JAM] != 2); break;  // also without a jam: set up, then jam
    case A_PONG: pongStart(); break;
    case A_FLAPPY: flappyStart(); break;
    case A_DUEL: duelStart(); break;
    case A_SKI: skiStart(); break;
    case A_ROCKET: rocketStart(); break;
    case A_BANDITOS: banditosStart(); break;
    case A_BEER: beerStart(); break;
    case A_TICK: tickStart(); break;
    case A_TOUCH: touchStart(); break;
    case A_FORM: formStart(); break;
    case A_A1_ENTER: alles1Enter(); break;
    case A_A1_EXIT: alles1ExitPress(); break;
    case A_RUNNER: runnerStart(); break;
    case A_POLICE: policeStart(); break;
    case A_DISCO: discoStart(); break;
    case A_DIVA: divaStart(); break;
    case A_MANDALA: mandalaStart(); break;
    case A_SCANNER: scannerStart(); break;
    case A_LOOP_REC: {
      int st = loopState;
      loopRequest(1);
      menuToast(st == LOOP_EMPTY ? "Records on next bar" : st == LOOP_ARMED ? "Cancelled" : st == LOOP_PLAY ? "Overdub on" : st == LOOP_DUB ? "Overdub off" : "Recording");
      menuOpen = st != LOOP_EMPTY;  // armed: back to the play view, the hands are needed now
      break;
    }
    case A_LOOP_STOP:
      loopRequest(2);
      menuToast(loopMuted ? "Loop plays" : "Loop stopped");
      break;
    case A_LOOP_CLEAR:
      loopRequest(3);
      menuToast("Loop cleared");
      break;
    case A_DRFILL:
      drumFillOnce();
      menuToast("Fill");
      break;
  }
}

void menuPress() {
  if (standbyOn) { standbyWake("menu knob"); return; }
  if (pedalView) { pedalToggle(); return; }
  if (whatsNewOpen) { whatsNewClose(); return; }
  if (padViewOpen) { padViewOpen = false; return; }
  if (jamSetupOn() && !menuOpen) { jamSetupPress(); return; }
  if (nearbyPromptOn() && !menuOpen) { nearbyAccept(); return; }
  menuLastInput = millis();
  if (gameId) {
    gamePress();
    return;
  }
  if (menuOpen || !presetBrowse) uiTick(2);
  if (webCompanionOn()) {
    webCompanionPress();
    return;
  }
  if (tutActive()) {  // the tour has the knob
    tutorialPress();
    return;
  }
  if (presetBrowse) {  // done browsing
    presetBrowse = false;
    return;
  }
  if (qrPage >= 0) {  // QR screen: any press closes it
    qrPage = -1;
    return;
  }
  if (!menuOpen && oscS2Hand && modNothingSet()) {  // the play view says "left hand: no effect": straight to Target 1
    loadMenuPresets();
    menuOpen = true;
    int sec = 0;
    for (int i = 0; i < SECTION_COUNT; i++)
      if (!strcmp(menuSections()[i].label, "Modulation")) sec = i;
    menuOpenAt(L_SECTION, sec, 4);
    menuSub = S_T1;
    menuSubFrom = 4;
    menuSel = 1;
    menuEdit = true;  // turning picks the target right away
    return;
  }
  if (!menuOpen) {
    loadMenuPresets();
    menuOpen = true;
    menuOpenAt(L_ROOT, 0, menuSection);  // back where the last visit started
    return;
  }
  switch (menuLevel) {
    case L_ROOT:
      if (menuSel >= SECTION_COUNT) menuOpen = false;
      else menuOpenAt(L_SECTION, menuSel, 1);  // first real row, "< Back" stays one turn away
      return;
    case L_UPDATE:  // press: install (after a confirm page) when there is something new, else check again
      if (updInstallable()) menuLevel = L_CONFIRM;
      else handleUpdateCommand("check");
      return;
    case L_CONFIRM:
      handleUpdateCommand("install");
      menuLevel = L_UPDATE;
      return;
    case L_ABOUT: menuLevel = L_SECTION; return;
  }
  const MenuItem &m = curItem(menuSel);
  if (m.type != M_SUB && m.type != M_BACK) menuMarkUsed(m);  // its orange "new" dot goes (whatsnew.ino)
  switch (m.type) {
    case M_BACK: menuBack(); break;
    case M_SUB:
      menuSubFrom = menuSel;
      menuSub = m.param;
      menuSel = 1;  // first real row, "< Back" stays one turn away
      break;
    case M_ACTION: runMenuAction(m.param); break;
    case M_TOGGLE: changeParam(m.param, params[m.param] > 0.5f ? 0 : 1); break;
    case M_NEWSND:
      if (!menuEdit) {  // start at the instrument playing now
        menuNewWave = constrain((int)params[P_WAVE], 0, WAVE_COUNT - 1);
        menuEdit = true;
      } else {  // confirm: a clean sound with the chosen instrument
        menuEdit = false;
        soundInit(menuNewWave);
        batchBegin();
        sendAllParams();
        presetList();
        batchEnd();
        markDirty();
        menuToast("New sound");
      }
      break;
    case M_SAVE:
      if (!menuEdit) {  // start at the loaded preset, else at the first empty slot
        menuPresetSlot = currentPreset;
        for (int s = 0; menuPresetSlot < 0 && s < PRESET_SLOTS; s++)
          if (!menuPresets[s][0]) menuPresetSlot = s;
        if (menuPresetSlot < 0) menuPresetSlot = 0;
        menuSaveArm = -1;
        menuEdit = true;
      } else if (menuPresets[menuPresetSlot][0] && menuPresetSlot != currentPreset && menuSaveArm != menuPresetSlot) {
        menuSaveArm = menuPresetSlot;  // another sound is stored there: ask once
        menuToast("Press again to replace");
      } else {
        menuEdit = false;
        menuSaveArm = -1;
        int slot = menuPresetSlot;
        batchBegin();
        presetSave(slot, presetName);
        loadMenuPresets();
        presetList();
        batchEnd();
        char t[32];
        snprintf(t, sizeof(t), "Saved to %d", slot + 1);
        menuToast(t);
      }
      break;
    case M_PRESET:
      if (!menuEdit) {
        menuPresetSlot = currentPreset >= 0 ? currentPreset : 0;
        menuEdit = true;
      } else {  // confirm: load the chosen slot
        menuEdit = false;
        batchBegin();
        if (presetLoad(menuPresetSlot)) {
          sendAllParams();
          presetList();
          menuToast("Preset loaded");
        }
        batchEnd();
        markDirty();
      }
      break;
    default: menuEdit = !menuEdit;
  }
}

// "< Back" and hold: out of a submenu to its row in the section, from a section to the root
void menuBack() {
  uiTick(3);
  menuEdit = false;
  if (menuSub >= 0) {
    menuSub = -1;
    menuSel = menuSubFrom;
  } else menuOpenAt(L_ROOT, menuSection, menuSection);
}

void presetBrowseToggle() {
  presetBrowse = !presetBrowse;
  if (presetBrowse) loadMenuPresets();
}

void menuLongPress() {
  if (standbyOn) { standbyWake("menu knob"); return; }
  if (pedalView) {  // back to the play view (opened by a hold) or to Effects (opened from the menu)
    pedalView = false;
    if (!pedalFromPlay) menuOpenAt(L_SECTION, menuSection, 1);
    pedalFromPlay = false;
    return;
  }
  if (whatsNewOpen) { whatsNewClose(); return; }
  if (padViewOpen) { padViewOpen = false; return; }
  if (jamSetupOn() && !menuOpen) { jamSetupHold(); return; }
  menuLastInput = millis();
  if (gameId) {
    gameStop();
    return;
  }
  if (webCompanionOn()) {
    webCompanionHold();
    return;
  }
  if (tutActive()) {  // hold: leave the tour
    tutorialStop();
    return;
  }
  if (qrPage >= 0) qrPage = -1;
  else if (presetBrowse) presetBrowse = false;  // hold again: close the browser
  else if (!menuOpen) {  // play view: the action of "Menu knob hold" (mhold, default the pedal board; 2026-11-15)
    emitf("INPUT menu knob held: %s", ACTION_NAMES[constrain((int)params[P_MHOLD], 0, 27)]);
    runButtonAction((int)params[P_MHOLD], millis());
  }
  else if (menuEdit) menuEdit = false;
  else if (menuLevel == L_CONFIRM) menuLevel = L_UPDATE;
  else if (menuLevel == L_UPDATE || menuLevel == L_ABOUT) menuLevel = L_SECTION;
  else if (menuLevel == L_SECTION) menuBack();
  else menuOpen = false;
}

void menuTurn(int dir) {
  if (standbyOn) { standbyTurn(dir, "menu knob"); return; }
  if (pedalView) { pedalTurn(dir); return; }
  if (whatsNewOpen) { whatsNewTurn(dir); return; }
  if (padViewOpen) return;
  if (jamSetupOn() && !menuOpen) { jamSetupTurn(dir); return; }
  if (nearbyPromptOn() && !menuOpen) { nearbyDismiss(); return; }
  menuLastInput = millis();
  if (gameId) {  // games that use the knob (Do Not Touch: choose an act)
    gameTurn(dir);
    return;
  }
  if (webCompanionOn()) {  // second screen of the browser games
    webCompanionTurn(dir);
    return;
  }
  if (tutActive()) {
    tutorialTurn(dir);
    return;
  }
  if (presetBrowse) {  // next / previous preset, loaded right away
    emitf("INPUT menu knob in preset browser: %+d", dir);
    batchBegin();
    presetStep(dir);
    batchEnd();
    markDirty();
    return;
  }
  if (qrPage >= 0) {  // QR screen: next / previous code (the single cards do not turn)
    if (qrPage < QR_SOON) qrPage = (qrPage + dir + qrPageCount()) % qrPageCount();
    return;
  }
  if (!menuOpen && params[P_VOLWHEEL] > 0.5f) {  // the volume wheel sets the volume: turning opens the preset browser
    presetBrowse = true;                             // (first detent only shows it; then each detent loads the next one)
    loadMenuPresets();
    emit("INPUT menu knob opens the preset browser");
    return;
  }
  if (!menuOpen) {  // normal view: volume
    changeParam(P_VOL, constrain(params[P_VOL] + dir * 0.01f, 0.0f, 1.0f));
    volumeShownUntil = millis() + 1500;
    return;
  }
  if (menuLevel == L_UPDATE) {  // scroll the release notes
    menuScroll = max(0, menuScroll + dir);
    return;
  }
  if (menuLevel == L_CONFIRM || menuLevel == L_ABOUT) return;
  if (menuEdit) {
    // Editing: a click only for settings; a sound's own value is heard in the sound itself
    int p = curList().items[menuSel].param;
    if (p < 0 || p >= P_COUNT || isGlobalParam(p)) uiTick(1);
    menuTurnValue(menuSel, dir);
  } else {
    int was = menuSel;
    menuSel = constrain(menuSel + dir, 0, menuCount() - 1);
    uiTick(menuSel == was ? 4 : 1);  // at the end of the list: a dull bump
  }
}

// Menu click sounds (uisnd / uivol): the audio task plays a short blip (audio.ino)
void uiTick(int kind) {
  if (params[P_UISND] > 0.5f && params[P_UIVOL] > 0.001f) uiTickReq = kind;
}

// loop(): back to the play view after 30 s without input (not on the update pages)
void menuIdleTick() {
  if (menuOpen && !menuEdit && menuLevel <= L_SECTION && millis() - menuLastInput > 30000) menuOpen = false;
  if (presetBrowse && millis() - menuLastInput > 5000) presetBrowse = false;
}

// ---- preset browsing from the play view: hold the knob, then turn = next / previous preset (loaded at once),
// press or 5 s without turning = done. For display.ino: the used slot `offset` steps away from the current one.
int presetBrowseSlot(int offset) {  // in browsing order (by category, presets.ino)
  if (!offset) return currentPreset;
  return presetOrderNeighbour(currentPreset, offset);
}
const char *menuPresetName(int slot) {
  return slot >= 0 && slot < PRESET_SLOTS ? menuPresets[slot] : "";
}
int menuPresetIcon(int slot) {
  return slot >= 0 && slot < PRESET_SLOTS ? menuPresetIcons[slot] : -1;
}
int presetUsedCount() {
  int n = 0;
  for (int s = 0; s < PRESET_SLOTS; s++) n += menuPresets[s][0] ? 1 : 0;
  return n;
}

void encoderSetup() {
  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);
  pcnt_unit_config_t unitCfg = {};
  unitCfg.low_limit = -10000;
  unitCfg.high_limit = 10000;
  if (pcnt_new_unit(&unitCfg, &encUnit) != ESP_OK) {
    Serial.println("Encoder: PCNT FAILED");
    return;
  }
  pcnt_glitch_filter_config_t filter = {};
  filter.max_glitch_ns = 1000;
  pcnt_unit_set_glitch_filter(encUnit, &filter);
  pcnt_chan_config_t a = {}, b = {};
  a.edge_gpio_num = ENC_CLK;
  a.level_gpio_num = ENC_DT;
  b.edge_gpio_num = ENC_DT;
  b.level_gpio_num = ENC_CLK;
  pcnt_channel_handle_t chA, chB;
  pcnt_new_channel(encUnit, &a, &chA);
  pcnt_new_channel(encUnit, &b, &chB);
  pcnt_channel_set_edge_action(chA, PCNT_CHANNEL_EDGE_ACTION_DECREASE, PCNT_CHANNEL_EDGE_ACTION_INCREASE);
  pcnt_channel_set_level_action(chA, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE);
  pcnt_channel_set_edge_action(chB, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_DECREASE);
  pcnt_channel_set_level_action(chB, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE);
  pcnt_unit_enable(encUnit);
  pcnt_unit_clear_count(encUnit);
  pcnt_unit_start(encUnit);
}

int encoderCount() {
  int c = 0;
  if (encUnit) pcnt_unit_get_count(encUnit, &c);
  return c;
}

// Called from loop() every ~5 ms
void encoderTick() {
  static int used = 0;  // counts already turned into detents
  int c = encoderCount();
  int detents = (c - used) / 4;
  if (detents) {
    used += detents * 4;
    int dir = detents > 0 ? 1 : -1;
    for (int i = 0; i < abs(detents); i++) menuTurn(dir);
  }
  if (abs(c) > 8000) {  // stay far from the counter limits
    pcnt_unit_clear_count(encUnit);
    used -= c;
  }

  // Push button: short = press, long (0.6 s) = back
  static bool down = false, longFired = false;
  static uint32_t changed = 0, pressedAt = 0;
  uint32_t now = millis();
  bool pressed = digitalRead(ENC_SW) == LOW;
  if (pressed != down && now - changed > 30) {
    changed = now;
    down = pressed;
    if (pressed) {
      pressedAt = now;
      longFired = false;
    } else if (!longFired) {
      menuPress();
    }
  }
  if (down && !longFired && now - pressedAt > 600) {
    longFired = true;
    menuLongPress();
  }
}

// Diagnostics: "enc" = pin levels and raw count
void encoderStatus() {
  emitf("ENC clk %d dt %d sw %d count %d menu %d sel %d edit %d", digitalRead(ENC_CLK),
        digitalRead(ENC_DT), digitalRead(ENC_SW), encoderCount(), (int)menuOpen, (int)menuSel,
        (int)menuEdit);
}
