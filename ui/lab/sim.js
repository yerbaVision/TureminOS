// Simulated board for testing without the ESP32: answers the same text protocol, keeps
// parameters and presets, moves two virtual hands and applies sensor-2 modulation.
// Nothing here is shown as real data: the header says "Simulator".
class Simulator {
  constructor(out) {
    this.out = out;
    this.p = {};
    for (const [k, [d]] of Object.entries(PDEF)) this.p[k] = d;
    Object.assign(this.p, { wave: 20, wtpos: 0.4, fxrev: 1, rmix: 0.35, fxfilt: 1, cut: 2400, fxecho: 1, dmix: 0.2,
      s2tgt: 3, s2min: 0.3, s2max: 0.9, s2tgt2: 13, scale: 4, lo: 50, oct: 2.5 });
    this.presets = ["Classic Theremin", "Glass Bells", "Fuzz Lead", "Sub Drone", "Flute", "Synthwave Arp", null, null];
    this.store = this.presets.map(() => null);
    this.current = 0;
    this.t0 = performance.now();
    this.meter = false;
    this.beat = 0;
    this.nextBeat = performance.now();
    this.timer = setInterval(() => this.tick(), 50);
    this.s2Timer = 0;
  }
  stop() { clearInterval(this.timer); }
  emit(line) { setTimeout(() => this.out(line), 5); }
  sendAll() {
    for (const k in this.p) this.emit(`P ${k} ${+this.p[k].toFixed(4)}`);
    this.emit("NET ap Turemin 192.168.4.1 sta Simulated-WiFi connected 192.168.1.50");
    this.emit(`OSC ${this.p.osc > 0.5 ? "on" : "off"} broadcast ${Math.round(this.p.oscport)}`);
    this.emit("HUE none - room -1 lights 0");
    this.emit("P end");
  }
  list() {
    this.presets.forEach((n, i) => n && this.emit(`PRESET ${i} ${n}`));
    this.emit(`PRESET current ${this.current}`);
    this.emit("PRESET end");
  }
  receive(text) {
    for (const raw of text.split("\n")) {
      const line = raw.trim();
      if (!line) continue;
      const [c, a, ...rest] = line.split(/\s+/);
      if (c === "set" && a in this.p) {
        const [, lo, hi] = PDEF[a];
        this.p[a] = Math.min(hi, Math.max(lo, +rest[0]));
        this.emit(`P ${a} ${+this.p[a].toFixed(4)}`);
      } else if (c === "get") this.sendAll();
      else if (c === "preset") {
        const n = +rest[0];
        if (a === "list") this.list();
        else if (a === "load" && this.presets[n]) { this.current = n; if (this.store[n]) Object.assign(this.p, this.store[n]); this.sendAll(); this.list(); }
        else if (a === "save") { this.presets[n] = rest.slice(1).join(" ") || "Untitled"; this.store[n] = { ...this.p }; this.current = n; this.list(); }
        else if (a === "dump") { if (this.presets[n]) { this.emit(`PD ${n} name ${this.presets[n]}`);
            const src = this.store[n] || this.p; for (const k in src) if (!["near", "far", "midi", "osc", "hue"].includes(k)) this.emit(`PD ${n} ${k} ${+src[k].toFixed(4)}`); }
          this.emit(`PD ${n} end`); }
        else if (a === "init") { for (const [k, [d]] of Object.entries(PDEF)) if (!["near", "far", "lo", "oct"].includes(k)) this.p[k] = d; this.current = -1; this.sendAll(); this.list(); }
      } else if (c === "meter") this.meter = a !== "off";
      else if (c === "osc") this.emit(`OSC ${this.p.osc > 0.5 ? "on" : "off"} ${a === "ip" && rest[0] !== "auto" ? rest[0] : a === "here" ? "192.168.1.20" : "broadcast"} ${Math.round(this.p.oscport)}`);
      else if (c === "hue") this.emit(a === "scan" ? "HUE searching" : "HUE none - room -1 lights 0");
      else if (c === "defaults") { for (const [k, [d]] of Object.entries(PDEF)) this.p[k] = d; this.sendAll(); }
      else this.emit(`OK ${line} (simulated)`);
    }
  }
  tick() {
    const now = performance.now(), t = (now - this.t0) / 1000, p = this.p;
    // pitch hand: drifts in and out, glides up and down
    const present = Math.sin(t * 0.35) > -0.55 || p.hold > 0.5;
    if (present) {
      const mm = Math.round(p.near + (p.far - p.near) * (0.5 + 0.42 * Math.sin(t * 0.8) * Math.cos(t * 0.23)));
      let pos = 1 - (mm - p.near) / (p.far - p.near);
      if (p.inv > 0.5) pos = 1 - pos;
      let note = p.lo + pos * p.oct * 12;
      if (p.scale > 0.5) note = Math.round(note);
      const hz = 440 * Math.pow(2, (note - 69) / 12);
      this.out(`${Math.round(now)} ms  ${mm} mm  (status 0)  ${hz.toFixed(1)} Hz  ${noteName(note)}${p.hold > 0.5 ? "  HOLD" : ""}`);
    } else this.out(`${Math.round(now)} ms  Out of range`);

    // modulation hand: 10 per second, applies its targets like mod.ino
    if (++this.s2Timer % 2 === 0) {
      const s2present = p.s2on > 0.5 && Math.sin(t * 0.27 + 1.3) > -0.3;
      if (p.s2on < 0.5) this.out("S2 off");
      else if (!s2present) this.out("S2 out");
      else {
        const x = 0.5 + 0.48 * Math.sin(t * 0.6 + 0.7);
        const mm = Math.round(p.s2far - x * (p.s2far - p.s2near));
        this.out(`S2 ${mm} mm ${x.toFixed(2)}`);
        [["s2tgt", "s2min", "s2max", "s2start"], ["s2tgt2", "s2min2", "s2max2", "s2start2"], ["s2tgt3", "s2min3", "s2max3", "s2start3"]].forEach(([tg, mn, mx, st]) => {
          const key = L.s2tgt[Math.round(p[tg])][0];
          if (!key || x < p[st]) return;
          const xs = p[st] > 0 ? (x - p[st]) / (1 - p[st]) : x;
          const [, lo, hi] = PDEF[key], f = p[mn] + (p[mx] - p[mn]) * xs;
          const v = key === "cut" ? lo * Math.pow(hi / lo, f) : lo + f * (hi - lo);
          p[key] = v;
          this.out(`P ${key} ${+v.toFixed(4)}`);
        });
      }
    }
    if (p.met > 0.5 && now >= this.nextBeat) {
      this.out(`BEAT ${this.beat}`);
      this.beat = (this.beat + 1) % Math.max(1, Math.round(p.mbeats));
      this.nextBeat = now + 60000 / p.bpm / (p.mdiv > 0.5 ? 2 : 1);
    } else if (p.met < 0.5) this.nextBeat = now;
    if (this.meter && this.s2Timer % 2 === 0) {
      const db = present && p.mute < 0.5 ? -6 - 3 * Math.abs(Math.sin(t * 2)) + 20 * Math.log10(Math.max(0.01, p.vol / 0.25)) / 4 : -99;
      this.out(`LVL ${Math.pow(10, db / 20).toFixed(3)} ${db.toFixed(1)} ${db.toFixed(1)} 70 0`);
    }
  }
}
