#!/bin/sh
# Host test of key, scale and chord logic (the "pitch mapping" section of sensors.ino).
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d)
sed -n '/^\/\/ ---------- pitch mapping ----------/,/^void pitchColor/p' sketches/synth_wifi/sensors.ino | sed '$d' > "$T/pitch_section.inc"
clang++ -std=c++17 -O1 -Wno-unused-variable -I"$T" -o "$T/test" tests/chords_test.cpp
"$T/test"
