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

Press the Right arrow for the next pattern and the Left arrow for the previous one;
they stand in for buttons A and B on the watch. The mouse stands in for a finger:
clicks and drags go to the pattern that is showing (try Disco Ball) and never
switch patterns.

Patterns that use sound (try VU Meter) listen through the computer's microphone;
macOS asks once whether the terminal or IDE that launched the simulator may use
it, and they hear silence if it may not. To hear a built-in drum loop instead:

```bash
STOPWATCH_MIC=demo pio run -e sim -t exec
```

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

To respond to touch, read `FrameInfo::touch`. Touch never switches patterns (only
the buttons do), so a pattern can use it freely.

To respond to sound, override `usesAudio()` to return true and read
`FrameInfo::audio`, which gives the loudness, the spectrum and the power in any
band of frequencies (see `lib/fx_core/src/fx/audio.h`). The microphone only runs
while a pattern that uses it is showing. `VuMeterPattern` is the example;
`tools/shot.sh` plays it a drum loop so that its screenshot has something to show.

## IDE

In CLion, install the PlatformIO plugin and open this folder; the three
environments in `platformio.ini` appear as build targets. Any editor works,
since everything is driven by `pio` on the command line.
