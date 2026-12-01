#!/usr/bin/env python3
"""Live view of the VL53L0X distance as number + bar. Stop with Ctrl+C.

Usage:
  python3 tools/live.py [PORT] [--max MM] [--seconds N]
"""
import glob, os
import argparse
import re
import time

import serial

DEFAULT_PORT = os.environ.get("TUREMIN_PORT") or next(iter(sorted(glob.glob("/dev/cu.wchusbserial*"))), "/dev/ttyUSB0")  # CH343 UART
LINE_RE = re.compile(r"(\d+) mm\s+\(status (\d+)\)")
BAR_WIDTH = 50


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port", nargs="?", default=DEFAULT_PORT)
    ap.add_argument("--max", type=int, default=500, help="mm for a full bar")
    ap.add_argument("--seconds", type=float, default=0, help="0 = endless")
    args = ap.parse_args()

    ser = serial.Serial()
    ser.port = args.port
    ser.baudrate = 115200
    ser.timeout = 0.5
    # Keep DTR/RTS released so opening the port does not reset the board
    ser.dtr = False
    ser.rts = False
    ser.open()

    print(f"Live-Distanz von {args.port}  (Ctrl+C beendet)\n")
    end = time.time() + args.seconds if args.seconds else None
    try:
        while end is None or time.time() < end:
            line = ser.readline().decode("utf-8", errors="replace").strip()
            if not line:
                continue
            m = LINE_RE.search(line)
            if m:
                mm, status = int(m.group(1)), int(m.group(2))
                filled = min(BAR_WIDTH, round(mm / args.max * BAR_WIDTH))
                bar = "█" * filled + "·" * (BAR_WIDTH - filled)
                note = "" if status == 0 else f"  status {status}"
                print(f"{mm:5d} mm  {bar}{note}")
            elif "Out of range" in line:
                print("  ---    " + " " * BAR_WIDTH + "  Out of range")
    except KeyboardInterrupt:
        pass
    finally:
        ser.close()


if __name__ == "__main__":
    main()
