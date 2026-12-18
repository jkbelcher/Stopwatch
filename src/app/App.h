#pragma once

#include <M5GFX.h>

#include <cstddef>
#include <cstdint>

#include "app/BrightnessScreen.h"
#include "app/NameEditScreen.h"
#include "fx/audio.h"
#include "fx/brightness.h"
#include "fx/button.h"
#include "fx/name.h"
#include "fx/tap.h"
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
// Touch goes to the pattern, except on a Name pattern (patterns/NamePattern.h),
// where a tap opens the screen for typing a new name. There B saves what has
// been typed and A cancels, and the pattern waits as it does for brightness.
//
// It also owns the sound every pattern shares: it runs the microphone while
// the active pattern uses sound, and passes what it hears to the pattern.
//
// And the motion sensor: it reads it while the active pattern uses motion,
// and tells the pattern which way it is being pulled.
//
// And it owns the panel's brightness: it puts back the saved level at start
// and saves a new one when the brightness screen closes.
//
// And the name the Name patterns show: it loads it at start, hands it to the
// pattern each frame, and saves a new one when it is typed in.
class App {
 public:
  // Allocates the canvas. Returns false (and shows a message) if that fails.
  bool begin();

  // Runs one frame: input, render, present, frame pacing.
  void update();

  void selectPattern(size_t index);

  // Opens the brightness screen, as holding button B does.
  void showBrightness();

  // Opens the screen for typing a new name, as a tap on a Name pattern does.
  // `typed`, if given, is typed into it straight away.
  void showNameEditor(const char* typed = nullptr);

  // Makes `name` the name the Name patterns show and saves it, as typing it
  // in does. A name with nothing in it is ignored.
  void setName(const char* name);

  size_t patternIndex() const { return index_; }
  uint32_t frameCount() const { return frame_; }
  M5Canvas& canvas() { return canvas_; }

 private:
  void drawNoMicrophone();
  void setListening(bool wanted);
  void hear();
  void closeBrightness();
  void applyBrightness(int percent);
  void closeNameEditor(bool save);

  // What is on the screen: the active pattern, or a screen over it.
  enum class Screen { Pattern, Brightness, NameEdit };

  M5Canvas canvas_;
  fx::Button buttonA_;
  fx::Button buttonB_;
  Screen screen_ = Screen::Pattern;
  BrightnessScreen brightness_;
  int savedBrightness_ = fx::kDefaultBrightnessPercent;  // as last saved
  int shownBrightness_ = -1;   // as the panel is set now; -1 before the first time
  NameEditScreen nameEdit_;
  fx::TapDetector nameTap_;    // taps on a Name pattern
  char name_[fx::kMaxNameLength + 1] = "";  // set in begin(); never empty after it
  fx::AudioAnalyzer audio_;
  size_t audioFill_ = 0;  // samples since the last complete microphone block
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
