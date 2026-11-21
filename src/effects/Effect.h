#pragma once

#include <M5GFX.h>

#include <cstdint>

// Timing for the frame being drawn.
struct FrameInfo {
  uint32_t timeMs;  // milliseconds since the app started
  float dt;         // seconds since the previous frame
  uint32_t frame;   // frame counter, starting at 0
};

// One visual effect. An effect draws a complete frame into the canvas each
// time render() is called; the app owns the canvas and pushes it to the panel.
//
// The panel is round, so anything outside the inscribed circle is not visible.
class Effect {
 public:
  virtual ~Effect() = default;

  // Short name shown when the effect is selected.
  virtual const char* name() const = 0;

  // Called each time the effect becomes active. Reset animation state here.
  virtual void begin(int width, int height) {
    (void)width;
    (void)height;
  }

  virtual void render(M5Canvas& canvas, const FrameInfo& frame) = 0;
};
