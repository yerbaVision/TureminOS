#!/usr/bin/env python3
"""Read the ESP32 serial port for a fixed time, print everything, exit.

Replaces `arduino-cli monitor`, which blocks forever.

Usage:
  python3 tools/serial_read.py [PORT] [--seconds N] [--baud B] [--reset]

--reset pulses EN via RTS (DevKitC auto-reset circuit) so the output
starts from a fresh boot.
"""
import glob, os
import argparse
import sys
import time

import serial

DEFAULT_PORT = os.environ.get("TUREMIN_PORT") or next(iter(sorted(glob.glob("/dev/cu.wchusbserial*"))), "/dev/ttyUSB0")  # CH343 UART


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port", nargs="?", default=DEFAULT_PORT)
    ap.add_argument("--seconds", type=float, default=5.0)
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--reset", action="store_true")
    args = ap.parse_args()

    ser = serial.Serial()
    ser.port = args.port
    ser.baudrate = args.baud
    ser.timeout = 0.1
    # DTR/RTS are wired to GPIO0/EN on the DevKitC. Keep both released
    # before opening, otherwise the board may be held in reset or boot mode.
    ser.dtr = False
    ser.rts = False
    ser.open()

    if args.reset:
        ser.rts = True   # EN low -> reset
        time.sleep(0.1)
        ser.rts = False  # EN high -> run (GPIO0 stays high -> normal boot)

    end = time.time() + args.seconds
    while time.time() < end:
        data = ser.read(ser.in_waiting or 1)
        if data:
            sys.stdout.write(data.decode("utf-8", errors="replace"))
            sys.stdout.flush()
    ser.close()
    print(f"\n--- {args.seconds:.0f} s gelesen von {args.port} ---")


if __name__ == "__main__":
    main()
