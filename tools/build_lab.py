#!/usr/bin/env python3
"""Builds ui/lab.html (Design Lab: all UI design candidates in one self-contained file)
from the sources in ui/lab/. The ESP32 serves single files, so CSS and JS are inlined.
Order: shell.html with <!--CSS--> and <!--JS--> markers; JS files in JS_ORDER."""
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent / "ui"
SRC = ROOT / "lab"
JS_ORDER = ["pdef.js", "core.js", "sim.js", "panels.js",
            "skin_classic.js", "skin_instrument.js", "skin_flow.js",
            "skin_board.js", "skin_studio.js", "skin_canvas.js", "boot.js"]

shell = (SRC / "shell.html").read_text()
css = (SRC / "base.css").read_text()
js = "\n".join(f"// ===== {name} =====\n" + (SRC / name).read_text()
               for name in JS_ORDER if (SRC / name).exists())
out = shell.replace("<!--CSS-->", "<style>\n" + css + "\n</style>").replace(
    "<!--JS-->", "<script>\n" + js + "\n</script>")
(ROOT / "lab.html").write_text(out)
print(f"ui/lab.html: {len(out)} bytes")
