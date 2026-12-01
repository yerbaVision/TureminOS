#!/usr/bin/env python3
"""ui/lab/pdef.js from PARAM_DEFS in sketches/synth_wifi/params.h: {"key": [default, min, max]}.
Run after adding parameters, then tools/build_lab.py and tools/embed_ui.py."""
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
src = (ROOT / "sketches/synth_wifi/params.h").read_text()
# the wave range is WAVE_COUNT - 1 (synth_wifi.ino), not a number in params.h
wave_count = int(re.search(r"const int WAVE_COUNT = (\d+);", (ROOT / "sketches/synth_wifi/synth_wifi.ino").read_text()).group(1))
src = src.replace("WAVE_COUNT - 1", str(wave_count - 1))
mod_last = int(re.search(r"const int MOD_TARGET_LAST = (\d+);", (ROOT / "sketches/synth_wifi/synth_wifi.ino").read_text()).group(1))
src = src.replace("MOD_TARGET_LAST", str(mod_last))
body = src[src.index("const ParamDef PARAM_DEFS[P_COUNT] = {"):]
body = body[:body.index("\n};")]
num = r"\s*(-?[\d.]+)f?\s*"
defs = {k: [float(a), float(b), float(c)] for k, a, b, c in
        re.findall(r'\{"(\w+)",' + num + "," + num + "," + num + r"\}", body)}
(ROOT / "ui/lab/pdef.js").write_text("const PDEF = " + json.dumps(defs, separators=(",", ":")) + ";\n")
print(len(defs), "parameters")
