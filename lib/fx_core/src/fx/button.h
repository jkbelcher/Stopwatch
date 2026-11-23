// Telling a short press of a button from a press and hold. No hardware or
// graphics dependencies, so it unit-tests on the host.
#pragma once

namespace fx {

struct ButtonConfig {
  float holdTime = 0.6f;  // seconds a button must stay down to count as held
};

enum class ButtonEvent {
  None,
  Click,  // let go before `holdTime`
  Hold,   // still down after `holdTime`
};

// Turns "the button is down" into clicks and holds.
//  - A click counts when the button is let go, since until then it might
//    still become a hold.
//  - A hold counts once, the moment `holdTime` is reached, while the button
//    is still down. Letting go afterwards is not also a click.
//  - A button already down when watching starts is ignored until let go.
class Button {
 public:
  explicit Button(const ButtonConfig& config = ButtonConfig());

  // Starts watching afresh. A button that is down now counts for nothing.
  void reset();

  // Advances by `dt` seconds with the button down or not.
  ButtonEvent update(float dt, bool down);

 private:
  enum class State { Ignoring, Up, Down, Held };

  ButtonConfig config_;
  State state_ = State::Ignoring;
  float downFor_ = 0.0f;  // seconds the button has been down
};

}  // namespace fx
