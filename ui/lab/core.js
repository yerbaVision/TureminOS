// Text from the board (preset names) must never be read as HTML
const esc = v => String(v ?? "").replace(/[&<>"'`]/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;", "`": "&#96;" })[c]);
// Core shared by every design: parameter store, connection (WiFi / USB / simulator),
// protocol parsing, live status and a declarative binder. Designs ("skins") only render
// HTML with data attributes; the binder keeps those elements and the board in sync.
//
//   <input type=range data-p="key">     slider (data-log for exponential)
//   <span data-v="key">                 formatted value
//   <div class="seg" data-p="key">      buttons with data-val
//   <select data-p="key">               options with value
//   <button data-tg="key">              on/off toggle (class "on")
//   <button data-cmd="text">            raw command
//   <x data-s="note|hz|mm|s2pct|s2tgt">  live status text
//   <x data-if="cond">                   shown only while COND[cond]() is true

// ---------- lists (must match the firmware) ----------
const L = {
  wave: ["Sine", "Triangle", "Saw", "Square", "Organ", "Guitar", "Bell", "E-Piano", "Marimba", "Bass",
    "Flute", "Clarinet", "Sax", "Violin", "Sitar", "Mandolin", "Rouds", "Jamond (STK)", "Choir", "Mogg",
    "Wavetable", "Drawbar organ", "Theremin", "Plaits", "Xylophone", "IUNO", "KR-106 (test)", "Kalimba", "Quena", "Pan flute", "Shepard"],
  waveGroups: [["Synth", [0, 1, 2, 3, 4, 20, 21, 22, 23, 25, 26]], ["Instruments", [5, 6, 7, 8, 9, 24]],
    ["Physical models", [10, 11, 12, 13, 14, 15, 16, 17, 18, 19]]],
  scale: ["Continuous", "Chromatic", "Major", "Minor", "Pent. minor", "Pent. major"],
  arp: [[0, "Off"], [5, "Repeat"], [1, "Up"], [2, "Down"], [3, "Up-down"], [4, "Random"]],
  arpdiv: [[5, "1/1"], [4, "1/2"], [0, "1/4"], [6, "1/4T"], [1, "1/8"], [2, "1/8T"], [3, "1/16"], [7, "1/16T"], [8, "1/32"]],
  key: ["Lowest note", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"],
  harm: ["Off", "Triads", "Sevenths", "Fixed type"],
  chord: ["Major", "Minor", "Major 7", "Minor 7", "Dom 7", "Sus4", "Power", "Octaves", "Dim", "Dim 7", "Aug", "Cluster"],
  dmode: ["Overdrive", "Distortion", "Fuzz"],
  dtype: ["Digital", "Tape"],
  flshape: ["Sine", "Triangle", "Saw", "Square", "Random"],
  fldiv: ["4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16"],
  wtbank: ["Classic", "Vocal", "Harmonic", "Sync"],
  perc: ["Off", "2nd", "3rd"],
  msound: ["Click", "Wood", "Beep"],
  huemode: ["Note colour", "Colour", "Brightness", "Both", "Two hands"],
  // index = s2tgt value (mod.ino MOD_TARGETS)
  s2tgt: [[null, "None (MIDI CC)"], ["vol", "Volume"], ["drive", "Drive"], ["cut", "Filter cutoff"],
    ["res", "Resonance"], ["rmix", "Reverb mix"], ["dmix", "Echo mix"], ["vibd", "Vibrato"],
    ["sub1", "Octaver −1"], ["bpm", "Tempo"], ["huebri", "Hue brightness"], ["glide", "Glide"],
    ["decay", "Decay"], ["wtpos", "Wavetable morph"], ["lspeed", "Leslie speed"],
    ["flrate", "Filter LFO rate"], ["fldepth", "Filter LFO depth"], ["drdens", "Drums: density"],
    ["drswing", "Drums: swing"], ["drtone", "Drums: tone"], ["drfill", "Drums: fill"], ["drstut", "Drums: stutter"],
    ["pw", "Pulse width"], ["noise", "Noise"], ["thbri", "Theremin brightness"], ["fvowel", "Vowel"],
    ["plharm", "Plaits harmonics"], ["pltimb", "Plaits timbre"], ["plmorph", "Plaits morph"], ["chordamt", "Chord"],
    ["tension", "Tension"], ["shrate", "Rise speed"], ["rmfreq", "Ring freq"], ["whpos", "Whammy"]],
  ftype: ["Lowpass", "Bandpass", "Highpass"],
  picon: ["Auto", "Sine", "Bell", "Bolt", "Drone", "Flute", "Arp", "Acid", "Saw", "Strings", "Bass", "Wind", "Chip", "Crystal", "Keys", "Organ", "Pluck", "Voice", "Wavetable", "Spark"],
  curve: ["Linear", "Slow start", "Fast start"], pcurve: ["Linear", "Wide low notes", "Wide high notes"],
  drmode: ["Loop + theremin", "Solo: sections", "Solo: air drums", "Solo: layers"],
  drstyle: ["House", "Techno", "Hip hop", "Rock", "Breakbeat", "Dembow"],
  drkit: ["Analog", "Tight", "Soft"],
  drleft: ["Auto (fits the play mode)", "Preset targets", "Density", "Swing", "Tone", "Fill", "Stutter", "Density + fill at top"],
  drsec: ["Intro", "Verse", "Chorus", "Ending"],
  drhint: ["Both hands play the theremin as always.",
    "Pitch hand: low = intro, then verse, chorus, top = ending. It changes on the next bar.",
    "Pitch hand: hover low (kick), middle (snare) or high (hat), then dip quickly to hit.",
    "Pitch hand: low = kick only, higher adds snare, hats, open hat and percussion, extras."],
  btn: ["– nothing –", "Hold", "Tap tempo", "Mute", "Next preset", "Previous preset", "Octave up",
    "Octave down", "Arp/repeat on/off", "Metronome on/off", "Sensor 2 on/off", "Drive on/off",
    "Echo on/off", "Reverb on/off", "Leslie slow/fast", "Classic sound (panic)", "Drums on/off", "Drum fill", "Dice: new sound", "Dice: new pattern", "Loop: record / overdub", "Loop: play / stop", "Loop: clear", "Light mode: next", "Filter on/off", "Freeze on/off"],
  drawbars: ["16′", "5⅓′", "8′", "4′", "2⅔′", "2′", "1⅗′", "1⅓′", "1′"],
};
const NOTE = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
const noteName = n => NOTE[((Math.round(n) % 12) + 12) % 12] + (Math.floor(Math.round(n) / 12) - 1);

// ---------- formatting ----------
const pct = v => Math.round(v * 100) + " %";
const FMT = {
  pct, vowel: v => ["a", "e", "i", "o", "u"][Math.min(4, Math.round(v * 4))], cent: v => (v > 0 ? "+" : "") + Math.round(v) + " ct", semi: v => (v > 0 ? "+" : "") + Math.round(v) + " st", db: v => (v > 0 ? "+" : "") + Math.round(v) + " dB", int: v => String(Math.round(v)), ms: v => v >= 1000 ? (v / 1000).toFixed(1) + " s" : Math.round(v) + " ms",
  s1: v => (+v).toFixed(1) + " s", hz: v => v >= 1000 ? (v / 1000).toFixed(1) + " kHz" : Math.round(v) + " Hz",
  hz1: v => (+v).toFixed(1) + " Hz", hz2: v => (+v).toFixed(2) + " Hz", bpm: v => Math.round(v) + " BPM",
  st: v => (+v).toFixed(2) + " st", mm: v => Math.round(v) + " mm", raw: v => String(Math.round(v)),
  bank: v => L.wtbank[Math.round(v)] || "", oct3: v => "±" + (v * 3).toFixed(1) + " oct", note: v => noteName(v),
  oct: v => { const s = Math.round(v * 12), o = Math.floor(s / 12), r = s % 12; return o ? `${o} oct${r ? " +" + r : ""}` : `${r} st`; },
};
// slider label, format, exponential
const SL = {
  vol: ["Volume", "pct"], decay: ["Decay", "s1"], glide: ["Glide", "ms"], att: ["Attack", "ms", 1],
  dec: ["Decay", "ms", 1], sus: ["Sustain", "pct"], rel: ["Release", "ms", 1], fenv: ["Filter envelope", "pct"],
  bpm: ["Tempo", "bpm"], oct: ["Range", "oct"], gate: ["Note length", "pct"], arpoct: ["Octave span", "int"],
  thbri: ["Brightness", "pct"], thwave: ["Waveform", "pct"], fvowel: ["Vowel", "vowel"], fmix: ["Voice mix", "pct"],
  uni: ["Unison", "pct"], pw: ["Pulse width", "pct"], noise: ["Noise", "pct"], ktrack: ["Key track", "pct"],
  fatt: ["Filter attack", "ms", 1], fdec: ["Filter decay", "ms", 1], fsus: ["Filter sustain", "pct"],
  tune: ["Fine tune", "cent"], transp: ["Transpose", "semi"],
  width: ["Stereo width", "pct"], loopvol: ["Loop volume", "pct"],
  eqlo: ["EQ low", "db"], eqmid: ["EQ mid", "db"], eqhi: ["EQ high", "db"], drdens: ["Density", "pct"],
  drswing: ["Swing", "pct"], drvol: ["Drum volume", "pct"], drtone: ["Drum tone", "pct"],
  rlen: ["Pattern length", "int"], divetime: ["Dive time", "ms"], sub2: ["−2 octaves", "pct"],
  sub1: ["−1 octave", "pct"], up1: ["+1 octave", "pct"], drive: ["Amount", "pct"], crbits: ["Bits", "int"],
  crrate: ["Rate ÷", "int"], wahsens: ["Sensitivity", "pct"], wahres: ["Resonance", "pct"],
  cut: ["Cutoff", "hz", 1], res: ["Resonance", "pct"], fldepth: ["LFO depth", "oct3"], flrate: ["LFO rate", "hz2"],
  phrate: ["Rate", "hz2"], phdepth: ["Depth", "pct"], phfb: ["Feedback", "pct"], chmix: ["Mix", "pct"],
  chrate: ["Rate", "hz2"], chdepth: ["Depth", "pct"], vibd: ["Depth", "st"], vibr: ["Rate", "hz1"],
  trdepth: ["Depth", "pct"], trrate: ["Rate", "hz1"], ldepth: ["Depth", "pct"], dmix: ["Mix", "pct"],
  dtime: ["Time", "ms"], dfb: ["Feedback", "pct"], dwow: ["Wow & flutter", "pct"], rmix: ["Mix", "pct"],
  rsize: ["Size", "pct"], rdamp: ["Damping", "pct"], shimmer: ["Shimmer", "pct"], metvol: ["Click volume", "pct"],
  kclick: ["Key click", "pct"], wtpos: ["Morph", "pct"], near: ["Pitch hand near", "mm"], far: ["Pitch hand far", "mm"],
  s2near: ["Mod hand near", "mm"], s2far: ["Mod hand far", "mm"], led: ["LED", "raw"], dispbri: ["Display", "pct"],
  huebri: ["Brightness playing", "pct"], huedim: ["Brightness idle", "pct"], huefix: ["Colour", "pct"],
  s2fade: ["Fade back", "ms"], mbeats: ["Beats per bar", "int"], lo: ["Lowest note", "note"],
  s2min: ["Min", "pct"], s2max: ["Max", "pct"], s2min2: ["Min", "pct"], s2max2: ["Max", "pct"],
  s2min3: ["Min", "pct"], s2max3: ["Max", "pct"], wtbank: ["Bank", "bank"],
  s2start: ["Starts at", "pct"], s2start2: ["Starts at", "pct"], s2start3: ["Starts at", "pct"],
};
const fmt = (key, v) => (FMT[(SL[key] || [])[1]] || FMT.raw)(v);

// ---------- store ----------
const P = {};  // current parameter values
for (const [k, [d]] of Object.entries(PDEF)) P[k] = d;
try { if (localStorage.getItem("turemin-theme") === "light") P.theme = 1; } catch (e) {}  // right look before the board answers
const ST = {   // live status
  s1: null,     // {mm, hz, note, name, status, hold}
  s2: null,     // {mm, x} | "off" | null
  presets: Array(8).fill(null), current: -1,
  net: null, osc: null, hue: null, beat: -1, beatAt: 0, level: null, connected: false, mode: "",
  history: [],  // recent notes for trails
};
const lastLocal = {};
const listeners = [];
const on = fn => listeners.push(fn);
const emitChange = (what, key) => listeners.forEach(fn => fn(what, key));

// ---------- transport ----------
let socket = null, port = null, writer = null, sim = null;
const pending = {};
let flushTimer = null;
function send(text) {
  if (sim) return sim.receive(text);
  if (socket && socket.readyState === 1) return socket.send(text);
  if (writer) writer.write(new TextEncoder().encode(text)).catch(() => {});
}
function set(key, v) {
  const [, lo, hi] = PDEF[key] || [0, -1e9, 1e9];
  v = Math.min(hi, Math.max(lo, +v));
  P[key] = v;
  lastLocal[key] = Date.now();
  pending[key] = v;
  if (!flushTimer) flushTimer = setTimeout(() => {
    flushTimer = null;
    const lines = Object.entries(pending).map(([k, x]) => `set ${k} ${+(+x).toFixed(4)}\n`).join("");
    for (const k in pending) delete pending[k];
    send(lines);
  }, 30);
  update(key);
  emitChange("param", key);
}
const toggle = key => set(key, P[key] > 0.5 ? 0 : 1);
const cmd = text => send(text.endsWith("\n") ? text : text + "\n");

function setConnected(on, mode) {
  ST.connected = on;
  ST.mode = mode || "";
  emitChange("conn");
}
function connectSim() {
  disconnect();
  sim = new Simulator(line => handleLine(line));
  setConnected(true, "Simulator");
  cmd("get"); cmd("preset list"); cmd("loop"); cmd("ma3");
}
function connectSocket(host) {
  disconnect();
  setConnected(false, "Connecting …");
  socket = new WebSocket(`ws://${host}/ws${(() => { try { const t = localStorage.getItem("turemin-pair"); return t ? "?t=" + encodeURIComponent(t) : ""; } catch (e) { return ""; } })()}`);
  socket.onopen = () => { setConnected(true, "WiFi"); cmd("get"); cmd("preset list"); cmd("loop"); cmd("ma3"); };
  socket.onmessage = e => String(e.data).split("\n").forEach(l => l && handleLine(l.replace(/\r$/, "")));
  socket.onclose = () => { if (socket) { setConnected(false, "Connection lost"); setTimeout(() => socket && connectSocket(host), 1500); } };
}
async function connectSerial() {
  if (!navigator.serial) { alert("USB needs Chrome (Web Serial)."); return; }
  disconnect();
  try {
    port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x1A86 }] });
    await port.open({ baudRate: 115200 });
    await port.setSignals({ dataTerminalReady: false, requestToSend: false });
    writer = port.writable.getWriter();
    setConnected(true, "USB");
    cmd("get"); cmd("preset list"); cmd("loop"); cmd("ma3");
    const reader = port.readable.pipeThrough(new TextDecoderStream()).getReader();
    let buf = "";
    while (port) {
      const { value, done } = await reader.read();
      if (done) break;
      buf += value;
      let i;
      while ((i = buf.indexOf("\n")) >= 0) { handleLine(buf.slice(0, i).replace(/\r$/, "")); buf = buf.slice(i + 1); }
    }
  } catch (e) { setConnected(false, "USB: " + e.message); }
}
function disconnect() {
  if (sim) { sim.stop(); sim = null; }
  if (socket) { const s = socket; socket = null; s.close(); }
  if (writer) { try { writer.releaseLock(); port.close(); } catch (e) {} writer = null; port = null; }
  setConnected(false, "");
}

