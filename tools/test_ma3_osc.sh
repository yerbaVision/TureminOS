#!/bin/sh
# Host test of the OSC packets for the grandMA3 remote (sections of osc.ino and ma3.ino).
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d)
sed -n '/^\/\/ ---------- OSC packet ----------/,/^\/\/ ---------- end of OSC packet ----------/p' sketches/synth_wifi/osc.ino > "$T/osc_section.inc"
sed -n '/^\/\/ ---------- MA3 address ----------/,/^\/\/ ---------- end of MA3 address ----------/p' sketches/synth_wifi/ma3.ino > "$T/ma3_section.inc"
clang++ -std=c++17 -O1 -Wall -I"$T" -o "$T/test" tests/ma3_osc_test.cpp
"$T/test"
