// Building blocks every design can use. Each returns HTML; widgets that need drawing or
// dragging are marked with data-w and brought to life by mountWidgets(root).

// ---------- rows ----------
const vhand = (hand, cls = "") => `<div data-w="vhand" data-hand="${hand}" class="${cls}"></div>`;
// Mod hand: hand height (0 near .. 1 far) and distance where slot i starts to act
const S2START = ["s2start", "s2start2", "s2start3"];
const s2StartHeight = i => P.s2inv > 0.5 ? P[S2START[i]] : 1 - P[S2START[i]];
const s2StartMm = i => Math.round(P.s2near + s2StartHeight(i) * Math.max(20, P.s2far - P.s2near));
const knob = (k, label) => `<div class="knob" data-w="knob" data-k="${k}"${label ? ` data-label="${label}"` : ""}></div>`;
// Numeric values are knobs everywhere (consecutive ones share one row); hslider() keeps a
// horizontal slider for the few places where that reads better (e.g. a header volume)
const knobs = (keys, labels = []) => `<div class="kgrid">${keys.map((k, i) => knob(k, labels[i])).join("")}</div>`;
const slider = (k, label) => knobs([k], [label]);
function hslider(k, label) {
  return `<div class="row sl"><label><span>${label || (SL[k] || [k])[0]}</span><output data-v="${k}"></output></label>
    <input type="range" data-p="${k}" ${sliderAttrs(k)}></div>`;
}
// On/off parameters are switches everywhere
const sw = (k, label) => `<button class="switch" role="switch" data-tg="${k}"><i></i>${label ? `<span>${label}</span>` : ""}</button>`;
let stepLayer = "rpat";
function seg(k, opts, label) {  // opts: ["A","B"] (values 0..) or [[v,"A"],...]
  const items = opts.map((o, i) => Array.isArray(o) ? o : [i, o]);
  if (items.length === 2 && items[0][0] === 0 && items[1][0] === 1 && /^off$/i.test(items[0][1]))  // Off / On -> switch
    return `<div class="row swrow">${sw(k, label || items[1][1])}${label && !/^on$/i.test(items[1][1]) ? `<small>${items[1][1]}</small>` : ""}</div>`;
  return `<div class="row">${label ? `<label><span>${label}</span></label>` : ""}<div class="seg" data-p="${k}">${
    items.map(([v, t]) => `<button data-val="${v}">${t}</button>`).join("")}</div></div>`;
}
function select(k, opts, label) {
  const items = opts.map((o, i) => Array.isArray(o) ? o : [i, o]);
  return `<div class="row">${label ? `<label><span>${label}</span></label>` : ""}<select data-p="${k}">${
    items.map(([v, t]) => `<option value="${v}">${t}</option>`).join("")}</select></div>`;
}
const tgl = (k, label) => sw(k, label);
// rows spec: "key" = slider, ["seg",k,opts,label], ["select",k,opts,label], ["toggle",k,label],
// ["if",cond,[rows]], ["html", "..."]
function rows(spec) {
  const out = [];
  let run = [];
  const flush = () => { if (run.length) out.push(knobs(run)); run = []; };
  spec.forEach(r => {
    if (typeof r === "string") { run.push(r); return; }
    flush();
    out.push(row1(r));
  });
  flush();
  return out.join("");
}
function row1(r) {
  {
    const [t, a, b, c] = r;
    if (t === "seg") return seg(a, b, c);
    if (t === "select") return select(a, b, c);
    if (t === "toggle") return `<div class="row">${tgl(a, b)}</div>`;
    if (t === "if") return `<div data-if="${a}">${rows(b)}</div>`;
    if (t === "html") return a;
    return "";
  }
}