// ---------- protocol ----------
const S1_RE = /(\d+) mm\s+\(status (\d+)\)\s+([\d.]+) Hz\s+(\S+)/;
const pendingPresets = [];
const logLines = [];
function handleLine(line) {
  const m = S1_RE.exec(line);
  if (m) {
    const hz = +m[3];
    ST.s1 = { mm: +m[1], status: +m[2], hz, note: 69 + 12 * Math.log2(hz / 440), name: m[4], hold: / HOLD$/.test(line) };
    ST.history.push(ST.s1.note); if (ST.history.length > 120) ST.history.shift();
    return;
  }
  if (/Out of range/.test(line)) { ST.s1 = null; ST.history.push(null); if (ST.history.length > 120) ST.history.shift(); return; }
  const s2 = /^S2 (\d+) mm ([\d.]+)$/.exec(line);
  if (s2) { ST.s2 = { mm: +s2[1], x: +s2[2] }; return; }
  if (line === "S2 out") { ST.s2 = null; return; }
  if (line === "S2 off") { ST.s2 = "off"; return; }
  const beat = /^BEAT (\d+)$/.exec(line);
  if (beat) { ST.beat = +beat[1]; ST.beatAt = performance.now(); emitChange("beat"); return; }
  const ld = /^LOAD (\d) (\d+)$/.exec(line);
  if (ld) { showLoadWarning(+ld[1], +ld[2]); return; }
  if (line.startsWith("WIFISCAN ")) { const r = line.slice(9), m = /^(-?\d+) (\d) (.*)$/.exec(r);
    if (r === "start") ST.nets = { state: "searching", list: [] }; else if (!ST.nets) ST.nets = { state: "", list: [] };
    if (m) ST.nets.list.push({ rssi: +m[1], secured: m[2] === "1", name: m[3] }); else if (r !== "start") ST.nets.state = r;
    emitChange("nets"); return; }
  const lp = /^LOOP (\w+) (\d+) (\d)/.exec(line);
  if (lp) { ST.loop = { state: lp[1], bars: +lp[2], muted: lp[3] === "1" }; emitChange("loop"); return; }
  const pd = /^PD (\d+) (\w+)(?: (.*))?$/.exec(line);  // preset dump (export)
  if (pd) { const [, n, k, v] = pd, d = presetDumps[n] || (presetDumps[n] = { params: {} });
    if (k === "name") d.name = v; else if (k === "end") { d.done = true; emitChange("dump", +n); } else d.params[k] = parseFloat(v);
    return; }
  const lvl = /^LVL ([\d.]+) (-?[\d.]+)/.exec(line);
  if (lvl) { ST.level = { rms: +lvl[1], db: +lvl[2], at: performance.now() }; return; }

  logLines.push(line); if (logLines.length > 200) logLines.shift();
  emitChange("log", line);
  const p = /^P (\w+) (-?[\d.e+-]+)$/.exec(line);
  if (p) {
    const k = p[1], v = parseFloat(p[2]);
    if (Date.now() - (lastLocal[k] || 0) < 400) { P[k] = P[k]; return; }  // own change in flight
    P[k] = v; update(k); emitChange("param", k);
    return;
  }
  if (line === "Synth ready") { cmd("get"); cmd("preset list"); cmd("loop"); cmd("ma3"); return; }
  const slots = /^PRESET slots (\d+)$/.exec(line);
  if (slots) { ST.presets.length = +slots[1]; return; }
  const pr = /^PRESET (\d+) (.+)$/.exec(line);
  if (pr) { pendingPresets[+pr[1]] = pr[2]; return; }
  const cur = /^PRESET current (-?\d+)$/.exec(line);
  if (cur) { ST.current = +cur[1]; return; }
  if (line === "PRESET end") {
    for (let i = 0; i < ST.presets.length; i++) ST.presets[i] = pendingPresets[i] || null;
    pendingPresets.length = 0;
    emitChange("presets");
    return;
  }
  const net = /^NET ap (\S+) (\S+) sta (.+) (off|connecting|resting|connected) (\S+)$/.exec(line);
  if (net) { ST.net = { ap: net[1], apIp: net[2], ssid: net[3], state: net[4], ip: net[5] }; emitChange("net"); return; }
  const ma3 = /^MA3 (on|off) (\S+) (\d+) (\S+) page (\d+)$/.exec(line);
  if (ma3) { ST.ma3 = { ip: ma3[2], port: +ma3[3], prefix: ma3[4], page: +ma3[5] }; emitChange("ma3"); return; }
  const osc = /^OSC (on|off) (\S+) (\d+)$/.exec(line);
  if (osc) { ST.osc = { target: osc[2], port: +osc[3] }; emitChange("osc"); return; }
  const hue = /^HUE (\w+) (\S+) room (-?\d+) lights (\d+)$/.exec(line);
  if (hue) { ST.hue = { state: hue[1], ip: hue[2], room: +hue[3], lights: +hue[4] }; emitChange("hue"); return; }
  const hr = /^HUEROOM (-?\d+) (.+)$/.exec(line);
  if (hr) { (ST.hueRoomsNext = ST.hueRoomsNext || []).push([+hr[1], hr[2]]); return; }
  if (line === "HUEROOM end") { ST.hueRooms = ST.hueRoomsNext || []; ST.hueRoomsNext = []; emitChange("hue"); return; }
}

