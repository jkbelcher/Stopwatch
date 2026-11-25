#pragma once

#include <M5GFX.h>

#include <cstdint>

namespace fx {
class AudioAnalyzer;  // fx/audio.h
}

// A finger on the screen, in canvas pixels.
struct TouchInfo {
  bool down = false;  // a finger is on the screen
  int x = 0;          // where, while `down`
  int y = 0;
};

// Timing, touch and sound for the frame being drawn.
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
