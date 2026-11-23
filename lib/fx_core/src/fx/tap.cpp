#include "fx/tap.h"

namespace fx {

TapDetector::TapDetector(const TapConfig& config) : config_(config) { reset(); }

void TapDetector::reset() {
  wasDown_ = false;
  clearFor_ = 0.0f;
}

bool TapDetector::update(float dt, bool down) {
  if (!(dt > 0.0f)) dt = 0.0f;  // negative or NaN

  if (!down) {
    wasDown_ = false;
    clearFor_ += dt;
    return false;
  }

  const bool tapped = !wasDown_ && clearFor_ >= config_.clearTime;
  wasDown_ = true;
  clearFor_ = 0.0f;
  return tapped;
}

}  // namespace fx
