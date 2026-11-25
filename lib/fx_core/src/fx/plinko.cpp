#include "fx/plinko.h"

#include <cmath>

namespace fx {

namespace {

// The longest time taken in one go. At the speed limit below a ball then moves
// about 4 pixels, far less than the size of a ball and a pin together, so it
// cannot pass through a pin between one look and the next.
constexpr float kSubStep = 1.0f / 240.0f;

// The most time one call to step() advances, so a hitch does not turn into a
// long burst of work.
constexpr float kMaxStep = 0.05f;

constexpr float kMaxSpeed = 1000.0f;

// A ball resting on a pin touches it on every step. Only a hit at least this
// fast lights the pin and counts.
constexpr float kHitSpeed = 40.0f;

}  // namespace

void Plinko::begin(const PlinkoConfig& config) {
  config_ = config;
  pinCount_ = 0;

  const float cx = config_.width * 0.5f;
  const float cy = config_.height * 0.5f;
  const float reach = (config_.width < config_.height ? config_.width : config_.height) * 0.5f -
                      config_.edgeMargin - config_.pinRadius;

  if (config_.pinSpacing > 1.0f && config_.rowSpacing > 1.0f && reach > 0.0f) {
    int row = 0;
    for (float y = config_.firstRowY; y <= config_.lastRowY && pinCount_ < kMaxPins;
         y += config_.rowSpacing, ++row) {
      const float dy = y - cy;
      if (std::fabs(dy) >= reach) continue;
      const float half = std::sqrt(reach * reach - dy * dy);

      // Even rows have a pin on the centre line; odd rows straddle it.
      const float shift = (row % 2 == 0) ? 0.0f : config_.pinSpacing * 0.5f;
      const int first = static_cast<int>(std::ceil((-half - shift) / config_.pinSpacing));
      const int last = static_cast<int>(std::floor((half - shift) / config_.pinSpacing));
      for (int k = first; k <= last && pinCount_ < kMaxPins; ++k) {
        Pin& p = pins_[pinCount_++];
        p = Pin();
        p.x = cx + shift + k * config_.pinSpacing;
        p.y = y;
      }
    }
  }
  clear(1);
}

void Plinko::clear(uint32_t seed) {
  ballCount_ = 0;
  hits_ = 0;
  random_ = seed != 0 ? seed : 1;  // xorshift never leaves zero
  for (int i = 0; i < pinCount_; ++i) {
    pins_[i].glow = 0.0f;
    pins_[i].hitBy = -1;
  }
}

int Plinko::addBall(float x, float y) {
  if (ballCount_ >= kMaxBalls) return -1;
  Ball& b = balls_[ballCount_];
  b = Ball();
  b.x = x;
  b.y = y;
  return ballCount_++;
}

float Plinko::random() {
  random_ ^= random_ << 13;
  random_ ^= random_ >> 17;
  random_ ^= random_ << 5;
  return static_cast<float>(random_ >> 8) * (2.0f / 16777216.0f) - 1.0f;
}

void Plinko::step(float dt) {
  if (!(dt > 0.0f)) return;  // negative or NaN
  if (dt > kMaxStep) dt = kMaxStep;

  const int steps = static_cast<int>(std::ceil(dt / kSubStep));
  const float each = dt / static_cast<float>(steps);
  for (int i = 0; i < steps; ++i) subStep(each);

  if (config_.glowTime > 0.0f) {
    const float fade = dt / config_.glowTime;
    for (int i = 0; i < pinCount_; ++i) {
      pins_[i].glow = pins_[i].glow > fade ? pins_[i].glow - fade : 0.0f;
    }
  }
}

void Plinko::subStep(float dt) {
  const float touching = config_.ballRadius + config_.pinRadius;

  for (int i = 0; i < ballCount_; ++i) {
    Ball& b = balls_[i];
    if (b.gone) continue;

    b.vy += config_.gravity * dt;
    const float speed = std::sqrt(b.vx * b.vx + b.vy * b.vy);
    if (speed > kMaxSpeed) {
      b.vx *= kMaxSpeed / speed;
      b.vy *= kMaxSpeed / speed;
    }
    b.x += b.vx * dt;
    b.y += b.vy * dt;

    for (int j = 0; j < pinCount_; ++j) {
      Pin& p = pins_[j];
      const float dy = b.y - p.y;
      if (dy >= touching || dy <= -touching) continue;
      const float dx = b.x - p.x;
      const float d2 = dx * dx + dy * dy;
      if (d2 >= touching * touching) continue;

      // Straight out from the pin to the ball; upwards if they coincide.
      const float d = std::sqrt(d2);
      const float nx = d > 0.001f ? dx / d : 0.0f;
      const float ny = d > 0.001f ? dy / d : -1.0f;

      b.x = p.x + nx * touching;
      b.y = p.y + ny * touching;

      const float approach = b.vx * nx + b.vy * ny;  // negative when closing
      if (approach < 0.0f) {
        b.vx -= (1.0f + config_.bounce) * approach * nx;
        b.vy -= (1.0f + config_.bounce) * approach * ny;
        b.vx += config_.nudge * random();
        if (approach < -kHitSpeed) {
          p.glow = 1.0f;
          p.hitBy = i;
          ++hits_;
        }
      }
    }

    if (b.y - config_.ballRadius > config_.height) b.gone = true;
  }
}

bool Plinko::finished() const {
  for (int i = 0; i < ballCount_; ++i) {
    if (!balls_[i].gone) return false;
  }
  return true;
}

}  // namespace fx
