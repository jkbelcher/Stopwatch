// A ring around a round screen that a finger turns to set a level, with a
// button in the middle. No hardware or graphics dependencies, so it unit-tests
// on the host.
#pragma once

namespace fx {

// Angles are in degrees, clockwise as seen on the screen, from 3 o'clock.
// Distances are fractions of the screen's radius.
struct DialConfig {
  float startAngle = 135.0f;   // where the ring begins: level 0
  float sweep = 270.0f;        // how far round it runs from there to level 1
  float ringInner = 0.55f;     // a touch that lands further out than this turns the ring
  float buttonRadius = 0.32f;  // a touch that lands closer in than this is on the button
};

// Follows one finger.
//  - A touch belongs to wherever it landed. Landing on the ring sets the level
//    there and then follows the finger round, even if it drifts inwards.
//    Landing on the button presses it, and lifting while still on it taps it.
//    Landing in between does nothing.
//  - The ring has a gap between its two ends. A finger dragged into or across
//    the gap leaves the level at the end it came from, rather than jumping to
//    the other end.
//  - A finger already down when watching starts is ignored until it lifts.
class Dial {
 public:
  explicit Dial(const DialConfig& config = DialConfig());

  // Starts watching afresh at `level`. Whatever is on the screen now is
  // ignored.
  void reset(float level);

  // Moves the level without a finger, clamped to 0..1.
  void setLevel(float level);

  // Takes this frame's touch: whether a finger is down, and where, measured
  // from the centre of the screen in radii with y downwards. Returns true on
  // the step the button is tapped.
  bool update(bool down, float x, float y);

  float level() const { return level_; }               // 0..1
  bool turning() const { return touch_ == Touch::Ring; }
  bool buttonDown() const { return touch_ == Touch::Button && onButton_; }

  // The angle the ring reaches at `level`, for drawing it.
  float angleAt(float level) const { return config_.startAngle + config_.sweep * level; }

 private:
  enum class Touch { None, Ignored, Ring, Button };

  DialConfig config_;
  Touch touch_ = Touch::Ignored;
  float level_ = 0.0f;
  bool onButton_ = false;  // the finger that pressed the button is still on it
};

}  // namespace fx