// ---------- content sections (same functions, any design) ----------
const SEC = {
  waves: () => `<div class="waves">${L.waveGroups.map(([g, ids]) => `<div class="wg"><small>${g}</small><div class="seg wrap" data-p="wave">${
    ids.map(i => `<button data-val="${i}">${L.wave[i]}</button>`).join("")}</div></div>`).join("")}</div>`,
  waveSelect: () => `<select data-p="wave">${L.waveGroups.map(([g, ids]) => `<optgroup label="${g}">${ids.map(i => `<option value="${i}">${L.wave[i]}</option>`).join("")}</optgroup>`).join("")}</select>`,
  instrumentExtras: () => `<div class="actions"><button data-cmd="dice sound">🎲 Dice: new sound</button></div><div data-if="thereminWave">${rows(["thbri", "thwave"])}</div><div data-if="synthVoice">${rows(["uni", "noise", ["if", "square", ["pw"]]])}</div>${rows([["select", "picon", L.picon, "Icon on the display"]])}<div data-if="wt">${seg("wtbank", L.wtbank, "Wavetable bank")}${slider("wtpos", "Morph")}<div data-w="wtview" class="wtview"></div></div>
    <div data-if="organ"><div data-w="drawbars" class="drawbars"></div>
      <div class="actions">${["888000000:Jazz", "888800000:Rock", "008400000:Soft", "888888888:Full"].map(x => { const [r, n] = x.split(":"); return `<button data-reg="${r}">${n}</button>`; }).join("")}</div>
      ${seg("perc", L.perc, "Percussion")}${seg("percfast", ["Slow", "Fast"], "Perc. decay")}${slider("kclick")}</div>`,
  instrument: () => SEC.waves() + SEC.instrumentExtras() + rows(["vol", ["if", "notSynth", ["decay"]], "glide"]),
  eq: () => rows(["width", ["seg", "fxeq", ["Off", "On"], "Equalizer"], ["if", "eqOn", ["eqlo", "eqmid", "eqhi"]]]),
  drums: () => rows([["seg", "drums", ["Off", "On"], "Drums"], ["select", "drmode", L.drmode, "How to play"],
    ["html", `<div class="hint" data-w="drhint"></div>`],
    ["if", "drumPattern", [["select", "drstyle", L.drstyle, "Style"]]], ["seg", "drkit", L.drkit, "Kit"],
    ["if", "drumSection", [["seg", "drsec", L.drsec, "Section"]]],
    ["select", "drleft", L.drleft, "Mod hand while drums are on"], "drdens", "drswing", "drvol", "drtone",
    ["seg", "drquant", ["Free", "Snap to beat"], "Hits"],
    ["html", `<div data-w="drumpads" class="actions"></div>`]]) + `<h3>LOOPER</h3><div data-w="looper"></div>` +
    rows([["seg", "looplen", ["1", "2", "4", "8"], "Bars"], "loopvol"]),
  envelope: () => `<canvas data-w="adsr" class="adsr"></canvas>` + rows(["att", "dec", "sus", "rel", "fenv"]),
  pitch: () => rows([["select", "pcurve", L.pcurve, "Hand response"], "transp", "tune", ["select", "scale", L.scale, "Scale"], ["select", "key", L.key, "Key"],
    ["seg", "harm", L.harm, "Chords"], ["if", "harmChord", [["select", "chord", L.chord, "Chord type"]]], "oct", ["seg", "inv", ["Near = high", "Near = low"], "Direction"],
    ["seg", "dive", ["Stop", "Dive down"], "Hand leaves"], ["if", "dive", ["divetime"]]]),
  keyboard: () => `<div data-w="keyboard" class="kbd"></div><div class="kbd-info" data-s="range"></div>`,
  rhythm: () => rows([["seg", "arp", L.arp], ["if", "arpOn", [["seg", "arpdiv", L.arpdiv, "Note value"]]],
    ["if", "arpChord", [["select", "chord", L.chord, "Chord"], "arpoct"]],
    ["if", "arpOn", ["gate", ["html", `<div class="row"><label><span>Pattern</span></label><div data-w="steplayer" class="seg"><button data-layer="rpat" class="on">Notes</button><button data-layer="racc">Accent</button><button data-layer="rslide">Slide</button></div><div data-w="steps" class="steps"></div></div>`], "rlen",
      ["seg", "rsync", ["Immediately", "On the beat"], "Start"]]]]) + `<div class="actions"><button data-cmd="dice pattern">🎲 Dice: new pattern</button></div>`,
  tempo: () => `<div class="tempo"><div class="big" data-v="bpm"></div><button data-w="tap" class="tap">TAP</button></div>` +
    rows(["bpm", ["seg", "met", ["Off", "On"], "Metronome"], ["if", "met", ["mbeats", ["seg", "mdiv", ["x/4", "x/8"], "Beat"],
      ["seg", "msound", L.msound, "Sound"], "metvol", ["seg", "maccent", ["No accent", "Accent"]]]]]) + `<h3>DRUMS</h3>` + SEC.drums(),
  pedal: p => `<div class="pedal-rows">${rows(p.rows)}</div>`,
  modSlots: () => `<div data-w="s2slots" class="s2slots"></div>` + rows([["seg", "s2inv", ["Near = max", "Near = min"], "Direction"],
    ["seg", "s2rest", ["Keep values", "Back to base"], "Hand leaves"], "s2fade"]),
  midi: () => rows([["seg", "midi", ["Off", "On"], "USB-MIDI"], ["seg", "miditrs", ["Off", "On"], "3.5 mm MIDI out"], ["seg", "mclkout", ["Off", "On"], "Clock out"], ["seg", "mclkin", ["Off", "Follow"], "Clock in (USB)"],
    ["select", "midich", Array.from({ length: 16 }, (_, i) => [i + 1, "Channel " + (i + 1)]), "Channel"],
    ["seg", "midinotes", ["Off", "Notes"], "Notes"], ["select", "midicc", [[0, "off"], ...Array.from({ length: 127 }, (_, i) => [i + 1, "CC " + (i + 1)])], "Pitch hand → CC"],
    ["select", "s2cc", [[0, "off"], ...Array.from({ length: 127 }, (_, i) => [i + 1, "CC " + (i + 1)])], "Mod hand → CC"],
    ["seg", "midibend", ["Off", "On"], "Pitch bend"], ["seg", "local", ["MIDI only", "On"], "Internal sound"]]) + `<h3>EQUALIZER (OUTPUT)</h3>` + SEC.eq(),
  osc: () => rows([["seg", "osc", ["Off", "On"], "OSC"]]) + `<div class="info" data-w="oscinfo"></div>
    <div class="actions"><button data-cmd="osc here">Send to this device</button><button data-cmd="osc ip auto">Whole network</button></div>
    <div class="row"><label><span>Port</span></label><input type="number" data-p="oscport" min="1" max="65535"></div>` +
    `<h3>GRANDMA3</h3>` + rows([["seg", "ma3", ["Off", "On"], "grandMA3 (OSC)"]]) + `<div class="info" data-w="ma3info"></div>
    <div class="row"><input data-w="ma3ip" placeholder="Console IP"><button data-w="ma3ipset">Use</button></div>
    <div class="row"><input data-w="ma3pre" placeholder="Prefix (may be empty)"><button data-w="ma3preset">Use</button></div>
    ${[["ma3port", "Port"], ["ma3page", "Page (0 = current)"], ["ma3fl", "Fader SL (left)"], ["ma3fr", "Fader SR (right)"], ["ma3key", "Key while playing"]].map(([k, n]) =>
      `<div class="row"><label><span>${n}</span></label><input type="number" data-p="${k}" min="0" max="65535"></div>`).join("")}` +
    rows([["seg", "ma3int", ["Decimal", "Whole numbers"], "Values"]]) +
    `<div class="actions"><button data-cmd="ma3 test">Test: faders to 50 %</button></div>
    <div class="hint">Hand higher = fader up. On the console: In &amp; Out → OSC → Enable Input, same port and prefix, Receive = Yes.</div>`,
  hue: () => rows([["seg", "hue", ["Off", "On"], "Philips Hue"]]) + `<div class="info" data-w="hueinfo"></div>
    <div class="actions"><button data-cmd="hue scan">Find bridge</button><button data-cmd="hue pair">Pair</button></div>` +
    `<div class="row"><label><span>Lights</span></label><div data-w="hueroom"></div></div>` +
    rows([["seg", "huemode", L.huemode, "Hands control"], "huebri", "huedim", "huefix"]) +
    `<div class="hint">Two hands: left sensor (SL) = colour, right sensor (SR) = brightness.</div>`,
  backup: () => `<div class="actions"><button data-w="export">⬇ Export all settings</button>
    <label class="filebtn">⬆ Import …<input type="file" accept="application/json,.json" data-w="import" hidden></label></div><div class="info" data-w="backupinfo">
    Saves every setting and all presets to a file. WiFi and OTA passwords and the Hue key stay on the board.</div>`,
  sensors: () => rows(["near", "far", ["seg", "s2on", ["Off", "On"], "Mod hand"], "s2near", "s2far",
    ["seg", "swapsens", ["Channel 0", "Channel 1"], "Pitch sensor"]]),
  device: () => rows(["led", ["seg", "disp", ["Off", "On"], "Display"], "dispbri", ["seg", "theme", ["Dark", "Light"], "Appearance"],
    ["seg", "vis", ["Off", "Wave", "Particles", "Spectrum", "Stereo"], "Play view"], ["seg", "mscope", ["Off", "On"], "Wave in menu"],
    ["html", `<div class="actions"><button data-cmd="tutorial start">Start the tutorial (on the display)</button></div>`],
    ["seg", "tutstart", ["When asked", "Every start"], "Tutorial"], ["seg", "welcome", ["Off", "Chime"], "Startup sound"]]) + "<h4 class='subh'>Backup</h4>" + SEC.backup(),
  wifi: () => `<div class="info" data-w="netinfo"></div><div class="actions"><button data-cmd="wifiscan">Search for networks</button></div>
    <div data-w="netlist" class="netlist"></div><div class="row"><input data-w="ssid" placeholder="Home WiFi name">
    <input data-w="pass" type="password" placeholder="Password"><button data-w="wifiset">Connect</button></div>
    <div class="actions"><button data-cmd="qr 0">Show “Connect phone” QR on the display</button><button data-cmd="qr off">Hide QR</button></div>`,
  presets: () => `<div data-w="presets" class="presets"></div>`,
  log: () => `<pre data-w="log" class="log"></pre>`,
};

