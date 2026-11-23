#include "fx/button.h"

namespace fx {

Button::Button(const ButtonConfig& config) : config_(config) { reset(); }

void Button::reset() {
  state_ = State::Ignoring;
  downFor_ = 0.0f;
}

ButtonEvent Button::update(float dt, bool down) {
  if (!(dt > 0.0f)) dt = 0.0f;  // negative or NaN

  switch (state_) {
    case State::Ignoring:
    case State::Held:
      if (!down) state_ = State::Up;
      return ButtonEvent::None;

    case State::Up:
      if (down) {
        state_ = State::Down;
        downFor_ = 0.0f;
      }
      return ButtonEvent::None;

    case State::Down:
      if (!down) {
        state_ = State::Up;
        return ButtonEvent::Click;
      }
      downFor_ += dt;
      if (downFor_ >= config_.holdTime) {
        state_ = State::Held;
        return ButtonEvent::Hold;
      }
      return ButtonEvent::None;
  }
  return ButtonEvent::None;
}

}  // namespace fx
