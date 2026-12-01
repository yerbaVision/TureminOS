#!/usr/bin/env python3
"""MIDI file -> "startmel" commands for a device's own start melody (welcome 3, sketches/synth_wifi/startmel.ino).
The melody is sent to one device and stored there; it never goes into the firmware or this repository
(keep the MIDI files in private/, which git ignores).

    python3 tools/midi_to_startmel.py <file.mid> [--bars 2] [--tracks 2,3] [--end 52,57,64] [--send 192.168.1.50]

Needs mido (pip install mido). Notes of the chosen tracks in the first bars, merged per 16th step (max. 3 notes),
--end adds a last chord that rings out on the step after the bars. --send: over WiFi (WebSocket), then "save" and
"set welcome 3"; without it the commands are printed."""
import argparse, base64, os, socket, sys, time
import mido

ap = argparse.ArgumentParser()
ap.add_argument("file")
ap.add_argument("--bars", type=int, default=2)
ap.add_argument("--tracks", default="")
ap.add_argument("--end", default="")
ap.add_argument("--send", default="")
a = ap.parse_args()

m = mido.MidiFile(a.file)
tpb = m.ticks_per_beat
tempo = next((x.tempo for t in m.tracks for x in t if x.type == "set_tempo"), 500000)
bpm = 60e6 / tempo
beats = next((x.numerator * 4 / x.denominator for t in m.tracks for x in t if x.type == "time_signature"), 4)
limit = a.bars * beats * 4  # 16ths
want = {int(x) for x in a.tracks.split(",") if x} or None
hits = {}
for i, t in enumerate(m.tracks):
    if want is not None and i not in want:
        continue
    tick, on = 0, {}
    for x in t:
        tick += x.time
        if x.type == "note_on" and x.velocity > 0 and x.channel != 9:
            on[(x.channel, x.note)] = tick
        elif x.type in ("note_off", "note_on") and (x.channel, x.note) in on:
            s = on.pop((x.channel, x.note))
            step = round(s / tpb * 4)
            if step < limit:
                h = hits.setdefault(step, [1, []])
                h[0] = max(h[0], max(1, round((tick - s) / tpb * 4)))
                if x.note not in h[1]:
                    h[1].append(x.note)
if a.end:
    hits[int(limit)] = [8, [int(n) for n in a.end.split(",")]]
cmds, line = [f"startmel clear {bpm:.1f}"], "startmel add"
for step in sorted(hits):
    ln, notes = hits[step]
    tok = f" {step}:{ln}:{','.join(map(str, sorted(notes)[:3]))}"
    if len(line) + len(tok) > 100:
        cmds.append(line)
        line = "startmel add"
    line += tok
cmds += [line, "startmel save", "set welcome 3"]
print(f"{len(hits)} hits, {bpm:.1f} BPM, {a.bars} bars", file=sys.stderr)
if not a.send:
    print("\n".join(cmds))
    sys.exit()

# minimal WebSocket client (the device's /ws, tools send no Origin)
s = socket.create_connection((a.send, 80), 5)
key = base64.b64encode(os.urandom(16)).decode()
s.sendall(f"GET /ws HTTP/1.1\r\nHost: {a.send}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
          f"Sec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n".encode())
buf = b""
while b"\r\n\r\n" not in buf:
    buf += s.recv(4096)
for c in cmds:
    d, mask = c.encode(), os.urandom(4)
    s.sendall(bytes([0x81, 0x80 | len(d)]) + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(d)))
    time.sleep(0.3)
s.settimeout(0.3)
out, end = b"", time.time() + 1.5  # the device streams readings all the time: read for a moment only
while time.time() < end:
    try:
        x = s.recv(65536)
    except socket.timeout:
        continue
    if not x:
        break
    out += x
s.close()
for ln in out.decode(errors="replace").splitlines():
    if "STARTMEL" in ln or "startmel" in ln or "welcome" in ln:
        print(ln[ln.find("S") if "STARTMEL" in ln else 0:].strip())
