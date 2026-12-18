#include <unity.h>

#include <cmath>

#include "fx/fun_meter.h"

using fx::FunMeter;
using Mode = FunMeter::Mode;

namespace {

void run(FunMeter& meter, int frames, float score, float dt = 1.0f / 60.0f) {
  for (int i = 0; i < frames; ++i) meter.update(dt, score);
}

void checkReset(const FunMeter& meter, Mode mode) {
  TEST_ASSERT_TRUE(meter.mode() == mode);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, meter.value());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, meter.needle());
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_modes_cycle_and_erase_previous_measurements() {
  FunMeter meter;
  checkReset(meter, Mode::AverageMax);
  run(meter, 190, 90.0f);
  meter.nextMode();
  checkReset(meter, Mode::RealTime);
  run(meter, 60, 80.0f);
  meter.nextMode();
  checkReset(meter, Mode::RecordPeak);
  run(meter, 60, 75.0f);
  meter.nextMode();
  checkReset(meter, Mode::AverageMax);
  run(meter, 60, 30.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 10.0f, meter.value());
  meter.nextMode();
  meter.update(0.1f, 100.0f);
  meter.reset();
  checkReset(meter, Mode::AverageMax);
}

static void test_average_max_starts_with_zeros_and_holds_the_best_three_seconds() {
  FunMeter meter;
  run(meter, 30, 90.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 15.0f, meter.value());
  run(meter, 150, 30.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 40.0f, meter.value());
  run(meter, 300, 0.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 40.0f, meter.value());
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 40.0f, meter.needle());
  run(meter, 180, 60.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 60.0f, meter.value());
}

static void test_window_slides_continuously_across_three_second_boundaries() {
  FunMeter meter;
  run(meter, 120, 0.0f);
  run(meter, 120, 90.0f);
  run(meter, 60, 30.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 70.0f, meter.value());
  // A second of silence evicts the beginning of that burst. Replacing it
  // with another short burst after the gap should not exceed the record.
  run(meter, 60, 0.0f);
  run(meter, 60, 90.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 70.0f, meter.value());
}

static void test_average_weights_elapsed_time_including_partial_slots() {
  FunMeter meter;
  meter.update(0.007f, 90.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.21f, meter.value());
  TEST_ASSERT_EQUAL_FLOAT(meter.value(), meter.needle());
  meter.update(0.493f, 30.0f);
  run(meter, 250, 12.0f, 0.01f);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 15.14f, meter.value());
}

static void test_real_time_tracks_each_frame() {
  FunMeter meter;
  meter.nextMode();
  const float scores[] = {80, 15, 100, 100, 0};
  for (float score : scores) {
    TEST_ASSERT_EQUAL_FLOAT(score, meter.update(0.01f, score));
    TEST_ASSERT_EQUAL_FLOAT(score, meter.needle());
  }
}

static void test_record_peak_shows_a_single_frame_immediately() {
  FunMeter meter;
  meter.nextMode();
  meter.nextMode();
  meter.update(0.005f, 95.0f);
  TEST_ASSERT_EQUAL_FLOAT(95.0f, meter.value());
  TEST_ASSERT_EQUAL_FLOAT(95.0f, meter.needle());
  run(meter, 360, 7.0f);
  TEST_ASSERT_EQUAL_FLOAT(95.0f, meter.value());
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 95.0f, meter.needle());
  meter.update(0.01f, 99.0f);
  TEST_ASSERT_EQUAL_FLOAT(99.0f, meter.needle());
}

static void test_held_pointers_never_drop_or_swing_past_the_record() {
  FunMeter meter;
  for (int m = 0; m < 2; ++m) {
    for (int i = 0; i < 600; ++i) {
      const float before = meter.needle();
      meter.update(1.0f / 60.0f, i < 120 ? 70.0f : (i < 300 ? 93.0f : 0.0f));
      TEST_ASSERT_TRUE(meter.needle() >= before);
      TEST_ASSERT_EQUAL_FLOAT(meter.value(), meter.needle());
    }
    meter.nextMode();
    meter.nextMode();
  }
}

static void test_rates_agree_on_score_and_pointer_motion() {
  FunMeter slow, fast;
  for (int m = 0; m < 3; ++m) {
    run(slow, 100, 54.0f, 1.0f / 25.0f);
    run(fast, 400, 54.0f, 1.0f / 100.0f);
    run(slow, 3, 90.0f, 1.0f / 25.0f);
    run(fast, 12, 90.0f, 1.0f / 100.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, fast.value(), slow.value());
    TEST_ASSERT_FLOAT_WITHIN(0.2f, fast.needle(), slow.needle());
    slow.nextMode();
    fast.nextMode();
  }
}

static void test_bad_data_and_long_steps_cannot_break_the_meter() {
  FunMeter meter;
  for (int m = 0; m < 3; ++m) {
    meter.update(-0.1f, 99.0f);
    meter.update(0.0f, 99.0f);
    meter.update(NAN, 99.0f);
    meter.update(INFINITY, 99.0f);
    meter.update(0.1f, NAN);
    meter.update(0.1f, INFINITY);
    meter.update(0.1f, -5.0f);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, meter.value());
    meter.update(100000.0f, 300.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 100.0f, meter.value());
    TEST_ASSERT_EQUAL_FLOAT(100.0f, meter.needle());
    meter.nextMode();
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_modes_cycle_and_erase_previous_measurements);
  RUN_TEST(test_average_max_starts_with_zeros_and_holds_the_best_three_seconds);
  RUN_TEST(test_window_slides_continuously_across_three_second_boundaries);
  RUN_TEST(test_average_weights_elapsed_time_including_partial_slots);
  RUN_TEST(test_real_time_tracks_each_frame);
  RUN_TEST(test_record_peak_shows_a_single_frame_immediately);
  RUN_TEST(test_held_pointers_never_drop_or_swing_past_the_record);
  RUN_TEST(test_rates_agree_on_score_and_pointer_motion);
  RUN_TEST(test_bad_data_and_long_steps_cannot_break_the_meter);
  return UNITY_END();
}
