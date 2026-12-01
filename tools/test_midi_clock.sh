#!/bin/sh
# Host test of the MIDI clock (out: 24/quarter, Start on the bar line, Stop; in: tempo + phase lock).
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d)
sed -n '/^\/\/ ---------- MIDI clock ----------/,$p' sketches/synth_wifi/midi.ino > "$T/clock_section.inc"
clang++ -std=c++17 -O1 -Wall -Wno-unused-variable -I"$T" -o "$T/test" tests/midi_clock_test.cpp
"$T/test"
