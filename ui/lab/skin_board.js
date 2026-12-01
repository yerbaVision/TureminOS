// "Signal Flow Board": three columns (Optical input · Sound engine · FX stomp
// chain), master routing below. Only real values: the mock-up's latency/24-bit/DAC/limiter
// figures are replaced by what the instrument actually has.
SKINS.push({
  id: "board", name: "Flow Board", by: "three columns", meter: true,
  css: `
  .skin-board { --bg:#0a0e15; --panel:#111722; --panel2:#171f2d; --line:#232d3e; --text:#d9e4f2; --muted:#6f7e96;
    --accent:#18d4ee; --accent2:#ffc46b; --accent-soft:rgba(24,212,238,.15); --on-accent:#03161a; --radius:10px; --kbd-in:#9eeefa; --kbd-in-b:#0d7f90;
    --font: "Inter", -apple-system, "Segoe UI", sans-serif; }
  .sk-board { padding:12px; font-size:13px; }
  .sk-board .mono, .sk-board h2, .sk-board h3, .sk-board label span { font-family:var(--mono); letter-spacing:.08em; text-transform:uppercase; }
  .bdtop { display:flex; flex-wrap:wrap; align-items:center; gap:10px; margin-bottom:10px; }
  .bdtop > * { max-width:100%; } .bdpst { flex-wrap:wrap; } .sk-board { overflow-x:hidden; }
  .bdlogo { font:700 22px var(--font); } .bdlogo small { font:10px var(--mono); color:var(--muted); letter-spacing:.15em; margin-left:6px; }
  .bdpill { display:flex; align-items:center; gap:8px; background:var(--panel); border:1px solid var(--line); border-radius:8px; padding:6px 10px;
    font:11px var(--mono); letter-spacing:.08em; color:var(--muted); }
  .bdpill b { color:var(--text); font-weight:500; } .bdpill .hl { color:var(--accent2); }
  .bdpill .led { width:7px; height:7px; border-radius:50%; background:var(--muted); display:inline-block; }
  .bdpill .led.on { background:var(--accent); box-shadow:0 0 6px var(--accent); }
  .bdpst button { background:none; border:0; color:var(--muted); font:12px var(--mono); padding:2px 5px; cursor:pointer; border-radius:4px; }
  .bdpst button.on { color:var(--bg); background:var(--accent); } .bdpst button.empty { opacity:.3; }
  .bdpst .store { color:var(--accent2); background:var(--panel2); }
  .bdtap { background:var(--panel2); border:0; color:var(--accent2); font:11px var(--mono); padding:3px 8px; border-radius:4px; cursor:pointer; }
  .bdvol input { width:90px; }
  .bdgear { margin-left:auto; background:var(--panel); border:1px solid var(--line); border-radius:8px; width:36px; height:32px; cursor:pointer; color:var(--text); }
  .bdsub { display:flex; flex-wrap:wrap; align-items:center; gap:14px; padding:8px 4px 12px; font:11px var(--mono); letter-spacing:.1em; color:var(--muted); border-bottom:1px solid var(--line); margin-bottom:12px; }
  .bdsub b { color:var(--text); font-weight:500; } .bdsub .hl { color:var(--accent2); }
  .bdsub .panic { margin-left:auto; background:var(--panel2); border:1px solid var(--line); color:var(--accent2); font:11px var(--mono); letter-spacing:.1em; padding:6px 10px; border-radius:6px; cursor:pointer; }
  .bdcols { display:grid; grid-template-columns:repeat(3,1fr); gap:12px; align-items:start; }
  .bdcol { background:var(--panel); border:1px solid var(--line); border-radius:12px; padding:14px; }
  .bdcol > h2 { display:flex; align-items:center; gap:8px; margin:0 0 12px; font:600 17px var(--font); letter-spacing:.02em; text-transform:none; }
  .bdcol > h2 .tag { margin-left:auto; font:11px var(--mono); color:var(--accent2); background:var(--panel2); padding:3px 8px; border-radius:4px; letter-spacing:.08em; }
  .bdcard { background:var(--panel2); border:1px solid var(--line); border-radius:10px; padding:12px; margin-bottom:10px; }
  .bdcard h3 { display:flex; justify-content:space-between; margin:0 0 8px; font-size:11px; color:var(--muted); font-weight:500; }
  .bdcard h3 .live { color:var(--accent); } .bdcard h3 .live::before { content:"● "; }
  .bdcard h3 .hl { color:var(--accent2); }
  .bdread { display:grid; grid-template-columns:repeat(3,1fr); gap:6px; }
  .bdread small { display:block; font:10px var(--mono); letter-spacing:.1em; color:var(--muted); }
  .bdread b { font:500 20px var(--mono); } .bdread .big { font-size:30px; } .bdread .amb { color:var(--accent2); }
  .bdtrail { width:100%; height:100%; min-height:200px; display:block; background:rgba(0,0,0,.25); border-radius:6px; }
  .bds1g { display:grid; grid-template-columns:1fr 150px; gap:8px; margin:8px 0; --vh-h:220px; --vh-bg:rgba(0,0,0,.25); }
  .bds2g { display:grid; grid-template-columns:90px 1fr; gap:10px; align-items:start; --vh-h:170px; --vh-bg:rgba(0,0,0,.25); }
  .bds2g .bdchips { flex-direction:column; align-items:flex-start; }
  .bdbtns { display:flex; gap:6px; align-items:center; }
  .bdbtns .tgl { font:11px var(--mono); letter-spacing:.1em; padding:5px 10px; }
  .bdbtns .tgl.on { color:var(--bg); }
  .bdgrad { height:10px; border-radius:5px; background:var(--panel); overflow:hidden; margin:6px 0 10px; }
  .bdgrad i { display:block; height:100%; width:0; background:linear-gradient(90deg,#3a4a5e,var(--accent2)); border-radius:5px; }
  .bdchips { display:flex; flex-wrap:wrap; gap:6px; }
  .bdchips span { font:11px var(--mono); background:var(--panel); border:1px solid var(--line); border-radius:4px; padding:4px 8px; color:var(--muted); }
  .bdchips span b { color:var(--text); font-weight:500; } .bdchips span::before { content:"●"; margin-right:5px; color:var(--accent); }
  .bdchips span:nth-child(2)::before { color:var(--accent2); } .bdchips span:nth-child(3)::before { color:#ff8a9a; }
  .bdassign { font:11px var(--mono); letter-spacing:.1em; background:var(--panel); border:1px solid var(--line); color:var(--muted); padding:4px 8px; border-radius:4px; cursor:pointer; margin-top:8px; }
  .bdtabs { display:grid; grid-template-columns:repeat(3,1fr); gap:6px; margin-bottom:10px; }
  .bdtabs button { font:11px var(--mono); letter-spacing:.1em; padding:8px 4px; border-radius:6px; background:var(--panel2); border:1px solid var(--line); color:var(--muted); cursor:pointer; }
  .bdtabs button.on { background:var(--accent); color:var(--on-accent); border-color:var(--accent); }
  .bdframes { display:grid; grid-template-columns:repeat(8,1fr); gap:4px; align-items:end; height:70px; margin:6px 0; }
  .bdframes i { display:block; background:#2a3446; border-radius:3px; }
  .bdframes i.cur { background:var(--accent); } .bdframes i.near { background:var(--accent2); }
  .bdknobs { display:grid; grid-template-columns:repeat(4,1fr); gap:6px; }
  .bdknobs .kt { fill:none; stroke:#253044; stroke-width:5; } .bdknobs .kv { fill:none; stroke:var(--accent); stroke-width:5; stroke-linecap:round; }
  .bdknobs .knob:nth-child(2) .kv, .bdknobs .knob:nth-child(4) .kv { stroke:var(--accent2); }
  .bdknobs .kp { stroke:var(--text); stroke-width:3; stroke-linecap:round; }
  .bdadsrv { display:flex; gap:12px; font:12px var(--mono); color:var(--muted); } .bdadsrv b { color:var(--text); font-weight:500; }
  .bdped { display:grid; grid-template-columns:44px 1fr 90px 32px; align-items:center; gap:8px; background:var(--panel2); border:1px solid var(--line); border-radius:10px; padding:10px; margin-bottom:8px; }
  .bdped .pw { width:32px; height:32px; border-radius:50%; border:3px solid #34404f; background:var(--panel); cursor:pointer; padding:0; position:relative; }
  .bdped .pw::after { content:""; position:absolute; inset:7px; border-radius:50%; background:#34404f; }
  .bdped .pw.on { border-color:var(--accent); box-shadow:0 0 10px var(--accent-soft); } .bdped .pw.on::after { background:var(--accent); }
  .bdped:nth-child(even) .pw.on { border-color:var(--accent2); } .bdped:nth-child(even) .pw.on::after { background:var(--accent2); }
  .bdped b { font:600 12px var(--mono); letter-spacing:.1em; text-transform:uppercase; display:block; }
  .bdped small { color:var(--muted); font-size:12px; }
  .bdped .mini .knob { flex-direction:row; gap:6px; } .bdped .mini .knob svg { width:38px; height:38px; } .bdped .mini .knob small { display:none; }
  .bdped .ed { background:var(--panel); border:1px solid var(--line); color:var(--muted); border-radius:6px; height:32px; cursor:pointer; }
  .bdped .params { grid-column:1/-1; }
  .bdped.off b, .bdped.off small { opacity:.45; }
  .bdmaster { display:grid; grid-template-columns:auto 1fr auto auto; gap:14px; align-items:center; margin-top:12px; background:var(--panel); border:1px solid var(--line); border-radius:12px; padding:14px; }
  .bdmaster h2 { margin:0; font:600 17px var(--font); } .bdmaster p { margin:2px 0 0; color:var(--muted); font-size:12px; }
  .bdmeter { display:grid; grid-template-columns:24px 1fr 70px; align-items:center; gap:8px; font:12px var(--mono); color:var(--muted); }
  .bdmeter .seg { display:grid; grid-template-columns:repeat(24,1fr); gap:2px; height:16px; }
  .bdmeter .seg i { background:#1c2533; border-radius:1px; } .bdmeter .seg i.on { background:var(--accent); } .bdmeter .seg i.on.w { background:var(--accent2); } .bdmeter .seg i.on.r { background:#ff9a3d; }
  .bdbox { background:var(--panel2); border:1px solid var(--line); border-radius:8px; padding:10px 12px; font:11px var(--mono); letter-spacing:.1em; color:var(--muted); text-align:center; }
  .bdbox b { display:block; margin-top:6px; padding:4px 8px; border-radius:4px; color:var(--muted); background:var(--panel); }
  .bdbox b.on { background:var(--accent); color:var(--on-accent); }
  .bdfoot { display:flex; justify-content:space-between; flex-wrap:wrap; gap:10px; margin-top:16px; padding-top:10px; border-top:1px solid var(--line); font:10px var(--mono); letter-spacing:.14em; color:var(--muted); }
  .bddrawer { position:fixed; top:38px; right:0; bottom:0; width:min(440px,100%); background:var(--panel); border-left:1px solid var(--line); z-index:50;
    transform:translateX(100%); transition:transform .25s; overflow-y:auto; padding:16px; }
  .bddrawer.open { transform:none; box-shadow:-20px 0 40px rgba(0,0,0,.5); }
  .bddrawer h2 { display:flex; justify-content:space-between; margin:0 0 10px; font:600 16px var(--font); }
  .bddrawer h2 button { background:none; border:0; color:var(--muted); font-size:18px; cursor:pointer; }
  .bddrawer h3 { font:11px var(--mono); letter-spacing:.12em; color:var(--accent2); margin:18px 0 6px; }
  @media (max-width:1000px) { .bdcols { grid-template-columns:1fr } .bdmaster { grid-template-columns:auto 1fr } }
  `,
  render() {
    const pills = `<span class="bdpill" data-w="bdled"></span>`;
    return `<style>${this.css}</style>
    <div class="bdtop"><div class="bdlogo">Turemin<small>DSP·LAB</small></div>
      <div class="bdpill"><span class="led on" data-w="bdconn"></span><b data-s="conn"></b> · ESP32-S3 · <span class="hl">44.1kHz / 16b</span></div>
      <div class="bdpill bdpst" data-w="bdpst"></div>
      <div class="bdpill">BPM <b data-v="bpm"></b><button class="bdtap" data-w="tap">TAP</button></div>
      <div class="bdpill bdvol">VOL <input type="range" data-p="vol" ${sliderAttrs("vol")}><b data-v="vol"></b></div>
      ${pills}<button class="bdgear" data-w="bdgear" title="Settings">⚙</button></div>
    <div class="bdsub"><span>SIGNAL FLOW: <b>MONO PATH</b></span><span>·</span><span>CLOCK: <span class="hl">INTERNAL <span data-v="bpm"></span></span></span>
      <button class="panic" data-w="bdpanic">⏻ ALL PEDALS OFF</button><span>PRESET: <b data-s="preset"></b></span></div>
    <div class="bdcols">
      <section class="bdcol"><h2>◉ 01. Optical Input<span class="tag">DUAL VL53L0X</span></h2>
        <div class="bdcard"><h3>Sensor 1 // pitch <span class="live" data-s="s1state"></span></h3>
          <div class="bdread"><div><small>TARGET NOTE</small><b class="big" data-s="note"></b></div><div><small>HERTZ</small><b data-s="hz"></b></div><div><small>ALTITUDE</small><b class="amb" data-s="cm"></b></div></div>
          <div class="bds1g"><canvas class="bdtrail" data-w="bdtrail"></canvas>${vhand(1)}</div>
          <div class="bdbtns">${tgl("hold", "HOLD")}${tgl("mute", "MUTE")}<span style="margin-left:auto" class="mono">${tgl("dive", "DIVE ON RELEASE")}</span></div></div>
        <div class="bdcard"><h3>Sensor 2 // modulation <span class="hl" data-s="s2pct"></span></h3>
          <div class="bds2g">${vhand(2)}<div class="bdchips" data-w="bdchips"></div></div>
          <button class="bdassign" data-w="bdassign">+ ASSIGN</button><div data-w="bdslots" hidden>${SEC.modSlots()}</div></div>
        <div class="bdcard"><h3>Active key range: <span data-s="range"></span> <span class="hl" data-w="bdscale"></span></h3>${SEC.keyboard()}</div>
      </section>
      <section class="bdcol"><h2>⫶ 02. Sound Engine<span class="tag" data-s="wave"></span></h2>
        <div class="bdtabs" data-w="bdtabs">${["SYNTH", "WAVETABLE", "DRAWBAR", "INSTRUMENT", "PHYS MODEL", "ALL"].map((t, i) => `<button data-et="${i}">${t}</button>`).join("")}</div>
        <div data-w="bdengine"></div>
        <div data-if="wt" class="bdcard"><h3>Current: bank <span data-v="wtbank"></span> <span class="hl">Morph <span data-v="wtpos"></span></span></h3>
          <div class="bdframes" data-w="bdframes"></div>${seg("wtbank", L.wtbank)}${slider("wtpos")}</div>
        <div data-if="organ" class="bdcard"><h3>Tonewheel drawbars</h3><div data-w="drawbars" class="drawbars"></div>${seg("perc", L.perc, "Percussion")}${slider("kclick")}</div>
        <div class="bdcard"><div class="bdknobs">${knob("cut", "Tone")}${knob("glide", "Glide")}${knob("sub1", "Sub-osc")}${knob("vol", "Eng vol")}${knob("uni", "Unison")}${knob("noise", "Noise")}${knob("pw", "Pulse w.")}</div>
          <div class="actions"><button data-cmd="dice sound">🎲 Dice: new sound</button></div></div>
        <div class="bdcard"><h3>VCA / filter envelope (ADSR) <span class="bdadsrv">A <b data-v="att"></b> D <b data-v="dec"></b> S <b data-v="sus"></b> R <b data-v="rel"></b></span></h3>
          <canvas data-w="adsr" class="adsr" style="height:110px"></canvas><details><summary class="info">edit</summary>${rows(["att", "dec", "sus", "rel", "fenv"])}</details></div>
      </section>
      <section class="bdcol"><h2>⊙ 03. FX Stomp Chain<span class="tag"><span data-s="pedalsOn"></span> SERIALLY LINKED</span></h2>
        ${PEDALS.map((p, i) => { const main = p.rows.find(r => typeof r === "string");
          return `<div class="bdped" data-bped="${p.sw}">${sw(p.sw)}
          <div><b>${String(i + 1).padStart(2, "0")} // ${p.name}</b><small data-w="bdsum" data-id="${p.id}"></small></div>
          <div class="mini">${knob(main)}</div>
          <button class="ed" data-ed="${p.id}">☰</button><div class="params" data-pp="${p.id}" hidden>${SEC.pedal(p)}</div></div>`; }).join("")}
      </section>
    </div>
    <section class="bdmaster"><span style="font-size:30px">🔊</span><div><h2>04. Master Routing</h2><p>MAX98357A speaker · PCM5102A 3.5 mm line out</p></div>
      <div class="bdmeter"><span>OUT</span><div class="seg" data-w="bdmeter">${"<i></i>".repeat(24)}</div><b data-s="level"></b></div>
      <div style="display:flex;gap:10px"><div class="bdbox">SOFT LIMITER<b data-w="bdlim">IDLE</b></div><div class="bdbox">TELEMETRY<b class="on" data-w="bdtel"></b></div></div></section>
    <div class="bdfoot"><span>TUREMIN CONTACTLESS SYNTHESIS SYSTEM // ESP32-S3</span><span>AUDIO ENGINE: 44.1 kHz · BLOCK 64 SAMPLES (1.45 ms) · MONO</span></div>
    <aside class="bddrawer" data-w="bddrawer"><h2>Settings <button data-w="bdclose">✕</button></h2>
      <h3>PITCH & SCALE</h3>${SEC.pitch()}<h3>RHYTHM</h3>${SEC.rhythm()}<h3>TEMPO</h3>${SEC.tempo()}
      <h3>PRESETS</h3>${SEC.presets()}<h3>MIDI</h3>${SEC.midi()}<h3>DISPLAY & BOARD</h3>${SEC.device()}<h3>WIFI</h3>${SEC.wifi()}<h3>HUE</h3>${SEC.hue()}
      <h3>SENSORS</h3>${SEC.sensors()}<h3>OSC & GRANDMA3</h3>${SEC.osc()}<h3>LOG</h3>${SEC.log()}</aside>`;
  },
  mount(root) {
    const $ = s => root.querySelector(s);
    const pst = $("[data-w=bdpst]");
    this.fill = () => pst.innerHTML = "PST " + ST.presets.map((n, i) => `<button data-preset="${i}" title="${n ? esc(n) : "empty"}" class="${i === ST.current ? "on" : ""} ${n ? "" : "empty"}">${i + 1}</button>`).join("") +
      `<button data-cmd="preset init">INIT</button><button class="store" data-w="bdstore">STORE</button>`;
    this.fill();
    pst.addEventListener("click", e => { if (e.target.closest("[data-w=bdstore]")) { const s = prompt(`Store in slot (1-${ST.presets.length}):`, ST.current >= 0 ? ST.current + 1 : 1); if (!s) return;
      const n = prompt("Name:", ST.presets[s - 1] || "My sound"); if (n) cmd(`preset save ${s - 1} ${n}`); } });
    const drawer = $("[data-w=bddrawer]");
    $("[data-w=bdgear]").onclick = () => drawer.classList.add("open");
    $("[data-w=bdclose]").onclick = () => drawer.classList.remove("open");
    $("[data-w=bdpanic]").onclick = () => PEDALS.forEach(p => set(p.sw, 0));
    $("[data-w=bdassign]").onclick = () => { const s = $("[data-w=bdslots]"); s.hidden = !s.hidden; };
    root.querySelectorAll("[data-ed]").forEach(b => b.onclick = () => { const p = root.querySelector(`[data-pp="${b.dataset.ed}"]`); p.hidden = !p.hidden; });
    // engine tabs: filter the instrument list
    const groups = [[0, 1, 2, 3, 4], [20], [21], [5, 6, 7, 8, 9], [10, 11, 12, 13, 14, 15, 16, 17, 18, 19], [...Array(22).keys()]];
    const eng = $("[data-w=bdengine]"), tabs = $("[data-w=bdtabs]");
    const showTab = (i, user) => { tabs.querySelectorAll("button").forEach(b => b.classList.toggle("on", +b.dataset.et === i));
      eng.innerHTML = groups[i].length > 1 ? `<div class="seg wrap" data-p="wave">${groups[i].map(w => `<button data-val="${w}">${L.wave[w].toUpperCase()}</button>`).join("")}</div>` : "";
      if (user && groups[i].length === 1) set("wave", groups[i][0]);
      update("wave", root); };
    tabs.onclick = e => { const b = e.target.closest("[data-et]"); if (b) showTab(+b.dataset.et, true); };
    const w = Math.round(P.wave);
    showTab(w === 22 ? 0 : w === 20 ? 1 : w === 21 ? 2 : w >= 10 ? 4 : w >= 5 ? 3 : 0);
    this.trail = $("[data-w=bdtrail]"); this.chips = $("[data-w=bdchips]");
    this.frames = $("[data-w=bdframes]"); this.meter = [...$("[data-w=bdmeter]").children]; this.lim = $("[data-w=bdlim]"); this.tel = $("[data-w=bdtel]");
    this.led = $("[data-w=bdled]"); this.sums = [...root.querySelectorAll("[data-w=bdsum]")]; this.peds = [...root.querySelectorAll("[data-bped]")];
    this.scale = $("[data-w=bdscale]");
  },
  onEvent(w) { if (w === "presets" && this.fill) this.fill(); },
  frame() {
    if (!this.trail || !this.trail.isConnected) return;
    drawTrail(this.trail);
    const chips = ["s2tgt", "s2tgt2", "s2tgt3"].map(k => L.s2tgt[Math.round(P[k])]).filter(x => x[0])
      .map(([key, n]) => `<span>${n.toUpperCase()}: <b>${fmt(key, P[key])}</b></span>`).join("") || "<span>NO TARGETS</span>";
    if (this.chips.innerHTML !== chips) this.chips.innerHTML = chips;
    if (this.frames.offsetParent) { const xf = P.wtpos * 7;
      const h = Array.from({ length: 8 }, (_, i) => { const d = Math.abs(i - xf); return `<i class="${d < 0.5 ? "cur" : d < 1.5 ? "near" : ""}" style="height:${Math.max(12, 100 - d * 28)}%"></i>`; }).join("");
      if (this.frames.innerHTML !== h) this.frames.innerHTML = h; }
    const lv = ST.level && performance.now() - ST.level.at < 1000 ? ST.level.db : -99, n = Math.max(0, Math.min(24, Math.round((lv + 48) / 2)));
    this.meter.forEach((m, i) => { m.className = i < n ? "on" + (i >= 21 ? " r" : i >= 16 ? " w" : "") : ""; });
    const limOn = lv > -3.1; this.lim.textContent = limOn ? "ENGAGED" : "IDLE"; this.lim.classList.toggle("on", limOn);
    const tel = `${P.midi > 0.5 ? "MIDI CH " + Math.round(P.midich) : "MIDI OFF"} · ${P.osc > 0.5 ? "OSC " + Math.round(P.oscport) : "OSC OFF"}`;
    if (this.tel.textContent !== tel) this.tel.textContent = tel;
    const led = [["MIDI", P.midi], ["TRS", P.miditrs * P.midi], ["OSC", P.osc], ["HUE", P.hue]].map(([n, v]) => `<span class="led ${v > 0.5 ? "on" : ""}"></span>${n}`).join(" ");
    if (this.led.innerHTML !== led) this.led.innerHTML = led;
    this.sums.forEach(s => { const p = PEDALS.find(x => x.id === s.dataset.id), v = P[p.sw] > 0.5 ? pedalSummary(p) : "BYPASS"; if (s.textContent !== v) s.textContent = v; });
    this.peds.forEach(el => el.classList.toggle("off", P[el.dataset.bped] < 0.5));
    const sc = L.scale[Math.round(P.scale)].toUpperCase(); if (this.scale.textContent !== sc) this.scale.textContent = sc;
  },
});
