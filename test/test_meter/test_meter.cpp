#include <unity.h>

#include <cmath>

#include "fx/meter.h"

namespace {

constexpr float kDt = 1.0f / 60.0f;

fx::LevelMeterConfig meterConfig() {
  fx::LevelMeterConfig c;
  c.floor = -40.0f;
  c.fallRate = 30.0f;
  c.peakHoldTime = 0.5f;
  c.peakFallRate = 10.0f;
  return c;
}

fx::AutoGainConfig gainConfig() {
  fx::AutoGainConfig c;
  c.quietest = -30.0f;
  c.riseTime = 0.3f;
  c.fallRate = 2.0f;
  return c;
}

int framesFor(float seconds) { return static_cast<int>(std::lround(seconds / kDt)); }

void run(fx::LevelMeter& meter, float seconds, float level) {
  for (int i = 0; i < framesFor(seconds); ++i) meter.update(kDt, level);
}

void run(fx::AutoGain& gain, float seconds, float level) {
  for (int i = 0; i < framesFor(seconds); ++i) gain.update(kDt, level);
}

}  // namespace

void setUp() {}
void tearDown() {}

// ----------------------------------------------------------- LevelMeter ---

static void test_meter_rests_at_the_floor() {
  fx::LevelMeter meter(meterConfig());
  TEST_ASSERT_EQUAL_FLOAT(-40.0f, meter.value());
  TEST_ASSERT_EQUAL_FLOAT(-40.0f, meter.peak());

  run(meter, 1.0f, -80.0f);  // quieter than it can show
  TEST_ASSERT_EQUAL_FLOAT(-40.0f, meter.value());
  TEST_ASSERT_EQUAL_FLOAT(-40.0f, meter.peak());
}

static void test_meter_jumps_straight_up() {
  fx::LevelMeter meter(meterConfig());
  meter.update(kDt, -6.0f);
  TEST_ASSERT_EQUAL_FLOAT(-6.0f, meter.value());
  TEST_ASSERT_EQUAL_FLOAT(-6.0f, meter.peak());

  meter.update(kDt, 2.5f);
  TEST_ASSERT_EQUAL_FLOAT(2.5f, meter.value());
  TEST_ASSERT_EQUAL_FLOAT(2.5f, meter.peak());
}

static void test_meter_falls_back_at_its_rate() {
  fx::LevelMeter meter(meterConfig());
  meter.update(kDt, 0.0f);
  run(meter, 0.5f, -80.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, -15.0f, meter.value());  // 30 per second

  run(meter, 2.0f, -80.0f);
  TEST_ASSERT_EQUAL_FLOAT(-40.0f, meter.value());  // and stops at the floor
}

static void test_meter_falls_only_as_far_as_the_sound() {
  fx::LevelMeter meter(meterConfig());
  meter.update(kDt, 0.0f);
  run(meter, 2.0f, -12.0f);
  TEST_ASSERT_EQUAL_FLOAT(-12.0f, meter.value());
}

static void test_peak_marker_holds_then_falls() {
  fx::LevelMeter meter(meterConfig());
  meter.update(kDt, 0.0f);

  // The reading falls away; the marker stays put for the hold time.
  run(meter, 0.45f, -80.0f);
  TEST_ASSERT_TRUE(meter.value() < -12.0f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, meter.peak());

  // Then it falls at its own, slower, rate.
  run(meter, 0.55f, -80.0f);  // 1.0 s after the peak: 0.5 s of falling
  TEST_ASSERT_FLOAT_WITHIN(0.2f, -5.0f, meter.peak());
  run(meter, 1.0f, -80.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.2f, -15.0f, meter.peak());

  // And comes to rest on the reading.
  run(meter, 5.0f, -80.0f);
  TEST_ASSERT_EQUAL_FLOAT(-40.0f, meter.peak());
}

