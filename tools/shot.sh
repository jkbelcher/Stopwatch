#!/usr/bin/env bash
# Saves one simulator frame as an image, so a pattern can be checked without
# watching the window.
#
#   tools/shot.sh [pattern-index] [frame-number]
#
# Writes shots/pattern-<index>.png on macOS, or .bmp where `sips` is missing.
set -euo pipefail
cd "$(dirname "$0")/.."

pattern="${1:-0}"
frame="${2:-90}"
bmp="shots/pattern-${pattern}.bmp"

mkdir -p shots
pio run -e sim --silent
STOPWATCH_PATTERN="$pattern" STOPWATCH_SHOT="$bmp" STOPWATCH_SHOT_FRAME="$frame" \
  .pio/build/sim/program

if command -v sips >/dev/null 2>&1; then
  png="${bmp%.bmp}.png"
  sips -s format png "$bmp" --out "$png" >/dev/null
  rm -f "$bmp"
  echo "wrote $png"
else
  echo "wrote $bmp"
fi
