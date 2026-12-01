#!/usr/bin/env python3
"""Copies Mutable Instruments Plaits (MIT, Emilie Gillet) into the firmware: sketches/synth_wifi/src/{plaits,stmlib},
plus the plate reverb of Rings (src/rings/dsp/fx).
Usage: python3 tools/vendor_plaits.py <eurorack checkout> <stmlib checkout>
(git clone --depth 1 https://github.com/pichenettes/eurorack ; .../stmlib)

Changes to the original, all marked "Turemin:":
- includes made relative (Arduino compiles src/ without an include path for it)
- plaits/dsp/dsp.h: sample rate 44100 (Turemin's), was 48000 / 47872.34 (the module's clock)
- stmlib/stmlib.h: TEST defined (portable code paths: no STM32 intrinsics, no flash access), stdio.h for the mock
"""
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DST = ROOT / "sketches" / "synth_wifi" / "src"
euro, stm = Path(sys.argv[1]), Path(sys.argv[2])

for d in ("plaits", "stmlib", "rings"):
    shutil.rmtree(DST / d, ignore_errors=True)
(DST / "plaits").mkdir(parents=True)
shutil.copytree(euro / "plaits" / "dsp", DST / "plaits" / "dsp")
for f in ("resources.cc", "resources.h", "user_data.h"):
    shutil.copy(euro / "plaits" / f, DST / "plaits" / f)
(DST / "rings" / "dsp" / "fx").mkdir(parents=True)  # the plate reverb of Rings (reverb.h + its fx_engine.h)
for f in ("reverb.h", "fx_engine.h"):
    shutil.copy(euro / "rings" / "dsp" / "fx" / f, DST / "rings" / "dsp" / "fx" / f)
(DST / "stmlib").mkdir()
for d in ("dsp", "utils", "fft"):
    shutil.copytree(stm / d, DST / "stmlib" / d)
for f in ("stmlib.h", "LICENSE"):
    shutil.copy(stm / f, DST / "stmlib" / f)

inc = re.compile(r'#include "((?:plaits|stmlib|rings)/[^"]+)"')
for p in DST.rglob("*"):
    if p.suffix not in (".h", ".cc", ".cpp"):
        continue
    text = p.read_text()
    text = inc.sub(lambda m: '#include "%s"' % os.path.relpath(DST / m.group(1), p.parent), text)
    p.write_text(text)

dsp = DST / "plaits" / "dsp" / "dsp.h"
t = dsp.read_text()
t = t.replace("static const float kSampleRate = 48000.0f;",
              "static const float kSampleRate = 44100.0f;  // Turemin: its sample rate (was 48000)")
t = t.replace("static const float kCorrectedSampleRate = 47872.34f;",
              "static const float kCorrectedSampleRate = 44100.0f;  // Turemin: exact I2S clock (module: 47872.34)")
dsp.write_text(t)
assert "44100" in t

s = DST / "stmlib" / "stmlib.h"
t = s.read_text()
t = t.replace("#ifndef STMLIB_STMLIB_H_\n#define STMLIB_STMLIB_H_\n",
              "#ifndef STMLIB_STMLIB_H_\n#define STMLIB_STMLIB_H_\n\n"
              "// Turemin: the portable code paths (no STM32 intrinsics, no flash access)\n"
              "#ifndef TEST\n#define TEST\n#endif\n#include <stdio.h>\n", 1)
assert "Turemin" in t
s.write_text(t)

rv = DST / "rings" / "dsp" / "fx" / "reverb.h"  # Turemin: its LFO rates assume 48 kHz
t = rv.read_text().replace("/ 48000.0f", "/ 44100.0f")
rv.write_text(t)

# Turemin: the .cc files with -O2 instead of Arduino's -Os (the DSP inlines live in the headers they include)
for p in DST.rglob("*.cc"):
    t = p.read_text()
    if "GCC optimize" not in t:
        p.write_text('#pragma GCC optimize("O2")  // Turemin: speed over size for the DSP\n' + t)

rev = lambda d: subprocess.run(["git", "-C", str(d), "rev-parse", "--short", "HEAD"], capture_output=True, text=True).stdout.strip()
(DST / "PLAITS.md").write_text(
    "# Plaits in Turemin\n\nMutable Instruments Plaits by Emilie Gillet, MIT licence (header of every file, stmlib/LICENSE).\n"
    f"From github.com/pichenettes/eurorack @ {rev(euro)} and github.com/pichenettes/stmlib @ {rev(stm)}, copied by\n"
    "tools/vendor_plaits.py. Changes (marked \"Turemin:\"): relative includes, sample rate 44100, TEST defined in stmlib.h, -O2 pragma in the .cc files.\n")
print("vendored into", DST)
