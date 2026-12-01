#!/usr/bin/env python3
"""OTA password of one Turemin (dev builds, #47 C, 2026-11-25).

Every self-built Turemin derives its own OTA password: SHA-256 of OTA_PASSWORD (config.h) + ":" + its WiFi MAC
(12 hex digits), the first 20 hex characters. This script asks the Turemin for its MAC ("version" over the WebSocket,
allowed without pairing) and prints the password, for:

    OTAPW=$(python3 tools/ota_pw.py 192.168.1.50)
    arduino-cli upload ... --protocol network --upload-field "password=$OTAPW" sketches/synth_wifi

    python3 tools/ota_pw.py --mac 3c84279f140c      # without asking the device
    python3 tools/ota_pw.py --pair 192.168.1.50  # pairing token of an own build (ws://<ip>/ws?t=<token>)

Never paste the output anywhere; it is only meant for the variable above.
"""
import base64, hashlib, os, re, socket, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def master():
    m = re.search(r'^#define OTA_PASSWORD "(.*)"', (ROOT / "sketches/synth_wifi/config.h").read_text(), re.M)
    if not m:
        sys.exit("OTA_PASSWORD not found in sketches/synth_wifi/config.h")
    return m.group(1)


def ask_mac(host):
    s = socket.create_connection((host, 80), 5)
    key = base64.b64encode(os.urandom(16)).decode()
    s.sendall(f"GET /ws HTTP/1.1\r\nHost: {host}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
              f"Sec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n".encode())
    buf = b""
    while b"\r\n\r\n" not in buf:
        buf += s.recv(4096)
    buf = buf.split(b"\r\n\r\n", 1)[1]
    msg, mask = b"version", os.urandom(4)
    s.sendall(bytes([0x81, 0x80 | len(msg)]) + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(msg)))
    s.settimeout(0.3)
    end = time.time() + 4
    while time.time() < end:
        try:
            buf += s.recv(65536)
        except socket.timeout:
            pass
        m = re.search(rb"VERSION .*? mac ([0-9a-f]{12})", buf)
        if m:
            return m.group(1).decode()
    sys.exit(f"no MAC from {host} (old firmware? then use the old password from config.h once)")


def main():
    a = sys.argv[1:]
    pair = bool(a) and a[0] == "--pair"
    if pair:
        a = a[1:]
    if len(a) == 2 and a[0] == "--mac":
        mac = a[1].lower().replace(":", "")
    elif len(a) == 1:
        mac = ask_mac(a[0])
    else:
        sys.exit(__doc__)
    pw = hashlib.sha256(f"{master()}:{mac}".encode()).hexdigest()[:20]
    print(hashlib.sha256(f"{pw}:pair".encode()).hexdigest()[:16] if pair else pw)


if __name__ == "__main__":
    main()