static void test_peak_marker_is_pushed_up_and_holds_again() {
  fx::LevelMeter meter(meterConfig());
  meter.update(kDt, -10.0f);
  run(meter, 1.0f, -80.0f);  // well past the hold, marker falling
  TEST_ASSERT_TRUE(meter.peak() < -10.0f);

  meter.update(kDt, -3.0f);  // louder than the marker: it rides up
  TEST_ASSERT_EQUAL_FLOAT(-3.0f, meter.peak());
  run(meter, 0.45f, -80.0f);  // and gets a fresh hold
  TEST_ASSERT_EQUAL_FLOAT(-3.0f, meter.peak());
}

static void test_sound_below_the_marker_does_not_move_it() {
  fx::LevelMeter meter(meterConfig());
  meter.update(kDt, 0.0f);
  run(meter, 0.2f, -80.0f);
  meter.update(kDt, -2.0f);  // a second, quieter hit during the hold
  TEST_ASSERT_EQUAL_FLOAT(-2.0f, meter.value());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, meter.peak());

  // The hold still runs from the first hit: by 0.75 s after it the marker has
  // been falling for a quarter of a second.
  run(meter, 0.75f - 0.2f - kDt, -80.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.3f, -2.5f, meter.peak());
}

static void test_peak_marker_never_drops_below_the_reading() {
  fx::LevelMeterConfig c = meterConfig();
  c.fallRate = 5.0f;  // a reading that falls more slowly than its marker
  c.peakHoldTime = 0.1f;
  c.peakFallRate = 50.0f;
  fx::LevelMeter meter(c);
  meter.update(kDt, 0.0f);
  for (int i = 0; i < framesFor(3.0f); ++i) {
    meter.update(kDt, -80.0f);
    TEST_ASSERT_TRUE(meter.peak() >= meter.value());
  }
}

static void test_meter_handles_long_and_bad_steps() {
  fx::LevelMeter meter(meterConfig());
  meter.update(kDt, 0.0f);

  // Zero, negative and NaN steps move nothing.
  meter.update(0.0f, -80.0f);
  meter.update(-1.0f, -80.0f);
  meter.update(NAN, -80.0f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, meter.value());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, meter.peak());

  // A NaN level reads as silence rather than sticking.
  meter.update(kDt, NAN);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, -0.5f, meter.value());

  // One very long step lands on the floor, not below it.
  meter.update(100.0f, -80.0f);
  TEST_ASSERT_EQUAL_FLOAT(-40.0f, meter.value());
  TEST_ASSERT_EQUAL_FLOAT(-40.0f, meter.peak());
}

static void test_long_step_only_drops_the_marker_for_the_time_past_its_hold() {
  fx::LevelMeter meter(meterConfig());
  meter.update(kDt, 0.0f);
  meter.update(0.7f, -80.0f);  // 0.5 s of hold, then 0.2 s of falling
  TEST_ASSERT_FLOAT_WITHIN(0.01f, -2.0f, meter.peak());
}

static void test_meter_reset() {
  fx::LevelMeter meter(meterConfig());
  meter.update(kDt, 3.0f);
  meter.reset();
  TEST_ASSERT_EQUAL_FLOAT(-40.0f, meter.value());
  TEST_ASSERT_EQUAL_FLOAT(-40.0f, meter.peak());
}

// ------------------------------------------------------------- AutoGain ---

static void test_gain_starts_at_its_quietest() {
  fx::AutoGain gain(gainConfig());
  TEST_ASSERT_EQUAL_FLOAT(-30.0f, gain.reference());

  // Hiss below that never moves it.
  run(gain, 5.0f, -55.0f);
  TEST_ASSERT_EQUAL_FLOAT(-30.0f, gain.reference());
}

static void test_gain_rises_quickly_but_not_at_once() {
  fx::AutoGain gain(gainConfig());
  const float returned = gain.update(kDt, -10.0f);
  TEST_ASSERT_EQUAL_FLOAT(returned, gain.reference());
  // One frame in: barely moved, so the jump reads well above the reference.
  TEST_ASSERT_TRUE(gain.reference() < -28.0f);

  run(gain, 0.3f - kDt, -10.0f);  // one time constant: 63% of the way
  TEST_ASSERT_FLOAT_WITHIN(0.3f, -30.0f + 20.0f * 0.632f, gain.reference());

  run(gain, 3.0f, -10.0f);  // settles on the sound, never past it
  TEST_ASSERT_FLOAT_WITHIN(0.01f, -10.0f, gain.reference());
  TEST_ASSERT_TRUE(gain.reference() <= -10.0f);
}

