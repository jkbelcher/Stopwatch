---
name: new-pattern
description: Create a new visual pattern for the Stopwatch watch firmware - the pattern class, its registry entry, unit-tested logic in lib/ where there is any, and a simulator screenshot to check the result. Use this whenever the user asks to add, create, make or scaffold a pattern, effect, animation or visualizer for the watch ("add a starfield", "make something that pulses with the bass", "new pattern that follows my finger"), even if they never say the word "pattern".
argument-hint: "[what the pattern should show]"
---

# New pattern

A pattern is one class in `src/patterns/` that draws a complete frame into a
canvas each time `render()` is called. Adding one means a header, a `.cpp`, and
two lines in `src/patterns/registry.cpp`; logic worth testing goes in
`lib/fx_core/` with a unit test.

`src/patterns/Pattern.h` is the source of truth for the interface. Read it
first, since it may have grown since this was written.

## 1. Decide what it is

From the request, settle five things: its name, whether it reacts to touch,
whether it reacts to sound, whether it reacts to the watch being moved, and
whether it is a Name pattern, one that shows the user's name. Where the look is left open, make the choices
yourself and say what you chose; don't interview the user about colours.

Design it from the request, not from the patterns already there. Everything
needed to write one is below and in `Pattern.h`, so there is no need to read
the other patterns or to borrow their look or structure.

## 2. Write the class

Name the class `<Name>Pattern` in `src/patterns/<Name>Pattern.h` and `.cpp`.
`name()` returns the short title the app shows for a moment when the pattern
is selected ("Star Field", not "StarFieldPattern").

```cpp
// src/patterns/<Name>Pattern.h
#pragma once

#include "patterns/Pattern.h"

// What it looks like, and what touch or sound does to it, in plain words.
class <Name>Pattern : public Pattern {
 public:
  const char* name() const override { return "<Title>"; }
  void begin(int width, int height) override;
  void render(M5Canvas& canvas, const FrameInfo& frame) override;

 private:
  float turn_ = 0.0f;  // state carried between frames, if any
};
```

```cpp
// src/patterns/<Name>Pattern.cpp
#include "patterns/<Name>Pattern.h"

#include <cmath>

#include "fx/color.h"

namespace {
constexpr float kTwoPi = 6.28318530718f;
constexpr float kTurnsPerSecond = 0.25f;
}  // namespace

void <Name>Pattern::begin(int width, int height) {
  (void)width;
  (void)height;
  turn_ = 0.0f;
}

void <Name>Pattern::render(M5Canvas& canvas, const FrameInfo& frame) {
  const int cx = canvas.width() / 2;
  const int cy = canvas.height() / 2;
  const float radius = (cx < cy ? cx : cy) * 0.86f;  // inside the round panel

  turn_ += frame.dt * kTurnsPerSecond;
  turn_ -= std::floor(turn_);

  canvas.fillScreen(TFT_BLACK);
  const float angle = turn_ * kTwoPi;
  const int x = cx + static_cast<int>(std::lround(std::cos(angle) * radius));
  const int y = cy + static_cast<int>(std::lround(std::sin(angle) * radius));
  canvas.fillCircle(x, y, 14, fx::hsv565(turn_, 0.9f, 1.0f));
}
```

Drop `begin()` and the members if the pattern is a pure function of
`frame.timeMs`.

What makes a pattern work on the watch, and why:

- **Draw the whole frame.** The canvas still holds the previous frame, so
  start with `fillScreen` unless trails are the point.
- **The panel is round.** Take the size from `canvas.width()` and `height()`
  rather than assuming 466, and keep anything that matters inside the
  inscribed circle; the corners are never seen. Black is the natural
  background: on this AMOLED black pixels are simply off.
- **Animate by time, not by frame count.** The watch and the simulator run at
  different frame rates. Use `frame.timeMs` or accumulate `frame.dt`. `dt` is
  about zero on the first frame and can be long after a hitch, so don't divide
  by it and don't let one long step throw the state off.
- **Keep state in members and reset it in `begin()`.** The pattern object
  lives for the whole program and `begin()` runs every time it is selected.
- **No heap allocation in `render()`.** Use fixed-size member arrays, and
  build tables once in the constructor or `begin()`. The constructor is not
  told the canvas size, so anything that depends on it belongs in `begin()`.
