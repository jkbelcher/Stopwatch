#!/usr/bin/env bash
# Run without a display or USB connection. Reuse the simulator's M5GFX build.
set -euo pipefail
cd "$(dirname "$0")/../.."
export PLATFORMIO_BUILD_DIR="${PLATFORMIO_BUILD_DIR:-$PWD/.pio/fun-meter-check}"
pio run -e sim --silent
d="$PLATFORMIO_BUILD_DIR/sim"
"${CXX:-c++}" -std=c++17 -O2 -Isrc -Ilib/fx_core/src -I.pio/libdeps/sim/M5GFX/src \
  $(sdl2-config --cflags) tools/fun-meter/check.cpp \
  "$d"/src/patterns/partypack/FunMeterPattern.o "$d"/src/patterns/OrbitsPattern.o \
  "$d"/src/platform/sim/demo_beat.o "$d"/lib*/libfx_core.a "$d"/lib*/libM5GFX.a \
  $(sdl2-config --libs) -o "$d/check-meter"
"$d/check-meter"