static void test_gain_relaxes_slowly_when_it_gets_quieter() {
  fx::AutoGain gain(gainConfig());
  run(gain, 5.0f, -10.0f);
  run(gain, 2.0f, -60.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.1f, -14.0f, gain.reference());  // 2 dB per second

  run(gain, 60.0f, -60.0f);
  TEST_ASSERT_EQUAL_FLOAT(-30.0f, gain.reference());  // and stops at its quietest
}

static void test_gain_relaxes_only_as_far_as_the_sound() {
  fx::AutoGain gain(gainConfig());
  run(gain, 5.0f, -10.0f);
  run(gain, 60.0f, -18.0f);
  TEST_ASSERT_EQUAL_FLOAT(-18.0f, gain.reference());
}

static void test_gain_keeps_a_steady_beat_near_the_top() {
  // A hit of 0.1 s every half second, 12 dB above what is between. The
  // reference should sit just under the hits, so they read a little over 0.
  fx::AutoGain gain(gainConfig());
  float over = 0.0f;
  for (int beat = 0; beat < 40; ++beat) {
    for (int i = 0; i < framesFor(0.1f); ++i) {
      over = -12.0f - gain.reference();  // how the hit reads as it lands
      gain.update(kDt, -12.0f);
    }
    run(gain, 0.4f, -24.0f);
  }
  TEST_ASSERT_TRUE(over > 0.0f);
  TEST_ASSERT_TRUE(over < 4.0f);
}

static void test_gain_handles_bad_steps() {
  fx::AutoGain gain(gainConfig());
  run(gain, 5.0f, -10.0f);
  const float before = gain.reference();
  gain.update(0.0f, 0.0f);
  gain.update(-1.0f, 0.0f);
  gain.update(NAN, 0.0f);
  TEST_ASSERT_EQUAL_FLOAT(before, gain.reference());

  gain.update(kDt, NAN);  // reads as silence
  TEST_ASSERT_TRUE(gain.reference() < before);
  TEST_ASSERT_TRUE(gain.reference() > before - 0.1f);

  gain.update(1000.0f, 0.0f);  // a very long step lands on the sound
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.0f, gain.reference());
}

static void test_gain_reset() {
  fx::AutoGain gain(gainConfig());
  run(gain, 5.0f, -5.0f);
  gain.reset();
  TEST_ASSERT_EQUAL_FLOAT(-30.0f, gain.reference());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_meter_rests_at_the_floor);
  RUN_TEST(test_meter_jumps_straight_up);
  RUN_TEST(test_meter_falls_back_at_its_rate);
  RUN_TEST(test_meter_falls_only_as_far_as_the_sound);
  RUN_TEST(test_peak_marker_holds_then_falls);
  RUN_TEST(test_peak_marker_is_pushed_up_and_holds_again);
  RUN_TEST(test_sound_below_the_marker_does_not_move_it);
  RUN_TEST(test_peak_marker_never_drops_below_the_reading);
  RUN_TEST(test_meter_handles_long_and_bad_steps);
  RUN_TEST(test_long_step_only_drops_the_marker_for_the_time_past_its_hold);
  RUN_TEST(test_meter_reset);
  RUN_TEST(test_gain_starts_at_its_quietest);
  RUN_TEST(test_gain_rises_quickly_but_not_at_once);
  RUN_TEST(test_gain_relaxes_slowly_when_it_gets_quieter);
  RUN_TEST(test_gain_relaxes_only_as_far_as_the_sound);
  RUN_TEST(test_gain_keeps_a_steady_beat_near_the_top);
  RUN_TEST(test_gain_handles_bad_steps);
  RUN_TEST(test_gain_reset);
  return UNITY_END();
}
