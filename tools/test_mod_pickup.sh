#!/bin/sh
# Host test of the mod hand (mod.ino): keep + pickup, zones, back to base.
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d)
clang++ -std=c++17 -O1 -Wno-unused-variable -I sketches/synth_wifi -x c++ -o "$T/test" tests/mod_pickup_test.cpp
"$T/test"