// ---------- export / import of all settings ----------
// Export: current parameters + every used preset (names and values) as a JSON file.
// WiFi password, OTA password and the Hue key are not readable and stay on the board.
const presetDumps = {};
const sleep = ms => new Promise(r => setTimeout(r, ms));
async function exportAll(progress = () => {}) {
  const out = { app: "Turemin", format: 1, exported: new Date().toISOString(), params: { ...P }, presets: [] };
  delete out.params.hold; delete out.params.mute;
  for (let n = 0; n < ST.presets.length; n++) {
    if (!ST.presets[n]) continue;
    progress(`Reading preset ${n + 1} …`);
    delete presetDumps[n];
    cmd(`preset dump ${n}`);
    for (let t = 0; t < 40 && !(presetDumps[n] && presetDumps[n].done); t++) await sleep(50);
    const d = presetDumps[n];
    if (d && d.done) out.presets.push({ slot: n, name: d.name || ST.presets[n], params: d.params });
  }
  const blob = new Blob([JSON.stringify(out, null, 1)], { type: "application/json" });
  const a = document.createElement("a");
  a.href = URL.createObjectURL(blob);
  a.download = `turemin-settings-${out.exported.slice(0, 10)}.json`;
  a.click();
  progress(`Exported ${Object.keys(out.params).length} settings and ${out.presets.length} presets.`);
}
// The board queues at most 16 command lines: send in small chunks
async function sendSets(obj) {
  const lines = Object.entries(obj).filter(([k]) => k in PDEF && k !== "hold" && k !== "mute").map(([k, v]) => `set ${k} ${+(+v).toFixed(4)}\n`);
  for (let i = 0; i < lines.length; i += 8) { send(lines.slice(i, i + 8).join("")); await sleep(60); }
  Object.entries(obj).forEach(([k, v]) => { if (k in P && k !== "hold" && k !== "mute") { P[k] = +v; update(k); } });
}
async function importAll(file, progress = () => {}) {
  const data = JSON.parse(await file.text());
  if (!["Turemin", "AllesEins"].includes(data.app) || !data.params) throw new Error("not a Turemin settings file");
  if (!confirm(`Import ${data.presets ? data.presets.length : 0} presets and all settings from "${file.name}"? This replaces the current ones.`)) return;
  cmd("set mute 1");
  for (const p of data.presets || []) {
    progress(`Writing preset ${p.slot + 1}: ${p.name} …`);
    await sendSets(p.params);
    cmd(`preset save ${p.slot} ${p.name}`);
    await sleep(150);
  }
  progress("Writing settings …");
  await sendSets(data.params);
  await sleep(200);
  cmd("set mute 0"); cmd("get"); cmd("preset list"); cmd("loop"); cmd("ma3");
  progress(`Imported ${data.presets ? data.presets.length : 0} presets and the settings.`);
}

