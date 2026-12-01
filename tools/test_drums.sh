#!/bin/sh
# Host test of the drum kit, sequencer and air drums (sketches/synth_wifi/drums.h).
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d)
clang++ -std=c++17 -O1 -Wall -Wno-unused-variable -I sketches/synth_wifi -o "$T/test" tests/drums_test.cpp
"$T/test"
