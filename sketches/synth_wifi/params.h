// Parameters: ids and the table of keys, defaults and ranges. New parameters only ever go at the END of
// ParamId and PARAM_DEFS (stored settings and presets are arrays in this order). Setup parameters that presets
// leave alone are listed in isGlobalParam() (presets.ino). ui/lab/pdef.js is generated from this table
// (tools/gen_pdef.py).
#pragma once
#include <stdint.h>

enum ParamId {
  P_VOL, P_WAVE, P_FADE, P_NEAR, P_FAR, P_LO, P_OCT, P_SCALE, P_INV, P_GLIDE,
  P_VIBR, P_VIBD, P_DRIVE, P_CUT, P_RES, P_DTIME, P_DFB, P_DMIX, P_LED,
  // Appended later; new params must go at the end so saved settings stay valid
  P_DMODE, P_SUB2, P_SUB1, P_UP1, P_RMIX, P_RSIZE, P_RDAMP,
  P_DECAY, P_ARP, P_CHORD, P_BPM, P_ARPDIV, P_ARPOCT, P_GATE,
  P_HUE, P_HUEBRI, P_HUEDIM, P_HUECOL, P_HUEMODE, P_HUEFIX, P_HOLD,
  P_MIDI, P_MIDICH, P_MIDINOTES, P_MIDICC, P_MIDIBEND, P_LOCAL,
  P_S2ON, P_S2TGT, P_S2MIN, P_S2MAX, P_S2NEAR, P_S2FAR, P_S2INV, P_S2REST, P_S2CC,
  P_WELCOME,
  P_FXDRIVE, P_FXOCT, P_FXVIB, P_FXFILT, P_FXECHO, P_FXREV,
  P_S2TGT2, P_S2MIN2, P_S2MAX2, P_S2TGT3, P_S2MIN3, P_S2MAX3,
  P_ATT, P_DEC, P_SUS, P_REL, P_FENV, P_DTYPE, P_DWOW,
  P_FXCHOR, P_CHMIX, P_CHRATE, P_CHDEPTH, P_FXTREM, P_TRRATE, P_TRDEPTH, P_TRSYNC,
  P_FXPHAS, P_PHRATE, P_PHDEPTH, P_PHFB, P_FXWAH, P_WAHSENS, P_WAHRES,
  P_FXCRUSH, P_CRBITS, P_CRRATE, P_SHIMMER,
  P_MET, P_MBEATS, P_MDIV, P_METVOL, P_MACCENT, P_MSOUND,
  P_RPAT, P_RLEN, P_RSYNC,
  P_S2FADE, P_DIVE, P_DIVETIME,
  P_BTN1S, P_BTN1L, P_BTN2S, P_BTN2L, P_BTN3S, P_BTN3L, P_MUTE,
  P_OSC, P_OSCPORT,
  P_WTBANK, P_WTPOS,
  P_DB1, P_DB2, P_DB3, P_DB4, P_DB5, P_DB6, P_DB7, P_DB8, P_DB9, P_PERC, P_PERCFAST, P_KCLICK,
  P_FXLESLIE, P_LSPEED, P_LDEPTH,
  P_FLFO, P_FLDEPTH, P_FLRATE, P_FLSHAPE, P_FLSYNC, P_FLDIV,
  P_MIDITRS, P_SWAPSENS, P_DISP, P_DISPBRI,
  P_S2START, P_S2START2, P_S2START3, P_MCLKOUT, P_MCLKIN, P_UPDCHK, P_UPDAUTO, P_VOLMAX, P_SENSFAST,
  P_KEY, P_HARM, P_RACC, P_RSLIDE,
  P_FXEQ, P_EQLO, P_EQMID, P_EQHI,
  P_DRUMS, P_DRMODE, P_DRKIT, P_DRSTYLE, P_DRSEC, P_DRDENS, P_DRVOL, P_DRSWING, P_DRTONE, P_DRFILL, P_DRSTUT,
  P_DRQUANT, P_DRLEFT, P_THEME,
  P_UNI, P_PW, P_NOISE, P_FTYPE, P_KTRACK, P_FESEP, P_FATT, P_FDEC, P_FSUS, P_TUNE, P_TRANSP,
  P_S2CURVE, P_S2CURVE2, P_S2CURVE3, P_PCURVE,
  P_DPONG, P_WIDTH, P_LOOPLEN, P_LOOPVOL, P_TUTSTART,
  P_MA3, P_MA3PORT, P_MA3PAGE, P_MA3FL, P_MA3FR, P_MA3KEY, P_MA3INT, P_PICON,
  P_THBRI, P_THWAVE, P_FXFORM, P_FVOWEL, P_FMIX, P_VIS, P_MSCOPE,
  P_K1TGT, P_K2TGT, P_K3TGT, P_K4TGT, P_K1BTN, P_K2BTN, P_K3BTN, P_K4BTN, P_DISP28,
  P_RINGS, P_RINGMODE, P_RINGBRI, P_RINGHUE, P_RINGROT, P_VOLWHEEL,
  P_KPAGE, P_CRISE, P_CFALL, P_CHOLD, P_CAMT, P_CTGT,
  P_PLMODEL, P_PLHARM, P_PLTIMB, P_PLMORPH, P_PLDECAY, P_RTYPE, P_ALLES1, P_PORTAL, P_A1SOUND, P_A1IDLE, P_SCMODE, P_RINGIDLE, P_BATT, P_I2S16, P_I2S2, P_SPKON, P_SPKVOL, P_LINEON, P_LINEVOL, P_MUXCH2, P_MINMM, P_MUXCH1, P_SENSPWR, P_INSTCL, P_FVOICE, P_JAM,
  P_JSAW, P_JPULSE, P_JSUB, P_JPWM, P_JLRATE, P_JHPF, P_CHTYPE, P_KRPATCH, P_PCAT, P_CHORDAMT, P_DUO, P_DUOWAVE, P_DUOOCT, P_DUOVOL, P_DUOREL, P_TENSION, P_SHRATE, P_PDRUMS, P_PDRSTYLE, P_PDRKIT, P_DRVERB, P_DRHUMAN, P_DRPUMP, P_DRPK, P_DRPS, P_DRPC, P_DRPH, P_DRPO, P_DRPP, P_DRPT, P_UISND, P_UIVOL, P_FXAMP, P_AMPGAIN, P_AMPTONE, P_AMPMODE, P_STANDBY, P_NEARBY, P_LANG, P_PERSONA, P_SENSRANGE, P_FXRING, P_RMFREQ, P_RMMIX, P_FXWHAM, P_WHSHIFT, P_WHPOS, P_WHMIX, P_FXFRZ, P_FZLVL, P_RINGHUE2, P_WIFION, P_MHOLD, P_MIDIIN, P_MIDIINCH, P_BENDRNG, P_USBHOST, P_GTEMPO, P_GKEY, P_HELP, P_AUTOJAM, P_AJBARS, P_JROLE, P_JGUIDE, P_PKEEP, P_SWDEP, P_SWRATE, P_SWSHAPE, P_SWSYNC, P_SWDIV, P_SWSNAP, P_BKON, P_BKPROG, P_BKBARS, P_BKCHORD, P_BKBASS, P_BKVOL, P_BKFOLLOW, P_COUNT
};

