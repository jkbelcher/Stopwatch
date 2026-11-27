#pragma once

#include <cstdint>

#include "fx/shake.h"
#include "fx/tumble.h"
#include "patterns/Pattern.h"

// A block of coloured squares, covering about a third of the screen, that
// falls the way the watch is tilted and piles up against the rim. Turn the
// watch and the pile tumbles round to the new bottom. Shake it like a snow
// globe and the squares are stirred up: they swirl round, twirling, and
// drift slowly back down onto the pile. Touch does nothing.
//
// Working out where the squares go takes about as long as drawing them, so
// on the watch it is done on the other core (platform::startJob) while this
// one draws the frame before. What is drawn is a frame behind the pile.
class TumblePattern : public Pattern {
 public:
  const char* name() const override { return "Tumble"; }
  bool usesMotion() const override { return true; }
  void begin(int width, int height) override;
  void render(M5Canvas& canvas, const FrameInfo& frame) override;

 private:
  static void stepPile(void* pattern);  // the job: one step of the pile

  // Belongs to the job while one runs.
  fx::Tumble pile_;
  float step_ = 0.0f;  // seconds the job steps the pile on

  fx::ShakeMeter shake_;
  // The squares' corners as the last step left them, to draw from.
  float corners_[fx::Tumble::kMaxSquares][8] = {};
  int shown_ = 0;
  uint16_t color_[fx::Tumble::kMaxSquares] = {};
  float inset_ = 1.5f;   // drawn this far inside its edge, to part it from its neighbours
  uint32_t round_ = 0;   // times the pattern has been started
};