- **Draw only through the canvas** with the M5GFX API. Don't include
  `M5Unified.h` or call `platform::` from a pattern. If the idea needs
  something a pattern cannot reach yet (the clock, the vibration motor, the
  motion sensor's gyroscope), that is a bigger change than a pattern: it goes through
  `Platform.h`, implemented for both device and simulator, and reaches
  patterns in `FrameInfo`. Tell the user before taking that on.
- **The watch is much slower than the computer.** The simulator will happily
  run something the ESP32 cannot. Prefer shape primitives; for a field
  computed over the whole screen, work on a coarse grid (cells of around 6
  pixels) rather than pixel by pixel.
- Colours are RGB565: `fx::rgb565(r, g, b)` for constants and
  `fx::hsv565(hue, saturation, value)` for anything that cycles.

### Touch

`frame.touch` says whether a finger is down and where, in canvas pixels.
Touch always belongs to the active pattern and never switches patterns, so
use it freely.

A screenshot cannot show touch, so the only way to know touch behaviour is
right is a unit test. Put the behaviour (physics, gestures, what a flick
means) in a class under `lib/fx_core/` that takes plain numbers, test it, and
leave the pattern to turn `frame.touch` into those numbers.

### Sound

Override `usesAudio()` to return true and read `frame.audio`, an
`fx::AudioAnalyzer`: `rms()` and `peak()` for loudness, `spectrum()`,
`bandPower(lowHz, highHz)` and `bands(...)` for frequencies up to 8 kHz. The
app owns the microphone and only runs it while such a pattern is showing, so
never capture or analyse sound anywhere else. With no microphone the pattern
hears silence and the app says so on screen itself.

Raw levels differ enormously between a quiet room and a loud one. Work in
decibels (`fx::powerToDb`), let `fx::AutoGain` find the range, and use
`fx::LevelMeter` for anything that should jump up and fall back. Their
headers, `lib/fx_core/src/fx/audio.h` and `fx/meter.h`, say how each is used.

### Motion

Override `usesMotion()` to return true and read `frame.gravity`, an
`fx::Vec3`: which way loose things inside the watch are pulled, and how hard,
in g. Its axes are the screen's: x to the right, y down the screen, z into
it. Held upright and still it is (0, 1, 0); flat on its back, (0, 0, 1). A
shake shows up in it too, as a brief pull of more than 1 g. For something
that slides or falls across the screen, x and y are the pull to apply. The
app only reads the sensor while such a pattern is showing; other patterns
are told the watch is upright and still.

On a wrist the watch is rarely upright, so x and y together are often well
under 1 g, and a real reading is never perfectly steady. Limit what a hard
shake can do, and put the behaviour in a class under `lib/fx_core/` that
takes the pull as plain numbers, so that it can be unit-tested.
`fx/tumble.h` is such a class.

For something that reacts to being shaken rather than tilted, feed
`frame.gravity` and `frame.dt` to an `fx::ShakeMeter` (`fx/shake.h`) each
frame. It reads how hard the watch is being shaken, in g: 0 held still,
under 1 for a brisk turn, 1.5 to 3 for a hard shake. Reset it in `begin()`.
Tumble uses it to stir its squares up like the snow in a snow globe.

A screenshot shows the watch held upright. `STOPWATCH_TURN=<degrees>` holds
it turned that far clockwise instead, so things fall toward another edge:

```bash
STOPWATCH_TURN=90 tools/shot.sh <index>
```

`STOPWATCH_SHAKE=<from>-<to>` shakes it from side to side between those
times, in seconds from the start. The simulator draws about 55 frames a
second, so this saves frame 220, a second after a one-second shake:

```bash
STOPWATCH_SHAKE=2-3 tools/shot.sh <index> 220
```

`STOPWATCH_TILT=<x>,<y>` has the watch lie flat on its back instead, tilted
so that things are pulled x g toward the right of its screen and y g toward
the bottom; `0,0` is level. Live, Space lays it flat and T, F, G and H tilt
it:

```bash
STOPWATCH_TILT=0.1,0 tools/shot.sh <index>
```

### Name

A Name pattern shows the user's name as part of the animation. Derive from
`NamePattern` (`src/patterns/NamePattern.h`) instead of `Pattern` and draw
`frame.name`: up to `fx::kMaxNameLength` (12) printable ASCII characters,
never empty, possibly with spaces inside. Design for one letter and for
twelve wide ones; the top and bottom of a round screen are narrow.

The app owns the name, and a tap on any Name pattern opens the screen for
typing a new one, so a Name pattern cannot use taps for anything else. When a
new name is saved the app calls `begin()` again. `begin()` is not given the
name, so set up whatever depends on it on the first `render()` after it.

A screenshot shows the default name, "Name". Check others, long and short:

```bash
STOPWATCH_NAME="Maximilian" tools/shot.sh <index>
```

## 3. Put testable logic in lib/

Maths, physics, timing and signal processing that can be checked without a
screen go in `lib/fx_core/src/fx/<thing>.h` and `.cpp`, in namespace `fx`,
with a test in `test/test_<thing>/test_<thing>.cpp`. Code there cannot
include M5GFX: the test build has no libraries at all.

Tests use Unity:

```cpp
#include <unity.h>

#include "fx/<thing>.h"

void setUp() {}
void tearDown() {}

static void test_it_does_the_thing() {
  TEST_ASSERT_EQUAL_FLOAT(1.0f, fx::thing(1.0f));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_it_does_the_thing);
  return UNITY_END();
}
```

Don't invent a `lib/` class for a pattern that is only drawing.

## 4. Register it

In `src/patterns/registry.cpp` add the include (they are alphabetical), a
`static <Name>Pattern <name>;` and `&<name>` in the list. The list is the
order the buttons step through, so add it at the end unless the user asked
for a position. Its place in the list, counting from 0, is its index.

## 5. Check it

1. `pio test -e test` if anything under `lib/` or `test/` changed.
2. `tools/shot.sh <index>`, then open `shots/pattern-<index>.png` and look at
   it. The script prints `pattern <n>: <Title>`; make sure that is the new
   pattern, because an index past the end wraps round to another one without
   complaint. Check that everything sits inside the circle and that it looks
   like what was asked for.
3. Render a later moment too, `tools/shot.sh <index> 300`, to see that it
   moves. It writes the same file, so look at the first image before running
   it. The second argument is the frame to save: 60 is roughly a second, and
   the default of 90 lands just as the title overlay disappears, so a larger
   number also keeps the title out of the picture. Patterns that use sound
   are played a drum loop, so they should be visibly reacting.
4. `pio run -e stopwatch` to build the firmware. The device build uses a
   different compiler with exceptions and RTTI off, and catches what the
   simulator build lets through. This only builds; don't flash unless asked.

## 6. Tell the user

Say what the pattern is called and what it does with touch or sound, show the
screenshot, and give the way to try it live:

```bash
STOPWATCH_PATTERN=<index> pio run -e sim -t exec
```

Be plain about what was not checked: a screenshot says nothing about how
touch feels, the simulator's motion is only ever a watch held upright or flat,
turned, tilted or shaken in a few set ways, and nothing run on the computer
says how fast it is on the watch.
