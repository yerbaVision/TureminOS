#!/bin/sh
# Host test of the formant (vowel) filter in fx.h.
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d)
clang++ -std=c++17 -O2 -I sketches/synth_wifi -o "$T/test" tests/formant_test.cpp
"$T/test"