// ---------- binder ----------
const LOG_STEPS = 1000;
const toSlider = (k, v) => { const [, lo, hi] = PDEF[k]; return (SL[k] || [])[2] ? Math.round(Math.log(v / lo) / Math.log(hi / lo) * LOG_STEPS) : v; };
const fromSlider = (k, s) => { const [, lo, hi] = PDEF[k]; return (SL[k] || [])[2] ? lo * Math.pow(hi / lo, s / LOG_STEPS) : +s; };
const sliderStep = k => { const [, lo, hi] = PDEF[k]; if ((SL[k] || [])[2]) return 1; const r = hi - lo; return Number.isInteger(lo) && Number.isInteger(hi) && r >= 8 && !["pct"].includes((SL[k] || [])[1]) ? 1 : r / 200; };
function sliderAttrs(k) {
  const [, lo, hi] = PDEF[k];
  return (SL[k] || [])[2] ? `min="0" max="${LOG_STEPS}" step="1"` : `min="${lo}" max="${hi}" step="${sliderStep(k)}"`;
}

const COND = {
  wt: () => Math.round(P.wave) === 20, organ: () => Math.round(P.wave) === 21,
  synthVoice: () => [0, 1, 2, 3, 4, 20, 22].includes(Math.round(P.wave)), thereminWave: () => Math.round(P.wave) === 22, square: () => Math.round(P.wave) === 3, fesep: () => P.fesep > 0.5,
  synth: () => [0, 1, 2, 3, 4, 20, 21, 22].includes(Math.round(P.wave)), notSynth: () => ![0, 1, 2, 3, 4, 20, 21, 22].includes(Math.round(P.wave)),
  arpChord: () => P.arp >= 1 && P.arp <= 4, drumsOn: () => P.drums > 0.5, drumPattern: () => Math.round(P.drmode) !== 2,
  drumSection: () => P.drmode < 1.5, eqOn: () => P.fxeq > 0.5, harmChord: () => P.harm > 2.5 || (P.harm > 0.5 && P.scale < 1.5), arpOn: () => P.arp > 0.5, flfo: () => P.flfo > 0.5,
  flFree: () => P.flfo > 0.5 && P.flsync < 0.5, flSync: () => P.flfo > 0.5 && P.flsync > 0.5,
  trFree: () => P.trsync < 0.5, tape: () => P.dtype > 0.5, dive: () => P.dive > 0.5, met: () => P.met > 0.5,
  hue: () => P.hue > 0.5, osc: () => P.osc > 0.5, midi: () => P.midi > 0.5, s2: () => P.s2on > 0.5,
};

