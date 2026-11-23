// How a level meter's display moves, and how it finds its range. No hardware
// or graphics dependencies, so it unit-tests on the host.
#pragma once

namespace fx {

struct LevelMeterConfig {
  float floor = -60.0f;        // the lowest reading; the meter rests here
  float fallRate = 30.0f;      // how fast the reading falls back, per second
  float peakHoldTime = 0.8f;   // seconds the peak marker stays where it was left
  float peakFallRate = 15.0f;  // how fast it falls after that, per second
};

// The moving parts of a bar-graph level meter:
//  - The reading jumps straight up to a louder level and falls back at a
//    steady rate when the level drops, so even a short sound can be seen.
//  - The peak marker rides up with the reading, stays at the highest point
//    for a moment after the reading falls away, then falls after it.
//
// Levels are in whatever unit the caller uses, usually decibels: a steady
// fall in decibels is the exponential decay of a real meter's circuit.
class LevelMeter {
 public:
  explicit LevelMeter(const LevelMeterConfig& config = LevelMeterConfig());

  // Back to rest at the floor.
  void reset();

  // Advances by `dt` seconds with the sound now at `level`.
  void update(float dt, float level);

  float value() const { return value_; }
  float peak() const { return peak_; }  // never below value()

 private:
  LevelMeterConfig config_;
  float value_ = 0.0f;
  float peak_ = 0.0f;
  float heldFor_ = 0.0f;  // seconds since the reading last left the peak marker
};

struct AutoGainConfig {
  float quietest = -40.0f;  // the reference never goes below this
  float riseTime = 0.3f;    // seconds; time constant for rising to louder sound
  float fallRate = 1.5f;    // decibels per second it relaxes when things get quieter
};

// Follows how loud the sound has been lately, so a display can use its whole
// scale whether the room is quiet or loud: subtract reference() from a level
// and the loud moments come out near 0.
//  - Louder sound pulls the reference up quickly, though not at once, so a
//    sudden jump still reads above 0 for a moment.
//  - When things get quieter it relaxes slowly, so the gaps in music stay gaps.
//  - It never goes below `quietest`. Without that limit the faint hiss of a
//    silent room would be stretched to fill the scale.
//
// Levels are in decibels.
class AutoGain {
 public:
  explicit AutoGain(const AutoGainConfig& config = AutoGainConfig());

  // Back to the quietest reference.
  void reset();

  // Advances by `dt` seconds with the sound now at `level`, and returns the
  // new reference().
  float update(float dt, float level);

  float reference() const { return reference_; }

 private:
  AutoGainConfig config_;
  float reference_ = 0.0f;
};

}  // namespace fx
