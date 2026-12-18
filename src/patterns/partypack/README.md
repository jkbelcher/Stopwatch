# PartyPack

Keep new modes in this folder on the `PartyPack` branch. Both the Mac simulator and the watch compile these sources. The commands below run from the repository root.

## Fun Meter

Run `./Simulator.command 9` for the built-in 120 BPM loop. The simulator feeds the sound into the meter silently. Hold **D** for a few seconds to add a 120 BPM bounce. Release it and watch MOVE fade. Use **S** to compare with a fast, irregular shake.

Click anywhere on the dial to advance one mode and clear the score, motion history and audio detections. A held touch counts once. Reopening Fun Meter starts in Average Max. Tap three times to clear a reading and return to the same mode.

| Mode | Needle behavior |
| --- | --- |
| Average Max | Holds the highest rolling three-second mean. Empty time counts as zero while the window fills. |
| Real Time | Shows the current score on the same frame it is calculated. |
| Record Peak | Holds the highest score, including peaks between display frames. |

The lamps show current activity even when the needle holds a record. The score combines these signals, capped at 100. All audio processing happens locally. The meter saves no recordings.

| Lamp | What drives it | Maximum contribution |
| --- | --- | --- |
| LAUGH | Three bright or six lower vocal bursts, 110 to 310 ms apart. Each must rise above the background and fall to about half its peak. | 78 |
| BEAT | Four regularly spaced hits. Kicks, kick harmonics and hi-hats are tracked separately so offbeats do not interrupt the pulse. | 46 |
| MOVE | Three or more repeating accelerometer strokes, after accounting for the watch's resting orientation. | 33 |
| BEAT and MOVE | Extra credit for matching tempos, including half time and double time. | 14 |

The weights, thresholds and three-second window are starting values. See [the detector](../../../lib/fx_core/src/fx/fun_signals.cpp), [the mode logic](../../../lib/fx_core/src/fx/fun_meter.cpp) and [the face](FunMeterPattern.cpp). The detector reads overlapping 32 ms audio windows every 16 ms. Rhythm and voice quality are useful cues for [distinguishing laughter from speech](https://www.isca-archive.org/diss_2023/ludusan23_diss.html). These lightweight rules can miss short chuckles, rhythmic speech can register as laughter, and walking can register as dancing.

### Artwork

The simulator and watch share the same 466 × 466 face. M5GFX 0.2.36 gives the StopWatch a 468 × 468 canvas. The renderer centers the face with a one-pixel border and uses the canvas width for each row. Future patterns should use the dimensions the app supplies. The artwork builder draws the scale and mode text at four times the final width and height, then downsamples them to smooth the edges. [FunMeterPattern.cpp](FunMeterPattern.cpp) draws the moving needle, its shadow and the changing lamp brightness.

The artwork is ready to use. To change it, edit [console.png](../../../tools/fun-meter/console.png) or [bake.mm](../../../tools/fun-meter/bake.mm) and run `./tools/fun-meter/bake.sh` on macOS from the repository root. Keep the regenerated `FunMeter.rgb565` and `FunMeterArt.h` together with the source changes.

### Room test

Run `STOPWATCH_MIC=real ./Simulator.command 9` and allow microphone access if prompted. If the input cannot open, the simulator displays **No microphone**. Click once for Real Time. Leave the watch still in a quiet room for 30 seconds and check that all three lamps stay dark. Try 15 seconds each of ordinary conversation, repeated laughs and a four-on-the-floor track. Include a phone or laptop speaker. Use a section with a steady kick and watch for BEAT after several hits. Then hold D during the track. On hardware, repeat the test while standing still, walking and dancing.

### Local checks

Run `./tools/fun-meter/check.sh` from the repository root to check rendering at both sizes with the simulator libraries. It switches from Orbits to Fun Meter, compares the pixels through all three modes with music and motion, and checks that reopening the meter resets the reading.

The native tests use generated signals, including quiet hum, background noise and a 126 BPM loop with gaps in the melody. The rendering check also tests bass-filtered music at both display sizes. Repeat the room test on the watch after changing the detector.

## Add a mode

1. Create a matching header and C++ source file here. Use [Orbits](../OrbitsPattern.cpp) and [its header](../OrbitsPattern.h) as a starting point. Give the class and its `name()` a unique name.
2. In [registry.cpp](../registry.cpp), include the new header using `patterns/partypack/YourPattern.h`, declare a static instance in `allPatterns()`, and append its address to the list. The original patterns use indices 0 through 8. Fun Meter is 9.
3. Read touch, sound and gravity through [FrameInfo](../Pattern.h). For audio or motion, override `usesAudio()` or `usesMotion()` to return true. Keep device-specific calls in the platform layer.
4. Put reusable logic in `lib/fx_core/src/fx/` and tests in `test/test_<feature>/`.

## Preview and test

Double-click **Simulator.command** in Finder or run it in Terminal. Close the window and relaunch after saving edits. The default drum loop feeds sound-reactive modes without using the Mac microphone.

| Command | Result |
| --- | --- |
| `./Simulator.command` | Build and launch the current working tree |
| `./Simulator.command 2` | Start on Disco Ball |
| `./Simulator.command 9` | Start on Fun Meter |
| `./Simulator.command shot 2 90` | Save frame 90 to `shots/pattern-2.png` on macOS |
| `./Simulator.command test` | Run the native unit tests |
| `./flash.sh --build-only` | Check that the ESP32-S3 firmware compiles without writing to the watch |

Use the left and right arrows to change modes. Hold Right for brightness. Click or drag for touch. Press R or L to rotate and hold S to shake. For Marble Maze, press Space to lay the watch flat, then use T, F, G and H to tilt up, left, down and right.

Flashing is a separate step. Review the preview and the firmware build before replacing the software on the watch.
