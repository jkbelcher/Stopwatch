#!/usr/bin/env bash
# Builds this firmware and writes it to an M5Stack StopWatch plugged in over
# USB. Nothing has to be installed first: no IDE, no PlatformIO, no Python.
#
#   ./flash.sh                 build the firmware and flash the watch
#   ./flash.sh --build-only    build it without touching a watch
#   ./flash.sh --port <port>   flash the watch on this serial port
#   ./flash.sh --remove-tools  delete the build tools this script downloaded
#
# Runs on macOS and Linux. The build tools (uv, Python, PlatformIO and the
# ESP32 compiler) are downloaded once into ~/.stopwatch-flash and nothing else
# on the computer changes. They are kept apart from ~/.platformio on purpose:
# the ESP32 platform deletes and rebuilds the Python environment in
# PlatformIO's home folder whenever a different Python version runs it, which
# would break a PlatformIO that is already installed there.
set -euo pipefail

# Versions of the tools downloaded here. PlatformIO's own version is in
# tools/requirements.txt, which CI installs from as well.
UV_VERSION=0.13.9
PYTHON_VERSION=3.12 # The ESP32 platform needs 3.10 to 3.14; macOS ships 3.9.

# Free disk space wanted before the first run, and how long to wait for a
# watch to show up once the firmware is built.
FIRST_RUN_FREE_GB=7
WATCH_WAIT_SECONDS=60

repo="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
tools="${HOME:?}/.stopwatch-flash"
uv="$tools/bin/uv"
venv="$tools/venv"
watch_port=""

say() { printf '%s\n' "$*"; }
step() { printf '\n==> %s\n' "$*"; }
die() {
  printf '\nflash.sh: %s\n' "$*" >&2
  exit 1
}

usage() {
  cat <<'EOF'
Builds the Stopwatch firmware and writes it to a watch plugged in over USB.

  ./flash.sh                 build the firmware and flash the watch
  ./flash.sh --build-only    build it without touching a watch
  ./flash.sh --port <port>   flash the watch on this serial port
  ./flash.sh --remove-tools  delete the build tools this script downloaded

The build tools are kept in ~/.stopwatch-flash and nowhere else.
EOF
}

# The name uv gives its download for this computer.
uv_target() {
  case "$(uname -s)/$(uname -m)" in
    Darwin/arm64) echo aarch64-apple-darwin ;;
    Darwin/x86_64) echo x86_64-apple-darwin ;;
    Linux/x86_64) echo x86_64-unknown-linux-gnu ;;
    Linux/aarch64 | Linux/arm64) echo aarch64-unknown-linux-gnu ;;
    *) return 1 ;;
  esac
}

# SHA-256 of each uv download, copied from sha256.sum on the uv release page.
# Change all four together with UV_VERSION.
uv_sha256() {
  case "$1" in
    aarch64-apple-darwin) echo 5aeca67f2283f75235de40d0bd9c0a5bbc5fce23b6d48b3bf9fa1b2db08382ca ;;
    x86_64-apple-darwin) echo 617a3211261b0fc739562f0071aa34e9739797c510208ede8e2977c30903d041 ;;
    x86_64-unknown-linux-gnu) echo a7fbaff2b9a271d85c1bdb540941090fd1ce011797b4abeb48e4dcd39c2471d5 ;;
    aarch64-unknown-linux-gnu) echo 0797542018e541a9288855df555c8077eed06f7a47d206362030480e8ecc9f3d ;;
  esac
}

sha256_of() {
  if command -v sha256sum >/dev/null 2>&1; then
    sha256sum "$1" | awk '{ print $1 }'
  else
    shasum -a 256 "$1" | awk '{ print $1 }'
  fi
}

check_host() {
  [ -z "${SUDO_USER:-}" ] || die "Run this without sudo, as your own user."
  if [ ! -f "$repo/platformio.ini" ] || [ ! -f "$repo/tools/requirements.txt" ]; then
    die "flash.sh has to stay in the Stopwatch folder it came with."
  fi
  uv_target >/dev/null || die "This script runs on macOS and Linux (64-bit Intel/AMD or ARM).
On other systems, install PlatformIO Core and run: pio run -e stopwatch -t upload"

  # git is here because the ESP32 platform refuses to load without it on the
  # PATH, even though this build never runs it.
  local tool
  for tool in curl tar git; do
    command -v "$tool" >/dev/null 2>&1 || die "$tool is needed but is not installed.
Install it and run this again (on Debian or Ubuntu: sudo apt install $tool)."
  done
}

