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
class TumblePattern : public Pattern {
 public:
  const char* name() const override { return "Tumble"; }
  bool usesMotion() const override { return true; }
  void begin(int width, int height) override;
  void render(M5Canvas& canvas, const FrameInfo& frame) override;

 private:
  fx::Tumble pile_;
  fx::ShakeMeter shake_;
  uint16_t color_[fx::Tumble::kMaxSquares] = {};
  float inset_ = 1.5f;   // drawn this far inside its edge, to part it from its neighbours
  uint32_t round_ = 0;   // times the pattern has been started
};
