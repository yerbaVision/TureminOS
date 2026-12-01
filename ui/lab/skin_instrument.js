// "Instrument First": compact performance header, then Sound · Effects ·
// Modulation · Output · Device. Inside each area: the important part first, details fold out.
SKINS.push({
  id: "instrument", name: "Instrument First", by: "compact",
  css: `
  .skin-instrument { --bg:#0f1115; --panel:#171a21; --panel2:#20242d; --line:#2b303b; --text:#eef1f6; --muted:#8a93a6;
    --accent:#7aa2ff; --accent2:#c4d4ff; --accent-soft:rgba(122,162,255,.18); --on-accent:#0b1020; --radius:12px; --kbd-in:#cfdcff; --kbd-in-b:#3d5bb3; }
  .sk-instrument { max-width: 1100px; margin: 0 auto; padding: 14px; }
  .ifh { display:flex; align-items:center; gap:12px; margin-bottom:12px; }
  .ifh h1 { font-size:18px; margin:0; letter-spacing:.02em; }
  .ifh .preset { flex:1; display:flex; gap:8px; align-items:center; }
  .ifh .preset select { max-width:260px; }
  .ifh .conn { color:var(--muted); font-size:12px; }
  .ifperf { display:grid; grid-template-columns: 1.3fr 1fr; gap:12px; }
  .ifcard { background:var(--panel); border:1px solid var(--line); border-radius:var(--radius); padding:14px; }
  .ifs1 { display:grid; grid-template-columns:170px 1fr; gap:16px; align-items:center; --vh-h:220px; }
  .pitch-right .ifs1 { order:2; } .pitch-right .ifperf { grid-template-columns:1fr 1.3fr; }
  /* the gauges sit on the outer side, where the hand is */
  .pitch-right .ifs1 { grid-template-columns:1fr 170px; } .pitch-right .ifs1 > .vh { order:2; }
  body:not(.pitch-right) .ifs2 { grid-template-columns:1fr 110px; } body:not(.pitch-right) .ifs2 > .vh { order:2; }
  .ifs2 { display:grid; grid-template-columns:110px 1fr; gap:16px; align-items:center; --vh-h:220px; }
  .ifs1 .btns { margin-top:12px; }
  .ifs1 .note { font:700 54px/1 var(--font); min-width:120px; }
  .ifs1 .meta { color:var(--muted); font-family:var(--mono); font-size:12px; }
  .ifbar { height:8px; background:var(--panel2); border-radius:4px; overflow:hidden; margin:8px 0; }
  .ifbar i { display:block; height:100%; width:0; background:var(--accent); border-radius:4px; transition:width .08s linear; }
  .ifs1 .btns { display:flex; gap:6px; }
  .ifs2 h3, .ifcard h3 { margin:0 0 6px; font-size:12px; color:var(--muted); text-transform:uppercase; letter-spacing:.08em; font-weight:600; }
  .ifs2 .tgts { display:flex; flex-wrap:wrap; gap:6px; }
  .ifs2 .tgts span { background:var(--panel2); border-radius:20px; padding:3px 10px; font-size:12px; }
  .ifrange { margin-top:12px; }
  .iftabs { position:sticky; top:38px; z-index:5; display:flex; gap:4px; margin:14px 0 12px; padding:6px; background:var(--panel); border:1px solid var(--line); border-radius:var(--radius); }
  .iftabs button { flex:1; background:none; border:0; padding:9px; border-radius:8px; color:var(--muted); cursor:pointer; font-weight:600; }
  .iftabs button.on { background:var(--accent); color:var(--on-accent); }
  .ifpage { display:none; } .ifpage.on { display:block; }
  .ifgrid { display:grid; grid-template-columns: repeat(auto-fit, minmax(300px,1fr)); gap:12px; }
  details.iffold { background:var(--panel); border:1px solid var(--line); border-radius:var(--radius); margin-top:10px; }
  details.iffold summary { cursor:pointer; padding:12px 14px; font-weight:600; list-style:none; display:flex; justify-content:space-between; }
  details.iffold summary::after { content:"▸"; color:var(--muted); } details.iffold[open] summary::after { content:"▾"; }
  details.iffold > div { padding:0 14px 12px; }
  details.iffold summary small { color:var(--muted); font-weight:400; margin-left:auto; margin-right:10px; }
  .ifpedals { display:flex; flex-wrap:wrap; gap:8px; margin-bottom:12px; }
  .ifpedal { display:flex; flex-direction:column; align-items:center; gap:6px; min-width:76px; padding:10px 8px; background:var(--panel);
    border:1px solid var(--line); border-radius:var(--radius); cursor:pointer; }
  .ifpedal.sel { border-color:var(--accent); }
  .ifpedal b { font-size:12px; }
  .ifpedal .dot { width:14px; height:14px; border-radius:50%; border:2px solid var(--muted); background:none; padding:0; cursor:pointer; }
  .ifpedal .dot.on { background:var(--accent); border-color:var(--accent); box-shadow:0 0 8px var(--accent); }
  .ifpedal small { font-size:10px; color:var(--muted); }
  @media (max-width:700px) { .ifperf { grid-template-columns:1fr; } .ifs1 .note { font-size:42px; min-width:90px; } .iftabs button { padding:8px 2px; font-size:12px; } }
  `,
  render() {
    const page = (id, html) => `<section class="ifpage" data-page="${id}">${html}</section>`;
    const fold = (title, body, hint = "") => `<details class="iffold"><summary>${title}${hint ? `<small data-s="${hint}"></small>` : ""}</summary><div>${body}</div></details>`;
    const card = (title, body) => `<div class="ifcard"><h3>${title}</h3>${body}</div>`;
    return `<style>${this.css}</style>
    <header class="ifh"><h1>Turemin</h1>
      <div class="preset"><select data-w="ifpreset"></select><button class="tgl" data-w="ifstore">Store</button></div>
      <span class="conn" data-s="conn"></span></header>
    <div class="ifperf">
      <div class="ifcard ifs1">${vhand(1)}<div><div class="note" data-s="note"></div>
        <div class="meta"><span data-s="hz"></span> · <span data-s="mm"></span> · <span data-s="s1state"></span></div>
          <div class="btns">${tgl("hold", "Hold")}${tgl("mute", "Mute")}<span class="meta" style="margin-left:auto" data-s="wave"></span></div></div></div>
      <div class="ifcard ifs2">${vhand(2)}<div><h3>Mod hand <span data-s="s2pct"></span></h3><div class="tgts" data-w="iftgts"></div></div></div>
    </div>
    <div class="ifcard ifrange">${SEC.keyboard()}</div>
    <nav class="iftabs">${["Sound", "Effects", "Modulation", "Output", "Device"].map((t, i) => `<button data-tab="${i}">${t}</button>`).join("")}</nav>
    ${page(0, `<div class="ifcard">${SEC.waveSelect()}${SEC.instrumentExtras()}${rows(["vol", ["if", "notSynth", ["decay"]], "glide"])}</div>
      ${fold("Envelope", SEC.envelope())}${fold("Pitch & scale", SEC.pitch(), "range")}${fold("Rhythm / arpeggiator", SEC.rhythm())}
      ${fold("Tempo & metronome", SEC.tempo())}${fold("Presets", SEC.presets())}`)}
    ${page(1, `<div class="ifpedals">${PEDALS.map(p => `<div class="ifpedal" data-pedal="${p.id}">${sw(p.sw)}<b>${p.name}</b><small data-w="ifsum" data-id="${p.id}"></small></div>`).join("")}
        <button class="tgl" data-w="ifoff">All off</button></div>
      ${PEDALS.map(p => `<div class="ifcard" data-pedalpage="${p.id}" hidden><h3>${p.name}</h3>${SEC.pedal(p)}</div>`).join("")}`)}
    ${page(2, `<div class="ifcard"><h3>Mod hand → targets</h3>${SEC.modSlots()}</div>`)}
    ${page(3, `<div class="ifgrid">${card("MIDI (USB + 3.5 mm)", SEC.midi())}${card("Philips Hue", SEC.hue())}${card("OSC & grandMA3", SEC.osc())}</div>`)}
    ${page(4, `<div class="ifgrid">${card("Display & board", SEC.device())}${card("WiFi", SEC.wifi())}${card("Sensors", SEC.sensors())}
      ${card("Log", SEC.log())}</div>`)}`;
  },
  mount(root) {
    const tabs = root.querySelectorAll("[data-tab]"), pages = root.querySelectorAll("[data-page]");
    const show = i => { tabs.forEach(t => t.classList.toggle("on", +t.dataset.tab === i)); pages.forEach(p => p.classList.toggle("on", +p.dataset.page === i)); };
    root.querySelector(".iftabs").onclick = e => { const b = e.target.closest("[data-tab]"); if (b) show(+b.dataset.tab); };
    show(0);
    // effects: click a pedal to see its settings
    const selPedal = id => { root.querySelectorAll("[data-pedal]").forEach(p => p.classList.toggle("sel", p.dataset.pedal === id));
      root.querySelectorAll("[data-pedalpage]").forEach(p => p.hidden = p.dataset.pedalpage !== id); };
    root.querySelector(".ifpedals").addEventListener("click", e => { const p = e.target.closest("[data-pedal]"); if (p && !e.target.closest(".switch")) selPedal(p.dataset.pedal); });
    selPedal("filt");
    root.querySelector("[data-w=ifoff]").onclick = () => PEDALS.forEach(p => set(p.sw, 0));
    // presets in the header
    const ps = root.querySelector("[data-w=ifpreset]");
    const fill = () => { ps.innerHTML = `<option value="-1">— no preset —</option>` + ST.presets.map((n, i) => n ? `<option value="${i}">${i + 1} · ${esc(n)}</option>` : "").join(""); ps.value = ST.current; };
    ps.onchange = () => +ps.value >= 0 && cmd(`preset load ${ps.value}`);
    this.fill = fill; fill();
    root.querySelector("[data-w=ifstore]").onclick = () => { const slot = prompt(`Store current sound in slot (1-${ST.presets.length}):`, ST.current >= 0 ? ST.current + 1 : 1);
      if (!slot) return; const name = prompt("Name:", ST.presets[slot - 1] || "My sound"); if (name) cmd(`preset save ${slot - 1} ${name}`); };
    this.s1 = true;
    this.tg = root.querySelector("[data-w=iftgts]"); this.sums = [...root.querySelectorAll("[data-w=ifsum]")];
  },
  onEvent(w) { if (w === "presets" && this.fill) this.fill(); },
  frame() {
    if (!this.tg || !this.tg.isConnected) return;
    const t = ["s2tgt", "s2tgt2", "s2tgt3"].map(k => L.s2tgt[Math.round(P[k])]).filter(x => x[0]).map(x => `<span>${x[1]}</span>`).join("") || "<span>no targets</span>";
    if (this.tg.innerHTML !== t) this.tg.innerHTML = t;
    this.sums.forEach(s => { const p = PEDALS.find(x => x.id === s.dataset.id), v = P[p.sw] > 0.5 ? pedalSummary(p) : "off"; if (s.textContent !== v) s.textContent = v; });
  },
});
