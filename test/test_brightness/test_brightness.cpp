#include <unity.h>

#include "fx/brightness.h"

void setUp() {}
void tearDown() {}

static void test_the_dimmest_setting_is_not_off() {
  TEST_ASSERT_GREATER_THAN_INT(0, fx::panelBrightness(0));
}

static void test_the_brightest_setting_is_the_panels_maximum() {
  TEST_ASSERT_EQUAL_INT(255, fx::panelBrightness(100));
}

static void test_brighter_settings_are_never_dimmer() {
  for (int percent = 1; percent <= 100; ++percent) {
    TEST_ASSERT_GREATER_OR_EQUAL_INT(fx::panelBrightness(percent - 1),
                                     fx::panelBrightness(percent));
  }
}

static void test_the_dim_end_has_the_finer_steps() {
  const int low = fx::panelBrightness(10) - fx::panelBrightness(0);
  const int high = fx::panelBrightness(100) - fx::panelBrightness(90);
  TEST_ASSERT_LESS_THAN_INT(high, low);
}

static void test_the_default_is_close_to_the_display_librarys_own() {
  TEST_ASSERT_INT_WITHIN(8, 127, fx::panelBrightness(fx::kDefaultBrightnessPercent));
}

static void test_out_of_range_settings_are_clamped() {
  TEST_ASSERT_EQUAL_INT(0, fx::clampBrightness(-40));
  TEST_ASSERT_EQUAL_INT(100, fx::clampBrightness(4000));
  TEST_ASSERT_EQUAL_INT(55, fx::clampBrightness(55));
  TEST_ASSERT_EQUAL_INT(fx::panelBrightness(0), fx::panelBrightness(-40));
  TEST_ASSERT_EQUAL_INT(fx::panelBrightness(100), fx::panelBrightness(4000));
}

static void test_a_step_moves_by_ten() {
  TEST_ASSERT_EQUAL_INT(80, fx::stepBrightness(70, +1));
  TEST_ASSERT_EQUAL_INT(60, fx::stepBrightness(70, -1));
  TEST_ASSERT_EQUAL_INT(70, fx::stepBrightness(70, 0));
}

static void test_a_step_from_between_lands_on_the_next_ten() {
  TEST_ASSERT_EQUAL_INT(80, fx::stepBrightness(73, +1));
  TEST_ASSERT_EQUAL_INT(70, fx::stepBrightness(73, -1));
}

static void test_steps_stop_at_the_ends() {
  TEST_ASSERT_EQUAL_INT(100, fx::stepBrightness(100, +1));
  TEST_ASSERT_EQUAL_INT(100, fx::stepBrightness(95, +1));
  TEST_ASSERT_EQUAL_INT(0, fx::stepBrightness(0, -1));
  TEST_ASSERT_EQUAL_INT(0, fx::stepBrightness(4, -1));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_dimmest_setting_is_not_off);
  RUN_TEST(test_the_brightest_setting_is_the_panels_maximum);
  RUN_TEST(test_brighter_settings_are_never_dimmer);
  RUN_TEST(test_the_dim_end_has_the_finer_steps);
  RUN_TEST(test_the_default_is_close_to_the_display_librarys_own);
  RUN_TEST(test_out_of_range_settings_are_clamped);
  RUN_TEST(test_a_step_moves_by_ten);
  RUN_TEST(test_a_step_from_between_lands_on_the_next_ten);
  RUN_TEST(test_steps_stop_at_the_ends);
  return UNITY_END();
}