check_disk_space() {
  local free_kb
  free_kb="$(df -Pk "$tools" | awk 'NR == 2 { print $4 }')"
  if [ "$free_kb" -lt $((FIRST_RUN_FREE_GB * 1024 * 1024)) ]; then
    die "The build tools need about $FIRST_RUN_FREE_GB GB of free disk space and there is less than that.
Free some space and run this again."
  fi
}

install_uv() {
  if [ -x "$uv" ] && [ "$("$uv" --version 2>/dev/null | awk '{ print $2 }')" = "$UV_VERSION" ]; then
    return
  fi
  local target url download="$tools/download"
  target="$(uv_target)"
  url="https://github.com/astral-sh/uv/releases/download/$UV_VERSION/uv-$target.tar.gz"
  rm -rf "$download"
  mkdir -p "$download" "$tools/bin"
  curl --fail --location --silent --show-error --retry 3 \
    --proto '=https' --proto-redir '=https' \
    --output "$download/uv.tar.gz" "$url" || die "Could not download $url
Check the internet connection and run this again."
  if [ "$(sha256_of "$download/uv.tar.gz")" != "$(uv_sha256 "$target")" ]; then
    die "The download of $url does not match its expected checksum, so it was not used."
  fi
  tar -xzf "$download/uv.tar.gz" -C "$download"
  mv -f "$download/uv-$target/uv" "$uv"
  rm -rf "$download"
}

# uv with its cache and its Python kept inside the tools folder, and without
# any settings the user may have for their own uv.
run_uv() {
  UV_CACHE_DIR="$tools/uv-cache" UV_PYTHON_INSTALL_DIR="$tools/python" UV_NO_CONFIG=1 \
    "$uv" "$@"
}

# Puts PlatformIO in its own Python environment. The stamp records what the
# environment was built from, so a change to any of it rebuilds it.
install_platformio() {
  local stamp="$venv/stopwatch-stamp" want
  want="uv $UV_VERSION, python $PYTHON_VERSION, requirements $(sha256_of "$repo/tools/requirements.txt")"
  if [ -x "$venv/bin/pio" ] && [ "$(cat "$stamp" 2>/dev/null)" = "$want" ]; then
    return
  fi
  run_uv venv --quiet --clear --managed-python --python "$PYTHON_VERSION" "$venv" ||
    die "Could not set up Python. Check the internet connection and run this again."
  run_uv pip install --quiet --python "$venv/bin/python" -r "$repo/tools/requirements.txt" ||
    die "Could not install PlatformIO. Check the internet connection and run this again."
  printf '%s\n' "$want" >"$stamp"
}

# Runs the private PlatformIO. Its folders come first on the PATH so that
# whatever the build starts as "python" or "uv" is the private copy, and the
# uv settings keep the ESP32 platform's own uv calls inside the tools folder
# (it would otherwise leave a cache in ~/.cache/uv). PlatformIO is pinned, so
# its notices about newer versions and about tidying its cache are switched
# off.
run_pio() {
  PATH="$venv/bin:$tools/bin:$PATH" \
    PLATFORMIO_CORE_DIR="$tools/platformio" \
    PLATFORMIO_SETTING_CHECK_PLATFORMIO_INTERVAL=36500 \
    PLATFORMIO_SETTING_CHECK_PRUNE_SYSTEM_THRESHOLD=0 \
    UV_CACHE_DIR="$tools/uv-cache" UV_PYTHON_INSTALL_DIR="$tools/python" UV_NO_CONFIG=1 \
    "$venv/bin/pio" "$@"
}

# Prints the serial port of each connected Espressif USB device, one per line.
# The watch's ESP32-S3 carries Espressif's USB vendor ID both when it is
# running and when it is in download mode.
list_watch_ports() {
  "$venv/bin/python" - <<'PY'
from serial.tools import list_ports

for port in list_ports.comports():
    if port.vid == 0x303A:
        print(port.device)
PY
}

