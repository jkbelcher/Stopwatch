#include <unity.h>

#include <cstddef>
#include <cstdint>

#include "fx/sample_ring.h"

void setUp() {}
void tearDown() {}

static void test_starts_empty() {
  fx::SampleRing<8> ring;
  int16_t out[4] = {7, 7, 7, 7};
  TEST_ASSERT_EQUAL_UINT(0, ring.size());
  const std::size_t got = ring.read(out, 4);
  TEST_ASSERT_EQUAL_UINT(0, got);
  TEST_ASSERT_EQUAL_INT16(7, out[0]);  // untouched
}

static void test_samples_come_out_in_the_order_they_went_in() {
  fx::SampleRing<8> ring;
  const int16_t in[5] = {10, -20, 30, -40, 50};
  const std::size_t written = ring.write(in, 5);
  TEST_ASSERT_EQUAL_UINT(5, written);
  TEST_ASSERT_EQUAL_UINT(5, ring.size());

  int16_t out[8] = {};
  const std::size_t got = ring.read(out, 8);
  TEST_ASSERT_EQUAL_UINT(5, got);
  TEST_ASSERT_EQUAL_INT16_ARRAY(in, out, 5);
  TEST_ASSERT_EQUAL_UINT(0, ring.size());
}

static void test_reading_part_leaves_the_rest() {
  fx::SampleRing<8> ring;
  const int16_t in[6] = {1, 2, 3, 4, 5, 6};
  ring.write(in, 6);

  int16_t out[6] = {};
  std::size_t got = ring.read(out, 2);
  TEST_ASSERT_EQUAL_UINT(2, got);
  TEST_ASSERT_EQUAL_INT16_ARRAY(in, out, 2);
  TEST_ASSERT_EQUAL_UINT(4, ring.size());
  got = ring.read(out, 6);
  TEST_ASSERT_EQUAL_UINT(4, got);
  TEST_ASSERT_EQUAL_INT16_ARRAY(in + 2, out, 4);
}

static void test_full_ring_drops_what_does_not_fit() {
  fx::SampleRing<8> ring;
  const int16_t in[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
  std::size_t written = ring.write(in, 12);
  TEST_ASSERT_EQUAL_UINT(8, written);
  TEST_ASSERT_EQUAL_UINT(8, ring.size());
  written = ring.write(in, 1);
  TEST_ASSERT_EQUAL_UINT(0, written);  // no room at all

  // What was waiting is intact, and reading makes room again.
  int16_t out[8] = {};
  std::size_t got = ring.read(out, 3);
  TEST_ASSERT_EQUAL_UINT(3, got);
  TEST_ASSERT_EQUAL_INT16_ARRAY(in, out, 3);
  written = ring.write(in + 8, 4);
  TEST_ASSERT_EQUAL_UINT(3, written);
  got = ring.read(out, 8);
  TEST_ASSERT_EQUAL_UINT(8, got);
  const int16_t expected[8] = {4, 5, 6, 7, 8, 9, 10, 11};
  TEST_ASSERT_EQUAL_INT16_ARRAY(expected, out, 8);
}

static void test_keeps_order_through_many_laps() {
  // Uneven chunk sizes, so the write and read positions cross the end of the
  // storage at every possible offset.
  fx::SampleRing<16> ring;
  int16_t nextIn = 0;
  int16_t nextOut = 0;
  for (int lap = 0; lap < 2000; ++lap) {
    int16_t in[7];
    const std::size_t writing = 1 + static_cast<std::size_t>(lap % 7);
    for (std::size_t i = 0; i < writing; ++i) in[i] = static_cast<int16_t>(nextIn + i);
    nextIn = static_cast<int16_t>(nextIn + ring.write(in, writing));

    int16_t out[5];
    const std::size_t got = ring.read(out, 1 + static_cast<std::size_t>(lap % 5));
    for (std::size_t i = 0; i < got; ++i) {
      TEST_ASSERT_EQUAL_INT16(nextOut, out[i]);
      nextOut = static_cast<int16_t>(nextOut + 1);
    }
    TEST_ASSERT_TRUE(ring.size() <= 16);
  }
  TEST_ASSERT_TRUE(nextOut > 5000);  // it did carry on round
}

static void test_clear_empties_it() {
  fx::SampleRing<8> ring;
  const int16_t in[5] = {1, 2, 3, 4, 5};
  int16_t out[8] = {};
  ring.write(in, 5);
  ring.read(out, 2);
  ring.clear();
  TEST_ASSERT_EQUAL_UINT(0, ring.size());
  const std::size_t got = ring.read(out, 8);
  TEST_ASSERT_EQUAL_UINT(0, got);

  // All 8 slots are usable again.
  const std::size_t first = ring.write(in, 5);
  const std::size_t second = ring.write(in, 5);
  TEST_ASSERT_EQUAL_UINT(5, first);
  TEST_ASSERT_EQUAL_UINT(3, second);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_starts_empty);
  RUN_TEST(test_samples_come_out_in_the_order_they_went_in);
  RUN_TEST(test_reading_part_leaves_the_rest);
  RUN_TEST(test_full_ring_drops_what_does_not_fit);
  RUN_TEST(test_keeps_order_through_many_laps);
  RUN_TEST(test_clear_empties_it);
  return UNITY_END();
}
