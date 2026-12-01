// "Performance & Studio": stage view (pitch hand, hot pads for presets, mod hand
// column, chromatic range strip) with a studio drawer for deep editing.
SKINS.push({
  id: "studio", name: "Perform & Studio", by: "stage",
  css: `
  .skin-studio { --bg:#0b0d10; --panel:#16191e; --panel2:#1e2229; --line:#2a2f38; --text:#e7ebf0; --muted:#7c8594;
    --accent:#14d3ec; --accent2:#ffb648; --accent-soft:rgba(20,211,236,.14); --on-accent:#021417; --radius:12px; --kbd-in:#9eeefa; --kbd-in-b:#0d7f90; }
  .sk-studio { padding:12px; }
  .sk-studio .mono, .sk-studio h3 { font-family:var(--mono); letter-spacing:.1em; text-transform:uppercase; }
  .stbar { display:flex; flex-wrap:wrap; align-items:center; gap:10px; margin-bottom:12px; }
  .stmode { display:flex; background:var(--panel); border:1px solid var(--line); border-radius:8px; padding:3px; }
  .stmode button { background:none; border:0; color:var(--muted); font:11px var(--mono); letter-spacing:.1em; padding:8px 12px; border-radius:6px; cursor:pointer; }
  .stmode button.on { background:var(--accent); color:var(--on-accent); }
  .stpatch { background:var(--panel); border:1px solid var(--line); border-radius:8px; padding:6px 12px; font:11px var(--mono); color:var(--muted); letter-spacing:.1em; }
  .stpatch b { font:700 18px var(--font); color:var(--text); letter-spacing:0; margin:0 8px; }
  .stpatch span { color:var(--accent2); background:#2a2416; padding:2px 6px; border-radius:4px; }
  .stright { margin-left:auto; display:flex; gap:8px; }
  .stright button { font:11px var(--mono); letter-spacing:.1em; padding:9px 12px; border-radius:8px; border:1px solid var(--line); background:var(--panel); color:var(--muted); cursor:pointer; }
  .stright button.on { color:var(--accent2); border-color:var(--accent2); }
  .stright .panic { background:#c21f2b; border-color:#c21f2b; color:#fff; }
  .strow { display:grid; grid-template-columns:1.1fr 1.6fr 1.1fr; gap:12px; align-items:stretch; }
  .pitch-right .strow { grid-template-columns:1.1fr 1.6fr 1.1fr; } .pitch-right .strow > .stcard:first-child { order:3; } .pitch-right .strow > .stcard:last-child { order:1; }
  .stcard { background:var(--panel); border:1px solid var(--line); border-radius:var(--radius); padding:14px; }
  .stcard > h3 { display:flex; justify-content:space-between; margin:0 0 12px; font-size:11px; color:var(--muted); font-weight:500; }
  .stcard > h3 .hl { color:var(--accent2); } .stcard > h3 i { font-style:normal; color:var(--accent); }
  .sts1 { background:var(--well, #0e1013); border-radius:10px; padding:16px; position:relative; }
  .sts1 small { font:10px var(--mono); letter-spacing:.12em; color:var(--muted); display:block; }
  .sts1 .pitch { font:700 52px/1.1 var(--font); } .sts1 .pitch span { font:500 18px var(--font); color:var(--accent); }
  .sts1 .scale { position:absolute; right:16px; top:16px; text-align:right; } .sts1 .scale b { color:var(--accent2); font:13px var(--mono); }
  .sts1 .dist { font:600 26px var(--mono); margin-top:10px; } .sts1 .dist em { font-size:12px; color:var(--muted); font-style:normal; }
  .sts1 { padding-right:136px; min-height:330px; } .stvh { position:absolute; right:10px; top:56px; bottom:12px; width:120px; --vh-h:100%; --vh-bg:#14171c; }
  .stvh .vh { min-width:0; } .stvh .vh-ticks em { left:52px; }
  .stvh .vh { height:100%; }
  .starc path { fill:none; stroke-width:8; stroke-linecap:round; } .starc .t { stroke:#20252d; } .starc .v { stroke:var(--accent); }
  .stcents { margin-top:14px; background:var(--panel2); border-radius:8px; padding:8px 10px; font:10px var(--mono); color:var(--muted); }
  .stcents .lbl { display:flex; justify-content:space-between; } .stcents .lbl b { color:var(--text); font-weight:500; }
  .stcents .tr { position:relative; height:6px; background:var(--well, #0e1013); border-radius:3px; margin-top:6px; }
  .stcents .tr i { position:absolute; top:-3px; width:12px; height:12px; border-radius:50%; background:var(--accent); left:50%; transform:translateX(-50%); }
  .stsw { display:grid; grid-template-columns:1fr 1fr; gap:10px; margin-top:12px; }
  .stsw button { background:var(--panel2); border:1px solid var(--line); border-radius:var(--radius); padding:16px; cursor:pointer; color:var(--text); text-align:center; }
  .stsw button small { display:block; font:10px var(--mono); letter-spacing:.12em; color:var(--muted); text-align:left; }
  .stsw button b { display:block; font:700 17px var(--font); letter-spacing:.06em; margin-top:8px; } .stsw button em { font:10px var(--mono); color:var(--muted); font-style:normal; letter-spacing:.12em; }
  .stsw button { position:relative; } .stsw .swi { position:absolute; right:12px; top:12px; width:34px; height:18px; border-radius:9px; background:var(--well, #0e1013); border:1px solid var(--line); }
  .stsw .swi::after { content:""; position:absolute; top:2px; left:2px; width:12px; height:12px; border-radius:50%; background:var(--muted); transition:left .15s; }
  .stsw button.on .swi { background:var(--accent2); border-color:var(--accent2); } .stsw button.on .swi::after { left:18px; background:#111; }
  .stsw button.on { border-color:var(--accent2); box-shadow:inset 0 0 0 1px var(--accent2); } .stsw .ic { font-size:26px; }
  .stpads { display:grid; grid-template-columns:1fr 1fr; gap:10px; }
  .stpads button { text-align:left; background:var(--panel2); border:1px solid var(--line); border-radius:10px; padding:12px; cursor:pointer; color:var(--text); position:relative; min-height:96px; }
  .stpads button small { font:10px var(--mono); background:#2a2f38; padding:2px 6px; border-radius:3px; color:var(--muted); }
  .stpads button b { display:block; font:600 17px var(--font); margin:8px 0 2px; } .stpads button em { font-style:normal; color:var(--muted); font-size:12px; }
  .stpads button.on { border-color:var(--accent); background:#152229; } .stpads button.on small { background:var(--accent); color:var(--on-accent); }
  .stpads button.empty { opacity:.4; } .stpads button::after { content:""; position:absolute; right:12px; top:14px; width:8px; height:8px; border-radius:50%; background:#2a2f38; }
  .stpads button.on::after { background:var(--accent); box-shadow:0 0 8px var(--accent); }
  .stpadfoot { display:flex; gap:8px; margin-top:10px; } .stpadfoot button { font:11px var(--mono); letter-spacing:.1em; padding:8px 12px; background:var(--panel2); border:1px solid var(--line); color:var(--text); border-radius:6px; cursor:pointer; }
  .sts2 { display:grid; grid-template-columns:96px 1fr; gap:14px; --vh-h:320px; --vh-bg:var(--well, #0e1013); }
  .stcol { position:relative; background:var(--well, #0e1013); border-radius:10px; overflow:hidden; min-height:300px; }
  .stcol i { position:absolute; left:8px; right:8px; bottom:8px; border-radius:6px; background:linear-gradient(0deg,var(--accent2),var(--accent)); height:0; box-shadow:0 0 14px rgba(20,211,236,.35); }
  .sts2 .amp small { font:10px var(--mono); letter-spacing:.12em; color:var(--muted); } .sts2 .amp b { display:block; font:700 46px var(--font); color:var(--accent2); }
  .stdest { margin-top:18px; } .stdest small { display:flex; justify-content:space-between; font:10px var(--mono); letter-spacing:.1em; color:var(--muted); }
  .stdest small b { color:var(--text); font-weight:500; } .stdest .b { height:6px; background:var(--well, #0e1013); border-radius:3px; margin-top:6px; overflow:hidden; }
  .stdest .b i { display:block; height:100%; width:0; background:var(--accent); } .stdest:nth-child(3) .b i { background:var(--accent2); } .stdest:nth-child(4) .b i { background:#ff8aa0; }
  .ststrip { margin-top:12px; } .ststrip .keys { display:flex; gap:3px; height:64px; }
  .ststrip .keys div { flex:1; background:#1a1e24; border-radius:4px; position:relative; font:9px var(--mono); color:var(--muted); }
  .ststrip .keys div.blk { background:#121519; } .ststrip .keys div span { position:absolute; left:4px; bottom:3px; }
  .ststrip .keys div.act { background:var(--accent); box-shadow:0 0 16px var(--accent); color:var(--on-accent); }
  .stdrawer { margin-top:12px; } .stdrawer > summary { list-style:none; cursor:pointer; display:flex; align-items:center; gap:10px; font:600 18px var(--font); padding:10px 4px; }
  .stdrawer > summary::before { content:"▸"; color:var(--muted); } .stdrawer[open] > summary::before { content:"▾"; }
  .stdrawer > summary span { font:11px var(--mono); color:var(--accent); background:var(--panel2); padding:3px 8px; border-radius:4px; letter-spacing:.1em; }
  .sttabs { display:flex; flex-wrap:wrap; gap:6px; margin:8px 0 12px; }
  .sttabs button { font:11px var(--mono); letter-spacing:.1em; padding:7px 12px; border-radius:6px; background:var(--panel); border:1px solid var(--line); color:var(--muted); cursor:pointer; }
  .sttabs button.on { color:var(--accent); border-color:var(--accent); }
  .stgrid { display:grid; grid-template-columns:repeat(auto-fit,minmax(300px,1fr)); gap:12px; }
  .ststomps { display:grid; grid-template-columns:repeat(auto-fill,minmax(130px,1fr)); gap:8px; }
  .ststomps button { background:var(--panel); border:1px solid var(--line); border-radius:10px; padding:12px 8px; cursor:pointer; color:var(--muted); text-align:center; position:relative; }
  .ststomps button small { position:absolute; left:8px; top:6px; font:10px var(--mono); }
  .ststomps button b { display:block; font:11px var(--mono); letter-spacing:.12em; margin-top:16px; } .ststomps button em { font:10px var(--mono); font-style:normal; }
  .ststomps button.on { border-color:var(--accent); color:var(--text); } .ststomps button.on:nth-child(3n) { border-color:var(--accent2); }
  .ststomps button.sel { box-shadow:0 0 0 2px var(--accent) inset; }
  .ststomps button::after { content:""; position:absolute; right:8px; top:8px; width:7px; height:7px; border-radius:50%; background:#2a2f38; }
  .ststomps button.on::after { background:var(--accent2); }
  .sk-studio.guard .stdrawer, .sk-studio.guard .stpadfoot { pointer-events:none; opacity:.4; }
  @media (max-width:1100px) { .strow { grid-template-columns:1fr } }
  `,
  render() {
    const tabs = [["eng", "ENGINE"], ["fx", "PEDALS"], ["play", "PITCH & RHYTHM"], ["mod", "MOD HAND"], ["out", "OUTPUT"], ["dev", "DEVICE"]];
    const card = (t, b) => `<div class="stcard"><h3>${t}</h3>${b}</div>`;
    return `<style>${this.css}</style>
    <div class="stbar"><div class="stmode"><button data-mode="stage" class="on">● STAGE PERFORM</button><button data-mode="studio">☰ STUDIO DEEP-EDIT</button></div>
      <div class="stpatch">PATCH: <b data-w="stpatch"></b><span data-s="wave"></span></div>
      <div class="stright"><button data-w="stguard">🔒 LIVE GUARD</button><button class="panic" data-w="stpanic">◆ PANIC (MUTE)</button></div></div>
    <div class="strow">
      <section class="stcard"><h3><span><i>●</i> Sensor 01 // optical range (pitch)</span><span data-s="s1state"></span></h3>
        <div class="sts1"><small>INTONATED PITCH</small><div class="pitch"><span data-s="note" style="font:700 52px var(--font);color:var(--text)"></span> <span>/ <span data-s="hz"></span></span></div>
          <div class="scale"><small>SCALE LOCK</small><b data-w="stscale"></b></div>
          <div class="stvh">${vhand(1)}</div>
          <small style="margin-top:14px">HAND DISTANCE</small><div class="dist"><span data-s="cm"></span></div><small data-w="stzone"></small>
          <div class="stcents"><div class="lbl"><span>-50ct (FLAT)</span><b data-s="cents"></b><span>+50ct (SHARP)</span></div><div class="tr"><i data-w="stcent"></i></div></div></div>
        <div class="stsw"><button data-tg="mute"><small>● SW-01</small><i class="swi"></i><span class="ic">🔇</span><b>MUTE</b><em>TAP TO CUT SOUND</em></button>
          <button data-tg="hold"><small>● SW-02</small><i class="swi"></i><span class="ic">∞</span><b>FREEZE</b><em>HOLD THE NOTE</em></button></div></section>
      <section class="stcard"><h3><span>⊞ Direct sound selection (hot pads)</span><span>PRESETS 1–8</span></h3>
        <div class="stpads" data-w="stpads"></div>
        <div class="stpadfoot"><button data-w="ststore">💾 QUICK-STORE</button><button data-w="strevert">↺ REVERT</button><button data-cmd="preset init">INIT</button></div></section>
      <section class="stcard"><h3><span><i style="color:var(--accent2)">●</i> Sensor 02 // gesture mod</span><span class="hl" data-w="stdir"></span></h3>
        <div class="sts2">${vhand(2)}
          <div><div class="amp"><small>GESTURE AMPLITUDE</small><b data-s="s2pct"></b><small data-s="s2mm"></small></div><div data-w="stdests"></div></div></div></section>
    </div>
    <section class="stcard ststrip"><h3><span>▥ Current sounding chromatic range (<span data-s="range"></span>)</span><span>ACTIVE KEY: <span data-s="note"></span> · QUANTIZE: <span data-w="stq"></span></span></h3>
      <div class="keys" data-w="stkeys"></div></section>
    <details class="stdrawer" data-w="stdrawer"><summary>STUDIO DRAWER // SOUND ENGINE & PEDAL MATRIX <span><span data-s="pedalsOn"></span> STOMPBOXES ACTIVE</span></summary>
      <div class="sttabs">${tabs.map(([id, t]) => `<button data-tab="${id}">${t}</button>`).join("")}</div>
      <div data-tp="eng" class="stgrid">${card("Active model / wavetable", SEC.waves() + SEC.instrumentExtras() + rows(["vol", ["if", "notSynth", ["decay"]], "glide"]))}${card("Amplitude envelope", SEC.envelope())}</div>
      <div data-tp="fx"><div class="ststomps">${PEDALS.map((p, i) => `<button data-st="${p.id}" data-sw="${p.sw}"><small>${String(i + 1).padStart(2, "0")}</small><b>${p.name.toUpperCase()}</b><em data-w="stsum" data-id="${p.id}"></em></button>`).join("")}</div>
        ${PEDALS.map(p => `<div class="stcard" data-sp="${p.id}" hidden style="margin-top:10px"><h3><span>${p.name}</span>${tgl(p.sw, "ON / BYPASS")}</h3>${SEC.pedal(p)}</div>`).join("")}</div>
      <div data-tp="play" class="stgrid">${card("Playing range", SEC.keyboard() + SEC.pitch())}${card("Rhythm / arpeggiator", SEC.rhythm())}${card("Tempo & metronome", SEC.tempo())}</div>
      <div data-tp="mod" class="stgrid">${card("Mod hand targets", SEC.modSlots())}</div>
      <div data-tp="out" class="stgrid">${card("MIDI", SEC.midi())}${card("Philips Hue", SEC.hue())}${card("OSC & grandMA3", SEC.osc())}</div>
      <div data-tp="dev" class="stgrid">${card("Display & board", SEC.device())}${card("WiFi", SEC.wifi())}${card("Sensors", SEC.sensors())}${card("Log", SEC.log())}</div>
    </details>`;
  },
  mount(root) {
    const $ = s => root.querySelector(s);
    const drawer = $("[data-w=stdrawer]");
    const tab = id => { root.querySelectorAll("[data-tab]").forEach(b => b.classList.toggle("on", b.dataset.tab === id)); root.querySelectorAll("[data-tp]").forEach(p => p.hidden = p.dataset.tp !== id); };
    root.querySelector(".sttabs").onclick = e => { const b = e.target.closest("[data-tab]"); if (b) tab(b.dataset.tab); }; tab("eng");
    root.querySelector(".stmode").onclick = e => { const b = e.target.closest("[data-mode]"); if (!b) return;
      root.querySelectorAll("[data-mode]").forEach(x => x.classList.toggle("on", x === b)); drawer.open = b.dataset.mode === "studio";
      if (drawer.open) drawer.scrollIntoView({ behavior: "smooth" }); };
    $("[data-w=stguard]").onclick = e => { root.classList.toggle("guard"); e.currentTarget.classList.toggle("on"); };
    $("[data-w=stpanic]").onclick = () => { set("hold", 0); set("mute", 1); };
    const selSt = id => { root.querySelectorAll("[data-st]").forEach(b => b.classList.toggle("sel", b.dataset.st === id)); root.querySelectorAll("[data-sp]").forEach(p => p.hidden = p.dataset.sp !== id); };
    root.querySelector(".ststomps").onclick = e => { const b = e.target.closest("[data-st]"); if (b) selSt(b.dataset.st); }; selSt("filt");
    const pads = $("[data-w=stpads]");
    this.fill = () => { pads.innerHTML = ST.presets.map((n, i) => `<button data-preset="${i}" class="${i === ST.current ? "on" : ""} ${n ? "" : "empty"}"><small>#${String(i + 1).padStart(2, "0")}</small>
      <b>${n ? esc(n) : "Empty slot"}</b><em>${i === ST.current ? L.wave[Math.round(P.wave)] : n ? "tap to load" : "store a sound here"}</em></button>`).join("");
      $("[data-w=stpatch]").textContent = ST.current >= 0 ? `P${String(ST.current + 1).padStart(2, "0")} // ${(ST.presets[ST.current] || "").toUpperCase()}` : "NO PRESET"; };
    this.fill();
    $("[data-w=ststore]").onclick = () => { const s = prompt(`Store in slot (1-${ST.presets.length}):`, ST.current >= 0 ? ST.current + 1 : 1); if (!s) return; const n = prompt("Name:", ST.presets[s - 1] || "My sound"); if (n) cmd(`preset save ${s - 1} ${n}`); };
    $("[data-w=strevert]").onclick = () => ST.current >= 0 && cmd(`preset load ${ST.current}`);
    Object.assign(this, { cent: $("[data-w=stcent]"), zone: $("[data-w=stzone]"), dests: $("[data-w=stdests]"),
      keys: $("[data-w=stkeys]"), scale: $("[data-w=stscale]"), q: $("[data-w=stq]"), dir: $("[data-w=stdir]"), sums: [...root.querySelectorAll("[data-w=stsum]")], stomps: [...root.querySelectorAll("[data-st]")] });
  },
  onEvent(w, key) { if ((w === "presets" || key === "wave") && this.fill) this.fill(); },
  frame() {
    if (!this.cent || !this.cent.isConnected) return;
    const d = ST.s1 ? 1 - s1Dist() : 0;
    const c = ST.s1 ? (ST.s1.note - Math.round(ST.s1.note)) : 0; this.cent.style.left = (50 + c * 100) + "%";
    const z = !ST.s1 ? "Zone: NO HAND" : d > 0.85 ? "Zone: NEAR EDGE" : d < 0.15 ? "Zone: FAR EDGE" : "Zone: SWEET SPOT"; if (this.zone.textContent !== z) this.zone.textContent = z;
    const dests = [["s2tgt", "s2min", "s2max"], ["s2tgt2", "s2min2", "s2max2"], ["s2tgt3", "s2min3", "s2max3"]].map(([t], i) => { const [key, n] = L.s2tgt[Math.round(P[t])];
      if (!key) return `<div class="stdest"><small>DEST ${i + 1}: —</small><div class="b"><i></i></div></div>`;
      const [, lo, hi] = PDEF[key], f = key === "cut" ? Math.log(P[key] / lo) / Math.log(hi / lo) : (P[key] - lo) / (hi - lo);
      return `<div class="stdest"><small>DEST ${i + 1}: ${n.toUpperCase()}<b>${fmt(key, P[key])}</b></small><div class="b"><i style="width:${Math.round(f * 100)}%"></i></div></div>`; }).join("");
    if (this.dests.innerHTML !== dests) this.dests.innerHTML = dests;
    const lo = Math.round(P.lo), hi = Math.round(P.lo + P.oct * 12), cur = ST.s1 ? Math.round(ST.s1.note) : -1, sig = `${lo}-${hi}-${cur}`;
    if (this.keys.dataset.sig !== sig) { this.keys.dataset.sig = sig;
      this.keys.innerHTML = Array.from({ length: hi - lo + 1 }, (_, i) => { const n = lo + i, blk = [1, 3, 6, 8, 10].includes(n % 12);
        return `<div class="${blk ? "blk" : ""} ${n === cur ? "act" : ""}">${n % 12 === 0 || n === cur ? `<span>${noteName(n)}</span>` : ""}</div>`; }).join(""); }
    const sc = L.scale[Math.round(P.scale)].toUpperCase(); if (this.scale.textContent !== sc) { this.scale.textContent = sc; this.q.textContent = sc; }
    const dir = P.s2inv > 0.5 ? "NEAR = MIN" : "NEAR = MAX"; if (this.dir.textContent !== dir) this.dir.textContent = dir;
    this.sums.forEach(s => { const p = PEDALS.find(x => x.id === s.dataset.id), v = P[p.sw] > 0.5 ? pedalSummary(p) : "BYPASSED"; if (s.textContent !== v) s.textContent = v; });
    this.stomps.forEach(b => b.classList.toggle("on", P[b.dataset.sw] > 0.5));
  },
});
