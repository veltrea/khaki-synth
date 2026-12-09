#!/bin/sh
# Renders every program of the built native plugin through the VST2 ABI and
# compares it, sample by sample, with the upstream engine driven the way the
# upstream VST3 processor drives it. Usage (from the project folder):
#   sh tests/compare/run.sh            sound comparison
#   CPU=1 sh tests/compare/run.sh      also print desktop CPU per program
set -e
cd "$(dirname "$0")/../.."
OUT=build/compare
mkdir -p "$OUT"
clang++ -std=c++17 -O2 -w -Itests/compare -Isrc/engine -I../sdk/framework \
  tests/compare/compare.cpp -o "$OUT/compare"
SWITCH2=1 V3=1 FRESH=1 PRE=1.0 "$OUT/compare" build/native/khaki-synth.dylib \
  "Content/Presets/Synth2 Factory" "Content/Presets/Madame Eljay" | grep -v "^DIFF.*e-3[0-9]"
