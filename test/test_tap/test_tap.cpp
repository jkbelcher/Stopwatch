#include <unity.h>

#include "fx/tap.h"

namespace {

constexpr float kDt = 1.0f / 60.0f;

fx::TapConfig tapConfig() {
  fx::TapConfig c;
  c.clearTime = 0.1f;
  return c;
}

// Runs for `frames` frames with a finger down or not and counts the taps.
int run(fx::TapDetector& taps, int frames, bool down) {
  int count = 0;
  for (int i = 0; i < frames; ++i) {
    if (taps.update(kDt, down)) ++count;
  }
  return count;
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_nothing_happens_with_no_finger() {
  fx::TapDetector taps(tapConfig());
  TEST_ASSERT_EQUAL_INT(0, run(taps, 120, false));
}

static void test_a_tap_counts_as_the_finger_comes_down() {
  fx::TapDetector taps(tapConfig());
  run(taps, 30, false);
  TEST_ASSERT_TRUE(taps.update(kDt, true));
}

static void test_holding_the_finger_down_is_one_tap() {
  fx::TapDetector taps(tapConfig());
  run(taps, 30, false);
  TEST_ASSERT_EQUAL_INT(1, run(taps, 300, true));
}

static void test_each_tap_counts() {
  fx::TapDetector taps(tapConfig());
  int count = 0;
  for (int i = 0; i < 3; ++i) {
    count += run(taps, 12, false);
    count += run(taps, 6, true);
  }
  TEST_ASSERT_EQUAL_INT(3, count);
}

static void test_a_touch_that_flickers_is_one_tap() {
  fx::TapDetector taps(tapConfig());
  run(taps, 30, false);
  int count = run(taps, 5, true);
  count += run(taps, 2, false);  // lost for two frames, well under clearTime
  count += run(taps, 5, true);
  TEST_ASSERT_EQUAL_INT(1, count);
}

static void test_a_finger_already_down_at_the_start_is_not_a_tap() {
  fx::TapDetector taps(tapConfig());
  TEST_ASSERT_EQUAL_INT(0, run(taps, 60, true));

  // Once it has lifted, the next one counts.
  run(taps, 12, false);
  TEST_ASSERT_TRUE(taps.update(kDt, true));
}

static void test_reset_ignores_the_finger_that_is_down() {
  fx::TapDetector taps(tapConfig());
  run(taps, 30, false);
  TEST_ASSERT_EQUAL_INT(1, run(taps, 10, true));

  taps.reset();
  TEST_ASSERT_EQUAL_INT(0, run(taps, 60, true));
}

static void test_a_bad_step_is_harmless() {
  fx::TapDetector taps(tapConfig());
  TEST_ASSERT_FALSE(taps.update(-1.0f, false));
  TEST_ASSERT_FALSE(taps.update(-1.0f, true));  // no time has passed: not clear yet
  run(taps, 12, false);
  TEST_ASSERT_TRUE(taps.update(0.0f, true));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_nothing_happens_with_no_finger);
  RUN_TEST(test_a_tap_counts_as_the_finger_comes_down);
  RUN_TEST(test_holding_the_finger_down_is_one_tap);
  RUN_TEST(test_each_tap_counts);
  RUN_TEST(test_a_touch_that_flickers_is_one_tap);
  RUN_TEST(test_a_finger_already_down_at_the_start_is_not_a_tap);
  RUN_TEST(test_reset_ignores_the_finger_that_is_down);
  RUN_TEST(test_a_bad_step_is_harmless);
  return UNITY_END();
}
