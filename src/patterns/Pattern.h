#pragma once

#include <M5GFX.h>

#include <cstdint>

#include "fx/vec3.h"

namespace fx {
class AudioAnalyzer;  // fx/audio.h
}

// A finger on the screen, in canvas pixels.
struct TouchInfo {
  bool down = false;  // a finger is on the screen
  int x = 0;          // where, while `down`
  int y = 0;
};

// Timing, touch, sound and motion for the frame being drawn.
struct FrameInfo {
  uint32_t timeMs;  // milliseconds since the app started
  float dt;         // seconds since the previous frame
  uint32_t frame;   // frame counter, starting at 0
  TouchInfo touch;
  // What the microphone hears: loudness, spectrum, frequency bands. It is
  // silence unless the pattern's usesAudio() returns true.
  const fx::AudioAnalyzer& audio;
  // The user's name, which the Name patterns show (patterns/NamePattern.h).
  // Never empty.
  const char* name;
  // Which way loose things inside the watch are pulled, and how hard, in g:
  // x to the right, y down the screen, z into it. Upright and still it is
  // (0, 1, 0), flat on its back (0, 0, 1). A shake shows up in it too. It
  // stays at upright and still unless the pattern's usesMotion() returns
  // true.
  fx::Vec3 gravity;
};

// One visual pattern. A pattern draws a complete frame into the canvas each
// time render() is called; the app owns the canvas and pushes it to the panel.
//
// The panel is round, so anything outside the inscribed circle is not visible.
//
// Touch belongs to the pattern that is showing: read FrameInfo::touch to
// respond to it. Touch never switches patterns; only the buttons do.
//
// A pattern that reacts to sound returns true from usesAudio() and reads
// FrameInfo::audio. The microphone only runs while such a pattern is showing,
// and each measurement is only worked out if the pattern asks for it.
//
// A pattern that reacts to the watch being tilted, turned or shaken returns
// true from usesMotion() and reads FrameInfo::gravity. The motion sensor is
// only read while such a pattern is showing.
//
// A pattern that shows the user's name derives from NamePattern instead
// (patterns/NamePattern.h). On those a tap opens the screen for changing the
// name.
class Pattern {
 public:
  virtual ~Pattern() = default;

  // Short name, written to the log when the pattern is selected.
  virtual const char* name() const = 0;

  // Whether the pattern wants the microphone on while it is showing.
  virtual bool usesAudio() const { return false; }

  // Optional fixed-duration audio updates for patterns that detect short
  // sounds. Called on the app thread, zero or more times before render().
  virtual void audioBlock(float, const fx::AudioAnalyzer&) {}

  // Whether the pattern wants the motion sensor read while it is showing.
  virtual bool usesMotion() const { return false; }

  // Whether this is a Name pattern. Derive from NamePattern rather than
  // overriding this.
  virtual bool usesName() const { return false; }

  // Called each time the pattern becomes active. Reset animation state here.
  virtual void begin(int width, int height) {
    (void)width;
    (void)height;
  }

  virtual void render(M5Canvas& canvas, const FrameInfo& frame) = 0;
};
