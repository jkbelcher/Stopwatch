#pragma once

#include <M5GFX.h>

#include <cstddef>
#include <cstdint>

#include "app/BrightnessScreen.h"
#include "fx/audio.h"
#include "fx/brightness.h"
#include "fx/button.h"
#include "patterns/Pattern.h"

// Owns the off-screen canvas, runs the active pattern and handles input.
//
// Buttons (see platform/Platform.h for the simulator's keys):
//   B, short press        next pattern
//   A, short press        previous pattern
//   B, press and hold     the brightness screen, and back again
// On the brightness screen a short press of B is brighter and of A dimmer.
// The pattern waits while that screen is up and carries on afterwards.
//
// It also owns the sound every pattern shares: it runs the microphone while
// the active pattern uses sound, and passes what it hears to the pattern.
//
// And it owns the panel's brightness: it puts back the saved level at start
// and saves a new one when the brightness screen closes.
class App {
 public:
  // Allocates the canvas. Returns false (and shows a message) if that fails.
  bool begin();

  // Runs one frame: input, render, present, frame pacing.
  void update();

  void selectPattern(size_t index);

  // Opens the brightness screen, as holding button B does.
  void showBrightness();

  size_t patternIndex() const { return index_; }
  uint32_t frameCount() const { return frame_; }
  M5Canvas& canvas() { return canvas_; }

 private:
  void drawNoMicrophone();
  void setListening(bool wanted);
  void hear();
  void closeBrightness();
  void applyBrightness(int percent);

  M5Canvas canvas_;
  fx::Button buttonA_;
  fx::Button buttonB_;
  BrightnessScreen brightness_;
  bool adjusting_ = false;     // the brightness screen is showing
  int savedBrightness_ = fx::kDefaultBrightnessPercent;  // as last saved
  int shownBrightness_ = -1;   // as the panel is set now; -1 before the first time
  fx::AudioAnalyzer audio_;
  bool listening_ = false;     // the microphone is running
  bool micMissing_ = false;    // the pattern wants it, but it would not start
  Pattern* pattern_ = nullptr;
  size_t index_ = 0;
  uint32_t frame_ = 0;
  uint32_t startMs_ = 0;
  uint32_t lastFrameMs_ = 0;
  bool ready_ = false;
};

// The single app instance, shared by the device and simulator entry points.
App& app();
