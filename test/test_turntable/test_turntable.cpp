#include <unity.h>

#include <cmath>

#include "fx/turntable.h"

namespace {

constexpr float kDt = 1.0f / 60.0f;
constexpr float kTwoPi = 6.28318530718f;

fx::TurntableConfig config() {
  fx::TurntableConfig c;
  c.motorSpeed = 1.0f;
  c.spinUpTime = 0.35f;
  c.spinDownTime = 1.5f;
  c.gripTime = 0.25f;
  c.gripDecel = 0.6f;
  c.maxSpeed = 8.0f;
  c.fingerWindow = 0.08f;
  return c;
}

int framesFor(float seconds) { return static_cast<int>(std::lround(seconds / kDt)); }

// Lets it run with no finger down.
void coast(fx::Turntable& t, float seconds) {
  for (int i = 0; i < framesFor(seconds); ++i) t.update(kDt, false, 0.0f);
}

// Rests a finger on it without moving.
void hold(fx::Turntable& t, float seconds) {
  for (int i = 0; i < framesFor(seconds); ++i) t.update(kDt, true, 0.0f);
}

// Puts a finger down, moves it at `speed` for `seconds`, then lifts it.
void flick(fx::Turntable& t, float speed, float seconds) {
  float at = 0.0f;
  t.update(kDt, true, at);
  for (int i = 0; i < framesFor(seconds); ++i) {
    at += speed * kDt;
    t.update(kDt, true, at);
  }
  t.update(kDt, false, 0.0f);
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_starts_at_motor_speed() {
  fx::Turntable t(config());
  TEST_ASSERT_EQUAL_FLOAT(1.0f, t.speed());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, t.angle());
  TEST_ASSERT_FALSE(t.touched());
}

static void test_motor_keeps_steady_speed() {
  fx::Turntable t(config());
  coast(t, 3.0f);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, 1.0f, t.speed());
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 3.0f, t.angle());
}

static void test_hold_drags_to_a_stop() {
  fx::Turntable t(config());

  t.update(kDt, true, 0.0f);
  TEST_ASSERT_TRUE(t.touched());
  // It slows down, rather than stopping dead.
  TEST_ASSERT_TRUE(t.speed() > 0.85f);
  TEST_ASSERT_TRUE(t.speed() < 1.0f);

  float previous = t.speed();
  int stoppedAt = -1;
  for (int frame = 1; frame < framesFor(2.0f); ++frame) {
    t.update(kDt, true, 0.0f);
    TEST_ASSERT_TRUE(t.speed() <= previous);
    TEST_ASSERT_TRUE(t.speed() >= 0.0f);
    if (t.speed() == 0.0f && stoppedAt < 0) stoppedAt = frame;
    previous = t.speed();
  }
  const float stopTime = (stoppedAt + 1) * kDt;
  TEST_ASSERT_TRUE(stoppedAt > 0);
  TEST_ASSERT_TRUE(stopTime > 0.2f);
  TEST_ASSERT_TRUE(stopTime < 0.8f);

  // Held there for as long as the finger stays.
  TEST_ASSERT_EQUAL_FLOAT(0.0f, t.speed());
}

static void test_hold_stops_a_boosted_spin() {
  fx::Turntable t(config());
  flick(t, 6.0f, 0.05f);
  hold(t, 1.5f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, t.speed());
}

static void test_release_after_stop_spins_back_up() {
  fx::Turntable t(config());
  hold(t, 1.0f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, t.speed());

  t.update(kDt, false, 0.0f);
  TEST_ASSERT_FALSE(t.touched());
  TEST_ASSERT_TRUE(t.speed() > 0.0f);
  TEST_ASSERT_TRUE(t.speed() < 0.1f);

  float previous = t.speed();
  for (int frame = 0; frame < framesFor(1.5f); ++frame) {
    t.update(kDt, false, 0.0f);
    TEST_ASSERT_TRUE(t.speed() >= previous);
    TEST_ASSERT_TRUE(t.speed() <= 1.0f);
    previous = t.speed();
  }
  TEST_ASSERT_FLOAT_WITHIN(0.02f, 1.0f, t.speed());
}

static void test_flick_forward_boosts_then_fades() {
  fx::Turntable t(config());
  flick(t, 6.0f, 0.05f);
  TEST_ASSERT_TRUE(t.speed() > 5.5f);
  TEST_ASSERT_TRUE(t.speed() <= 6.0f);

  // The boost lingers...
  coast(t, 1.0f);
  TEST_ASSERT_TRUE(t.speed() > 2.0f);

  // ...and fades back to the motor speed.
  coast(t, 9.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.02f, 1.0f, t.speed());
}

static void test_flick_is_capped() {
  fx::Turntable t(config());
  flick(t, 50.0f, 0.05f);
  TEST_ASSERT_TRUE(t.speed() <= 8.0f);
  TEST_ASSERT_TRUE(t.speed() > 7.5f);
}

