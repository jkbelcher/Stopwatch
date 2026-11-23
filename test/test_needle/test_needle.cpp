#include <unity.h>

#include <cmath>

#include "fx/needle.h"

namespace {

constexpr float kDt = 1.0f / 60.0f;

fx::NeedleConfig needleConfig() {
  fx::NeedleConfig c;
  c.min = 0.0f;
  c.max = 100.0f;
  c.frequency = 5.0f;
  c.damping = 0.7f;
  c.bounce = 0.3f;
  return c;
}

int framesFor(float seconds) { return static_cast<int>(std::lround(seconds / kDt)); }

// Runs the needle toward `target` and returns the furthest it got.
float run(fx::Needle& needle, float seconds, float target, float dt = kDt) {
  float highest = needle.position();
  const int frames = static_cast<int>(std::lround(seconds / dt));
  for (int i = 0; i < frames; ++i) {
    needle.update(dt, target);
    if (needle.position() > highest) highest = needle.position();
  }
  return highest;
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_rests_against_the_low_stop() {
  fx::Needle needle(needleConfig());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, needle.position());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, needle.speed());

  run(needle, 1.0f, 0.0f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, needle.position());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, needle.speed());
}

static void test_takes_time_to_reach_a_reading() {
  fx::Needle needle(needleConfig());
  needle.update(kDt, 50.0f);
  TEST_ASSERT_TRUE(needle.position() > 0.0f);
  TEST_ASSERT_TRUE(needle.position() < 10.0f);  // it has weight: no jump
  TEST_ASSERT_TRUE(needle.speed() > 0.0f);
}

static void test_settles_on_the_reading() {
  fx::Needle needle(needleConfig());
  run(needle, 2.0f, 50.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 50.0f, needle.position());
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 0.0f, needle.speed());
}

static void test_swings_a_little_past_and_comes_back() {
  fx::Needle needle(needleConfig());
  const float highest = run(needle, 2.0f, 50.0f);
  // Damping of 0.7 overshoots a jump by 4.6% of its size.
  TEST_ASSERT_FLOAT_WITHIN(0.4f, 52.3f, highest);
  TEST_ASSERT_TRUE(needle.position() < highest);
}

static void test_heavier_damping_swings_less() {
  fx::NeedleConfig c = needleConfig();
  c.damping = 1.0f;
  fx::Needle needle(c);
  const float highest = run(needle, 3.0f, 50.0f);
  TEST_ASSERT_TRUE(highest <= 50.01f);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 50.0f, needle.position());
}

static void test_reaches_its_peak_when_the_frequency_says() {
  // The first peak comes half a damped swing after the jump: 0.14 s here.
  fx::Needle needle(needleConfig());
  run(needle, 0.10f, 50.0f);
  TEST_ASSERT_TRUE(needle.position() < 50.0f);
  TEST_ASSERT_TRUE(needle.speed() > 0.0f);
  run(needle, 0.07f, 50.0f);
  TEST_ASSERT_TRUE(needle.position() > 50.0f);
  TEST_ASSERT_TRUE(needle.speed() < 0.0f);
}

static void test_falls_back_when_the_reading_drops() {
  fx::Needle needle(needleConfig());
  run(needle, 2.0f, 80.0f);
  run(needle, 2.0f, 20.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 20.0f, needle.position());
}

static void test_a_reading_off_the_scale_holds_it_at_a_stop() {
  fx::Needle needle(needleConfig());
  run(needle, 2.0f, 500.0f);
  TEST_ASSERT_EQUAL_FLOAT(100.0f, needle.position());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, needle.speed());

  run(needle, 2.0f, -500.0f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, needle.position());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, needle.speed());
}

static void test_never_leaves_the_scale() {
  fx::Needle needle(needleConfig());
  for (int i = 0; i < framesFor(4.0f); ++i) {
    // Thrown from one end to the other, twice a second.
    needle.update(kDt, (i / 15) % 2 == 0 ? 100.0f : 0.0f);
    TEST_ASSERT_TRUE(needle.position() >= 0.0f);
    TEST_ASSERT_TRUE(needle.position() <= 100.0f);
  }
}

static void test_bounces_off_a_stop() {
  // Loosely damped, so a jump to near the top swings it hard into the stop.
  fx::NeedleConfig c = needleConfig();
  c.damping = 0.3f;
  fx::Needle bouncy(c);
  c.bounce = 0.0f;
  fx::Needle dead(c);

  // In steps short enough to catch the moment it touches.
  constexpr float kShortDt = 0.002f;
  bool hit = false;
  for (int i = 0; i < 500 && !hit; ++i) {
    bouncy.update(kShortDt, 90.0f);
    dead.update(kShortDt, 90.0f);
    hit = dead.position() >= 100.0f;
  }
  TEST_ASSERT_TRUE(hit);
  // One stops dead against the stop; the other is thrown back off it.
  TEST_ASSERT_EQUAL_FLOAT(100.0f, bouncy.position());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, dead.speed());
  TEST_ASSERT_TRUE(bouncy.speed() < -100.0f);

  run(bouncy, 3.0f, 90.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 90.0f, bouncy.position());
}

static void test_does_not_depend_on_the_frame_rate() {
  fx::Needle fast(needleConfig());
  fx::Needle slow(needleConfig());
  run(fast, 0.1f, 50.0f, 1.0f / 100.0f);
  run(slow, 0.1f, 50.0f, 1.0f / 20.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, fast.position(), slow.position());
}

static void test_survives_a_long_or_bad_step() {
  fx::Needle needle(needleConfig());
  needle.update(30.0f, 50.0f);  // a hitch: treated as a tenth of a second
  TEST_ASSERT_TRUE(needle.position() > 0.0f);
  TEST_ASSERT_TRUE(needle.position() < 60.0f);

  const float before = needle.position();
  needle.update(0.0f, 90.0f);
  needle.update(-1.0f, 90.0f);
  needle.update(NAN, 90.0f);
  TEST_ASSERT_EQUAL_FLOAT(before, needle.position());

  run(needle, 2.0f, NAN);  // no reading at all: back to rest
  TEST_ASSERT_EQUAL_FLOAT(0.0f, needle.position());
}

static void test_reset_puts_it_back_at_rest() {
  fx::Needle needle(needleConfig());
  run(needle, 0.1f, 80.0f);
  needle.reset();
  TEST_ASSERT_EQUAL_FLOAT(0.0f, needle.position());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, needle.speed());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_rests_against_the_low_stop);
  RUN_TEST(test_takes_time_to_reach_a_reading);
  RUN_TEST(test_settles_on_the_reading);
  RUN_TEST(test_swings_a_little_past_and_comes_back);
  RUN_TEST(test_heavier_damping_swings_less);
  RUN_TEST(test_reaches_its_peak_when_the_frequency_says);
  RUN_TEST(test_falls_back_when_the_reading_drops);
  RUN_TEST(test_a_reading_off_the_scale_holds_it_at_a_stop);
  RUN_TEST(test_never_leaves_the_scale);
  RUN_TEST(test_bounces_off_a_stop);
  RUN_TEST(test_does_not_depend_on_the_frame_rate);
  RUN_TEST(test_survives_a_long_or_bad_step);
  RUN_TEST(test_reset_puts_it_back_at_rest);
  return UNITY_END();
}
