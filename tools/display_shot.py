#!/usr/bin/env python3
"""Screenshot of the board's display: sends "shot" (and optional commands before it, e.g.
"enc press") over USB and writes a PNG.   python3 tools/display_shot.py out.png ["enc press" ...]"""
import glob, os
import sys
import time

import serial
from PIL import Image

PORT = os.environ.get("TUREMIN_PORT") or next(iter(sorted(glob.glob("/dev/cu.wchusbserial*"))), "/dev/ttyUSB0")  # CH343 UART


def grab(s):
    s.reset_input_buffer()
    s.write(b"shot\n")
    raw = b""
    end = time.time() + 60
    while time.time() < end and b"SHOT end" not in raw:  # whole stream first: readline() can return half lines
        raw += s.read(65536)
    return raw


def parse(raw):
    w = h = 0
    pixels = []
    for line in raw.decode(errors="replace").splitlines():
        line = line.strip()
        if line.startswith("SHOT ") and line != "SHOT end":
            w, h = map(int, line.split()[1:3])
        elif line.startswith("SH ") and w:
            for tok in line.split()[1:]:
                if ":" not in tok:
                    continue
                n, c = tok.split(":")
                c = int(c, 16)
                rgb = (((c >> 11) & 31) * 255 // 31, ((c >> 5) & 63) * 255 // 63, (c & 31) * 255 // 31)
                pixels += [rgb] * int(n)
    return w, h, pixels


def main():
    out, cmds = sys.argv[1], sys.argv[2:]
    s = serial.Serial()
    s.port, s.baudrate, s.timeout, s.dtr, s.rts = PORT, 115200, 0.2, False, False
    s.open()
    for c in cmds:
        s.write((c + "\n").encode())
        time.sleep(0.4)
    time.sleep(0.4)
    for _ in range(3):  # output of other tasks (e.g. the update check) can cut a line: try again
        w, h, pixels = parse(grab(s))
        if w and len(pixels) == w * h:
            break
    s.close()
    assert w and len(pixels) == w * h, f"incomplete: {len(pixels)} of {w * h} pixels"
    img = Image.new("RGB", (w, h))
    img.putdata(pixels)
    img.save(out)
    print("saved", out, w, h)


if __name__ == "__main__":
    main()
