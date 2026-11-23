#pragma once

#include <M5GFX.h>

#include <cstdint>

// A finger on the screen, in canvas pixels.
struct TouchInfo {
  bool down = false;  // a finger is on the screen
  int x = 0;          // where, while `down`
  int y = 0;
};

// Timing and touch for the frame being drawn.
struct FrameInfo {
  uint32_t timeMs;  // milliseconds since the app started
  float dt;         // seconds since the previous frame
  uint32_t frame;   // frame counter, starting at 0
  TouchInfo touch;
};

// One visual pattern. A pattern draws a complete frame into the canvas each
// time render() is called; the app owns the canvas and pushes it to the panel.
//
// The panel is round, so anything outside the inscribed circle is not visible.
//
// Touch belongs to the pattern that is showing: read FrameInfo::touch to
// respond to it. Touch never switches patterns; only the buttons do.
class Pattern {
 public:
  virtual ~Pattern() = default;

  // Short name shown when the pattern is selected.
  virtual const char* name() const = 0;

  // Called each time the pattern becomes active. Reset animation state here.
  virtual void begin(int width, int height) {
    (void)width;
    (void)height;
  }

  virtual void render(M5Canvas& canvas, const FrameInfo& frame) = 0;
};
