#pragma once

#include <M5GFX.h>

#include <cstddef>
#include <cstdint>

#include "patterns/Pattern.h"

// Owns the off-screen canvas, runs the active pattern and handles input.
// See platform/Platform.h for what "next" and "previous" map to.
class App {
 public:
  // Allocates the canvas. Returns false (and shows a message) if that fails.
  bool begin();

  // Runs one frame: input, render, present, frame pacing.
  void update();

  void selectPattern(size_t index);
  size_t patternIndex() const { return index_; }
  uint32_t frameCount() const { return frame_; }
  M5Canvas& canvas() { return canvas_; }

 private:
  void drawPatternName();

  M5Canvas canvas_;
  Pattern* pattern_ = nullptr;
  size_t index_ = 0;
  uint32_t frame_ = 0;
  uint32_t startMs_ = 0;
  uint32_t lastFrameMs_ = 0;
  uint32_t selectedAtMs_ = 0;
  bool ready_ = false;
};

// The single app instance, shared by the device and simulator entry points.
App& app();
