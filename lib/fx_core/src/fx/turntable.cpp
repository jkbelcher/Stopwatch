#include "fx/turntable.h"

#include <cmath>

namespace fx {

namespace {

constexpr float kTwoPi = 6.28318530718f;

// Longest step simulated at once, so a stalled frame (the simulator paused in
// a debugger, say) doesn't throw the platter around.
constexpr float kMaxStep = 0.1f;

// Moves `value` toward `target` with time constant `tau`. Exact for any step,
// so it never overshoots.
float approach(float value, float target, float tau, float dt) {
  return target + (value - target) * std::exp(-dt / tau);
}

float clamp(float value, float limit) {
  return value > limit ? limit : (value < -limit ? -limit : value);
}

}  // namespace

Turntable::Turntable(const TurntableConfig& config) : config_(config) { reset(); }

void Turntable::reset() {
  angle_ = 0.0f;
  speed_ = config_.motorSpeed;
  touching_ = false;
  fingerSpeed_ = 0.0f;
  touchTime_ = 0.0f;
  sampleCount_ = 0;
}

void Turntable::update(float dt, bool touching, float fingerAngle) {
  if (!(dt > 0.0f)) return;  // also rejects NaN
  if (dt > kMaxStep) dt = kMaxStep;

  if (touching) {
    if (!touching_) {  // the finger just came down
      touchTime_ = 0.0f;
      sampleCount_ = 0;
    }
    touchTime_ += dt;
    addSample(fingerAngle);
    fingerSpeed_ = measureFingerSpeed();
    speed_ = drag(speed_, fingerSpeed_, dt);
  } else {
    if (touching_) release();
    const float tau = speed_ > config_.motorSpeed ? config_.spinDownTime : config_.spinUpTime;
    speed_ = approach(speed_, config_.motorSpeed, tau, dt);
  }
  touching_ = touching;
  speed_ = clamp(speed_, config_.maxSpeed);

  angle_ = std::fmod(angle_ + speed_ * dt, kTwoPi);
  if (angle_ < 0.0f) angle_ += kTwoPi;
  if (angle_ >= kTwoPi) angle_ = 0.0f;  // -tiny + 2*pi can round up to 2*pi
}

void Turntable::addSample(float fingerAngle) {
  newest_ = (newest_ + 1) % kSamples;
  samples_[newest_] = {touchTime_, fingerAngle};
  if (sampleCount_ < kSamples) ++sampleCount_;
}

// The finger's average speed over the last `fingerWindow` seconds, or between
// its two newest positions when those are further apart than that.
float Turntable::measureFingerSpeed() const {
  if (sampleCount_ < 2) return 0.0f;

  const Sample& newest = samples_[newest_];
  std::size_t oldest = (newest_ + kSamples - 1) % kSamples;
  for (std::size_t back = 2; back < sampleCount_; ++back) {
    const std::size_t i = (newest_ + kSamples - back) % kSamples;
    if (newest.time - samples_[i].time > config_.fingerWindow) break;
    oldest = i;
  }

  const float span = newest.time - samples_[oldest].time;
  return span > 0.0f ? (newest.angle - samples_[oldest].angle) / span : 0.0f;
}

// Friction from a finger on the platter: pulls its speed toward the finger's,
// smoothly at first, with a constant part so that it actually gets there.
float Turntable::drag(float speed, float target, float dt) const {
  float slip = (speed - target) * std::exp(-dt / config_.gripTime);
  const float firm = config_.gripDecel * dt;
  if (slip > firm) {
    slip -= firm;
  } else if (slip < -firm) {
    slip += firm;
  } else {
    slip = 0.0f;
  }
  return target + slip;
}

// The finger lifts. If it was moving faster than the platter, in either
// direction, the platter carries on at the finger's speed: a flick.
void Turntable::release() {
  const float finger = fingerSpeed_;
  if ((finger > 0.0f && finger > speed_) || (finger < 0.0f && finger < speed_)) {
    speed_ = finger;
  }
  fingerSpeed_ = 0.0f;
}

}  // namespace fx
