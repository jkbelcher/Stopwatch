#include <unity.h>

#include <cmath>

#include "fx/shake.h"

namespace {

constexpr float kDt = 1.0f / 60.0f;
constexpr float kPi = 3.14159265f;

const fx::Vec3 kUpright = {0.0f, 1.0f, 0.0f};

// The pull while the watch, held upright, is shaken from side to side
// `size` g each way, `hz` times a second, `t` seconds into the shake.
fx::Vec3 shaken(float size, float t, float hz = 5.0f) {
  return {size * std::sin(2.0f * kPi * hz * t), 1.0f, 0.0f};
}

// Held upright, then a quarter turn clockwise in `seconds`, starting and
// stopping gently as a hand does. Returns the highest shake read.
float worstOverQuarterTurn(float seconds, float dt) {
  fx::ShakeMeter meter;
  float worst = 0.0f;
  for (float t = 0.0f; t < seconds + 1.0f; t += dt) {
    const float along = t < seconds ? t / seconds : 1.0f;
    const float angle = (0.5f - 0.5f * std::cos(kPi * along)) * (kPi / 2.0f);
    const float shake = meter.update(dt, {std::sin(angle), std::cos(angle), 0.0f});
    if (shake > worst) worst = shake;
  }
  return worst;
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_held_still_there_is_no_shake() {
  fx::ShakeMeter meter;
  for (int i = 0; i < 120; ++i) meter.update(kDt, kUpright);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, meter.shake());
}

static void test_the_first_pull_is_taken_as_still() {
  // However the watch happens to be held when the meter starts.
  fx::ShakeMeter meter;
  TEST_ASSERT_EQUAL_FLOAT(0.0f, meter.update(kDt, {1.0f, 0.0f, 0.0f}));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, meter.update(kDt, {1.0f, 0.0f, 0.0f}));
  TEST_ASSERT_EQUAL_FLOAT(1.0f, meter.steady().x);
}

static void test_turning_the_watch_is_not_much_of_a_shake() {
  TEST_ASSERT_TRUE(worstOverQuarterTurn(1.0f, kDt) < 0.4f);
  TEST_ASSERT_TRUE(worstOverQuarterTurn(0.5f, kDt) < 0.6f);
  // Even a brisk turn reads well under a hard shake.
  TEST_ASSERT_TRUE(worstOverQuarterTurn(0.25f, kDt) < 1.0f);
}

static void test_a_hard_shake_reads_high_throughout() {
  fx::ShakeMeter meter;
  meter.update(kDt, kUpright);
  float lowest = 100.0f;
  float highest = 0.0f;
  for (float t = 0.0f; t < 1.0f; t += kDt) {
    const float shake = meter.update(kDt, shaken(2.5f, t));
    // After the first throw it does not drop away each time the shake turns.
    if (t > 0.2f && shake < lowest) lowest = shake;
    if (shake > highest) highest = shake;
  }
  TEST_ASSERT_TRUE(lowest > 1.5f);
  TEST_ASSERT_TRUE(highest < 3.0f);
}

static void test_a_harder_shake_reads_higher() {
  float reading[3];
  const float sizes[3] = {0.5f, 1.5f, 2.5f};
  for (int i = 0; i < 3; ++i) {
    fx::ShakeMeter meter;
    meter.update(kDt, kUpright);
    for (float t = 0.0f; t < 1.0f; t += kDt) reading[i] = meter.update(kDt, shaken(sizes[i], t));
  }
  TEST_ASSERT_TRUE(reading[0] < reading[1]);
  TEST_ASSERT_TRUE(reading[1] < reading[2]);
}

static void test_the_shake_dies_away_once_the_watch_is_still() {
  fx::ShakeMeter meter;
  meter.update(kDt, kUpright);
  for (float t = 0.0f; t < 1.0f; t += kDt) meter.update(kDt, shaken(2.5f, t));
  for (float t = 0.0f; t < 0.5f; t += kDt) meter.update(kDt, kUpright);
  TEST_ASSERT_TRUE(meter.shake() < 0.2f);
  for (float t = 0.0f; t < 1.0f; t += kDt) meter.update(kDt, kUpright);
  TEST_ASSERT_TRUE(meter.shake() < 0.01f);
}

