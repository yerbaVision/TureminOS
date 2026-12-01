#!/usr/bin/env python3
"""Sound packs (#17): packs/*.txt -> web/packs/<id>.json and web/packs/index.json for turemin.com/packs.
A pack line is "Name | key=value ..." like a factory preset; every key is checked against params.h (sound
parameters only, no setup ones), values against min/max. In the JSON each sound becomes the share text of
Sound > Share this sound ("key=value&..."), which the app loads with "sound + ..." / "sound end".
    python3 tools/make_packs.py"""
import json, re, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
params = {}
for m in re.finditer(r'\{"(\w+)",\s*([-\d.eE+f]+|\w+ ?- ?\d+|[A-Z_]+[^,]*),\s*([-\d.eE+f]+),\s*([^}]+)\}', (ROOT / "sketches/synth_wifi/params.h").read_text()):
    key, lo, hi = m.group(1), m.group(3), m.group(4)
    hi = hi.split("//")[0].strip()
    try: params[key] = (float(lo.rstrip("f")), float(hi.rstrip("f")))
    except ValueError: params[key] = (None, None)  # a bound from a constant (WAVE_COUNT - 1 …): not checked
SETUP = set(re.findall(r'case P_(\w+):', (ROOT / "sketches/synth_wifi/presets.ino").read_text().split("bool isGlobalParam")[1].split("\n}\n")[0]))
out = ROOT / "web" / "packs"
out.mkdir(parents=True, exist_ok=True)
index, errors = [], []
for f in sorted((ROOT / "packs").glob("*.txt")):
    meta, sounds = {}, []
    for ln, line in enumerate(f.read_text().splitlines(), 1):
        line = line.strip()
        if not line or line.startswith("#"): continue
        if line.startswith("@"):
            k, v = line[1:].split(" ", 1); meta[k] = v; continue
        name, body = [x.strip() for x in line.split("|", 1)]
        pairs = []
        for kv in body.split():
            k, v = kv.split("=")
            if k not in params: errors.append(f"{f.name}:{ln} unknown key {k}"); continue
            if k.upper() in SETUP: errors.append(f"{f.name}:{ln} {k} is a setup parameter (not in a sound)"); continue
            lo, hi = params[k]
            if lo is not None and not (lo <= float(v) <= hi): errors.append(f"{f.name}:{ln} {k}={v} outside {lo}..{hi}")
            pairs.append(f"{k}={v}")
        if len(name) > 20: errors.append(f"{f.name}:{ln} name longer than 20: {name}")
        sounds.append({"n": name, "t": "&".join(pairs)})
    pack = {"id": meta["id"], "name": meta["name"], "desc": meta.get("desc", ""), "sounds": sounds}
    (out / f"{meta['id']}.json").write_text(json.dumps(pack, ensure_ascii=False, indent=1))
    index.append({"id": pack["id"], "name": pack["name"], "desc": pack["desc"], "count": len(sounds), "names": [s["n"] for s in sounds]})
if errors: sys.exit("\n".join(errors))
(out / "index.json").write_text(json.dumps(index, ensure_ascii=False, indent=1))
print(f"{len(index)} pack(s):", ", ".join(f"{p['name']} ({p['count']})" for p in index))