# Sets watch_port to the one connected watch, waiting a while for it to appear.
find_watch() {
  local ports count waited=0
  while :; do
    ports="$(list_watch_ports)"
    count="$(printf '%s' "$ports" | grep -c . || true)"
    [ "$count" -eq 0 ] || break
    if [ "$waited" -eq 0 ]; then
      say "No watch found yet. Check that:"
      say "  - it is plugged into this computer with a USB-C cable that carries data"
      say "    (some cables only charge)"
      say "  - it is switched on: press the power button once"
      say "If it still does not show up, put it into download mode: hold the power"
      say "button until the green light blinks, then let go."
      say "Waiting up to $WATCH_WAIT_SECONDS seconds for it..."
    fi
    if [ "$waited" -ge "$WATCH_WAIT_SECONDS" ]; then
      die "No watch found. The firmware is built, so running ./flash.sh again
once the watch is connected takes only a moment."
    fi
    sleep 1
    waited=$((waited + 1))
  done
  if [ "$count" -gt 1 ]; then
    die "More than one Espressif device is connected:
$ports
Unplug the others, or say which one is the watch: ./flash.sh --port <port>"
  fi
  watch_port="$ports"
}

check_port_access() {
  local port="$1" group
  [ -e "$port" ] || die "There is no serial port $port."
  if [ ! -w "$port" ]; then
    group="$(stat -c %G "$port" 2>/dev/null || echo dialout)"
    die "Your account is not allowed to use $port.
Give it access with:  sudo usermod -aG $group $(id -un)
then log out and back in, and run this again."
  fi
}

remove_tools() {
  if [ ! -d "$tools" ]; then
    say "There are no build tools to remove: $tools does not exist."
    return
  fi
  local size
  size="$(du -sh "$tools" 2>/dev/null | awk '{ print $1 }' || true)"
  rm -rf "$tools"
  say "Removed $tools ($size)."
}

main() {
  local build_only=0 first_run=0
  while [ $# -gt 0 ]; do
    case "$1" in
      --build-only) build_only=1 ;;
      --port)
        [ $# -ge 2 ] || die "--port needs a serial port, for example: --port /dev/cu.usbmodem101"
        watch_port="$2"
        shift
        ;;
      --port=*) watch_port="${1#--port=}" ;;
      --remove-tools)
        remove_tools
        return
        ;;
      -h | --help)
        usage
        return
        ;;
      *)
        usage >&2
        die "Unknown option: $1"
        ;;
    esac
    shift
  done

  # A Python setup of the user's own must not leak into the private one.
  unset PYTHONHOME PYTHONPATH
  check_host
  cd "$repo"
  mkdir -p "$tools"

  if [ ! -f "$tools/ready" ]; then
    first_run=1
    step "First run: downloading the build tools"
    say "About 700 MB to download and 6 GB on disk, all of it in $tools."
    say "This takes a few minutes. Later runs take well under a minute."
    check_disk_space
  fi
  install_uv
  install_platformio

  if [ "$build_only" -eq 0 ] && [ -z "$watch_port" ] && [ -z "$(list_watch_ports)" ]; then
    say "No watch is connected yet. It is only needed at the end, so it can be"
    say "plugged in while the firmware builds."
  fi

  step "Building the firmware"
  run_pio run -e stopwatch || die "The build failed. The messages above say why."
  : >"$tools/ready"

  if [ "$build_only" -eq 1 ]; then
    step "Built .pio/build/stopwatch/firmware.bin"
    say "No watch was touched."
    return
  fi

  [ -n "$watch_port" ] || find_watch
  check_port_access "$watch_port"

  step "Writing the firmware to the watch on $watch_port"
  run_pio run -e stopwatch -t upload --upload-port "$watch_port" ||
    die "The firmware is built, but writing it to the watch failed.
Put the watch into download mode and run ./flash.sh again: hold the power
button until the green light blinks, then let go."

  step "Done"
  say "The watch restarts and shows the first pattern. Buttons A and B switch"
  say "patterns. If the screen stays dark, press the power button once."
  if [ "$first_run" -eq 1 ]; then
    say ""
    say "The build tools stay in $tools so that the next flash is quick."
    say "To delete them: ./flash.sh --remove-tools"
  fi
}

# Runs only when executed. Sourcing this file defines its functions without
# running anything, which is how the watch detection is tested with no watch.
if [ "${BASH_SOURCE[0]}" = "$0" ]; then
  main "$@"
fi
