// "Signal Flow": the instrument as a chain Sensors → Pitch → Sound → Effects →
// Output. Click a block to open it. The mod hand is drawn as a source with wires to its targets.
SKINS.push({
  id: "flow", name: "Signal Flow", by: "chain",
  css: `
  .skin-flow { --bg:#0b1210; --panel:#111b18; --panel2:#18241f; --line:#25362f; --text:#e3f2ea; --muted:#7f9a8e;
    --accent:#3ee08f; --accent2:#b9ffd9; --accent-soft:rgba(62,224,143,.16); --on-accent:#03140b; --radius:14px; --kbd-in:#c6f7dc; --kbd-in-b:#1f7a4c; }
  .sk-flow { max-width:1200px; margin:0 auto; padding:16px; }
  .flh { display:flex; align-items:center; gap:12px; margin-bottom:18px; }
  .flh h1 { margin:0; font-size:18px; letter-spacing:.12em; text-transform:uppercase; }
  .flh select { max-width:240px; margin-left:auto; }
  .flchain { display:grid; grid-template-columns:repeat(5,1fr); gap:0; position:relative; margin-bottom:18px; }
  .flnode { position:relative; display:flex; flex-direction:column; align-items:center; text-align:center; cursor:pointer; padding:0 6px; }
  .flnode::before { content:""; position:absolute; top:17px; left:-50%; width:100%; height:2px; background:var(--line); z-index:0; }
  .flnode:first-child::before { display:none; }
  .flnode.flowing::before { background:linear-gradient(90deg, var(--line), var(--accent), var(--line)); background-size:200% 100%; animation:flflow 1.2s linear infinite; }
  @keyframes flflow { from { background-position:100% 0 } to { background-position:-100% 0 } }
  .flnode .dot { position:relative; z-index:1; width:36px; height:36px; border-radius:50%; background:var(--panel); border:2px solid var(--line);
    display:grid; place-items:center; font:700 11px var(--mono); color:var(--muted); }
  .flnode.live .dot { border-color:var(--accent); color:var(--accent); box-shadow:0 0 14px var(--accent-soft); }
  .flnode.sel .dot { background:var(--accent); color:var(--on-accent); border-color:var(--accent); }
  .flnode h4 { margin:8px 0 2px; font-size:12px; letter-spacing:.12em; text-transform:uppercase; }
  .flnode p { margin:0; font:11px/1.5 var(--mono); color:var(--muted); min-height:34px; }
  .flpanel { background:var(--panel); border:1px solid var(--line); border-radius:var(--radius); padding:16px; }
  .flpanel h3 { margin:0 0 10px; font-size:12px; letter-spacing:.12em; text-transform:uppercase; color:var(--muted); }
  .flgrid { display:grid; grid-template-columns:repeat(auto-fit,minmax(280px,1fr)); gap:16px; }
  .flsub { background:var(--panel2); border-radius:calc(var(--radius) - 4px); padding:12px; }
  .pitch-right .fls1 { order:2; } .pitch-right .flmod { order:1; } .pitch-right .flgrid > .flsub:not(.fls1):not(.flmod) { order:3; }
  .pitch-right .fls1g > .vh { order:2; } .pitch-right .fls1g { grid-template-columns:1fr 160px; }
  .fls1 .note { font:700 56px/1 var(--font); } .fls1g { display:grid; grid-template-columns:160px 1fr; gap:14px; --vh-h:300px; }
  .flsrc .vh { --vh-h:300px; width:100%; min-width:0; }
  .fls1 canvas { width:100%; height:80px; display:block; margin:8px 0; }
  .flroute { display:grid; grid-template-columns:110px 80px 1fr; align-items:stretch; gap:0; }
  .flsrc { display:flex; flex-direction:column; align-items:center; justify-content:center; gap:8px; }
  .flsrc .meter { width:26px; height:150px; border-radius:13px; background:var(--panel2); position:relative; overflow:hidden; border:1px solid var(--line); }
  .flsrc .meter i { position:absolute; left:0; right:0; bottom:0; height:0; background:linear-gradient(0deg,var(--accent),var(--accent2)); }
  .flsrc b { font:600 13px var(--mono); }
  .flwires { width:100%; height:100%; }
  .flwires path { fill:none; stroke:var(--line); stroke-width:2; }
  .flwires path.live { stroke:var(--accent); stroke-dasharray:6 6; animation:fldash .8s linear infinite; }
  @keyframes fldash { to { stroke-dashoffset:-12 } }
  .flroute .s2slots .slot { background:var(--panel2); border-color:var(--line); }
  .flfx { display:flex; gap:8px; overflow-x:auto; padding-bottom:6px; align-items:center; }
  .flfx .ped { flex:0 0 auto; min-width:88px; padding:10px; border-radius:12px; background:var(--panel2); border:1px solid var(--line); cursor:pointer; text-align:center; }
  .flfx .ped b { display:block; font-size:12px; } .flfx .ped small { font:10px var(--mono); color:var(--muted); }
  .flfx .ped.on { border-color:var(--accent); } .flfx .ped.sel { box-shadow:0 0 0 2px var(--accent) inset; }
  .flfx .arrow { color:var(--muted); }
  .flfx .ped .tgl { margin-top:6px; padding:2px 8px; font-size:11px; }
  @media (max-width:700px) { .flnode h4 { font-size:10px; letter-spacing:.04em } .flnode p { display:none } .flroute { grid-template-columns:70px 40px 1fr } }
  `,
  render() {
    const nodes = [["IN", "Sensors"], ["PIT", "Pitch"], ["SND", "Sound"], ["FX", "Effects"], ["OUT", "Output"]];
    const sub = (t, b) => `<div class="flsub"><h3>${t}</h3>${b}</div>`;
    return `<style>${this.css}</style>
    <header class="flh"><h1>Turemin</h1><select data-w="flpreset"></select></header>
    <div class="flchain">${nodes.map(([a, n], i) => `<div class="flnode" data-node="${i}"><div class="dot">${a}</div><h4>${n}</h4><p data-w="flsum" data-i="${i}"></p></div>`).join("")}</div>
    <section class="flpanel" data-np="0"><div class="flgrid">
      <div class="flsub fls1"><h3>Pitch hand</h3><div class="fls1g">${vhand(1)}<div><div class="note" data-s="note"></div><div class="info"><span data-s="hz"></span> · <span data-s="mm"></span></div>
        <canvas data-w="fltrail"></canvas><div class="actions">${tgl("hold", "Hold")}${tgl("mute", "Mute")}</div></div></div></div>
      <div class="flsub flmod" style="grid-column:span 2"><h3>Mod hand → targets</h3>
        <div class="flroute"><div class="flsrc">${vhand(2)}<b data-s="s2pct"></b></div>
          <svg class="flwires" data-w="flwires" viewBox="0 0 80 300" preserveAspectRatio="none"></svg>${SEC.modSlots()}</div></div>
      ${sub("Sensor ranges", SEC.sensors())}</div></section>
    <section class="flpanel" data-np="1"><h3>Playing range</h3>${SEC.keyboard()}<div class="flgrid" style="margin-top:12px">${sub("Scale & direction", SEC.pitch())}${sub("Glide", rows(["glide"]))}</div></section>
    <section class="flpanel" data-np="2"><div class="flgrid">${sub("Instrument", SEC.waves() + SEC.instrumentExtras() + rows(["vol", ["if", "notSynth", ["decay"]]]))}
      ${sub("Envelope", SEC.envelope())}${sub("Rhythm", SEC.rhythm())}${sub("Tempo", SEC.tempo())}${sub("Presets", SEC.presets())}</div></section>
    <section class="flpanel" data-np="3"><h3>Signal chain (left → right)</h3>
      <div class="flfx">${PEDALS.map((p, i) => `${i ? '<span class="arrow">→</span>' : ""}<div class="ped" data-ped="${p.id}"><b>${p.name}</b><small data-w="flpsum" data-id="${p.id}"></small><br>${sw(p.sw)}</div>`).join("")}</div>
      ${PEDALS.map(p => `<div class="flsub" data-pp="${p.id}" hidden style="margin-top:12px"><h3>${p.name}</h3>${SEC.pedal(p)}</div>`).join("")}</section>
    <section class="flpanel" data-np="4"><div class="flgrid">${sub("MIDI", SEC.midi())}${sub("Display & board", SEC.device())}${sub("WiFi", SEC.wifi())}
      ${sub("Philips Hue", SEC.hue())}${sub("OSC & grandMA3", SEC.osc())}${sub("Log", SEC.log())}</div></section>`;
  },
  mount(root) {
    const sel = i => { root.querySelectorAll("[data-node]").forEach(n => n.classList.toggle("sel", +n.dataset.node === i));
      root.querySelectorAll("[data-np]").forEach(p => p.hidden = +p.dataset.np !== i); };
    root.querySelector(".flchain").onclick = e => { const n = e.target.closest("[data-node]"); if (n) sel(+n.dataset.node); };
    sel(0);
    const selPed = id => { root.querySelectorAll("[data-ped]").forEach(p => p.classList.toggle("sel", p.dataset.ped === id));
      root.querySelectorAll("[data-pp]").forEach(p => p.hidden = p.dataset.pp !== id); };
    root.querySelector(".flfx").addEventListener("click", e => { const p = e.target.closest("[data-ped]"); if (p && !e.target.closest(".switch")) selPed(p.dataset.ped); });
    selPed("filt");
    const ps = root.querySelector("[data-w=flpreset]");
    this.fill = () => { ps.innerHTML = `<option value="-1">— preset —</option>` + ST.presets.map((n, i) => n ? `<option value="${i}">${i + 1} · ${esc(n)}</option>` : "").join(""); ps.value = ST.current; };
    ps.onchange = () => +ps.value >= 0 && cmd(`preset load ${ps.value}`); this.fill();
    // wires from the S2 meter to the three slots
    this.wires = root.querySelector("[data-w=flwires]");
    this.wires.innerHTML = [50, 150, 250].map(y => `<path d="M0 150 C 40 150, 40 ${y}, 80 ${y}"/>`).join("");
    this.trail = root.querySelector("[data-w=fltrail]"); 
    this.sums = [...root.querySelectorAll("[data-w=flsum]")]; this.psums = [...root.querySelectorAll("[data-w=flpsum]")];
    this.nodes = [...root.querySelectorAll("[data-node]")]; this.peds = [...root.querySelectorAll("[data-ped]")];
  },
  onEvent(w) { if (w === "presets" && this.fill) this.fill(); },
  frame() {
    if (!this.trail || !this.trail.isConnected) return;
    if (this.trail.offsetParent) drawTrail(this.trail);
    const s2live = !!ST.s2 && ST.s2 !== "off";
    [...this.wires.children].forEach((p, i) => p.classList.toggle("live", s2live && P[["s2tgt", "s2tgt2", "s2tgt3"][i]] > 0.5));
    const fx = PEDALS.filter(p => P[p.sw] > 0.5);
    const outs = [P.midi > 0.5 ? "MIDI" : "", P.osc > 0.5 ? "OSC" : "", P.hue > 0.5 ? "Hue" : ""].filter(Boolean);
    const text = [
      `${statusText("note")} · ${statusText("s2pct")}`,
      `${L.scale[Math.round(P.scale)]}<br>${statusText("range")}`,
      `${L.wave[Math.round(P.wave)]}<br>A ${Math.round(P.att)} · R ${Math.round(P.rel)}`,
      `${fx.length} on<br>${fx.slice(0, 3).map(p => p.tag).join(" ")}`,
      `Audio${outs.length ? " · " + outs.join(" · ") : ""}`];
    this.sums.forEach((s, i) => { if (s.innerHTML !== text[i]) s.innerHTML = text[i]; });
    const playing = !!ST.s1;
    this.nodes.forEach((n, i) => { n.classList.toggle("live", playing || (i === 0 && s2live)); n.classList.toggle("flowing", playing && i > 0); });
    this.psums.forEach(s => { const p = PEDALS.find(x => x.id === s.dataset.id), v = P[p.sw] > 0.5 ? pedalSummary(p) : "bypass"; if (s.textContent !== v) s.textContent = v; });
    this.peds.forEach(el => el.classList.toggle("on", P[PEDALS.find(p => p.id === el.dataset.ped).sw] > 0.5));
  },
});
