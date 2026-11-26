# Stopwatch

Visual-pattern firmware for the [M5Stack StopWatch](https://docs.m5stack.com/en/core/StopWatch),
with a desktop simulator so patterns can be built and checked without flashing.

## Flash a watch

Nothing has to be installed first: no IDE, no PlatformIO, no Python. Plug the
watch into a Mac or Linux computer with a USB-C cable that carries data,
download this repository, open a terminal in its folder and run:

```bash
./flash.sh
```

The first run downloads its own build tools (about 700 MB, 6 GB once unpacked),
builds the firmware and writes it to the watch, which takes a few minutes. Later
runs take well under a minute. The tools live in `~/.stopwatch-flash` and nothing
else on the computer changes; `./flash.sh --remove-tools` deletes them again.

If the script cannot find the watch, press the power button once to switch it
on. If that does not help, put the watch into download mode: hold the power
button until the green light blinks, then let go. After a flash from download
mode the screen can stay dark until the power button is pressed once more.

`./flash.sh --build-only` builds without touching a watch, and
`./flash.sh --port <port>` says which board is the watch when several are
connected. If the terminal answers "permission denied", run `bash flash.sh`.

The script does not cover Windows; there, set up the requirements below and
flash with `pio run -e stopwatch -t upload`. To put back the firmware the watch
shipped with, follow M5Stack's
[restore guide](https://docs.m5stack.com/en/guide/stopwatch/restore_factory).

## Requirements

Only for working on the code; `./flash.sh` needs none of this.

- [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/) (`pio`).
  Building the firmware also needs `git`, and PlatformIO running on Python 3.10 or newer.
- SDL2 for the simulator: `brew install sdl2` on macOS, `apt install libsdl2-dev` on Debian/Ubuntu

## Quick start

Run the simulator:

```bash
pio run -e sim -t exec
```

Press the Right arrow for the next pattern and the Left arrow for the previous one;
they stand in for buttons B and A on the watch. The mouse stands in for a finger:
clicks and drags go to the pattern that is showing (try Disco Ball) and never
switch patterns.

Hold the Right arrow for a moment to open the brightness screen, as holding
button B (top right) does on the watch. Drag round the ring to set the
level, or press Right (button B) for brighter and Left (button A) for dimmer, then click Done or hold the Right arrow again. The
watch remembers the level when it is switched off, and when new firmware is
flashed. The simulator window itself is never dimmed.

Name patterns (try Name Plinko) show a name, "Name" until one is typed in.
Click one to open the name screen, click the keys to type a name of up to 12
characters, then press Right (button B) to save it or Left (button A) to
cancel. On the watch that is a tap on the screen, then buttons B and A. The
name is remembered like the brightness, and every Name pattern shows the same
one.

Patterns that use motion (try Tumble) follow the watch's accelerometer: tilt,
turn or shake the watch. Shake Tumble like a snow globe and its squares swirl
up and drift back down. In the simulator the watch is held upright; press R or
L to turn the window, and the watch with it, a quarter turn either way, and
hold S to shake it.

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

Save the brightness screen to `shots/brightness.png`:

```bash
tools/shot.sh brightness
```

Save the name screen to `shots/name.png`:

```bash
tools/shot.sh name
```

## Project layout

```
flash.sh                  build and flash a watch with nothing installed
platformio.ini            build environments: stopwatch, sim, test
src/main.cpp              setup() and loop()
src/app/                  App: canvas, active pattern, input, brightness and name screens
src/patterns/             one class per pattern, plus the registry
src/platform/Platform.h   the only interface to hardware
src/platform/device/      the watch (M5Unified)
src/platform/sim/         desktop simulator (SDL2)
lib/fx_core/              hardware-free logic, unit-tested on the host
test/                     host unit tests
tools/shot.sh             save a simulator frame as an image
tools/requirements.txt    PlatformIO version used by flash.sh and CI
.github/workflows/        CI: tests, simulator, firmware build
```

## Adding a pattern

1. Create `src/patterns/MyPattern.h` and `.cpp` with a class that implements `Pattern`.
2. Add an instance to the list in `src/patterns/registry.cpp`.
3. Run the simulator, or `tools/shot.sh <index>` to capture a frame.

Alternatively, use the skill `/new-pattern` followed by a description of the pattern. The
skill writes the class and its registry entry,
puts any testable logic in `lib/` with unit tests, and checks the result with a
simulator screenshot.

To respond to touch, read `FrameInfo::touch`. Touch never switches patterns (only
the buttons do), so a pattern can use it freely.

To show the user's name, derive from `NamePattern` instead of `Pattern` and
draw `FrameInfo::name`. A tap on such a pattern opens the screen for changing
the name, so it cannot use taps itself. `NamePlinkoPattern` is the example.

To respond to the watch being tilted, turned or shaken, override `usesMotion()`
to return true and read `FrameInfo::gravity`: which way things inside the watch
are pulled, in g, with x to the right, y down the screen and z into it.
`TumblePattern` is the example. `STOPWATCH_TURN=90 tools/shot.sh <index>` saves
a frame with the watch held a quarter turn clockwise, and
`STOPWATCH_SHAKE=2-3 tools/shot.sh <index> 220` one a second after it was
shaken for a second. To tell a shake from a tilt, feed `FrameInfo::gravity` to
an `fx::ShakeMeter` (`lib/fx_core/src/fx/shake.h`).

To respond to sound, override `usesAudio()` to return true and read
`FrameInfo::audio`, which gives the loudness, the spectrum and the power in any
band of frequencies (see `lib/fx_core/src/fx/audio.h`). The microphone only runs
while a pattern that uses it is showing. `VuMeterPattern` is the example;
`tools/shot.sh` plays it a drum loop so that its screenshot has something to show.

## IDE

In CLion, install the PlatformIO plugin and open this folder; the three
environments in `platformio.ini` appear as build targets. Any editor works,
since everything is driven by `pio` on the command line.

## License

[MIT](LICENSE). The libraries the firmware is built with keep their own
licenses: M5GFX and M5Unified are MIT, the ESP32 Arduino core and ESP-IDF are
Apache-2.0 and LGPL-2.1, and SDL2 (simulator only) is zlib.
