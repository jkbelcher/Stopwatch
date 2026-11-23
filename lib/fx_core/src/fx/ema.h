// Smoothing a value that is updated once a frame. No hardware or graphics
// dependencies, so it unit-tests on the host.
#pragma once

namespace fx {

struct EmaConfig {
  float riseTime = 0.1f;  // seconds; time constant while the input is above the value
  float fallTime = 0.1f;  // seconds; time constant while it is below
};

// An exponential moving average: each update moves the value part of the way
// toward the input, so a sudden jump in the input comes out as a smooth curve.
//
// The time constants are in seconds, not frames. After one time constant the
// value has covered about 63% of a jump in the input, and after three about
// 95%, however many frames that took. The watch and the simulator run at
// different frame rates, and a fixed fraction per frame would smooth them
// differently.
//
// Rises and falls can be followed at different speeds: a short riseTime and a
// longer fallTime make something that swells promptly and dies away slowly,
// like a pulse to a beat. Give both the same value for the plain average.
class Ema {
 public:
  explicit Ema(const EmaConfig& config = EmaConfig());

  // Puts the value straight at `value`, with nothing remembered.
  void reset(float value = 0.0f);

  // Advances by `dt` seconds with the input now at `input`, and returns the
  // new value(). It ends up at the input but never passes it, however long
  // the step. No time passing, or an input that is not a number, changes
  // nothing.
  float update(float dt, float input);

  float value() const { return value_; }

 private:
  EmaConfig config_;
  float value_ = 0.0f;
};

}  // namespace fx
