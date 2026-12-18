#!/bin/bash
# Open the desktop simulator from Finder or Terminal. No device targets.
set -euo pipefail
cd "$(dirname "$0")"

usage() {
  cat <<'HELP'
./Simulator.command                  Rebuild and open the simulator
./Simulator.command 2                Start on Disco Ball (zero-based index)
./Simulator.command 9                Start on Fun Meter, hold D to dance
./Simulator.command shot 2 90        Save frame 90 of Disco Ball in shots/
./Simulator.command test             Run the native unit tests
STOPWATCH_MIC=real ./Simulator.command 9    Use the microphone for Fun Meter
HELP
}

case "${1:-}" in
  -h|--help) usage; exit 0 ;;
  test) [[ $# == 1 ]] || { usage >&2; exit 2; } ;;
  shot)
    if [[ $# -lt 2 || $# -gt 3 || ! $2 =~ ^([0-9]+|brightness|name)$ || ! ${3:-90} =~ ^[1-9][0-9]*$ ]]; then
      usage >&2
      exit 2
    fi ;;
  *)
    if [[ $# -gt 1 || ! ${1:-0} =~ ^[0-9]+$ ]]; then usage >&2; exit 2; fi ;;
esac

# Finder may start Terminal without the Homebrew and PlatformIO paths.
export PATH="$HOME/.platformio/penv/bin:/opt/homebrew/bin:/usr/local/bin:$PATH"
if ! command -v pio >/dev/null; then
  echo "PlatformIO Core is missing. Install it or add pio to PATH." >&2
  exit 1
fi
if [[ -z ${PLATFORMIO_CORE_DIR:-} && -d .pio/host-core/platforms/native && -d .pio/host-core/packages/tool-scons ]]; then
  export PLATFORMIO_CORE_DIR="$PWD/.pio/host-core"
fi
export PLATFORMIO_SETTING_ENABLE_TELEMETRY=no
if [[ ${1:-} == test ]]; then exec pio test -e test; fi
if ! command -v sdl2-config >/dev/null; then
  echo "SDL2 is missing. Run brew install sdl2 and try again." >&2
  exit 1
fi
export STOPWATCH_MIC="${STOPWATCH_MIC:-demo}"
if [[ ${1:-} == shot ]]; then
  export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software
  exec ./tools/shot.sh "$2" "${3:-90}"
fi
if [[ $# == 1 ]]; then export STOPWATCH_PATTERN="$1"; fi
echo 'Use the arrow keys to switch modes. Click or drag to touch the screen.'
if [[ ${1:-} == 9 ]]; then
  # Smooth non-integer window scaling and Retina zoom without changing screenshots.
  export SDL_RENDER_SCALE_QUALITY="${SDL_RENDER_SCALE_QUALITY:-linear}"
  echo 'Fun Meter: click to change mode and reset. Hold D to simulate dancing.'
fi
echo 'Close the window, save your edits and run again to rebuild.'
exec pio run -e sim -t exec