function update(key, root = document) {
  const v = P[key];
  root.querySelectorAll(`[data-p="${key}"]`).forEach(el => {
    if (el.tagName === "INPUT" && el.type === "range") { if (document.activeElement !== el) el.value = toSlider(key, v); }
    else if (el.tagName === "SELECT") el.value = Math.round(v);
    else if (el.tagName === "INPUT") { if (document.activeElement !== el) el.value = Math.round(v); }
    else el.querySelectorAll("[data-val]").forEach(b => b.classList.toggle("on", +b.dataset.val === Math.round(v)));
  });
  root.querySelectorAll(`[data-v="${key}"]`).forEach(el => el.textContent = fmt(key, v));
  root.querySelectorAll(`[data-tg="${key}"]`).forEach(el => { el.classList.toggle("on", v > 0.5); el.setAttribute("aria-checked", v > 0.5); });
  root.querySelectorAll("[data-if]").forEach(el => el.hidden = !(COND[el.dataset.if] || (() => true))());
}
function updateAll(root = document) { for (const k in P) update(k, root); }

// One delegated listener per document covers every design
document.addEventListener("input", e => {
  const el = e.target, k = el.dataset && el.dataset.p;
  if (!k || !(k in P)) return;
  if (el.type === "range") set(k, fromSlider(k, el.value));
  else if (el.tagName === "INPUT" && el.type === "number") set(k, el.value);
});
document.addEventListener("change", e => {
  const el = e.target, k = el.dataset && el.dataset.p;
  if (k && el.tagName === "SELECT") set(k, +el.value);
});
document.addEventListener("click", e => {
  const seg = e.target.closest("[data-val]");
  if (seg) { const host = seg.closest("[data-p]"); if (host && host.tagName !== "SELECT") { set(host.dataset.p, +seg.dataset.val); return; } }
  const tg = e.target.closest("[data-tg]");
  if (tg) { toggle(tg.dataset.tg); return; }
  const c = e.target.closest("[data-cmd]");
  if (c) { cmd(c.dataset.cmd); return; }
  const pr = e.target.closest("[data-preset]");
  if (pr) { const n = +pr.dataset.preset; if (ST.presets[n]) { cmd(`preset load ${n}`); ST.current = n; emitChange("presets"); } }
});

