#include "fx/meter.h"

#include <cmath>

namespace fx {

LevelMeter::LevelMeter(const LevelMeterConfig& config) : config_(config) { reset(); }

void LevelMeter::reset() {
  value_ = config_.floor;
  peak_ = config_.floor;
  heldFor_ = 0.0f;
}

void LevelMeter::update(float dt, float level) {
  if (!(dt >= 0.0f)) dt = 0.0f;                         // negative or NaN
  if (!(level > config_.floor)) level = config_.floor;  // too quiet or NaN

  const float fallen = value_ - config_.fallRate * dt;
  value_ = level > fallen ? level : fallen;

  if (value_ >= peak_) {
    peak_ = value_;
    heldFor_ = 0.0f;
    return;
  }

  // The marker falls only for the part of this step that is past its hold.
  heldFor_ += dt;
  float falling = heldFor_ - config_.peakHoldTime;
  if (falling <= 0.0f) return;
  if (falling > dt) falling = dt;
  peak_ -= config_.peakFallRate * falling;
  if (peak_ < value_) peak_ = value_;
}

AutoGain::AutoGain(const AutoGainConfig& config) : config_(config) { reset(); }

void AutoGain::reset() { reference_ = config_.quietest; }

float AutoGain::update(float dt, float level) {
  if (!(dt > 0.0f)) return reference_;                        // also rejects NaN
  if (!(level > config_.quietest)) level = config_.quietest;  // too quiet or NaN

  if (level > reference_) {
    // Exact for any step, so it never overshoots the level.
    reference_ = level + (reference_ - level) * std::exp(-dt / config_.riseTime);
  } else {
    reference_ -= config_.fallRate * dt;
    if (reference_ < level) reference_ = level;
  }
  return reference_;
}

}  // namespace fx
