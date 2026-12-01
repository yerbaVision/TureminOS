#!/bin/sh
# Builds the public release firmware and checks it for private data before anything is published.
#   tools/build_release.sh v1.2.3      -> dist/turemin.bin + dist/version.json
# Used by .github/workflows/release.yml (and works locally, nothing is uploaded here).
#
# The release build (-DTUREMIN_RELEASE) contains no passwords: the board keeps them in NVS
# (loadSecrets in updater.ino). Paths of the build machine are rewritten (-ffile-prefix-map).
# The privacy check fails the build if the image or the embedded web UI contains any of:
# the passwords from config.h, the config.example.h placeholders, the home directory, user name,
# git e-mail, or "/Users/". It never prints the secrets themselves.
set -eu
cd "$(dirname "$0")/.."

VERSION="${1:-}"
echo "$VERSION" | grep -Eq '^v[0-9]+\.[0-9]+\.[0-9]+$' || { echo "usage: $0 vMAJOR.MINOR.PATCH" >&2; exit 2; }
MAJOR=$(echo "$VERSION" | cut -c2- | cut -d. -f1)
MINOR=$(echo "$VERSION" | cut -d. -f2)
PATCH=$(echo "$VERSION" | cut -d. -f3)

FQBN="esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,USBMode=default"
SKETCH=sketches/synth_wifi
OUT=dist
export ARDUINO_DIRECTORIES_USER="${ARDUINO_DIRECTORIES_USER:-$PWD/.arduino}"

# CI has no config.h (git-ignored): the example is enough, a release build uses no password from it
[ -f "$SKETCH/config.h" ] || cp "$SKETCH/config.example.h" "$SKETCH/config.h"

python3 tools/embed_ui.py >/dev/null  # the web UI that goes into the image is the committed one
python3 tools/gen_whatsnew.py >/dev/null  # What's new page from the CHANGELOG section of this release (#84)
rm -rf "$OUT"
mkdir -p "$OUT/build"
MAP="-ffile-prefix-map=$HOME=/build -ffile-prefix-map=$PWD=/src"
arduino-cli compile --clean --fqbn "$FQBN" \
  --build-property "compiler.cpp.extra_flags=-DTUREMIN_RELEASE -DFW_MAJOR=$MAJOR -DFW_MINOR=$MINOR -DFW_PATCH=$PATCH $MAP" \
  --build-property "compiler.c.extra_flags=$MAP" \
  --output-dir "$OUT/build" "$SKETCH" | grep -E "verwendet|uses" || true
cp "$OUT/build/synth_wifi.ino.bin" "$OUT/turemin.bin"

python3 - "$OUT" "$VERSION" "$SKETCH" <<'EOF'
import hashlib, json, os, re, subprocess, sys
out, version, sketch = sys.argv[1:]
img = open(f"{out}/turemin.bin", "rb").read()
# release notes: the section "## <version>" of CHANGELOG.md (public text, scanned below as well)
log = open("CHANGELOG.md").read()
m = re.search(r"^## %s\s*\n(.*?)(?=^## |\Z)" % re.escape(version), log, re.S | re.M)
if not m and os.environ.get("ALLOW_NO_CHANGELOG") != "1":
    sys.exit(f"CHANGELOG.md has no section '## {version}' - write what is new first")
# ALLOW_NO_CHANGELOG=1: community/fork builds (oss/public/.github/workflows/build.yml) without a section of their own
notes = "\n".join(l.rstrip()[:140] for l in m.group(1).strip().splitlines() if l.strip()) if m else ""
ui = b"".join(open(p, "rb").read() for p in ("ui/index.html", "ui/lab.html")) + notes.encode()

checks = []  # (label, bytes) - the label is printed, the value never
cfg = open(f"{sketch}/config.h").read()
for name in ("AP_PASSWORD", "OTA_PASSWORD"):
    m = re.search(r'#define\s+%s\s+"([^"]*)"' % name, cfg)
    if m and len(m.group(1)) >= 4:
        checks.append((f"{name} from config.h", m.group(1).encode()))
checks += [("config.example.h placeholder", b"change-me"), ("/Users/ path", b"/Users/"),
           ("e-mail address", b"gmail.com")]
# personal words (names, own addresses): one per line in tools/privacy_patterns.txt (private repo only, never exported)
pp = os.path.join(os.path.dirname(os.path.abspath(sketch)), "..", "tools", "privacy_patterns.txt")
if os.path.exists(pp):
    checks += [("personal pattern", l.strip().encode()) for l in open(pp) if l.strip() and not l.startswith("#")]
home = os.path.expanduser("~")
if home not in ("/", "/root", "/home/runner"):
    checks.append(("home directory", home.encode()))
user = os.environ.get("USER", "")
if len(user) >= 4 and user not in ("runner", "root"):
    checks.append(("user name", user.encode()))
try:
    mail = subprocess.run(["git", "config", "user.email"], capture_output=True, text=True).stdout.strip()
    if mail:
        checks.append(("git e-mail", mail.encode()))
except OSError:
    pass
bad = [label for label, value in checks for blob in (img, ui) if value.lower() in blob.lower()]
if bad:
    sys.exit("PRIVACY CHECK FAILED, found: " + ", ".join(sorted(set(bad))) + " - nothing published")
if f"Turemin".encode() not in img or version.encode() not in img:
    sys.exit("sanity check failed: version string missing in the image")

info = {"version": version,
        "url": f"https://github.com/yerbaVision/Turemin-firmware/releases/download/{version}/turemin.bin",
        "size": len(img), "sha256": hashlib.sha256(img).hexdigest(), "notes": notes}
# #47: signature of the image (ECDSA P-256 over its SHA-256, openssl), key from FIRMWARE_SIGNING_KEY (PEM text, CI secret) or
# FIRMWARE_SIGNING_KEY_FILE (local). Devices from v1.17.1 on refuse images without a valid one. REQUIRE_SIGNATURE=1: no key = fail.
import base64, tempfile
pem, keyfile = os.environ.get("FIRMWARE_SIGNING_KEY", ""), os.environ.get("FIRMWARE_SIGNING_KEY_FILE", "")
if pem.strip():
    tf = tempfile.NamedTemporaryFile("w", delete=False, suffix=".pem")
    tf.write(pem if pem.endswith("\n") else pem + "\n")
    tf.close()
    keyfile = tf.name
if keyfile:
    sig = subprocess.run(["openssl", "dgst", "-sha256", "-sign", keyfile, f"{out}/turemin.bin"], capture_output=True, check=True).stdout
    if pem.strip():
        os.unlink(keyfile)
    info["sig"] = base64.b64encode(sig).decode()
    print("signed (ECDSA P-256)")
elif os.environ.get("REQUIRE_SIGNATURE") == "1":
    sys.exit("no signing key (FIRMWARE_SIGNING_KEY): a release must be signed - nothing published")
else:
    print("NOT signed (no key): devices from v1.17.1 on will refuse this image")
json.dump(info, open(f"{out}/version.json", "w"), indent=2)
open(f"{out}/notes.md", "w").write(notes + "\n")
print(f"privacy check passed ({len(checks)} patterns), {len(img)} bytes, sha256 {info['sha256'][:16]}...")
EOF
cp "$OUT/build/synth_wifi.ino.elf" "$OUT/turemin.elf"  # debug symbols: decode crash dumps (private repo only, release.yml)
rm -rf "$OUT/build"
ls -l "$OUT"