static void test_flick_backward_spins_it_backward() {
  fx::Turntable t(config());
  flick(t, -4.0f, 0.05f);
  TEST_ASSERT_TRUE(t.speed() < -3.5f);

  coast(t, 3.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.02f, 1.0f, t.speed());
}

static void test_moving_finger_carries_it_along() {
  fx::Turntable forward(config());
  float at = 0.0f;
  forward.update(kDt, true, at);
  for (int i = 0; i < framesFor(1.5f); ++i) {
    at += 2.5f * kDt;
    forward.update(kDt, true, at);
  }
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 2.5f, forward.fingerSpeed());
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 2.5f, forward.speed());

  fx::Turntable backward(config());
  at = 0.0f;
  backward.update(kDt, true, at);
  for (int i = 0; i < framesFor(1.5f); ++i) {
    at -= 1.0f * kDt;
    backward.update(kDt, true, at);
  }
  TEST_ASSERT_FLOAT_WITHIN(0.05f, -1.0f, backward.speed());
}

static void test_finger_that_stops_before_lifting_does_not_flick() {
  fx::Turntable t(config());
  float at = 0.0f;
  t.update(kDt, true, at);
  for (int i = 0; i < framesFor(0.1f); ++i) {
    at += 6.0f * kDt;
    t.update(kDt, true, at);
  }
  for (int i = 0; i < framesFor(0.15f); ++i) t.update(kDt, true, at);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, t.fingerSpeed());

  const float before = t.speed();
  t.update(kDt, false, 0.0f);
  TEST_ASSERT_TRUE(t.speed() <= before + 0.05f);
  TEST_ASSERT_TRUE(t.speed() < 3.0f);
}

static void test_finger_speed_spans_slow_frames() {
  // Frames further apart than the measuring window still give a speed.
  fx::Turntable t(config());
  t.update(0.1f, true, 0.0f);
  t.update(0.1f, true, 0.3f);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 3.0f, t.fingerSpeed());
}

static void test_stalled_frame_is_shortened() {
  fx::Turntable t(config());
  t.update(5.0f, false, 0.0f);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.1f, t.angle());
}

static void test_bad_steps_are_ignored() {
  fx::Turntable t(config());
  t.update(0.0f, true, 1.0f);
  t.update(-1.0f, true, 1.0f);
  t.update(NAN, true, 1.0f);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, t.speed());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, t.angle());
  TEST_ASSERT_FALSE(t.touched());
}

static void test_big_steps_do_not_overshoot() {
  fx::Turntable t(config());
  for (int i = 0; i < 20; ++i) {
    t.update(0.1f, true, 0.0f);
    TEST_ASSERT_TRUE(t.speed() >= 0.0f);
  }
  TEST_ASSERT_EQUAL_FLOAT(0.0f, t.speed());

  for (int i = 0; i < 40; ++i) {
    t.update(0.1f, false, 0.0f);
    TEST_ASSERT_TRUE(t.speed() <= 1.0f);
  }
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 1.0f, t.speed());
}

static void test_angle_stays_in_range() {
  fx::Turntable t(config());
  flick(t, -8.0f, 0.05f);
  for (int i = 0; i < framesFor(30.0f); ++i) {
    t.update(kDt, false, 0.0f);
    TEST_ASSERT_TRUE(t.angle() >= 0.0f);
    TEST_ASSERT_TRUE(t.angle() < kTwoPi);
  }
}

static void test_reset_returns_to_rest() {
  fx::Turntable t(config());
  flick(t, 6.0f, 0.05f);
  t.update(kDt, true, 0.0f);
  t.update(kDt, true, 0.5f);
  t.reset();
  TEST_ASSERT_EQUAL_FLOAT(1.0f, t.speed());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, t.angle());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, t.fingerSpeed());
  TEST_ASSERT_FALSE(t.touched());

  // A touch after reset starts afresh: no speed carried from the old finger.
  t.update(kDt, true, 3.0f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, t.fingerSpeed());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_starts_at_motor_speed);
  RUN_TEST(test_motor_keeps_steady_speed);
  RUN_TEST(test_hold_drags_to_a_stop);
  RUN_TEST(test_hold_stops_a_boosted_spin);
  RUN_TEST(test_release_after_stop_spins_back_up);
  RUN_TEST(test_flick_forward_boosts_then_fades);
  RUN_TEST(test_flick_is_capped);
  RUN_TEST(test_flick_backward_spins_it_backward);
  RUN_TEST(test_moving_finger_carries_it_along);
  RUN_TEST(test_finger_that_stops_before_lifting_does_not_flick);
  RUN_TEST(test_finger_speed_spans_slow_frames);
  RUN_TEST(test_stalled_frame_is_shortened);
  RUN_TEST(test_bad_steps_are_ignored);
  RUN_TEST(test_big_steps_do_not_overshoot);
  RUN_TEST(test_angle_stays_in_range);
  RUN_TEST(test_reset_returns_to_rest);
  return UNITY_END();
}