static void test_the_steady_pull_leaves_most_of_the_shake_out() {
  fx::ShakeMeter meter;
  meter.update(kDt, kUpright);
  float widest = 0.0f;
  for (float t = 0.0f; t < 1.0f; t += kDt) {
    meter.update(kDt, shaken(2.5f, t));
    if (std::fabs(meter.steady().x) > widest) widest = std::fabs(meter.steady().x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, meter.steady().y);
  }
  TEST_ASSERT_TRUE(widest < 0.4f * 2.5f);  // well under half as far
}

static void test_shaking_toward_the_face_counts_too() {
  fx::ShakeMeter meter;
  meter.update(kDt, kUpright);
  for (float t = 0.0f; t < 1.0f; t += kDt) {
    meter.update(kDt, {0.0f, 1.0f, 2.5f * std::sin(2.0f * kPi * 5.0f * t)});
  }
  TEST_ASSERT_TRUE(meter.shake() > 1.5f);
}

static void test_a_slow_screen_reads_about_the_same() {
  float reading[2];
  const float dts[2] = {1.0f / 60.0f, 1.0f / 25.0f};
  for (int i = 0; i < 2; ++i) {
    fx::ShakeMeter meter;
    meter.update(dts[i], kUpright);
    float sum = 0.0f;
    int frames = 0;
    for (float t = 0.0f; t < 1.0f; t += dts[i]) {
      const float shake = meter.update(dts[i], shaken(2.0f, t, 4.0f));
      if (t > 0.3f) {
        sum += shake;
        ++frames;
      }
    }
    reading[i] = sum / static_cast<float>(frames);
  }
  TEST_ASSERT_FLOAT_WITHIN(0.25f, reading[0], reading[1]);
  TEST_ASSERT_TRUE(worstOverQuarterTurn(0.5f, 1.0f / 25.0f) < 0.7f);
}

static void test_bad_readings_and_steps_are_ignored() {
  fx::ShakeMeter meter;
  meter.update(kDt, kUpright);
  meter.update(kDt, {std::nanf(""), 1.0f, 0.0f});
  meter.update(kDt, {0.0f, INFINITY, 0.0f});
  meter.update(0.0f, {3.0f, 1.0f, 0.0f});
  meter.update(-1.0f, {3.0f, 1.0f, 0.0f});
  meter.update(std::nanf(""), {3.0f, 1.0f, 0.0f});
  TEST_ASSERT_EQUAL_FLOAT(0.0f, meter.shake());
  TEST_ASSERT_EQUAL_FLOAT(1.0f, meter.steady().y);
}

static void test_reset_forgets_the_shake() {
  fx::ShakeMeter meter;
  meter.update(kDt, kUpright);
  for (float t = 0.0f; t < 1.0f; t += kDt) meter.update(kDt, shaken(2.5f, t));
  meter.reset();
  TEST_ASSERT_EQUAL_FLOAT(0.0f, meter.shake());
  // And the next pull is still, wherever it points.
  TEST_ASSERT_EQUAL_FLOAT(0.0f, meter.update(kDt, {-1.0f, 0.0f, 0.0f}));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_held_still_there_is_no_shake);
  RUN_TEST(test_the_first_pull_is_taken_as_still);
  RUN_TEST(test_turning_the_watch_is_not_much_of_a_shake);
  RUN_TEST(test_a_hard_shake_reads_high_throughout);
  RUN_TEST(test_a_harder_shake_reads_higher);
  RUN_TEST(test_the_shake_dies_away_once_the_watch_is_still);
  RUN_TEST(test_the_steady_pull_leaves_most_of_the_shake_out);
  RUN_TEST(test_shaking_toward_the_face_counts_too);
  RUN_TEST(test_a_slow_screen_reads_about_the_same);
  RUN_TEST(test_bad_readings_and_steps_are_ignored);
  RUN_TEST(test_reset_forgets_the_shake);
  return UNITY_END();
}
