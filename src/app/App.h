#pragma once

#include <M5GFX.h>

#include <cstddef>
#include <cstdint>

#include "fx/audio.h"
#include "patterns/Pattern.h"

// Owns the off-screen canvas, runs the active pattern and handles input.
// See platform/Platform.h for what "next" and "previous" map to.
//
// It also owns the sound every pattern shares: it runs the microphone while
// the active pattern uses sound, and passes what it hears to the pattern.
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
  void drawNoMicrophone();
  void setListening(bool wanted);
  void hear();

  M5Canvas canvas_;
  fx::AudioAnalyzer audio_;
  bool listening_ = false;     // the microphone is running
  bool micMissing_ = false;    // the pattern wants it, but it would not start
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
