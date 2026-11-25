// A plinko board: balls dropped from the top bounce down through rows of pins
// and fall off the bottom. No hardware or graphics dependencies, so it
// unit-tests on the host.
#pragma once

#include <cstdint>

namespace fx {

// Distances are in pixels with y downwards, speeds in pixels a second.
struct PlinkoConfig {
  float width = 466.0f;     // the board, with a round screen inscribed in it
  float height = 466.0f;
  float firstRowY = 168.0f;   // the top row of pins
  float lastRowY = 440.0f;    // no row is lower than this
  float pinSpacing = 56.0f;   // between pins along a row
  float rowSpacing = 44.0f;   // between rows; every other row is shifted half a space
  float pinRadius = 4.0f;
  float edgeMargin = 10.0f;   // pins keep this far inside the screen's circle
  float ballRadius = 16.0f;
  float gravity = 900.0f;
  float bounce = 0.5f;        // share of its speed a ball keeps on hitting a pin
  float nudge = 40.0f;        // most sideways speed a hit adds, either way, at random
  float glowTime = 0.4f;      // seconds a pin stays lit after being hit
};

// The board and the balls on it.
//  - Pins sit in staggered rows and only inside the screen's circle, since
//    nothing outside it can be seen.
//  - There are no walls. A ball that bounces out past the pins just falls.
//  - Every hit pushes the ball a little to one side at random, as a real pin
//    does, so a ball landing square on top of a pin does not balance there
//    and no two drops go the same way.
//  - Balls pass through one another.
//  - The gaps between pins must be wider than a ball, or it will get stuck.
class Plinko {
 public:
  static constexpr int kMaxBalls = 16;
  static constexpr int kMaxPins = 96;

  struct Ball {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    bool gone = false;  // it has fallen off the bottom
  };

  struct Pin {
    float x = 0.0f;
    float y = 0.0f;
    float glow = 0.0f;  // 1 as a ball hits it, fading to 0
    int hitBy = -1;     // the ball that last hit it, or -1
  };

  // Lays the pins out and takes any balls off the board.
  void begin(const PlinkoConfig& config);

  // Takes the balls off the board and puts the pins' lights out. `seed`
  // decides which way the hits to come will push.
  void clear(uint32_t seed);

  // Puts a ball on the board, at rest. Returns its index, or -1 if the board
  // already has kMaxBalls.
  int addBall(float x, float y);

  // Advances by `dt` seconds. A long step is cut short rather than letting
  // the balls jump through pins.
  void step(float dt);

  // True once every ball has fallen off the bottom.
  bool finished() const;

  int ballCount() const { return ballCount_; }
  const Ball& ball(int index) const { return balls_[index]; }
  int pinCount() const { return pinCount_; }
  const Pin& pin(int index) const { return pins_[index]; }

  // How many times a ball has hit a pin since clear().
  uint32_t hits() const { return hits_; }

  const PlinkoConfig& config() const { return config_; }

 private:
  void subStep(float dt);
  float random();  // -1..1

  PlinkoConfig config_;
  Ball balls_[kMaxBalls];
  Pin pins_[kMaxPins];
  int ballCount_ = 0;
  int pinCount_ = 0;
  uint32_t hits_ = 0;
  uint32_t random_ = 1;
};

}  // namespace fx
