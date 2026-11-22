# Stopwatch

Visual-pattern firmware for the [M5Stack StopWatch](https://docs.m5stack.com/en/core/StopWatch),
with a desktop simulator so patterns can be built and checked without flashing.

## Requirements

- [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/) (`pio`)
- SDL2 for the simulator: `brew install sdl2` on macOS, `apt install libsdl2-dev` on Debian/Ubuntu

## Quick start

Run the simulator:

```bash
pio run -e sim -t exec
```

Click the window or press the Right arrow for the next pattern; Left arrow goes back.
Patterns that use touch, such as Disco Ball, take the mouse as a finger instead,
so leave them with the arrow keys (buttons A and B on the watch).

Run the unit tests:

```bash
pio test -e test
```

Build the firmware:

```bash
pio run -e stopwatch
```

Flash a connected watch over USB:

```bash
pio run -e stopwatch -t upload
```

Save a frame of pattern 1 to `shots/pattern-1.png`:

```bash
tools/shot.sh 1
```

## Project layout

```
platformio.ini            build environments: stopwatch, sim, test
src/main.cpp              setup() and loop()
src/app/                  App: canvas, active pattern, input
src/patterns/             one class per pattern, plus the registry
src/platform/Platform.h   the only interface to hardware
src/platform/device/      the watch (M5Unified)
src/platform/sim/         desktop simulator (SDL2)
lib/fx_core/              hardware-free logic, unit-tested on the host
test/                     host unit tests
tools/shot.sh             save a simulator frame as an image
.github/workflows/        CI: tests, simulator, firmware build
```

## Adding a pattern

1. Create `src/patterns/MyPattern.h` and `.cpp` with a class that implements `Pattern`.
2. Add an instance to the list in `src/patterns/registry.cpp`.
3. Run the simulator, or `tools/shot.sh <index>` to capture a frame.

To respond to touch, return `true` from `usesTouch()` and read `FrameInfo::touch`.
A tap then no longer switches patterns while yours is showing.

## IDE

In CLion, install the PlatformIO plugin and open this folder; the three
environments in `platformio.ini` appear as build targets. Any editor works,
since everything is driven by `pio` on the command line.
