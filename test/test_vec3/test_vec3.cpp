#include <unity.h>

#include "fx/vec3.h"

namespace {

constexpr float kHalfPi = 1.57079632679f;

void assertVec(fx::Vec3 expected, fx::Vec3 actual) {
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, expected.x, actual.x);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, expected.y, actual.y);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, expected.z, actual.z);
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_dot_and_length() {
  TEST_ASSERT_EQUAL_FLOAT(32.0f, fx::dot({1, 2, 3}, {4, 5, 6}));
  TEST_ASSERT_EQUAL_FLOAT(13.0f, fx::length({3, 4, 12}));
}

static void test_normalize() {
  assertVec({0.6f, 0.8f, 0.0f}, fx::normalize({3, 4, 0}));
  assertVec({0.0f, 0.0f, 0.0f}, fx::normalize({0, 0, 0}));
}

static void test_reflect() {
  assertVec({1, 1, 0}, fx::reflect({1, -1, 0}, {0, 1, 0}));
  // Looking straight at a mirror shows what is behind you.
  assertVec({0, 0, 1}, fx::reflect({0, 0, -1}, {0, 0, 1}));
}

static void test_rotation_directions() {
  assertVec({1, 0, 0}, fx::rotationY(kHalfPi) * fx::Vec3{0, 0, 1});
  assertVec({0, 0, 1}, fx::rotationX(kHalfPi) * fx::Vec3{0, 1, 0});
}

static void test_product_applies_right_matrix_first() {
  const fx::Vec3 front = {0, 0, 1};
  // Y first takes +z to +x, which X leaves alone.
  assertVec({1, 0, 0}, (fx::rotationX(kHalfPi) * fx::rotationY(kHalfPi)) * front);
  // X first takes +z to -y, which Y leaves alone.
  assertVec({0, -1, 0}, (fx::rotationY(kHalfPi) * fx::rotationX(kHalfPi)) * front);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_dot_and_length);
  RUN_TEST(test_normalize);
  RUN_TEST(test_reflect);
  RUN_TEST(test_rotation_directions);
  RUN_TEST(test_product_applies_right_matrix_first);
  return UNITY_END();
}
