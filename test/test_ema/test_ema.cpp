#include <unity.h>

#include <cmath>

#include "fx/ema.h"

namespace {

fx::EmaConfig config(float riseTime, float fallTime) {
  fx::EmaConfig c;
  c.riseTime = riseTime;
  c.fallTime = fallTime;
  return c;
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_starts_at_zero_and_resets_to_any_value() {
  fx::Ema ema;
  TEST_ASSERT_EQUAL_FLOAT(0.0f, ema.value());

  ema.reset(0.4f);
  TEST_ASSERT_EQUAL_FLOAT(0.4f, ema.value());

  ema.update(0.1f, 1.0f);
  ema.reset();
  TEST_ASSERT_EQUAL_FLOAT(0.0f, ema.value());
}

static void test_covers_63_percent_of_a_jump_in_one_time_constant() {
  fx::Ema ema(config(0.2f, 0.2f));
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.63212f, ema.update(0.2f, 1.0f));

  ema.update(0.4f, 1.0f);  // three time constants in all
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.95021f, ema.value());
}

static void test_the_curve_does_not_depend_on_the_frame_rate() {
  const fx::EmaConfig c = config(0.1f, 0.1f);
  fx::Ema oneStep(c);
  fx::Ema manySteps(c);
  fx::Ema unevenSteps(c);

  oneStep.update(0.25f, 1.0f);
  for (int i = 0; i < 25; ++i) manySteps.update(0.01f, 1.0f);
  const float uneven[] = {0.003f, 0.05f, 0.1f, 0.097f};  // also 0.25 s in all
  for (float dt : uneven) unevenSteps.update(dt, 1.0f);

  const float expected = 1.0f - std::exp(-2.5f);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, expected, oneStep.value());
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, expected, manySteps.value());
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, expected, unevenSteps.value());
}

static void test_rises_and_falls_at_their_own_speeds() {
  fx::Ema ema(config(0.05f, 0.5f));
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.63212f, ema.update(0.05f, 1.0f));

  // Falling straight after rising uses the fall time: a tenth of it.
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.63212f * std::exp(-0.1f), ema.update(0.05f, 0.0f));

  ema.reset(1.0f);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.36788f, ema.update(0.5f, 0.0f));
}

static void test_never_passes_the_input() {
  fx::Ema ema(config(0.1f, 0.1f));
  for (int i = 0; i < 600; ++i) {
    ema.update(1.0f / 60.0f, 1.0f);
    TEST_ASSERT_TRUE(ema.value() <= 1.0f);
  }

  ema.reset(0.0f);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, ema.update(100.0f, 1.0f));  // a very long step
  TEST_ASSERT_EQUAL_FLOAT(0.25f, ema.update(100.0f, 0.25f));
}

static void test_bad_steps_and_inputs_change_nothing() {
  fx::Ema ema(config(0.1f, 0.1f));
  ema.reset(0.5f);

  TEST_ASSERT_EQUAL_FLOAT(0.5f, ema.update(0.0f, 1.0f));
  TEST_ASSERT_EQUAL_FLOAT(0.5f, ema.update(-0.1f, 1.0f));
  TEST_ASSERT_EQUAL_FLOAT(0.5f, ema.update(NAN, 1.0f));
  TEST_ASSERT_EQUAL_FLOAT(0.5f, ema.update(0.1f, NAN));
  TEST_ASSERT_EQUAL_FLOAT(0.5f, ema.update(0.1f, INFINITY));
  TEST_ASSERT_EQUAL_FLOAT(0.5f, ema.update(0.1f, -INFINITY));
}

static void test_no_time_constant_follows_at_once() {
  fx::Ema ema(config(0.0f, -1.0f));
  TEST_ASSERT_EQUAL_FLOAT(0.7f, ema.update(0.01f, 0.7f));
  TEST_ASSERT_EQUAL_FLOAT(-0.2f, ema.update(0.01f, -0.2f));
}

// A beat at 120 a minute, as a slow frame rate sees it: the input slams
// between nothing and full on, and the average turns that into a pulse that
// moves a modest step each frame yet still swings over most of its range.
static void test_smooths_a_beat_into_a_pulse() {
  constexpr float kDt = 1.0f / 30.0f;
  constexpr int kOnFrames = 3;     // 0.1 s of sound
  constexpr int kBeatFrames = 15;  // 0.5 s from one beat to the next
  fx::Ema ema(config(0.08f, 0.3f));

  float last = 0.0f;
  float biggestStep = 0.0f;
  float lowest = 1.0f;
  float highest = 0.0f;
  for (int frame = 0; frame < 6 * kBeatFrames; ++frame) {
    const float input = frame % kBeatFrames < kOnFrames ? 1.0f : 0.0f;
    const float value = ema.update(kDt, input);
    if (frame >= 2 * kBeatFrames) {  // once it has settled into the beat
      biggestStep = std::fmax(biggestStep, std::fabs(value - last));
      lowest = std::fmin(lowest, value);
      highest = std::fmax(highest, value);
    }
    last = value;
  }

  TEST_ASSERT_TRUE(biggestStep < 0.3f);       // the input itself steps by 1
  TEST_ASSERT_TRUE(highest - lowest > 0.5f);  // but it is still a pulse
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_starts_at_zero_and_resets_to_any_value);
  RUN_TEST(test_covers_63_percent_of_a_jump_in_one_time_constant);
  RUN_TEST(test_the_curve_does_not_depend_on_the_frame_rate);
  RUN_TEST(test_rises_and_falls_at_their_own_speeds);
  RUN_TEST(test_never_passes_the_input);
  RUN_TEST(test_bad_steps_and_inputs_change_nothing);
  RUN_TEST(test_no_time_constant_follows_at_once);
  RUN_TEST(test_smooths_a_beat_into_a_pulse);
  return UNITY_END();
}
