// Design switcher, connection choice and the shared render loop.
const app = document.getElementById("app");
let skin = null;
const meterSkins = new Set(SKINS.filter(s => s.meter).map(s => s.id));

function useSkin(id) {
  const next = SKINS.find(s => s.id === id) || SKINS[1];
  if (skin && skin.unmount) skin.unmount();
  if (skin && skin.meter && !next.meter && ST.connected) cmd("meter off");
  skin = next;
  animated.clear();
  onParam.clear();
  document.body.className = "skin-" + skin.id + (P.swapsens > 0.5 ? " pitch-right" : "") + (P.theme > 0.5 ? " theme-light" : " theme-dark");
  app.className = "sk sk-" + skin.id;
  app.innerHTML = skin.render();
  mountWidgets(app);
  if (skin.mount) skin.mount(app);
  updateAll(app);
  tickStatus(app);
  if (skin.meter && ST.connected) cmd("meter on");
  document.querySelectorAll("#labSkins button").forEach(b => b.classList.toggle("on", b.dataset.skin === skin.id));
  try { localStorage.setItem("lab-skin", skin.id); } catch (e) {}
  window.scrollTo(0, 0);
}

document.getElementById("labSkins").innerHTML = SKINS.map(s =>
  `<button data-skin="${s.id}">${s.name}<small>${s.by}</small></button>`).join("");
document.getElementById("labSkins").onclick = e => { const b = e.target.closest("[data-skin]"); if (b) useSkin(b.dataset.skin); };
document.getElementById("labSim").onclick = connectSim;
document.getElementById("labUsb").onclick = connectSerial;
on(w => {
  if (w !== "conn") return;
  const el = document.getElementById("labConn");
  el.textContent = statusText("conn");
  el.classList.toggle("on", ST.connected);
  if (ST.connected && skin && skin.meter) cmd("meter on");
});
on((w, key) => { if (skin && skin.onEvent) skin.onEvent(w, key); });
// Hands appear on the side of their sensor: pitch sensor on mux channel 1 = right
on((w, key) => { if (w === "param" && key === "swapsens") document.body.classList.toggle("pitch-right", P.swapsens > 0.5); });
on((w, key) => { if (w === "param" && key === "theme") { const light = P.theme > 0.5;
  document.body.classList.toggle("theme-light", light); document.body.classList.toggle("theme-dark", !light);
  try { localStorage.setItem("turemin-theme", light ? "light" : "dark"); } catch (e) {} } });

// Render loop: live status ~15x/s, animated widgets every frame
let lastTick = 0;
function frame(t) {
  if (t - lastTick > 60) { lastTick = t; tickStatus(app); }
  animated.forEach(f => f(t));
  if (skin && skin.frame) skin.frame(t);
  requestAnimationFrame(frame);
}
requestAnimationFrame(frame);

// Served by the board -> its WebSocket; opened as a file -> simulator
const onBoard = location.protocol === "http:" && location.hostname && !["localhost", "127.0.0.1"].includes(location.hostname);
if (onBoard) connectSocket(location.host); else connectSim();
let saved = null;
try { saved = localStorage.getItem("lab-skin"); } catch (e) {}
useSkin(saved || "instrument");
