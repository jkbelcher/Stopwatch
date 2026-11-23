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

static void test_rgb565_packs_an_rgb() {
  TEST_ASSERT_EQUAL_HEX16(fx::rgb565(12, 200, 99), fx::rgb565(fx::Rgb{12, 200, 99}));
}

static void test_mix_runs_from_one_colour_to_the_other() {
  const fx::Rgb a = {0, 100, 250};
  const fx::Rgb b = {200, 50, 250};

  const fx::Rgb start = fx::mix(a, b, 0.0f);
  TEST_ASSERT_EQUAL_UINT8(0, start.r);
  TEST_ASSERT_EQUAL_UINT8(100, start.g);
  TEST_ASSERT_EQUAL_UINT8(250, start.b);

  const fx::Rgb half = fx::mix(a, b, 0.5f);
  TEST_ASSERT_EQUAL_UINT8(100, half.r);
  TEST_ASSERT_EQUAL_UINT8(75, half.g);
  TEST_ASSERT_EQUAL_UINT8(250, half.b);

  const fx::Rgb end = fx::mix(a, b, 1.0f);
  TEST_ASSERT_EQUAL_UINT8(200, end.r);
  TEST_ASSERT_EQUAL_UINT8(50, end.g);
  TEST_ASSERT_EQUAL_UINT8(250, end.b);
}

static void test_mix_clamps_out_of_range() {
  const fx::Rgb a = {10, 20, 30};
  const fx::Rgb b = {200, 210, 220};
  TEST_ASSERT_EQUAL_UINT8(10, fx::mix(a, b, -3.0f).r);
  TEST_ASSERT_EQUAL_UINT8(220, fx::mix(a, b, 7.0f).b);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_rgb565_packs_channels);
  RUN_TEST(test_rgb565_packs_an_rgb);
  RUN_TEST(test_mix_runs_from_one_colour_to_the_other);
  RUN_TEST(test_mix_clamps_out_of_range);
  RUN_TEST(test_hsv_primaries);
  RUN_TEST(test_hsv_hue_wraps);
  RUN_TEST(test_hsv_zero_saturation_is_grey);
  RUN_TEST(test_hsv_clamps_out_of_range);
  return UNITY_END();
}