// ---------- live status text ----------
function statusText(what) {
  const s1 = ST.s1, s2 = ST.s2;
  switch (what) {
    case "note": return s1 ? s1.name : "–";
    case "hz": return s1 ? s1.hz.toFixed(1) + " Hz" : "– Hz";
    case "mm": return s1 ? s1.mm + " mm" : "no hand";
    case "cm": return s1 ? (s1.mm / 10).toFixed(1) + " cm" : "–";
    case "cents": { if (!s1) return "–"; const c = Math.round((s1.note - Math.round(s1.note)) * 100); return (c > 0 ? "+" : "") + c + " ct"; }
    case "s1state": return s1 ? (s1.hold ? "HOLD" : "PLAYING") : "NO HAND";
    case "s2pct": return s2 && s2 !== "off" ? Math.round(s2.x * 100) + " %" : s2 === "off" ? "off" : "–";
    case "s2mm": return s2 && s2 !== "off" ? s2.mm + " mm" : "no hand";
    case "preset": return ST.current >= 0 && ST.presets[ST.current] ? ST.presets[ST.current] : "No preset";
    case "presetno": return ST.current >= 0 ? String(ST.current + 1).padStart(2, "0") : "--";
    case "wave": return L.wave[Math.round(P.wave)] || "";
    case "range": { const lo = Math.round(P.lo), hi = Math.round(P.lo + P.oct * 12); return `${noteName(lo)} – ${noteName(hi)}`; }
    case "conn": return ST.connected ? ST.mode : (ST.mode || "Not connected");
    case "level": return ST.level && performance.now() - ST.level.at < 1000 ? ST.level.db.toFixed(1) + " dB" : "– dB";
    case "pedalsOn": return String(PEDALS.filter(p => P[p.sw] > 0.5).length);
  }
  return "";
}
function tickStatus(root = document) {
  root.querySelectorAll("[data-s]").forEach(el => { const t = statusText(el.dataset.s); if (el.textContent !== t) el.textContent = t; });
}
// 0..1 helpers for gauges
const s1Pos = () => ST.s1 ? Math.min(1, Math.max(0, (ST.s1.note - P.lo) / Math.max(1, P.oct * 12))) : 0;
const s2Pos = () => ST.s2 && ST.s2 !== "off" ? ST.s2.x : 0;
const s1Dist = () => ST.s1 ? Math.min(1, Math.max(0, (ST.s1.mm - P.near) / Math.max(20, P.far - P.near))) : 0;

