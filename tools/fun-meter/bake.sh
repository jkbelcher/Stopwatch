#!/bin/bash
# This is only needed when changing the art on macOS.
set -eu
cd "$(dirname "$0")/../.."
mkdir -p .pio
clang++ -std=c++17 -O2 -fobjc-arc -framework AppKit -framework CoreText \
  -framework CoreGraphics -framework ImageIO tools/fun-meter/bake.mm -o .pio/fun-meter-bake
.pio/fun-meter-bake
