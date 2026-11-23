#include "fx/dial.h"

#include <cmath>

namespace fx {

namespace {

constexpr float kRadToDeg = 57.29577951f;

// Closer to the centre than this, the angle of a finger means little.
constexpr float kDeadCentre = 0.12f;

float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

}  // namespace

Dial::Dial(const DialConfig& config) : config_(config) { reset(0.0f); }

void Dial::reset(float level) {
  touch_ = Touch::Ignored;
  onButton_ = false;
  setLevel(level);
}

void Dial::setLevel(float level) { level_ = (level == level) ? clamp01(level) : 0.0f; }

bool Dial::update(bool down, float x, float y) {
  if (!down) {
    const bool tapped = touch_ == Touch::Button && onButton_;
    touch_ = Touch::None;
    onButton_ = false;
    return tapped;
  }

  const float distance = std::sqrt(x * x + y * y);
  const bool landed = touch_ == Touch::None;
  if (landed) {
    if (distance <= config_.buttonRadius) {
      touch_ = Touch::Button;
    } else if (distance >= config_.ringInner) {
      touch_ = Touch::Ring;
    } else {
      touch_ = Touch::Ignored;
    }
  }

  if (touch_ == Touch::Button) {
    onButton_ = distance <= config_.buttonRadius;
  } else if (touch_ == Touch::Ring && distance >= kDeadCentre) {
    // How far round from the start of the ring the finger is, 0..360.
    float round = std::fmod(std::atan2(y, x) * kRadToDeg - config_.startAngle, 360.0f);
    if (round < 0.0f) round += 360.0f;

    float target;
    if (round <= config_.sweep) {
      target = config_.sweep > 0.0f ? round / config_.sweep : 0.0f;
    } else {
      // In the gap: whichever end is nearer.
      const float gap = 360.0f - config_.sweep;
      target = (round - config_.sweep) < gap * 0.5f ? 1.0f : 0.0f;
    }

    // A finger does not get from one half of the ring to the other in a frame
    // except by crossing the gap, and then the level stays at the end it was
    // heading for.
    if (!landed && std::fabs(target - level_) > 0.5f) {
      target = level_ > 0.5f ? 1.0f : 0.0f;
    }
    level_ = target;
  }
  return false;
}

}  // namespace fx
