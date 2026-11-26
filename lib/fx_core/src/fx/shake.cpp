#include "fx/shake.h"

#include <cmath>

namespace fx {

namespace {

// How long the running average takes to follow a change in the pull. Short
// enough that turning the watch is followed closely, long enough that a
// shake, at 3 to 8 times a second, is not.
constexpr float kSteadyTime = 0.15f;

// How long the shake takes to die away from a peak. It is measured afresh
// each frame, and this holds it up between one throw and the next.
constexpr float kHoldTime = 0.2f;

}  // namespace

void ShakeMeter::reset() {
  steady_ = Vec3();
  shake_ = 0.0f;
  started_ = false;
}

float ShakeMeter::update(float dt, const Vec3& pull) {
  if (!(dt > 0.0f) || !std::isfinite(pull.x + pull.y + pull.z)) return shake_;
  if (!started_) {
    steady_ = pull;
    started_ = true;
    return shake_;
  }

  const float strayed = length(pull - steady_);
  steady_ += (pull - steady_) * (1.0f - std::exp(-dt / kSteadyTime));
  const float held = shake_ * std::exp(-dt / kHoldTime);
  shake_ = strayed > held ? strayed : held;
  return shake_;
}

}  // namespace fx
