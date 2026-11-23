#include "fx/ema.h"

#include <cmath>

namespace fx {

Ema::Ema(const EmaConfig& config) : config_(config) {}

void Ema::reset(float value) { value_ = value; }

float Ema::update(float dt, float input) {
  if (!(dt > 0.0f)) return value_;  // also rejects NaN
  if (!std::isfinite(input)) return value_;

  const float time = input > value_ ? config_.riseTime : config_.fallTime;
  if (!(time > 0.0f)) {
    value_ = input;
    return value_;
  }
  // The gap left after `dt` seconds, worked out exactly rather than stepped:
  // many short steps and one long one end in the same place.
  value_ = input + (value_ - input) * std::exp(-dt / time);
  return value_;
}

}  // namespace fx