// Pedals (order = signal flow)
const PEDALS = [
  { id: "oct", name: "Octaver", sw: "fxoct", tag: "OCT", rows: ["sub2", "sub1", "up1"] },
  { id: "drive", name: "Drive", sw: "fxdrive", tag: "DRV", rows: [["seg", "dmode", L.dmode], "drive"] },
  { id: "amp", name: "Amp", sw: "fxamp", tag: "AMP", rows: [["seg", "ampmode", ["Crunch", "High gain"]], "ampgain", "amptone"] },
  { id: "crush", name: "Bitcrusher", sw: "fxcrush", tag: "BIT", rows: ["crbits", "crrate"] },
  { id: "wah", name: "Auto-Wah", sw: "fxwah", tag: "WAH", rows: ["wahsens", "wahres"] },
  { id: "filt", name: "Filter", sw: "fxfilt", tag: "FLT", rows: [["seg", "ftype", L.ftype], "cut", "res", "ktrack",
    ["seg", "fesep", ["Volume env.", "Own"], "Filter envelope"], ["if", "fesep", ["fatt", "fdec", "fsus"]], ["toggle", "flfo", "LFO"],
    ["if", "flfo", ["fldepth", ["seg", "flshape", L.flshape], ["seg", "flsync", ["Free", "Tempo"]]]],
    ["if", "flFree", ["flrate"]], ["if", "flSync", [["select", "fldiv", L.fldiv]]]] },
  { id: "form", name: "Voice (formant)", sw: "fxform", tag: "VOX", rows: ["fvowel", "fmix"] },
  { id: "phas", name: "Phaser", sw: "fxphas", tag: "PHS", rows: ["phrate", "phdepth", "phfb"] },
  { id: "chor", name: "Chorus", sw: "fxchor", tag: "CHO", rows: ["chmix", "chrate", "chdepth"] },
  { id: "vib", name: "Vibrato", sw: "fxvib", tag: "VIB", rows: ["vibd", "vibr"] },
  { id: "trem", name: "Tremolo", sw: "fxtrem", tag: "TRM", rows: ["trdepth", ["seg", "trsync", ["Free", "Tempo"]], ["if", "trFree", ["trrate"]]] },
  { id: "leslie", name: "Leslie", sw: "fxleslie", tag: "LES", rows: [["seg", "lspeed", ["Slow", "Fast"]], "ldepth"] },
  { id: "echo", name: "Echo", sw: "fxecho", tag: "ECH", rows: [["seg", "dtype", L.dtype], ["seg", "dpong", ["Centre", "Ping-pong"]], "dmix", "dtime", "dfb", ["if", "tape", ["dwow"]]] },
  { id: "rev", name: "Reverb", sw: "fxrev", tag: "REV", rows: ["rmix", "rsize", "rdamp", "shimmer"] },
];
// short summary of a pedal's main value (for compact chips)
function pedalSummary(p) {
  switch (p.id) {
    case "oct": return `${pct(P.sub1)} / ${pct(P.sub2)}`;
    case "drive": return `${L.dmode[Math.round(P.dmode)]} ${pct(P.drive)}`;
    case "filt": return fmt("cut", P.cut) + (P.flfo > 0.5 ? " · LFO" : "");
    case "leslie": return P.lspeed > 0.5 ? "Fast" : "Slow";
    case "echo": return `${L.dtype[Math.round(P.dtype)]} ${Math.round(P.dtime)} ms`;
    case "rev": return `Mix ${pct(P.rmix)}`;
    default: return fmt(p.rows.find(r => typeof r === "string"), P[p.rows.find(r => typeof r === "string")]);
  }
}

// Processor load warning ("LOAD <0|1|2> <percent>" from the board): a bar at the top of every design
function showLoadWarning(state, pct) {
  let el = document.getElementById("loadWarn");
  if (!el) {
    el = document.createElement("div");
    el.id = "loadWarn";
    el.style.cssText = "position:fixed;left:50%;transform:translateX(-50%);top:46px;z-index:999;max-width:92vw;padding:9px 14px;" +
      "border-radius:10px;font:600 13px/1.35 var(--font);box-shadow:0 4px 18px rgba(0,0,0,.35)";
    document.body.appendChild(el);
  }
  el.hidden = state === 0;
  el.style.background = state === 2 ? "#e03b2a" : "#f0a020";
  el.style.color = state === 2 ? "#fff" : "#1d1b18";
  el.textContent = state === 2 ? `Processor at ${pct} %: the sound will drop out. Switch off an effect, the drums, unison or the Voice pedal.`
    : `Processor at ${pct} %: close to the limit. One more effect may cause dropouts.`;
}
