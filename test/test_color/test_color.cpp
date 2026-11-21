#include <unity.h>

#include "fx/color.h"

void setUp() {}
void tearDown() {}

static void test_rgb565_packs_channels() {
  TEST_ASSERT_EQUAL_HEX16(0x0000, fx::rgb565(0, 0, 0));
  TEST_ASSERT_EQUAL_HEX16(0xFFFF, fx::rgb565(255, 255, 255));
  TEST_ASSERT_EQUAL_HEX16(0xF800, fx::rgb565(255, 0, 0));
  TEST_ASSERT_EQUAL_HEX16(0x07E0, fx::rgb565(0, 255, 0));
  TEST_ASSERT_EQUAL_HEX16(0x001F, fx::rgb565(0, 0, 255));
}

static void test_hsv_primaries() {
  TEST_ASSERT_EQUAL_HEX16(0xF800, fx::hsv565(0.0f, 1.0f, 1.0f));
  TEST_ASSERT_EQUAL_HEX16(0x07E0, fx::hsv565(1.0f / 3.0f, 1.0f, 1.0f));
  TEST_ASSERT_EQUAL_HEX16(0x001F, fx::hsv565(2.0f / 3.0f, 1.0f, 1.0f));
}

static void test_hsv_hue_wraps() {
  TEST_ASSERT_EQUAL_HEX16(fx::hsv565(0.25f, 1.0f, 1.0f), fx::hsv565(1.25f, 1.0f, 1.0f));
  TEST_ASSERT_EQUAL_HEX16(fx::hsv565(0.75f, 1.0f, 1.0f), fx::hsv565(-0.25f, 1.0f, 1.0f));
}

static void test_hsv_zero_saturation_is_grey() {
  TEST_ASSERT_EQUAL_HEX16(0xFFFF, fx::hsv565(0.4f, 0.0f, 1.0f));
  TEST_ASSERT_EQUAL_HEX16(0x0000, fx::hsv565(0.4f, 0.0f, 0.0f));
}

static void test_hsv_clamps_out_of_range() {
  TEST_ASSERT_EQUAL_HEX16(fx::hsv565(0.0f, 1.0f, 1.0f), fx::hsv565(0.0f, 4.0f, 9.0f));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_rgb565_packs_channels);
  RUN_TEST(test_hsv_primaries);
  RUN_TEST(test_hsv_hue_wraps);
  RUN_TEST(test_hsv_zero_saturation_is_grey);
  RUN_TEST(test_hsv_clamps_out_of_range);
  return UNITY_END();
}
