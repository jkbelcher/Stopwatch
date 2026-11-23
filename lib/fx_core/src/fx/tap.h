// Telling a tap from a finger that is simply there. No hardware or graphics
// dependencies, so it unit-tests on the host.
#pragma once

namespace fx {

struct TapConfig {
  float clearTime = 0.1f;  // seconds the screen must be untouched before a tap
};

// Counts taps for something that switches on each one, like a lamp.
//  - A tap counts the moment the finger comes down, so the answer is
//    immediate. Holding the finger there, or dragging it, adds nothing.
//  - The screen must have been untouched for `clearTime` first. A touch that
//    flickers off for a frame is then still one tap, and a finger already
//    down when watching starts is not a tap at all.
class TapDetector {
 public:
  explicit TapDetector(const TapConfig& config = TapConfig());

  // Starts watching afresh. Whatever is on the screen now is not a tap.
  void reset();

  // Advances by `dt` seconds with a finger down or not. Returns true on the
  // step a tap begins.
  bool update(float dt, bool down);

 private:
  TapConfig config_;
  bool wasDown_ = false;
  float clearFor_ = 0.0f;  // seconds the screen has been untouched
};

}  // namespace fx
