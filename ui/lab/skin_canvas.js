// "Spatial Instrument Canvas": visual canvas around the two hands. Lissajous and
// waveform pictures are drawn from the real hand positions and the selected waveform (the
// board sends no audio), labelled as visualisations.
SKINS.push({
  id: "canvas", name: "Spatial Canvas", by: "visual",
  css: `
  .skin-canvas { --bg:#05080d; --panel:#0c121b; --panel2:#111a26; --line:#1b2636; --text:#dce8f5; --muted:#647690;
    --accent:#19d5ef; --accent2:#ffbe55; --accent-soft:rgba(25,213,239,.15); --on-accent:#021317; --radius:12px; --kbd-in:#a8f1fb; --kbd-in-b:#0e8394; }
  .sk-canvas { padding:12px; background:radial-gradient(1200px 500px at 50% -10%, rgba(25,213,239,.08), transparent); }
  .sk-canvas .mono, .sk-canvas h3 { font-family:var(--mono); letter-spacing:.1em; text-transform:uppercase; }
  .cvtop { display:flex; flex-wrap:wrap; gap:10px; align-items:center; margin-bottom:10px; font:11px var(--mono); letter-spacing:.1em; color:var(--muted); }
  .cvtop b { color:var(--text); font-weight:500; } .cvtop .pill { background:var(--panel); border:1px solid var(--line); border-radius:6px; padding:6px 10px; }
  .cvtop .pill.hl { color:var(--accent2); border-color:#3a3020; } .cvtop .cy { background:var(--accent); color:var(--on-accent); border:0; border-radius:6px; padding:7px 12px; font:11px var(--mono); letter-spacing:.1em; cursor:pointer; }
  .cvtop select { width:auto; font:11px var(--mono); }
  .cvgrid { display:grid; grid-template-columns:1fr 2fr 1.1fr; gap:12px; align-items:start; }
  .cvp { background:var(--panel); border:1px solid var(--line); border-radius:var(--radius); padding:12px; margin-bottom:12px; }
  .cvp > h3 { display:flex; justify-content:space-between; margin:0 0 10px; font-size:11px; color:var(--muted); font-weight:500; }
  .cvp > h3 .hl { color:var(--accent2); } .cvp > h3 .cy { color:var(--accent); }
  .cvp h2 { display:flex; align-items:center; gap:8px; margin:0 0 10px; font:600 18px var(--font); }
  .cvp h2 .tag { font:10px var(--mono); color:var(--accent2); background:#2a2416; padding:2px 6px; border-radius:4px; letter-spacing:.1em; }
  .cvliss { width:100%; aspect-ratio:1.1; display:block; background:var(--well, #03060a); border-radius:8px; }
  .cvwave { width:100%; height:70px; display:block; }
  .cvsc { display:grid; grid-template-columns:repeat(3,1fr); gap:4px; } .cvsc button { font:11px var(--mono); letter-spacing:.08em; }
  .cveng { display:flex; justify-content:flex-end; gap:4px; } .cveng button { font:10px var(--mono); letter-spacing:.1em; background:none; border:0; color:var(--muted); padding:5px 8px; border-radius:4px; cursor:pointer; }
  .cveng button.on { background:var(--panel2); color:var(--accent); }
  .cvtri { display:grid; grid-template-columns:repeat(3,1fr); gap:8px; }
  .cvtri > div { background:var(--panel2); border-radius:8px; padding:10px; min-height:150px; }
  .cvtri small { display:flex; justify-content:space-between; font:10px var(--mono); letter-spacing:.1em; color:var(--muted); }
  .cvtri small b { color:var(--text); font-weight:500; }
  .cvtri canvas { width:100%; height:90px; display:block; }
  .cvbars { display:grid; grid-template-columns:repeat(9,1fr); gap:3px; align-items:end; height:90px; }
  .cvbars i { display:block; background:#1d2838; border-radius:2px; } .cvbars i.on { background:var(--accent2); } .cvbars i.on.w { background:var(--accent); }
  .cvhud { display:grid; grid-template-columns:1fr 1fr; gap:10px; }
  .pitch-right .cvhud > .cvhand:first-child { order:2; }
  .cvhand { background:var(--panel2); border-radius:10px; padding:12px; }
  .cvhand h4 { display:flex; justify-content:space-between; margin:0 0 8px; font:600 15px var(--font); }
  .cvhand h4 small { font:10px var(--mono); color:var(--accent); letter-spacing:.1em; }
  .cvhand .rd { display:flex; justify-content:space-between; align-items:flex-end; background:var(--well, #0a1018); border-radius:8px; padding:10px; }
  .cvhand .rd small { display:block; font:10px var(--mono); letter-spacing:.1em; color:var(--muted); }
  .cvhand .rd b { font:700 34px var(--mono); } .cvhand .rd .amb { color:var(--accent2); }
  .cvg { --vh-h:300px; --vh-bg:var(--well, #0a1018); margin-top:10px; }
  .cvgauge .tick { position:absolute; left:0; right:0; border-top:1px solid #152031; font:10px var(--mono); color:var(--muted); padding-left:8px; }
  .cvgauge .tick em { font-style:normal; position:absolute; left:64px; opacity:.7; }
  .cvgauge .col { position:absolute; left:50%; width:22px; margin-left:-11px; top:10px; bottom:10px; background:#141d2a; border-radius:11px; overflow:hidden; }
  .cvgauge .col i { position:absolute; left:0; right:0; bottom:0; height:0; border-radius:11px; background:linear-gradient(0deg,var(--accent),#7ee8f6); }
  .cvhand.h2 .cvgauge .col i { background:linear-gradient(0deg,var(--accent2),var(--accent)); }
  .cvgauge .mark { position:absolute; left:8%; right:8%; border-top:2px solid var(--accent); transition:top .08s linear; }
  .cvgauge .mark span { position:absolute; right:0; top:-11px; background:var(--accent); color:var(--on-accent); font:10px var(--mono); padding:2px 6px; border-radius:4px; }
  .cvtg { position:absolute; right:10px; display:flex; align-items:center; gap:8px; font:11px var(--mono); }
  .cvtg span { background:#141d2a; border:1px solid var(--line); border-radius:4px; padding:4px 8px; }
  .cvhudbtn { display:grid; grid-template-columns:1fr 1fr; gap:6px; margin-top:8px; } .cvhudbtn .switch span { font:10px var(--mono); letter-spacing:.1em; }
  .cvhudbtn button { font:10px var(--mono); letter-spacing:.1em; padding:9px; border-radius:6px; border:1px solid var(--line); background:var(--well, #0a1018); color:var(--muted); cursor:pointer; }
  .cvhudbtn button.on { background:var(--accent); color:var(--on-accent); border-color:var(--accent); }
  .cvhand.h2 .cvhudbtn button.on { background:var(--accent2); border-color:var(--accent2); }
  .cvrack .rk { border-left:3px solid var(--line); background:var(--panel2); border-radius:8px; padding:10px; margin-bottom:8px; }
  .cvrack .rk.on { border-left-color:var(--accent2); } .cvrack .rk:nth-child(even).on { border-left-color:var(--accent); }
  .cvrack .rk h4 { display:flex; align-items:center; gap:8px; margin:0; font:600 14px var(--font); cursor:pointer; }
  .cvrack .rk h4 .tg { width:14px; height:14px; border-radius:50%; border:2px solid var(--muted); background:none; padding:0; cursor:pointer; }
  .cvrack .rk h4 .tg.on { background:var(--accent2); border-color:var(--accent2); }
  .cvrack .rk h4 small { margin-left:auto; font:10px var(--mono); color:var(--muted); letter-spacing:.08em; }
  .cvrack .knobs { display:flex; justify-content:space-around; margin-top:8px; }
  .cvrack .knob svg { width:44px; height:44px; } .cvrack .kt { fill:var(--well, #0a1018); stroke:#1d2838; stroke-width:4; }
  .cvrack .kv { fill:none; stroke:var(--accent2); stroke-width:4; stroke-linecap:round; } .cvrack .kp { stroke:var(--text); stroke-width:3; stroke-linecap:round; }
  .cvrack .rk.off .knobs { opacity:.35; }
  .cvarp { display:flex; flex-wrap:wrap; align-items:center; gap:10px; margin-bottom:10px; }
  .cvarp .seg button { font:11px var(--mono); }
  .cvdrawer { position:fixed; top:38px; right:0; bottom:0; width:min(440px,100%); background:var(--panel); border-left:1px solid var(--line); z-index:50; transform:translateX(100%); transition:transform .25s; overflow-y:auto; padding:16px; }
  .cvdrawer.open { transform:none; box-shadow:-20px 0 40px rgba(0,0,0,.6); }
  .cvdrawer h2 { display:flex; justify-content:space-between; margin:0; font:600 16px var(--font); } .cvdrawer h2 button { background:none; border:0; color:var(--muted); font-size:18px; cursor:pointer; }
  .cvdrawer h3 { font:11px var(--mono); letter-spacing:.12em; color:var(--accent2); margin:18px 0 6px; }
  .viz { font:9px var(--mono); color:var(--muted); letter-spacing:.1em; }
  .cvgrid > div, .cvhud > div, .cvtri > div { min-width:0; }
  @media (max-width:1150px) { .cvgrid { grid-template-columns:1fr } .cvliss { aspect-ratio:1.6 } }
  @media (max-width:700px) { .cvhud, .cvtri { grid-template-columns:1fr } .cveng { flex-wrap:wrap; justify-content:flex-start } .cvgauge { height:220px } }
  `,
  render() {
    const engines = [["SYNTH", [0, 1, 2, 3, 4]], ["WAVETABLE MORPH", [20]], ["ORGAN 9-DRAW", [21]], ["PHYS-MODEL", [10, 11, 12, 13, 14, 15, 16, 17, 18, 19]], ["INSTRUMENT", [5, 6, 7, 8, 9]]];
    this.engines = engines;
    const rackKnobs = { oct: ["sub1", "sub2", "up1"], drive: ["drive"], amp: ["ampgain", "amptone"], form: ["fvowel", "fmix"], crush: ["crbits", "crrate"], wah: ["wahsens", "wahres"], filt: ["cut", "res", "fldepth"],
      phas: ["phrate", "phdepth", "phfb"], chor: ["chmix", "chrate", "chdepth"], vib: ["vibd", "vibr"], trem: ["trdepth", "trrate"], leslie: ["ldepth"],
      echo: ["dmix", "dtime", "dfb"], rev: ["rmix", "rsize", "shimmer"] };
    return `<style>${this.css}</style>
    <div class="cvtop"><span class="pill">● <b data-s="conn"></b></span><span class="pill">SENSORS: <b>2× VL53L0X TOF · 940 nm</b></span>
      <span class="pill">PITCH: <b data-s="cm"></b> · MOD: <b data-s="s2mm"></b></span>
      <span class="pill hl">SCALE SNAP: <span data-w="cvscale"></span></span>
      <select data-w="cvpreset"></select><span class="pill">BPM <b data-v="bpm"></b></span><button class="cy" data-w="cvgear">⚙ SETTINGS</button></div>
    <div class="cvgrid">
      <div>
        <div class="cvp"><h3><span>⫶ Lissajous phasor beam</span><span class="viz">VISUALISATION · S1 × S2</span></h3><canvas class="cvliss" data-w="cvliss"></canvas></div>
        <div class="cvp"><h3><span>Wave time-domain</span><span class="cy" data-s="wave"></span></h3><canvas class="cvwave" data-w="cvwave"></canvas>
          <h3 style="margin-top:12px"><span>Micro-tonal interval engine</span></h3><div class="cvsc seg" data-p="scale">${L.scale.map((s, i) => `<button data-val="${i}">${s.toUpperCase()}</button>`).join("")}</div>
          ${slider("glide", "Glide (portamento)")}</div>
        <div class="cvp"><h3><span>Optical field</span><span class="cy" data-w="cvzone"></span></h3>${knobs(["near", "far"])}</div>
      </div>
      <div>
        <div class="cvp"><h2>● Orbital Synthesis Engine <span class="tag">ESP32-S3</span></h2>
          <div class="cveng" data-w="cveng">${engines.map(([n], i) => `<button data-eng="${i}">${n}</button>`).join("")}</div>
          <div data-w="cvwaves" style="margin:8px 0"></div>
          <div class="cvtri">
            <div><small>MORPH INDEX <b data-w="cvwv"></b></small><canvas data-w="cvmorph"></canvas><small>BANK <b data-v="wtbank"></b></small></div>
            <div><small>TONEWHEEL DRAWBARS <b data-w="cvreg"></b></small><div class="cvbars" data-w="cvbars"></div><small>PERC <b data-w="cvperc"></b></small></div>
            <div><small>ADSR SHAPER <b data-w="cvadsrv"></b></small><canvas data-w="adsr" class="adsr" style="height:90px"></canvas><small>CURVE <b>EXP</b></small></div></div>
          <details style="margin-top:8px"><summary class="viz" style="cursor:pointer">EDIT ENGINE</summary>${SEC.instrumentExtras()}${rows(["vol", ["if", "notSynth", ["decay"]], "att", "dec", "sus", "rel", "fenv"])}</details></div>
        <div class="cvp"><h2>((·)) Gestural Flight HUD <span class="tag">RANGE <span data-v="near"></span> – <span data-v="far"></span></span></h2>
          <div class="cvhud">
            <div class="cvhand"><h4>● Hand 1: Pitch <small>OPTICAL TOF</small></h4>
              <div class="rd"><div><small>NOTE VALUE</small><b data-s="note"></b></div><div style="text-align:right"><small>FREQUENCY</small><b class="amb" data-s="hz"></b></div></div>
              ${vhand(1, "cvg")}
              <div class="cvhudbtn">${sw("mute", "GATE MUTE")}${sw("hold", "HOLD")}</div></div>
            <div class="cvhand h2"><h4>● Hand 2: Modulation <small>3-ORBIT ROUTER</small></h4>
              <div class="rd"><div><small>EXPRESSION ENERGY</small><b class="amb" data-s="s2pct"></b></div><div style="text-align:right"><small>ACTIVE TARGETS</small><b data-w="cvntg"></b></div></div>
              ${vhand(2, "cvg")}
              <div class="cvhudbtn">${sw("s2inv", "INVERT RANGE")}${sw("flfo", "FILTER AUTO-LFO")}</div></div></div></div>
      </div>
      <div>
        <div class="cvp cvrack"><h2>☰ Vertical FX Rack <span class="tag"><span data-s="pedalsOn"></span> ACTIVE</span></h2>
          ${PEDALS.map(p => `<div class="rk" data-rk="${p.sw}"><h4>${sw(p.sw)}<span data-rkopen="${p.id}">${p.name.toUpperCase()}</span><small data-w="cvsum" data-id="${p.id}"></small></h4>
            <div class="knobs">${(rackKnobs[p.id] || []).map(k => knob(k)).join("")}</div><div data-rkp="${p.id}" hidden>${SEC.pedal(p)}</div></div>`).join("")}</div>
        <div class="cvp"><h3><span>💡 Hue immersion bridge</span><span class="cy" data-w="cvhue"></span></h3>${rows([["seg", "hue", ["Off", "On"]], ["seg", "huemode", L.huemode], "huebri"])}</div>
      </div>
    </div>
    <div class="cvp"><h3><span>▥ Zoomable keyboard expression ribbon</span><span>VIEW WINDOW: <b data-s="range"></b> · TUNING A4 = 440 Hz (12-TET)</span></h3>${SEC.keyboard()}</div>
    <div class="cvp"><h3><span>● Gesture-driven 16-step arpeggiator</span><span>DIV <span data-w="cvdiv"></span></span></h3>
      <div class="cvarp">${seg("arp", L.arp)}${tgl("rsync", "ON THE BEAT")}</div><div data-w="steps" class="steps"></div>
      <div data-if="arpOn">${rows([["seg", "arpdiv", L.arpdiv], ["if", "arpChord", [["select", "chord", L.chord, "Chord"], "arpoct"]], "gate", "rlen"])}</div><div class="actions"><button data-cmd="dice pattern">🎲 Dice: new pattern</button></div></div>
    <aside class="cvdrawer" data-w="cvdrawer"><h2>Settings <button data-w="cvclose">✕</button></h2>
      <h3>TEMPO & METRONOME</h3>${SEC.tempo()}<h3>PITCH</h3>${SEC.pitch()}<h3>MOD HAND TARGETS</h3>${SEC.modSlots()}<h3>PRESETS</h3>${SEC.presets()}
      <h3>MIDI</h3>${SEC.midi()}<h3>DISPLAY & BOARD</h3>${SEC.device()}<h3>WIFI</h3>${SEC.wifi()}<h3>HUE</h3>${SEC.hue()}
      <h3>SENSORS</h3>${SEC.sensors()}<h3>OSC & GRANDMA3</h3>${SEC.osc()}<h3>LOG</h3>${SEC.log()}</aside>`;
  },
  mount(root) {
    const $ = s => root.querySelector(s);
    const dr = $("[data-w=cvdrawer]"); $("[data-w=cvgear]").onclick = () => dr.classList.add("open"); $("[data-w=cvclose]").onclick = () => dr.classList.remove("open");
    const ps = $("[data-w=cvpreset]");
    this.fill = () => { ps.innerHTML = `<option value="-1">PRESET —</option>` + ST.presets.map((n, i) => n ? `<option value="${i}">P${i + 1} ${esc(n.toUpperCase())}</option>` : "").join(""); ps.value = ST.current; };
    ps.onchange = () => +ps.value >= 0 && cmd(`preset load ${ps.value}`); this.fill();
    const eng = $("[data-w=cveng]"), waves = $("[data-w=cvwaves]");
    const showEng = (i, user) => { eng.querySelectorAll("button").forEach(b => b.classList.toggle("on", +b.dataset.eng === i));
      const ids = this.engines[i][1]; waves.innerHTML = ids.length > 1 ? `<div class="seg" data-p="wave">${ids.map(w => `<button data-val="${w}">${L.wave[w]}</button>`).join("")}</div>` : "";
      if (user && ids.length === 1) set("wave", ids[0]); update("wave", root); };
    eng.onclick = e => { const b = e.target.closest("[data-eng]"); if (b) showEng(+b.dataset.eng, true); };
    const w = Math.round(P.wave); showEng(w === 22 ? 0 : w === 20 ? 1 : w === 21 ? 2 : w >= 10 ? 3 : w >= 5 ? 4 : 0);
    root.querySelector(".cvrack").addEventListener("click", e => { const t = e.target.closest("[data-rkopen]"); if (t) { const p = root.querySelector(`[data-rkp="${t.dataset.rkopen}"]`); p.hidden = !p.hidden; } });
    Object.assign(this, { liss: $("[data-w=cvliss]"), wave: $("[data-w=cvwave]"), morph: $("[data-w=cvmorph]"), bars: $("[data-w=cvbars]"),
      wv: $("[data-w=cvwv]"), reg: $("[data-w=cvreg]"), perc: $("[data-w=cvperc]"), adsrv: $("[data-w=cvadsrv]"), ntg: $("[data-w=cvntg]"), scale: $("[data-w=cvscale]"),
      zone: $("[data-w=cvzone]"), hue: $("[data-w=cvhue]"), div: $("[data-w=cvdiv]"), sums: [...root.querySelectorAll("[data-w=cvsum]")], racks: [...root.querySelectorAll("[data-rk]")], ph: 0 });
  },
  onEvent(w) { if (w === "presets" && this.fill) this.fill(); },
  waveAt(x) {  // picture of the selected waveform (not the audio)
    const w = Math.round(P.wave), T = 2 * Math.PI * x;
    if (w === 1) return 1 - 4 * Math.abs(x - 0.5); if (w === 2) return 1 - 2 * x; if (w === 3) return x < 0.5 ? 0.8 : -0.8;
    if (w === 4) return (Math.sin(T) + 0.5 * Math.sin(2 * T) + 0.25 * Math.sin(3 * T)) / 1.75;
    if (w === 21) { const r = [0.5, 1.5, 1, 2, 3, 4, 5, 6, 8]; let s = 0, a = 0; r.forEach((h, i) => { const l = P["db" + (i + 1)] > 0 ? Math.pow(10, (P["db" + (i + 1)] - 8) * 3 / 20) : 0; s += l * Math.sin(T * h * 2); a += l; }); return a ? s / a * 1.4 : 0; }
    if (w === 20) { const f = P.wtpos; return (1 - f) * Math.sin(T) + f * (x < 0.5 ? 0.9 : -0.9); }
    return Math.sin(T) * Math.exp(-x * (w >= 5 ? 2 : 0));
  },
  frame(t) {
    if (!this.liss || !this.liss.isConnected) return;
    // Lissajous: x/y frequencies from the two hands
    { const [ctx, w, h] = fit(this.liss); ctx.fillStyle = "rgba(3,6,10,.35)"; ctx.fillRect(0, 0, w, h);
      const a = 1 + Math.round(s1Pos() * 4), b = 1 + Math.round(s2Pos() * 3) + (ST.s2 ? 0 : 1), amp = ST.s1 ? 0.42 : 0.18; this.ph += 0.012;
      [[cssVar("--accent"), 0], [cssVar("--accent2"), 1.3]].forEach(([c, o]) => { ctx.beginPath();
        for (let i = 0; i <= 400; i++) { const s = i / 400 * 2 * Math.PI; ctx.lineTo(w / 2 + Math.sin(a * s + this.ph + o) * w * amp, h / 2 + Math.sin(b * s) * h * amp); }
        ctx.strokeStyle = c; ctx.lineWidth = 1.5; ctx.shadowColor = c; ctx.shadowBlur = 8; ctx.stroke(); }); ctx.shadowBlur = 0; }
    { const [ctx, w, h] = fit(this.wave); ctx.clearRect(0, 0, w, h); ctx.beginPath();
      for (let i = 0; i <= 240; i++) { const x = i / 240, cyc = (x * 2 + t / 4000) % 1; ctx.lineTo(x * w, h / 2 - this.waveAt(cyc) * h * 0.38); }
      ctx.strokeStyle = cssVar("--accent"); ctx.lineWidth = 2; ctx.stroke(); }
    { const [ctx, w, h] = fit(this.morph); ctx.clearRect(0, 0, w, h); ctx.beginPath(); const f = P.wtpos;
      for (let i = 0; i <= 120; i++) { const x = i / 120; ctx.lineTo(x * w, h / 2 - ((1 - f) * Math.sin(x * 6 * Math.PI) + f * Math.sign(Math.sin(x * 6 * Math.PI)) * 0.8) * h * 0.3); }
      ctx.strokeStyle = cssVar("--accent2"); ctx.lineWidth = 2; ctx.stroke(); ctx.fillStyle = cssVar("--accent2"); ctx.beginPath(); ctx.arc(f * w, h / 2, 5, 0, 7); ctx.fill(); }
    const bars = Array.from({ length: 9 }, (_, i) => { const v = Math.round(P["db" + (i + 1)]); return `<i class="${v ? "on" : ""} ${i === 8 ? "w" : ""}" style="height:${8 + v * 11.5}%"></i>`; }).join("");
    if (this.bars.innerHTML !== bars) this.bars.innerHTML = bars;
    const set1 = (el, s) => { if (el.textContent !== s) el.textContent = s; };
    set1(this.wv, "WAVE " + (P.wtpos * 7).toFixed(2)); set1(this.reg, Array.from({ length: 9 }, (_, i) => Math.round(P["db" + (i + 1)])).join("").replace(/(..)(....)(...)/, "$1 $2 $3"));
    set1(this.perc, L.perc[Math.round(P.perc)].toUpperCase() + (P.perc > 0.5 ? (P.percfast > 0.5 ? " FAST" : " SLOW") : ""));
    set1(this.adsrv, `A:${Math.round(P.att)} D:${Math.round(P.dec)} S:${Math.round(P.sus * 100)} R:${Math.round(P.rel)}`);
    const tg = ["s2tgt", "s2tgt2", "s2tgt3"].filter(k => P[k] > 0.5).length; set1(this.ntg, tg + " LINKED");
    set1(this.scale, L.scale[Math.round(P.scale)].toUpperCase()); set1(this.div, (L.arpdiv.find(([v]) => v === Math.round(P.arpdiv)) || [0, ""])[1]);
    set1(this.zone, !ST.s1 ? "PITCH: NO HAND" : ST.s1.status === 0 ? "ZONE 1: REFLECTION OK" : "ZONE 1: WEAK SIGNAL");
    set1(this.hue, ST.hue ? ST.hue.state.toUpperCase() : "–");
    this.sums.forEach(s => { const p = PEDALS.find(x => x.id === s.dataset.id); set1(s, P[p.sw] > 0.5 ? pedalSummary(p).toUpperCase() : "BYPASS"); });
    this.racks.forEach(r => { const on = P[r.dataset.rk] > 0.5; r.classList.toggle("on", on); r.classList.toggle("off", !on); });
  },
});
