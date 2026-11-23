// How the pointer of a moving-coil meter moves. No hardware or graphics
// dependencies, so it unit-tests on the host.
#pragma once

namespace fx {

struct NeedleConfig {
  float min = 0.0f;        // the stop the needle rests against
  float max = 1.0f;        // the stop at the far end of the scale
  float frequency = 5.0f;  // Hz; how fast the spring would swing it undamped
  float damping = 0.7f;    // 1 creeps up with no overshoot, less swings past
  float bounce = 0.3f;     // share of its speed kept when it hits a stop
};

// The pointer of an analog meter: a light arm on a spring, pulled toward the
// reading it is given.
//  - It has weight, so it takes a moment to get there, swings a little past
//    and settles back. How far past is set by `damping`: 0.7 overshoots a
//    jump by about 5% of its size, 0.8 by 1.5% as a studio VU meter does.
//  - It cannot leave the scale. A reading beyond a stop holds it against the
//    stop, and a swing that carries it into one bounces off, losing speed.
//
// Positions are in whatever unit the scale uses.
class Needle {
 public:
  explicit Needle(const NeedleConfig& config = NeedleConfig());

  // Back to rest against the `min` stop.
  void reset();

  // Advances by `dt` seconds with the reading now at `target`. Steps longer
  // than 0.1 s are shortened to that.
  void update(float dt, float target);

  float position() const { return position_; }  // always within min..max
  float speed() const { return speed_; }        // units per second

 private:
  NeedleConfig config_;
  float position_ = 0.0f;
  float speed_ = 0.0f;
};

}  // namespace fx
