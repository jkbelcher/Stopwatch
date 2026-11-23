#include <unity.h>

#include "fx/button.h"

namespace {

constexpr float kDt = 1.0f / 60.0f;

fx::ButtonConfig buttonConfig() {
  fx::ButtonConfig c;
  c.holdTime = 0.6f;
  return c;
}

struct Counts {
  int clicks = 0;
  int holds = 0;
};

// Runs for `frames` frames with the button down or not and counts what happens.
Counts run(fx::Button& button, int frames, bool down) {
  Counts counts;
  for (int i = 0; i < frames; ++i) {
    const fx::ButtonEvent event = button.update(kDt, down);
    if (event == fx::ButtonEvent::Click) ++counts.clicks;
    if (event == fx::ButtonEvent::Hold) ++counts.holds;
  }
  return counts;
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_nothing_happens_with_the_button_up() {
  fx::Button button(buttonConfig());
  const Counts counts = run(button, 120, false);
  TEST_ASSERT_EQUAL_INT(0, counts.clicks);
  TEST_ASSERT_EQUAL_INT(0, counts.holds);
}

static void test_a_short_press_clicks_when_let_go() {
  fx::Button button(buttonConfig());
  run(button, 5, false);

  const Counts pressed = run(button, 10, true);
  TEST_ASSERT_EQUAL_INT(0, pressed.clicks);
  TEST_ASSERT_EQUAL_INT(0, pressed.holds);

  TEST_ASSERT_TRUE(button.update(kDt, false) == fx::ButtonEvent::Click);
  TEST_ASSERT_EQUAL_INT(0, run(button, 60, false).clicks);
}

static void test_a_long_press_is_one_hold_while_still_down() {
  fx::Button button(buttonConfig());
  run(button, 5, false);

  // Not yet, half a second in.
  TEST_ASSERT_EQUAL_INT(0, run(button, 30, true).holds);
  // It arrives without letting go, and only once however long it lasts.
  const Counts held = run(button, 300, true);
  TEST_ASSERT_EQUAL_INT(1, held.holds);
  TEST_ASSERT_EQUAL_INT(0, held.clicks);
}

static void test_letting_go_after_a_hold_is_not_a_click() {
  fx::Button button(buttonConfig());
  run(button, 5, false);
  run(button, 60, true);

  const Counts after = run(button, 60, false);
  TEST_ASSERT_EQUAL_INT(0, after.clicks);
  TEST_ASSERT_EQUAL_INT(0, after.holds);
}

static void test_presses_keep_working_after_a_hold() {
  fx::Button button(buttonConfig());
  run(button, 5, false);
  run(button, 60, true);
  run(button, 5, false);

  run(button, 6, true);
  TEST_ASSERT_EQUAL_INT(1, run(button, 5, false).clicks);
  TEST_ASSERT_EQUAL_INT(1, run(button, 60, true).holds);
}

static void test_a_button_already_down_at_the_start_counts_for_nothing() {
  fx::Button button(buttonConfig());
  const Counts held = run(button, 120, true);
  TEST_ASSERT_EQUAL_INT(0, held.holds);
  TEST_ASSERT_EQUAL_INT(0, run(button, 5, false).clicks);

  // Once it has been let go, the next press counts.
  run(button, 6, true);
  TEST_ASSERT_EQUAL_INT(1, run(button, 5, false).clicks);
}

static void test_reset_ignores_the_press_in_progress() {
  fx::Button button(buttonConfig());
  run(button, 5, false);
  run(button, 10, true);

  button.reset();
  TEST_ASSERT_EQUAL_INT(0, run(button, 120, true).holds);
  TEST_ASSERT_EQUAL_INT(0, run(button, 5, false).clicks);
}

static void test_a_bad_step_is_harmless() {
  fx::Button button(buttonConfig());
  run(button, 5, false);
  button.update(kDt, true);
  // No time passes, so it never becomes a hold.
  for (int i = 0; i < 1000; ++i) {
    TEST_ASSERT_TRUE(button.update(-1.0f, true) == fx::ButtonEvent::None);
  }
  TEST_ASSERT_TRUE(button.update(0.0f, false) == fx::ButtonEvent::Click);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_nothing_happens_with_the_button_up);
  RUN_TEST(test_a_short_press_clicks_when_let_go);
  RUN_TEST(test_a_long_press_is_one_hold_while_still_down);
  RUN_TEST(test_letting_go_after_a_hold_is_not_a_click);
  RUN_TEST(test_presses_keep_working_after_a_hold);
  RUN_TEST(test_a_button_already_down_at_the_start_counts_for_nothing);
  RUN_TEST(test_reset_ignores_the_press_in_progress);
  RUN_TEST(test_a_bad_step_is_harmless);
  return UNITY_END();
}
