#!/bin/sh
# Host test of the TCA9555 quadrature decoder in knobs.ino (board V2 encoders).
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d)
sed -n '/^\/\/ ---------- TCA9555 quadrature/,/^\/\/ ---------- end quadrature/p' sketches/synth_wifi/knobs.ino > "$T/quad_section.inc"
clang++ -std=c++17 -O1 -Wall -I"$T" -o "$T/test" tests/knob_quad_test.cpp
"$T/test"
