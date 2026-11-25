#pragma once

#include <cstdint>

#include "fx/plinko.h"
#include "patterns/NamePattern.h"

// The letters of the user's name as a game of plinko. The name appears in a
// row at the top and stays a moment to be read. Then every letter is let go
// at once and they bounce down through rows of pins, each pin lighting in the
// colour of the letter that hit it, and fall off the bottom. When the last
// has gone the name comes back and drops again, never the same way twice.
//
// As on every Name pattern, a tap opens the screen for changing the name.
class NamePlinkoPattern : public NamePattern {
 public:
  const char* name() const override { return "Name Plinko"; }
  void begin(int width, int height) override;
  void render(M5Canvas& canvas, const FrameInfo& frame) override;

 private:
  enum class Phase {
    Start,  // nothing set up yet: the next frame starts a round
    Hold,   // the name sits at the top
    Drop,   // the letters are falling
    Rest,   // the board is empty for a moment
  };

  void startRound(M5Canvas& canvas, const char* name);

  fx::PlinkoConfig config_;
  fx::Plinko board_;
  Phase phase_ = Phase::Start;
  float phaseTime_ = 0.0f;  // seconds into the phase
  uint32_t round_ = 0;      // rounds played since power on
  float scale_ = 1.0f;      // the screen's size against the watch's
  bool small_ = false;      // a long name is drawn in smaller letters
  int nameLength_ = 1;
  char letter_[fx::Plinko::kMaxBalls] = {};   // what each ball is
  uint8_t place_[fx::Plinko::kMaxBalls] = {}; // where it comes in the name
};