// ---------- widgets ----------
const widgetMounts = [];
function mountWidgets(root) {
  root.querySelectorAll("[data-w]").forEach(el => { const f = WIDGETS[el.dataset.w]; if (f && !el._w) { el._w = true; f(el); } });
  root.querySelectorAll("[data-reg]").forEach(b => b.onclick = () => [...b.dataset.reg].forEach((c, i) => set("db" + (i + 1), +c)));
  updateAll(root);
}
function cssVar(name, el = document.body) { return getComputedStyle(el).getPropertyValue(name).trim() || "#fff"; }
function fit(canvas) {
  const r = canvas.getBoundingClientRect(), d = devicePixelRatio || 1;
  if (canvas.width !== Math.round(r.width * d) || canvas.height !== Math.round(r.height * d)) { canvas.width = Math.round(r.width * d); canvas.height = Math.round(r.height * d); }
  const ctx = canvas.getContext("2d"); ctx.setTransform(d, 0, 0, d, 0, 0);
  return [ctx, r.width, r.height];
}
const animated = new Set();  // widgets redrawn every frame (cleared on design switch)
const onParam = new Map();   // element -> redraw on param change

const WIDGETS = {
  adsr(el) {
    const draw = () => {
      if (!el.isConnected) return;
      const [ctx, w, h] = fit(el);
      ctx.clearRect(0, 0, w, h);
      const a = Math.log10(P.att + 1), d = Math.log10(P.dec + 1), r = Math.log10(P.rel + 1), tot = a + d + 1.2 + r;
      const x = t => 4 + t / tot * (w - 8), y = v => h - 4 - v * (h - 10);
      ctx.beginPath(); ctx.moveTo(x(0), y(0)); ctx.lineTo(x(a), y(1)); ctx.lineTo(x(a + d), y(P.sus)); ctx.lineTo(x(a + d + 1.2), y(P.sus)); ctx.lineTo(x(tot), y(0));
      ctx.fillStyle = cssVar("--accent-soft"); ctx.fill();
      ctx.strokeStyle = cssVar("--accent"); ctx.lineWidth = 2; ctx.lineJoin = "round"; ctx.stroke();
      ctx.fillStyle = cssVar("--accent2");
      [[a, 1], [a + d, P.sus], [a + d + 1.2, P.sus], [tot, 0]].forEach(([t, v]) => { ctx.beginPath(); ctx.arc(x(t), y(v), 3.5, 0, 7); ctx.fill(); });
    };
    onParam.set(el, k => ["att", "dec", "sus", "rel"].includes(k) && draw());
    requestAnimationFrame(draw); new ResizeObserver(draw).observe(el);
  },
  drawbars(el) {
    const cols = ["#7a4a26", "#7a4a26", "#e9e4d8", "#e9e4d8", "#222", "#e9e4d8", "#222", "#222", "#e9e4d8"];
    el.innerHTML = L.drawbars.map((n, i) => `<div class="db" style="--bar:${cols[i]}"><b data-v="db${i + 1}"></b>
      <input type="range" data-p="db${i + 1}" min="0" max="8" step="1"><span>${n}</span></div>`).join("");
  },
  steplayer(el) {  // which layer a tap on a step changes: notes, accents (A) or slides (S)
    el.onclick = e => { const b = e.target.closest("[data-layer]"); if (!b) return;
      stepLayer = b.dataset.layer; [...el.children].forEach(x => x.classList.toggle("on", x === b)); };
  },
  steps(el) {
    el.innerHTML = Array.from({ length: 16 }, (_, i) => `<button data-step="${i}" class="${i % 4 ? "" : "bar"}"></button>`).join("");
    const show = () => { const len = Math.round(P.rlen), pat = Math.round(P.rpat), acc = Math.round(P.racc), sl = Math.round(P.rslide);
      [...el.children].forEach((b, i) => { b.disabled = i >= len; b.classList.toggle("on", i < len && ((pat >> i) & 1) === 1);
        b.textContent = i < len ? (((acc >> i) & 1) ? "A" : "") + (((sl >> i) & 1) ? "S" : "") : ""; }); };
    el.onclick = e => { const b = e.target.closest("[data-step]"); if (b && !b.disabled) set(stepLayer, Math.round(P[stepLayer]) ^ (1 << +b.dataset.step)); };
    onParam.set(el, k => ["rpat", "rlen", "racc", "rslide"].includes(k) && show()); show();
  },
  netlist(el) {  // networks in range; a tap puts the name into the field next to it
    const show = () => { const n = ST.nets; el.textContent = "";
      if (!n) return;
      if (!n.list.length) { el.textContent = n.state === "searching" ? "Searching …" : n.state === "failed" ? "The search did not work. Try again." : "No networks found."; return; }
      n.list.forEach(x => { const b = document.createElement("button"), a = document.createElement("span"), i = document.createElement("small");
        a.textContent = x.name; i.textContent = (x.rssi > -60 ? "strong" : x.rssi > -75 ? "good" : "weak") + (x.secured ? " · password" : " · open");
        b.append(a, i); b.onclick = () => { const root = el.parentElement, s = root.querySelector("[data-w=ssid]"); if (s) { s.value = x.name; root.querySelector("[data-w=pass]").focus(); } };
        el.append(b); }); };
    on(w => w === "nets" && show()); show();
  },
  looper(el) {  // record / overdub, stop / play, clear; the board reports the state
    el.innerHTML = `<div class="actions"><button data-cmd="loop rec" data-lr="1">Record</button><button data-cmd="loop stop" data-ls="1">Stop</button><button data-cmd="loop clear">Clear</button></div><div class="hint" data-lt="1"></div>`;
    const show = () => { const l = ST.loop || { state: "empty", bars: 4, muted: false }, b = l.bars + (l.bars === 1 ? " bar" : " bars");
      el.querySelector("[data-lt]").textContent = { empty: "No loop yet. Record waits for the next bar line.", armed: `Waiting for the bar line, then recording ${b} …`,
        rec: `Recording ${b} …`, play: l.muted ? `Loop of ${b} is stopped.` : `Loop of ${b} is playing.`, dub: "Overdub: what you play is added." }[l.state] || l.state;
      el.querySelector("[data-lr]").textContent = l.state === "empty" ? "Record" : l.state === "armed" || l.state === "rec" ? "Cancel" : l.state === "dub" ? "Overdub off" : "Overdub";
      el.querySelector("[data-ls]").textContent = l.muted ? "Play" : "Stop"; };
    on(w => w === "loop" && show()); show();
  },
  drhint(el) {
    const show = () => { el.textContent = L.drhint[Math.round(P.drmode)] || ""; };
    onParam.set(el, k => k === "drmode" && show()); show();
  },
  drumpads(el) {
    el.innerHTML = ["Kick", "Snare", "Hat", "Open hat", "Clap", "Perc"].map((n, i) => `<button data-drum="${i}">${n}</button>`).join("") +
      `<button data-fill="1">Fill</button>`;
    el.onclick = e => { const b = e.target.closest("button"); if (!b) return;
      send(b.dataset.fill ? "drum fill\n" : `drum hit ${b.dataset.drum}\n`); };
  },
  tap(el) {
    const taps = [];
    el.onclick = () => { const n = performance.now(); if (taps.length && n - taps[taps.length - 1] > 2000) taps.length = 0;
      taps.push(n); if (taps.length > 5) taps.shift();
      if (taps.length > 1) set("bpm", Math.round(60000 / ((taps[taps.length - 1] - taps[0]) / (taps.length - 1)))); };
  },
  presets(el) {
    const show = () => { el.innerHTML = ST.presets.map((n, i) => `<button data-preset="${i}" class="${i === ST.current ? "on" : ""} ${n ? "" : "empty"}">
      <small>${String(i + 1).padStart(2, "0")}</small><b>${n ? esc(n) : "empty"}</b></button>`).join("") +
      `<button data-cmd="preset init" class="init"><small>--</small><b>New sound</b></button>`; };
    on(w => el.isConnected && w === "presets" && show()); show();
  },
  keyboard(el) {
    // C1..B8, drag the left/right handle to set lo / range, drag the middle to move
    const LOW = 24, OCT = 8, W = OCT * 7 * 10, WHITE = [0, 2, 4, 5, 7, 9, 11], BLACK = [[1, 0], [3, 1], [6, 3], [8, 4], [10, 5]];
    let html = `<svg viewBox="0 0 ${W} 60" preserveAspectRatio="none">`;
    for (let o = 0; o < OCT; o++) {
      WHITE.forEach((st, w) => html += `<rect class="wk" data-n="${LOW + o * 12 + st}" x="${(o * 7 + w) * 10}" y="0" width="10" height="60"/>`);
      BLACK.forEach(([st, w]) => html += `<rect class="bk" data-n="${LOW + o * 12 + st}" x="${(o * 7 + w) * 10 + 7}" y="0" width="6" height="36"/>`);
      html += `<text x="${o * 70 + 2}" y="56">C${o + 1}</text>`;
    }
    html += `<rect class="sel" y="0" height="60"/><rect class="h hl" y="0" width="3" height="60"/><rect class="h hr" y="0" width="3" height="60"/><rect class="cur" y="44" height="16" width="6"/></svg>`;
    el.innerHTML = html;
    const svg = el.firstChild, keys = [...svg.querySelectorAll("[data-n]")];
    const xOf = n => { const o = Math.floor((n - LOW) / 12), st = (n - LOW) % 12, wi = WHITE.indexOf(st);
      return wi >= 0 ? (o * 7 + wi) * 10 : (o * 7 + BLACK.find(b => b[0] === st)[1]) * 10 + 7; };
    const show = () => {
      const lo = Math.round(P.lo), hi = Math.min(LOW + OCT * 12 - 1, Math.round(P.lo + P.oct * 12));
      keys.forEach(k => k.classList.toggle("in", +k.dataset.n >= lo && +k.dataset.n <= hi));
      const x0 = xOf(lo), x1 = xOf(hi) + 8;
      svg.querySelector(".sel").setAttribute("x", x0); svg.querySelector(".sel").setAttribute("width", Math.max(2, x1 - x0));
      svg.querySelector(".hl").setAttribute("x", x0 - 1); svg.querySelector(".hr").setAttribute("x", x1 - 2);
    };
    const noteAt = e => { const r = svg.getBoundingClientRect(), x = (e.clientX - r.left) / r.width * W;
      return Math.max(LOW, Math.min(LOW + OCT * 12 - 1, LOW + Math.floor(x / 70) * 12 + [0, 2, 4, 5, 7, 9, 11][Math.min(6, Math.floor((x % 70) / 10))])); };
    let drag = null;
    svg.onpointerdown = e => { const n = noteAt(e), lo = P.lo, hi = P.lo + P.oct * 12;
      drag = Math.abs(n - lo) <= 2 ? "lo" : Math.abs(n - hi) <= 2 ? "hi" : (n > lo && n < hi) ? ["mv", n, lo] : (n < lo ? "lo" : "hi");
      svg.setPointerCapture(e.pointerId); svg.onpointermove(e); };
    svg.onpointermove = e => { if (!drag) return; const n = noteAt(e), lo = P.lo, hi = P.lo + P.oct * 12;
      if (drag === "lo" && n <= hi - 3) { set("lo", n); set("oct", (hi - n) / 12); }
      else if (drag === "hi" && n >= lo + 3) set("oct", (n - lo) / 12);
      else if (Array.isArray(drag)) { const nl = Math.max(LOW, Math.min(LOW + OCT * 12 - 1 - Math.round(P.oct * 12), drag[2] + n - drag[1])); set("lo", nl); }
      show(); };
    svg.onpointerup = () => drag = null;
    onParam.set(el, k => (k === "lo" || k === "oct") && show());
    animated.add(() => { const c = svg.querySelector(".cur"); if (ST.s1) { c.style.display = ""; c.setAttribute("x", xOf(Math.round(ST.s1.note)) + 2); } else c.style.display = "none"; });
    show();
  },
  s2slots(el) {
    const slots = [["s2tgt", "s2min", "s2max"], ["s2tgt2", "s2min2", "s2max2"], ["s2tgt3", "s2min3", "s2max3"]];
    el.innerHTML = slots.map(([t, mn, mx], i) => `<div class="slot"><div class="slot-h"><b>${i + 1}</b>${select(t, L.s2tgt.map(([, n], v) => [v, n]))}</div>
      <div data-w="s2bar" data-slot="${i}" class="s2bar"></div><div class="hint" data-w="s2from" data-slot="${i}"></div>${knobs([["s2start", "s2start2", "s2start3"][i], mn, mx], ["Starts at", "From", "To"])}${select(["s2curve", "s2curve2", "s2curve3"][i], L.curve, "Response")}</div>`).join("");
    el.querySelectorAll("[data-w=s2from]").forEach(f => { f._w = true; WIDGETS.s2from(f); });
    el.querySelectorAll("[data-w=s2bar]").forEach(b => { b._w = true; const [t, mn, mx] = slots[+b.dataset.slot];
      const st = ["s2start", "s2start2", "s2start3"][+b.dataset.slot];
      const cv = ["s2curve", "s2curve2", "s2curve3"][+b.dataset.slot];
      animated.add(() => { const z = P[st], x0 = s2Pos(), inZone = x0 >= z, xl = z > 0 ? Math.max(0, (x0 - z) / (1 - z)) : x0;
        const c = Math.round(P[cv]), x = c === 1 ? xl ** 3 : c === 2 ? 1 - (1 - xl) ** 3 : xl;
        const active = P[t] > 0.5 && inZone, lo = Math.min(P[mn], P[mx]), hi = Math.max(P[mn], P[mx]);
        b.style.setProperty("--lo", lo); b.style.setProperty("--hi", hi);
        b.style.setProperty("--x", P[mn] + (P[mx] - P[mn]) * x); b.classList.toggle("live", active && !!ST.s2 && ST.s2 !== "off"); b.classList.toggle("off", !active); }); });
  },
  s2from(el) {  // "starts below 210 mm" under each slot
    const i = +el.dataset.slot, show = () => el.textContent = P[S2START[i]] > 0.001
      ? `Starts ${P.s2inv > 0.5 ? "above" : "below"} ${s2StartMm(i)} mm (hand ${P.s2inv > 0.5 ? "higher" : "lower"} than that)` : "Whole range of the mod hand";
    onParam.set(el, k => [S2START[i], "s2inv", "s2near", "s2far"].includes(k) && show()); show(); },
  wtview(el) {  // drawn from the bank/morph setting, not from the audio
    const c = document.createElement("canvas"); el.appendChild(c);
    const shape = (bank, f, x) => { const T = 2 * Math.PI * x;
      if (bank === 0) { const sh = [Math.sin(T), 1 - 4 * Math.abs(x - 0.5) - 0, 1 - 2 * x, x < 0.5 ? 1 : -1, x < 0.3 ? 1 : -1, x < 0.2 ? 1 : -1, x < 0.12 ? 1 : -1, x < 0.06 ? 1 : -1]; return sh[f]; }
      if (bank === 1) { let s = 0; for (let h = 1; h < 12; h++) s += Math.sin(T * h) / h * Math.exp(-Math.pow((h * 110 - [300, 450, 570, 730, 660, 530, 390, 270][f]) / 250, 2)) * 3; return Math.max(-1.2, Math.min(1.2, s + 0.4 * Math.sin(T))); }
      if (bank === 2) { const n = [1, 2, 3, 5, 8, 13, 24, 48][f]; let s = 0; for (let h = 1; h <= n; h++) s += Math.sin(T * h) / Math.sqrt(h); return s / Math.sqrt(n) * 0.9; }
      const r = 1 + f * 0.5, t = x * r; return 2 * (t - Math.floor(t)) - 1; };
    const draw = () => { if (!el.isConnected) return; const [ctx, w, h] = fit(c); ctx.clearRect(0, 0, w, h);
      const bank = Math.round(P.wtbank), xf = P.wtpos * 7, f = Math.min(6, Math.floor(xf)), fr = xf - f;
      ctx.beginPath(); for (let i = 0; i <= 200; i++) { const x = i / 200, v = shape(bank, f, x) * (1 - fr) + shape(bank, f + 1, x) * fr;
        ctx.lineTo(x * w, h / 2 - v * h * 0.38); }
      ctx.strokeStyle = cssVar("--accent"); ctx.lineWidth = 2; ctx.stroke(); };
    onParam.set(el, k => (k === "wtbank" || k === "wtpos") && draw()); requestAnimationFrame(draw); new ResizeObserver(draw).observe(el);
  },
  knob(el) {  // rotary control: drag up/down (or scroll); value text below
    const k = el.dataset.k;
    el.innerHTML = `<svg viewBox="0 0 60 60"><circle cx="30" cy="30" r="22" class="kt"/><path class="kv"/><line x1="30" y1="30" x2="30" y2="12" class="kp"/></svg>
      <output data-v="${k}"></output><small>${el.dataset.label || (SL[k] || [k])[0]}</small>`;
    const svg = el.firstChild, arc = svg.querySelector(".kv"), ptr = svg.querySelector(".kp");
    const norm = () => { const s = +toSlider(k, P[k]), [, lo, hi] = PDEF[k]; return (SL[k] || [])[2] ? s / LOG_STEPS : (s - lo) / (hi - lo); };
    const show = () => { const n = Math.min(1, Math.max(0, norm())), a0 = -135, a1 = a0 + 270 * n, rad = a => (a - 90) * Math.PI / 180;
      const p = a => `${30 + 22 * Math.cos(rad(a))} ${30 + 22 * Math.sin(rad(a))}`;
      arc.setAttribute("d", `M ${p(a0)} A 22 22 0 ${a1 - a0 > 180 ? 1 : 0} 1 ${p(a1)}`);
      ptr.setAttribute("transform", `rotate(${a1} 30 30)`); };
    const setNorm = n => { n = Math.min(1, Math.max(0, n)); const [, lo, hi] = PDEF[k];
      set(k, (SL[k] || [])[2] ? fromSlider(k, n * LOG_STEPS) : lo + n * (hi - lo)); };
    let y0 = 0, n0 = 0;
    el.onpointerdown = e => { y0 = e.clientY; n0 = norm(); el.setPointerCapture(e.pointerId); el.onpointermove = ev => setNorm(n0 + (y0 - ev.clientY) / 160); };
    el.onpointerup = () => el.onpointermove = null;
    el.onwheel = e => { e.preventDefault(); setNorm(norm() - Math.sign(e.deltaY) * 0.02); };
    el.ondblclick = () => set(k, PDEF[k][0]);  // back to the default
    el.title = "Drag up/down or scroll · double-click = default";
    onParam.set(el, key => key === k && show()); show();
  },
  // Vertical hand gauge, because the hands move up and down: data-hand="1" (pitch: mm scale
  // with the note at each height, marker at the hand) or "2" (modulation: 0-100 %).
  // Top = far (hand high), bottom = near.
  vhand(el) {
    const h2 = el.dataset.hand === "2";
    el.classList.add("vh", h2 ? "vh2" : "vh1");
    el.innerHTML = `<div class="vh-col"><i></i></div><div class="vh-area"><div class="vh-ticks"></div>${h2 ? "" : `<div class="vh-mark"><span></span></div>`}</div>`;
    if (h2) el.querySelector(".vh-area").insertAdjacentHTML("beforeend", `<div class="vh-zones"></div>`);
    const ticks = el.querySelector(".vh-ticks"), fill = el.querySelector(".vh-col i"), mark = el.querySelector(".vh-mark"), zones = el.querySelector(".vh-zones");
    const n = +(el.dataset.ticks || (h2 ? 5 : 9));
    const build = () => {
      ticks.innerHTML = Array.from({ length: n }, (_, i) => { const f = 1 - i / (n - 1);  // f: 1 = top
        if (h2) return `<div style="top:${(1 - f) * 100}%"><b>${Math.round(P.s2near + f * (P.s2far - P.s2near))} mm</b></div>`;
        const mm = P.near + f * (P.far - P.near);
        let pos = 1 - (mm - P.near) / Math.max(1, P.far - P.near); if (P.inv > 0.5) pos = 1 - pos;
        return `<div style="top:${(1 - f) * 100}%"><b>${Math.round(mm)} mm</b><em>${noteName(P.lo + pos * P.oct * 12)}</em></div>`; }).join(""); };
    build();
    onParam.set(el, k => ["near", "far", "lo", "oct", "inv", "s2near", "s2far"].includes(k) && build());
    animated.add(() => {
      if (!el.isConnected) return;
      if (h2) {  // hand height like the pitch hand: near = bottom (zones are on the mod value, mirrored unless s2inv)
        const on = ST.s2 && ST.s2 !== "off", h = on ? Math.min(1, Math.max(0, (ST.s2.mm - P.s2near) / Math.max(1, P.s2far - P.s2near))) : 0;
        fill.style.height = (h * 100) + "%"; el.classList.toggle("idle", !on);
        // where each slot starts (s2start = mod value, mirrored unless s2inv), its band reaches to the "max" end
        const z = [["s2tgt", "s2start"], ["s2tgt2", "s2start2"], ["s2tgt3", "s2start3"]].map(([t, s], i) => {
          if (P[t] < 0.5 || P[s] <= 0.001) return "";
          const top = (1 - s2StartHeight(i)) * 100, band = P.s2inv > 0.5 ? `top:0;height:${top}%` : `top:${top}%;bottom:0`;
          return `<div class="vh-band" style="${band}"></div><div class="vh-zone" style="top:${top}%"><span>${i + 1} ${esc((L.s2tgt[P[t]] || [, ""])[1])} · ${s2StartMm(i)} mm</span></div>`; }).join("");
        if (zones.innerHTML !== z) zones.innerHTML = z; return; }
      const on = !!ST.s1, f = on ? Math.min(1, Math.max(0, (ST.s1.mm - P.near) / Math.max(1, P.far - P.near))) : 0;
      fill.style.height = (f * 100) + "%";
      mark.style.display = on ? "" : "none";
      if (on) { mark.style.top = ((1 - f) * 100) + "%"; mark.firstChild.textContent = `${ST.s1.mm} mm · ${ST.s1.name}`; }
      el.classList.toggle("idle", !on);
    });
  },
  export(el) { el.onclick = () => { const info = el.closest("div").parentElement.querySelector("[data-w=backupinfo]");
    exportAll(t => info && (info.textContent = t)); }; },
  import(el) { el.onchange = () => { const info = el.closest("div").parentElement.querySelector("[data-w=backupinfo]"), f = el.files[0]; if (!f) return;
    importAll(f, t => info && (info.textContent = t)).catch(e => info && (info.textContent = "Import failed: " + e.message)); el.value = ""; }; },
  oscinfo(el) { const show = () => el.textContent = ST.osc ? `Sending to ${ST.osc.target === "broadcast" ? "whole network" : ST.osc.target} · port ${ST.osc.port}` : "–"; on(w => w === "osc" && el.isConnected && show()); show(); },
  ma3info(el) { const show = () => { const m = ST.ma3; el.textContent = !m ? "Console: –" : m.ip === "-" ? "Console: no IP yet" :
      `Console: ${m.ip}:${m.port}${m.prefix !== "-" ? " · prefix " + m.prefix : ""} · page ${m.page || "current"}`; };
    on(w => w === "ma3" && el.isConnected && show()); show(); },
  ma3ipset(el) { el.onclick = () => { const v = el.parentElement.querySelector("[data-w=ma3ip]").value.trim(); if (v) cmd(`ma3 ip ${v}`); }; },
  ma3preset(el) { el.onclick = () => { const v = el.parentElement.querySelector("[data-w=ma3pre]").value.trim().replace(/^\/+|\/+$/g, ""); cmd(`ma3 prefix ${v || "none"}`); }; },
  hueroom(el) {  // room, zone or all lights of the bridge
    const show = () => { const rooms = ST.hueRooms || [], cur = ST.hue ? ST.hue.room : -1;
      if (!rooms.length) { el.innerHTML = `<button data-cmd="hue rooms">Load rooms</button>`; return; }
      el.innerHTML = `<select>${rooms.map(([id, n]) => `<option value="${id}"${id === cur ? " selected" : ""}>${esc(n)}</option>`).join("")}</select>`;
      el.querySelector("select").onchange = e => cmd(`hue room ${e.target.value}`); };
    on(w => w === "hue" && el.isConnected && show()); show();
  },
  hueinfo(el) { const show = () => el.textContent = ST.hue ? `Bridge: ${ST.hue.state}${ST.hue.ip !== "-" ? " · " + ST.hue.ip : ""}${ST.hue.lights ? " · " + ST.hue.lights + " lights" : ""}` : "Bridge: –"; on(w => w === "hue" && el.isConnected && show()); show(); },
  netinfo(el) { const show = () => el.textContent = ST.net ? `Board WiFi: ${ST.net.ap} (${ST.net.apIp}) · Home: ${ST.net.state === "off" ? "not set up" : ST.net.ssid + " · " + ST.net.state + (ST.net.ip !== "-" ? " · " + ST.net.ip : "")}` : "–"; on(w => w === "net" && el.isConnected && show()); show(); },
  wifiset(el) { el.onclick = () => { const r = el.closest(".row"), s = r.querySelector("[data-w=ssid]").value.trim(), p = r.querySelector("[data-w=pass]").value; if (s) cmd(`wifi\t${s}\t${p}`); }; },
  log(el) { const show = () => el.textContent = logLines.slice(-60).join("\n"); on(w => w === "log" && el.isConnected && show()); show(); },
};
on((what, key) => { if (what === "param") onParam.forEach((f, el) => el.isConnected ? f(key) : onParam.delete(el)); });

// Note trail (pitch over time), shared by several designs
function drawTrail(canvas, color) {
  const [ctx, w, h] = fit(canvas);
  ctx.clearRect(0, 0, w, h);
  const lo = P.lo, span = Math.max(1, P.oct * 12), hist = ST.history;
  ctx.strokeStyle = color || cssVar("--accent"); ctx.lineWidth = 2; ctx.lineJoin = "round";
  ctx.beginPath(); let pen = false;
  hist.forEach((n, i) => { const x = i / 119 * w; if (n == null) { pen = false; return; }
    const y = h - 4 - Math.min(1, Math.max(0, (n - lo) / span)) * (h - 8); pen ? ctx.lineTo(x, y) : ctx.moveTo(x, y); pen = true; });
  ctx.stroke();
}
