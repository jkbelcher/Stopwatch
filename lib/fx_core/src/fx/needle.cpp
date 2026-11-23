#include "fx/needle.h"

#include <cmath>

namespace fx {

namespace {

constexpr float kTwoPi = 6.28318530718f;
constexpr float kMaxDt = 0.1f;      // seconds; longer steps are shortened
constexpr float kMaxStep = 0.002f;  // seconds; small enough for a stiff spring

}  // namespace

Needle::Needle(const NeedleConfig& config) : config_(config) { reset(); }

void Needle::reset() {
  position_ = config_.min;
  speed_ = 0.0f;
}

void Needle::update(float dt, float target) {
  if (!(dt > 0.0f)) return;  // also rejects NaN
  if (dt > kMaxDt) dt = kMaxDt;
  if (!(target > config_.min)) target = config_.min;  // off the scale or NaN
  if (target > config_.max) target = config_.max;

  const float omega = kTwoPi * config_.frequency;
  const float spring = omega * omega;
  const float drag = 2.0f * config_.damping * omega;
  // A bounce slower than this is not worth showing: the needle just stops.
  const float restSpeed = (config_.max - config_.min) * 0.01f;

  // Whole small steps, so the result does not depend on the frame rate.
  const int steps = static_cast<int>(std::ceil(dt / kMaxStep));
  const float h = dt / static_cast<float>(steps);
  for (int i = 0; i < steps; ++i) {
    speed_ += (spring * (target - position_) - drag * speed_) * h;
    position_ += speed_ * h;

    if (position_ < config_.min) {
      position_ = config_.min;
      speed_ = -speed_ * config_.bounce;
      if (speed_ < restSpeed) speed_ = 0.0f;
    } else if (position_ > config_.max) {
      position_ = config_.max;
      speed_ = -speed_ * config_.bounce;
      if (speed_ > -restSpeed) speed_ = 0.0f;
    }
  }
}

}  // namespace fx
