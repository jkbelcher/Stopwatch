#pragma once

#include <M5GFX.h>

#include "fx/dial.h"
#include "patterns/Pattern.h"

// The screen for setting how bright the panel is: a ring round the edge that a
// finger turns, the level as a percentage, and a Done button in the middle.
//
// It only keeps and draws the level being chosen. The app opens and closes
// it, passes it touch and button presses, and applies and saves the result.
class BrightnessScreen {
 public:
  // Starts at `percent` (0..100) on a canvas of this size. A finger already
  // on the screen is ignored until it lifts.
  void open(int width, int height, int percent);

  // Takes this frame's touch, and `step`: +1 or -1 for one press brighter or
  // dimmer, else 0. Returns true when Done has been tapped.
  bool update(const TouchInfo& touch, int step);

  int percent() const { return percent_; }

  void render(M5Canvas& canvas) const;

 private:
  fx::Dial dial_;
  int percent_ = 0;
  float cx_ = 0.0f;
  float cy_ = 0.0f;
  float radius_ = 1.0f;
};