struct ParamDef {
  const char *key;
  float def, min, max;
};

const ParamDef PARAM_DEFS[P_COUNT] = {
  {"vol",   0.25f, 0.0f,   1.0f},    // output volume
  {"wave",  0,     0,      WAVE_COUNT - 1},  // WAVE_COUNT (synth_wifi.ino): a fixed number here once clamped JUNO to Xylophone      // synth: 0 sine, 1 triangle, 2 saw, 3 square, 4 organ, 20 wavetable,
                                     // 21 drawbar organ
                                     // instruments: 5 guitar, 6 bell, 7 e-piano, 8 marimba, 9 bass, 24 xylophone
                                     // STK models (stk.ino): 10 flute, 11 clarinet, 12 sax,
                                     // 13 violin, 14 sitar, 15 mandolin, 16 rhodes, 17 hammond,
                                     // 18 choir, 19 moog
  {"fade",  30,    5,      1000},    // attack/release in ms
  {"near",  30,    20,     300},     // mm, one end of the playing range (30 = the sensor's own minimum)
  {"far",   400,   100,    1200},    // mm, other end; beyond = silence
  {"lo",    45,    24,     107},     // lowest note (MIDI, 45 = A2), set on the UI keyboard
  {"oct",   4,     0.25f,  8},       // range in octaves, fractional = semitone ranges
  {"scale", 0,     0,      5},       // 0 off, 1 chromatic, 2 major, 3 minor, 4 pent. minor, 5 pent. major
  {"inv",   0,     0,      1},       // 0: near = high, 1: near = low
  {"glide", 20,    0,      500},     // pitch glide in ms
  {"vibr",  5,     0.1f,   12},      // vibrato rate Hz
  {"vibd",  0,     0,      1},       // vibrato depth in semitones
  {"drive", 0,     0,      1},       // distortion amount
  {"cut",   12000, 100,    12000},   // lowpass cutoff Hz
  {"res",   0,     0,      0.95f},   // filter resonance
  {"dtime", 300,   20,     1000},    // echo time ms
  {"dfb",   0.35f, 0,      0.9f},    // echo feedback
  {"dmix",  0,     0,      1},       // echo level
  {"led",   40,    0,      255},     // LED brightness
  {"dmode", 0,     0,      2},       // distortion type: 0 overdrive, 1 distortion, 2 fuzz
  {"sub2",  0,     0,      1},       // octaver: level 2 octaves down
  {"sub1",  0,     0,      1},       // octaver: level 1 octave down
  {"up1",   0,     0,      1},       // octaver: level 1 octave up
  {"rmix",  0,     0,      1},       // reverb level
  {"rsize", 0.7f,  0,      1},       // reverb room size
  {"rdamp", 0.4f,  0,      1},       // reverb damping (higher = darker)
  {"decay", 1.5f,  0.1f,   6},       // instruments: ring time in s
  {"arp",   0,     0,      5},       // 0 off, 1 up, 2 down, 3 up-down, 4 random, 5 repeat (hand note)
  {"chord", 0,     0,      11},      // 0 maj, 1 min, 2 maj7, 3 min7, 4 dom7, 5 sus4, 6 power, 7 octave, 8 dim, 9 dim7, 10 aug, 11 m2 cluster
  {"bpm",   120,   40,     240},     // arpeggiator tempo
  {"arpdiv", 1,    0,      8},       // note value, see STEPS_PER_QUARTER
  {"arpoct", 1,    1,      3},       // arpeggio range in octaves
  {"gate",  0.5f,  0.1f,   1},       // synth waves: note length as fraction of a step
  {"hue",   0,     0,      1},       // Philips Hue lights follow the music (see hue.ino)
  {"huebri", 0.8f, 0,      1},       // Hue brightness while playing
  {"huedim", 0.1f, 0,      1},       // Hue brightness without a hand (0 = off)
  {"huecol", 0,    0,      1},       // note -> color: 0 chromatic, 1 circle of fifths
  {"huemode", 0,   0,      4},       // distance controls: 0 note color, 1 color, 2 brightness, 3 both, 4 SL color + SR brightness
  {"huefix", 0.08f, 0,     1},       // fixed color (0..1 color wheel) for brightness mode
  {"hold",  0,     0,      1},       // freeze the last note (never restored from flash)
  {"midi",  1,     0,      1},       // USB-MIDI out on/off (see midi.ino)
  {"midich", 1,    1,      16},      // MIDI channel
  {"midinotes", 1, 0,      1},       // send notes
  {"midicc", 1,    0,      127},     // CC number for hand distance, 0 = off (1 = mod wheel)
  {"midibend", 1,  0,      1},       // pitch bend in continuous scale mode
  {"local", 1,     0,      1},       // internal sound on/off (off = MIDI only)
  {"s2on",  1,     0,      1},       // sensor 2 modulation on/off (see mod.ino)
  {"s2tgt", 0,     0,      MOD_TARGET_LAST},      // sensor 2 target, index into MOD_TARGETS (0 = none)
  {"s2min", 0,     0,      1},       // target value at the "min" end (fraction of its range)
  {"s2max", 1,     0,      1},       // target value at the "max" end
  {"s2near", 30,   20,     300},     // sensor 2 playing range, mm
  {"s2far", 400,   100,    1200},
  {"s2inv", 0,     0,      1},       // 0: near = max, 1: near = min
  {"s2rest", 1,    0,      1},       // hand gone: 0 keep last value, 1 back to base value
  {"s2cc",  0,     0,      127},     // MIDI CC for sensor 2, 0 = off
  {"welcome", 1,   0,      3},       // sound when the board starts: 0 none, 1 chime, 2 hero fanfare (own riff), 3 own melody
                                     // (startmel.ino, stored on the device only)
  // Pedal on/off (bypass) switches; the pedal's settings are kept while it is off
  {"fxdrive", 0,   0,      1},
  {"fxoct", 0,     0,      1},
  {"fxvib", 0,     0,      1},
  {"fxfilt", 0,    0,      1},
  {"fxecho", 0,    0,      1},
  {"fxrev", 0,     0,      1},
  // Sensor 2 modulation slots 2 and 3 (slot 1 = s2tgt/s2min/s2max)
  {"s2tgt2", 0,    0,      MOD_TARGET_LAST},
  {"s2min2", 0,    0,      1},
  {"s2max2", 1,    0,      1},
  {"s2tgt3", 0,    0,      MOD_TARGET_LAST},
  {"s2min3", 0,    0,      1},
  {"s2max3", 1,    0,      1},
  // ADSR for the synth waves ("fade" above is the old single attack/release, kept for
  // old presets: they are migrated to att/rel when loaded)
  {"att",   10,    1,      3000},    // attack ms
  {"dec",   300,   1,      5000},    // decay ms
  {"sus",   1,     0,      1},       // sustain level
  {"rel",   60,    5,      5000},    // release ms
  {"fenv",  0,     0,      1},       // envelope opens the filter by up to 5 octaves
  {"dtype", 0,     0,      1},       // echo: 0 digital, 1 tape (wow/flutter, darker, saturated)
  {"dwow",  0.4f,  0,      1},       // tape wow & flutter amount
  {"fxchor", 0,    0,      1},       // chorus pedal
  {"chmix", 0.5f,  0,      1},
  {"chrate", 0.8f, 0.05f,  5},       // Hz
  {"chdepth", 0.5f, 0,     1},
  {"fxtrem", 0,    0,      1},       // tremolo pedal
  {"trrate", 5,    0.5f,   15},      // Hz (free running)
  {"trdepth", 0.6f, 0,     1},
  {"trsync", 0,    0,      1},       // 1: eighth notes at the tempo (bpm)
  {"fxphas", 0,    0,      1},       // phaser pedal
  {"phrate", 0.4f, 0.05f,  5},       // Hz
  {"phdepth", 0.7f, 0,     1},
  {"phfb",  0.5f,  0,      0.9f},
  {"fxwah", 0,     0,      1},       // auto-wah pedal
  {"wahsens", 0.6f, 0,     1},
  {"wahres", 0.7f, 0,      0.95f},
  {"fxcrush", 0,   0,      1},       // bitcrusher pedal
  {"crbits", 6,    2,      16},
  {"crrate", 4,    1,      32},      // keep every n-th sample
  {"shimmer", 0,   0,      1},       // reverb: octave-up feedback (max loop gain 0.15)
  {"met",   0,     0,      1},       // metronome on/off
  {"mbeats", 4,    1,      12},      // beats per bar
  {"mdiv",  0,     0,      1},       // beat unit: 0 quarter (x/4), 1 eighth (x/8)
  {"metvol", 0.5f, 0,      1},
  {"maccent", 1,   0,      1},       // accent on the first beat
  {"msound", 0,    0,      2},       // 0 click, 1 wood block, 2 beep
  // Rhythm pattern for arpeggiator and repeat: bit i = step i plays (1) or rests (0)
  {"rpat",  65535, 0,      65535},
  {"rlen",  1,     1,      16},      // pattern length in steps (1 = every step plays)
  {"rsync", 0,     0,      1},       // 0: start when the hand comes, 1: on the beat grid
  {"s2fade", 300,  0,      3000},    // sensor 2 hand gone: ms to glide back to the base values
  {"dive",  0,     0,      1},       // sensor 1 hand gone: pitch dives to the lowest note, then stops
  {"divetime", 800, 50,    5000},    // dive duration ms
  // Push buttons on GPIO 15/16/18 (buttons.ino): action for short / long press, see BTN_*
  {"btn1s", 1,     0,      27},      // hold
  {"btn1l", 5,     0,      27},      // previous preset
  {"btn2s", 2,     0,      27},      // tap tempo
  {"btn2l", 9,     0,      27},      // metronome on/off
  {"btn3s", 3,     0,      27},      // mute
  {"btn3l", 4,     0,      27},      // next preset
  {"mute",  0,     0,      1},       // internal sound off, MIDI keeps going (never restored)
  {"osc",   0,     0,      1},       // OSC out over WiFi (osc.ino), target IP via "osc ip"
  {"oscport", 7000, 1,     65535},   // Resolume's default OSC input port
  {"wtbank", 0,    0,      3},       // wavetable bank: 0 classic, 1 vocal, 2 harmonic, 3 sync
  {"wtpos", 0.3f,  0,      1},       // morph position across the bank's 8 frames
  // Drawbar organ (organ.h): 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1', each 0..8
  {"db1",   8,     0,      8},
  {"db2",   8,     0,      8},
  {"db3",   8,     0,      8},
  {"db4",   0,     0,      8},
  {"db5",   0,     0,      8},
  {"db6",   0,     0,      8},
  {"db7",   0,     0,      8},
  {"db8",   0,     0,      8},
  {"db9",   0,     0,      8},
  {"perc",  0,     0,      2},       // percussion: 0 off, 1 second harmonic, 2 third
  {"percfast", 1,  0,      1},       // percussion decay: 1 fast (0.2 s), 0 slow (1 s)
  {"kclick", 0.3f, 0,      1},       // key click level
  {"fxleslie", 0,  0,      1},       // Leslie pedal (fx.h)
  {"lspeed", 0,    0,      1},       // 0 slow (chorale) .. 1 fast (tremolo), glides with inertia
  {"ldepth", 0.7f, 0,      1},
  // Filter LFO: sweeps the cutoff up and down around "cut" (switches the filter on by itself)
  {"flfo",  0,     0,      1},       // on/off
  {"fldepth", 0.5f, 0,     1},       // sweep: 1 = +-3 octaves
  {"flrate", 1,    0.05f,  10},      // Hz (free running)
  {"flshape", 0,   0,      4},       // 0 sine, 1 triangle, 2 saw down, 3 square, 4 random steps
  {"flsync", 0,    0,      1},       // 1: locked to the tempo (bpm), cycle length = fldiv
  {"fldiv", 2,     0,      6},       // cycle: 0 4 bars, 1 2 bars, 2 1 bar, 3 1/2, 4 1/4, 5 1/8, 6 1/16
  {"miditrs", 1,   0,      1},       // MIDI also out of the 3.5 mm TRS jack (GPIO 17, midi.ino)
  {"swapsens", 0,  0,      1},       // 1: pitch sensor on mux channel 1, modulation on channel 0
  {"disp",  1,     0,      1},       // status display on/off (display.ino)
  {"dispbri", 0.8f, 0.05f, 1},       // display backlight
  // Mod hand zones: a slot only works from its start position on (fraction of the hand
  // range), then sweeps min..max over the rest. E.g. slot 1 at 0, slot 2 from 0.5
  {"s2start", 0,   0,      0.95f},
  {"s2start2", 0,  0,      0.95f},
  {"s2start3", 0,  0,      0.95f},
  {"mclkout", 0,   0,      1},       // send MIDI clock (24/quarter) + Start/Stop on USB and TRS (midi.ino)
  {"mclkin", 0,    0,      1},       // follow an incoming USB-MIDI clock: tempo and beat position (midi.ino)
  {"updchk", 1,    0,      1},       // look for a firmware update after joining the home WiFi (updater.ino)
  {"updauto", 0,   0,      1},       // ... and install it without asking
  {"volmax", 1,    0.05f,  1},       // volume limit: protects ears and speaker (vol, encoder, mod hand)
  {"sensfast", 0,  0,      1},       // sensors in high-speed mode: 20 instead of 33 ms per reading (less latency, a bit more noise)
  {"key",   0,     0,      12},      // root of the scale: 0 = the lowest note's pitch class, 1..12 = C..B
  {"harm",  0,     0,      3},       // chords on every note: 0 off, 1 triad, 2 seventh (from the scale), 3 fixed type (chord)
  {"racc",  0,     0,      65535},   // pattern: accented steps (louder, filter opens further), bit per step like rpat
  {"rslide", 0,    0,      65535},   // pattern: steps the note slides into (tied, no new attack); 0 = glide on every note
  // Equalizer on the output (fx::Eq3), setup: it mostly makes up for the speaker
  {"fxeq",  0,     0,      1},
  {"eqlo",  0,     -12,    12},      // dB at 180 Hz and below
  {"eqmid", 0,     -12,    12},      // dB around 1 kHz
  {"eqhi",  0,     -12,    12},      // dB at 4.5 kHz and above
  // Drums (drums.h, drums.ino), setup: they keep running when the sound preset changes
  {"drums", 0,     0,      1},       // on/off
  {"drmode", 0,    0,      3},       // 0 loop (hands play the theremin on top), solo: 1 sections, 2 air drums, 3 layers
  {"drkit", 0,     0,      4},       // 0 analog, 1 tight, 2 soft, 3 epic (taiko), 4 horror
  {"drstyle", 0,   0,      14},      // drums::STYLES, 10 = Custom (drpk …), 11 Cumbia, 12 Jazz, 13 Blues, 14 Punk
  {"drsec", 1,     0,      3},       // 0 intro, 1 verse, 2 chorus, 3 ending (changes on the bar line)
  {"drdens", 0.7f, 0,      1},       // density: tracks join one by one (kick, snare, hats, open hat/perc, extras)
  {"drvol", 0.6f,  0,      1},
  {"drswing", 0,   0,      1},       // off-beat 16ths late, 1 = triplet feel
  {"drtone", 1,    0,      1},       // lowpass on the drums, 1 = open
  {"drfill", 0,    0,      1},       // while 1: fill (roll) instead of the groove
  {"drstut", 0,    0,      1},       // while 1: the current eighth note repeats
  {"drquant", 1,   0,      1},       // air drums / pads: hits snap to the next 16th
  {"drleft", 0,    0,      7},       // mod hand while the drums are on (mod.ino drumLeft): 0 auto (sections: density, air drums:
                                     // tone, layers: fill, loop: the preset's targets), 1 preset targets, 2 density, 3 swing, 4 tone,
                                     // 5 fill, 6 stutter, 7 density + fill at the top
  {"theme", 0,     0,      1},       // look of the display and the apps: 0 dark (black), 1 light
  // Synth voice (waves 0-4 and wavetable)
  {"uni",   0,     0,      1},       // unison: two more oscillators detuned by up to +-40 cents (0 = off)
  {"pw",    0.5f,  0.05f,  0.95f},   // pulse width of the square wave (S2 target 22)
  {"noise", 0,     0,      1},       // white noise instead of the oscillator: 0 none .. 1 noise only (S2 target 23)
  {"ftype", 0,     0,      2},       // filter: 0 lowpass, 1 bandpass, 2 highpass
  {"ktrack", 0,    0,      1},       // filter follows the pitch: 1 = cutoff moves one octave per octave (around C4)
  {"fesep", 0,     0,      1},       // filter envelope: 0 the volume envelope, 1 its own (fatt/fdec/fsus, release as volume)
  {"fatt",  1,     1,      3000},
  {"fdec",  250,   1,      5000},
  {"fsus",  0,     0,      1},
  // Setup
  {"tune",  0,     -100,   100},     // fine tuning in cents (0 = A4 at 440 Hz)
  {"transp", 0,    -12,    12},      // transpose in semitones: notes, scale and key move together
  // Response curve of the hands (handCurve): 0 linear, 1 slow start (little happens at first, most at the end), 2 fast start
  {"s2curve", 0,   0,      2},       // mod hand, per target slot (part of the sound)
  {"s2curve2", 0,  0,      2},
  {"s2curve3", 0,  0,      2},
  {"pcurve", 0,    0,      2},       // pitch hand (setup): 1 = more room for the low notes, 2 = for the high notes
  {"dpong", 0,     0,      1},       // echo: 1 = ping-pong, repeats alternate left / right (echo time up to 0.5 s then)
  // Setup
  {"width", 1,     0,      1},       // stereo width of the output: 0 = mono (both channels the same)
  {"looplen", 2,   0,      3},       // looper: 1, 2, 4 or 8 bars
  {"loopvol", 0.8f, 0,     1},       // looper playback level
  {"tutstart", 0,  0,      1},       // show the tutorial once on the next start, then it switches itself off (tutorial.ino); a new device shows it once anyway
  // grandMA3 remote over OSC (ma3.ino), setup
  {"ma3",   0,     0,      1},       // on/off
  {"ma3port", 8000, 1,     65535},   // the port of the console's OSC line
  {"ma3page", 1,   0,      9999},    // executor page, 0 = the console's current page
  {"ma3fl", 201,   0,      9999},    // executor fader for the left sensor (SL), 0 = none
  {"ma3fr", 202,   0,      9999},    // executor fader for the right sensor (SR), 0 = none
  {"ma3key", 0,    0,      9999},    // executor key pressed while the pitch hand is there, 0 = none
  {"ma3int", 0,    0,      1},       // send integers 0..100 instead of floats
  {"picon", 0,     0,      19},      // icon of the sound (display): 0 = by the instrument, see SOUND_ICON_NAMES
  {"thbri", 0.35f, 0,      1},       // theremin wave: brightness (overtones), S2 target 24
  {"thwave", 0.3f, 0,      1},       // theremin wave: waveform from round to nasal (even overtones)
  {"fxform", 0,    0,      1},       // formant filter pedal ("voice")
  {"fvowel", 0,    0,      1},       // vowel: 0 a, .25 e, .5 i, .75 o, 1 u (S2 target 25)
  {"fmix",  0.8f,  0,      1},       // formant filter mix
  {"vis",   2,     0,      4},       // play view background (visual.ino): 0 off, 1 wave, 2 particles, 3 spectrum, 4 stereo
  {"mscope", 1,    0,      1},       // wave picture in the display menu (Sound, Effects)
  // Four soft knobs under the display (knobs.ino), setup: turn = target (index into MOD_TARGETS, like s2tgt),
  // press = button action (ButtonAction, like btn1s)
  {"k1tgt", 2,     0,      MOD_TARGET_LAST},      // drive      (one effect per knob: turn = amount, press = on/off)
  {"k2tgt", 3,     0,      MOD_TARGET_LAST},      // cutoff
  {"k3tgt", 6,     0,      MOD_TARGET_LAST},      // echo mix
  {"k4tgt", 5,     0,      MOD_TARGET_LAST},      // reverb mix
  {"k1btn", 11,    0,      27},      // drive pedal on/off
  {"k2btn", 24,    0,      27},      // filter on/off
  {"k3btn", 12,    0,      27},      // echo pedal on/off
  {"k4btn", 13,    0,      27},      // reverb pedal on/off
  {"disp28", 1,    1,      1},       // unused since 2026-11-24 (only the 2.8" ILI9341 exists); kept: the order of the saved settings
  // LED rings around the sensors (lights.ino) and the volume thumbwheel, setup
  {"rings", 1,     0,      1},       // LED rings on/off
  {"ringmode", 0,  0,      7},       // 0 Hands, 1 Glow, 2 Rainbow, 3 Orbit, 4 Beat, 5 Level, 6 Lamp, 7 Drums (LIGHT_MODE_NAMES)
  {"ringbri", 0.5f, 0.05f, 1},       // brightness (the firmware also limits the current)
  {"ringhue", 0.05f, 0,    1},       // colour of the pitch ring: its glow and Glow / Orbit / Beat / Lamp (hue 0..1, 0.05 = logo orange)
  {"ringrot", 0,   0,      11},      // LED that sits at the top of the ring (turns the pictures)
  {"volwheel", 0,  0,      1},       // volume thumbwheel on GPIO 7 (off: the pin is not read, nothing floats into vol)
  {"kpage", 0,     0,      5},       // knob page (knobs.ino, setup): 0 FX, 1 OSC, 2 FILTER, 3 ENVELOPE, 4 LFO, 5 CYCLE
  // Cycling envelope (audio.ino), sound: rise -> hold -> fall, over and over, restarts with each new note
  {"crise", 300,   1,      5000},    // rise time, ms
  {"cfall", 600,   1,      5000},    // fall time, ms
  {"chold", 0,     0,      5000},    // time at the top, ms
  {"camt",  0,     0,      1},       // amount, 0 = off
  {"ctgt",  0,     0,      2},       // target: 0 cutoff (up to 4 octaves), 1 pitch (up to 1 octave), 2 volume (pulses)
  // Plaits (wave 23, plaits.ino): Mutable Instruments' 24 engines, sound parameters
  {"plmodel", 8,   0,      23},      // engine (PLAITS_NAMES), 8 = virtual analog
  {"plharm", 0.5f, 0,      1},       // harmonics
  {"pltimb", 0.5f, 0,      1},       // timbre
  {"plmorph", 0.5f, 0,     1},       // morph
  {"pldecay", 0.5f, 0,     1},       // decay of the struck engines (DX7, string, modal, drums)
  {"rtype", 0,     0,      1},       // reverb: 0 classic (combs), 1 plate (Mutable Rings, plate.ino), sound parameter
  // Alles1 party mode (alles1.ino), setup: everything of the party lives behind this switch
  {"alles1", 0,    0,      1},       // 1 = Alles1 mode: own menu, portals, sounds, games, attract screen
  {"portal", 0,    0,      5},       // the portal / dimension (PORTALS in alles1.h)
  {"a1sound", 0,   0,      3},       // sound of the portal (0..3)
  {"a1idle", 1,    0,      1},       // attract screen + the portal's sound back when nobody played for 45 s
  {"scmode", 0,    0,      1},       // Portal Scanner: 0 classic (green / red), 1 boarding (pair: First Class + Economy)
  {"ringidle", 1,  0,      1},       // LED rings: steady glow without hands (0 = dark until a hand comes), setup
  {"batt", 1,      0,      1},       // battery gauge (divider 2 x 100k from B+ to GPIO 1, battery.ino), setup
  {"i2s16", 0,     0,      1},       // I2S frames: 0 = 32 bit (BCLK 64 fs), 1 = 16 bit (BCLK 32 fs, as before v1.11.0); after a restart
  {"i2s2", 0,      0,      1},       // speaker amp on its own I2S output (GPIO 41 BCLK, 42 LRC, 2 DIN), line-out stays on 4/5/6; after a restart
  // Speaker and headphones / line-out each on and off with their own level (audio.ino, setup). Separate only while
  // the speaker has its own output (i2s2); with one shared output the line settings act on both.
  {"spkon", 1,     0,      1},       // speaker amp (MAX98357A) on
  {"spkvol", 1,    0,      1},       // speaker level, after the main volume
  {"lineon", 1,    0,      1},       // headphones / line-out (PCM5102A) on
  {"linevol", 1,   0,      1},       // headphones / line-out level, after the main volume
  {"muxch2", 1,    0,      7},       // mux channel of the second sensor line (normally 1), another one if channel 1 is broken
  {"minmm", 30,    30,     300},     // mm, both sensors ignore anything closer (a cover window or the hole's edge reads as a hand)
  {"muxch1", 0,    0,      7},       // mux channel of the first sensor line (normally 0)
  {"senspwr", 0,   0,      1},       // main board V2.4: GPIO 48 switches the sensors' supply (not the DevKit LED); hung sensors get a power cycle
  {"instcl", 0,    0,      1},       // choosing an instrument: 0 keeps the rest of the sound, 1 starts clean (like "New sound"), setup
  {"fvoice", 0,    0,      1},       // vowel filter voice: 0 alto (a e i o u), 1 bass (u o a e i, dark to bright), sound parameter
  {"jam",   0,     0,      2},       // play together over WiFi (jam.ino): 0 off, 1 lead (sends tempo, beat, key), 2 join (follows), setup
  {"jsaw",  1,     0,      1},       // JUNO voice (wave 25): saw on
  {"jpulse", 0,    0,      1},       // JUNO: pulse on (width = pw, moved by jpwm)
  {"jsub",  0.5,   0,      1},       // JUNO: square one octave down, level
  {"jpwm",  0,     0,      1},       // JUNO: pulse width modulation by its own triangle LFO, depth
  {"jlrate", 1.5,  0.1,    20},      // JUNO: LFO rate in Hz (PWM)
  {"jhpf",  1,     0,      3},       // JUNO high-pass: 0 bass boost, 1 flat, 2 240 Hz, 3 720 Hz
  {"chtype", 0,    0,      3},       // chorus: 0 normal, 1 JUNO I, 2 JUNO II, 3 JUNO I+II (bucket brigade, any sound)
  {"krpatch", 0,   0,      255},     // KR-106 (wave 26): factory patch 0-127 Juno-60 bank, 128-255 Juno-106 bank
  {"pcat",   0,    0,      11},      // sound category (CATEGORY_NAMES): 0 auto from the instrument, 1 Theremin … 10 FX & fun
  {"chordamt", 0,  0,      1},       // chord from the mod hand (target 29 "Chord"): 0 single note … 1 seventh + ninth; 0 = "Chords" setting rules
  // Duo (duo.ino, setup): the left hand plays a second voice instead of modulating
  {"duo",   0,     0,      1},       // left hand: 0 modulates (mod targets), 1 plays a second voice
  {"duowave", 2,   0,      WAVE_COUNT - 1},  // its instrument: sine, triangle, saw, square, organ, Theremin, Quena, Pan flute (others play sine)
  {"duooct", -1,   -3,     2},       // octaves against the pitch hand (same scale, key and range)
  {"duovol", 0.7,  0,      1},       // its level against the main voice
  {"duorel", 200,  10,     2000},    // ms, how long it sounds after the hand leaves
  {"tension", 1,   0,      1},       // mod target "Tension": 1 = the sound as set; lower = darker, quieter, slower, fewer drums
  {"shrate", 0.15, -1,     1},       // Shepard tone (wave 30): octaves per second it rises (negative: falls)
  // Drums that come with a sound (presets.ino presetDrumsTick): 0 leave the drums as they are, 1 drums on with this
  // style and kit (Loop mode), 2 drums off. Sound parameters; the drum settings themselves stay setup parameters.
  {"pdrums", 0,    0,      2},
  {"pdrstyle", 0,  0,      14},      // drums::STYLES, 10 = Custom, 11-14 Cumbia, Jazz, Blues, Punk
  {"pdrkit", 0,    0,      4},       // DRUM_KITS
  {"drverb", 0.3,  0,      1},       // drums into the reverb (snare, clap, hats, toms; not the kick), setup
  {"drhuman", 0.3, 0,      1},       // drums: every hit a little louder or softer (up to +-30 %), setup
  {"drpump", 0,    0,      1},       // sidechain pump: the sound ducks on every kick and swells back (~220 ms), setup
  // Drum style "Custom" (drstyle 10): one 16-step pattern per drum, bit n = step n (app grid, "drum copy"), setup
  {"drpk",  0,     0,      65535},   // kick
  {"drps",  0,     0,      65535},   // snare
  {"drpc",  0,     0,      65535},   // clap
  {"drph",  0,     0,      65535},   // hat
  {"drpo",  0,     0,      65535},   // open hat
  {"drpp",  0,     0,      65535},   // perc
  {"drpt",  0,     0,      65535},   // tom
  {"uisnd", 1,     0,      1},       // click sounds when turning / pressing in the menu (no vibration motor), setup
  {"uivol", 0.4,   0,      1},       // their level, setup
  // Amp pedal (#20, sound parameters): tube-like gain stage(s) + speaker cabinet, after the drive pedal
  {"fxamp", 0,     0,      1},
  {"ampgain", 0.5, 0,      1},       // pre-gain (crunch: x2..x22, high gain: up to x60 into a second stage)
  {"amptone", 0.5, 0,      1},       // cabinet: dark (2 kHz) .. bright (6.5 kHz)
  {"ampmode", 0,   0,      1},       // 0 crunch (one stage), 1 high gain (two stages)
  {"standby", 10,  0,      60},      // minutes without hand/sound/input until the Turemin sleeps (0 = never), setup
  {"nearby", 1,    0,      1},       // look for other Turemins (WiFi names, hello over UDP) and offer a jam, setup
  {"lang",  0,     0,      2},
  {"persona", 0,   0,      2},       // the Turemin's comments: 0 off, 1 mild, 2 on (persona.ino), setup       // language of the tutorial and its personality: 0 English, 1 Deutsch, 2 Español, setup
  {"sensrange", 1, 0,      2},       // sensor sensitivity: 0 low (steadier, shorter reach), 1 mid, 2 high (long-range mode), setup
  // Ring modulator, Whammy, Freeze (2026-11-15): sound parameters except fxfrz (a live switch, never loaded, setup)
  {"fxring", 0,    0,      1},       // ring modulator pedal
  {"rmfreq", 220,  20,     2000},    // its carrier, Hz (knobs and the mod hand: exponential)
  {"rmmix", 1,     0,      1},       // 0 dry .. 1 only the ring-modulated sound
  {"fxwham", 0,    0,      1},       // Whammy: pitch shift by delay taps (fx::PitchShift)
  {"whshift", 12,  -24,    24},      // semitones at the "toe" (whpos 1)
  {"whpos", 1,     0,      1},       // the expression pedal: 0 = no shift .. 1 = whshift (mod hand target "Whammy")
  {"whmix", 1,     0,      1},       // 1 = only the shifted sound (classic), 0.5 = harmony with the dry one
  {"fxfrz", 0,     0,      1},       // Freeze: on = the last moment of sound hangs as a drone (fx::Freeze), setup
  {"fzlvl", 0.8,   0,      1},       // its level
  {"ringhue2", 0.05f, 0,   1},       // colour of the mod-hand ring (ringhue = the pitch ring), setup (2026-11-15)
  {"wifi",  1,     0,      1},       // WiFi radio: 0 = off (own WiFi and home network, no app/OTA/jam), stays off after a restart, setup
  {"mhold", 26,    0,      27},
  // MIDI in (2026-11-15, #70): a keyboard plays the Turemin (midi.ino), setup
  {"midiin", 1,    0,      1},       // notes / bend / mod wheel / sustain from USB-MIDI; pads on channel 10 = drums
  {"midiinch", 0,  0,      16},      // channel of the keys: 0 = all (omni), 1-16
  {"bendrng", 2,   0,      24},      // pitch bend range, semitones
  {"usbhost", 0,   0,      1},       // USB-C port: 0 = a computer (USB-MIDI device), 1 = a keyboard plugs in (host, via a powered hub), restart
  // Global tempo / key (2026-11-17, #76): on = bpm (gtempo) or key + scale (gkey) belong to the device, presets and
  // instrument changes leave them alone (presets.ino isGlobalParam), setup
  {"gtempo", 1,    0,      1},
  {"gkey",  1,     0,      1},
  {"help",  1,     0,      1},       // help tips: staying 1.2 s on a menu entry shows one line about it (#75), setup
  // Auto jam (2026-11-19, #78, jam_auto.ino): Turemins play phrases by themselves and answer each other, setup
  {"autojam", 0,   0,      3},       // 0 off, 1 call and answer, 2 play along (by role), 3 answer + swap instruments
                                     // (never loaded: starts off after a restart)
  {"ajbars", 2,    1,      4},       // bars per phrase
  {"jrole", 0,     0,      5},       // role in a jam (jam_setup.ino): 0 free, 1 lead, 2 chords, 3 bass, 4 voice, 5 drums
  {"jguide", 1,    0,      1},       // starting a jam opens the guided session setup
  // Pitch hand leaves (2026-11-22, #85): 0 the note stops, 1 the last note keeps sounding until the hand comes back, setup
  {"pkeep", 0,     0,      1},
  // Pitch sweep (2026-11-22, #86): an LFO that moves the pitch through the range (lo .. lo + oct), sound parameters
  {"swdep", 0,     0,      1},       // 0 off; 1 = the whole range (the hand only switches the sound on), 0.5 = half hand, half sweep
  {"swrate", 0.25f, 0.02f, 8},       // Hz (free running)
  {"swshape", 0,   0,      4},       // 0 up-down, 1 smooth (sine), 2 up, 3 down, 4 random notes
  {"swsync", 0,    0,      1},       // 1: locked to the tempo, cycle length = swdiv
  {"swdiv", 2,     0,      6},       // cycle: 0 4 bars, 1 2 bars, 2 1 bar, 3 1/2, 4 1/4, 5 1/8, 6 1/16
  {"swsnap", 1,    0,      1},       // 1: step through the notes of the scale (like keys), 0: slide
  // Backing track (2026-11-22, backing.ino): bass + chords from a progression in the key, with the drums, setup
  {"bkon",  0,     0,      1},       // on/off (never loaded: starts off after a restart)
  {"bkprog", 0,    0,      8},       // 0 Pop, 1 50s, 2 Jazz ii-V-I, 3 Blues 12 bars, 4 Andalusian, 5 Epic, 6 Reggae, 7 Minor, 8 Surprise
  {"bkbars", 1,    0,      2},       // chord length: 0 half a bar, 1 one bar, 2 two bars (blues: always one)
  {"bkchord", 1,   0,      3},       // chord sound: 0 pad, 1 stabs (rhythm of the drum style), 2 arpeggio, 3 off
  {"bkbass", 1,    0,      1},       // bass line on/off
  {"bkvol", 0.6f,  0,      1},       // backing volume
  {"bkfollow", 0,  0,      1},       // 1: the pitch hand snaps to the notes of the current chord
};
