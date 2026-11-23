#include <unity.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>

#include "fx/fft.h"

namespace {

constexpr double kTwoPi = 6.283185307179586;

// A repeatable pseudo-random number in [-1, 1).
float noise(uint32_t& state) {
  state = state * 1664525u + 1013904223u;
  return static_cast<float>(state >> 8) * (2.0f / 16777216.0f) - 1.0f;
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_size_is_a_power_of_two_within_limits() {
  TEST_ASSERT_EQUAL_UINT(64, fx::Fft(64).size());
  TEST_ASSERT_EQUAL_UINT(64, fx::Fft(100).size());  // rounded down
  TEST_ASSERT_EQUAL_UINT(2, fx::Fft(0).size());
  TEST_ASSERT_EQUAL_UINT(fx::Fft::kMaxSize, fx::Fft(fx::Fft::kMaxSize).size());
  TEST_ASSERT_EQUAL_UINT(fx::Fft::kMaxSize, fx::Fft(1u << 20).size());
}

static void test_a_single_spike_holds_every_frequency_equally() {
  const fx::Fft fft(16);
  float re[16] = {};
  float im[16] = {};
  re[0] = 1.0f;
  fft.forward(re, im);
  for (int k = 0; k < 16; ++k) {
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, 1.0f, re[k]);
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, 0.0f, im[k]);
  }
}

static void test_a_constant_is_all_in_entry_zero() {
  const fx::Fft fft(32);
  float re[32];
  float im[32] = {};
  for (float& v : re) v = 1.0f;
  fft.forward(re, im);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 32.0f, re[0]);
  for (int k = 1; k < 32; ++k) {
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.0f, re[k]);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.0f, im[k]);
  }
}

static void test_a_wave_lands_in_its_own_entry() {
  // A cosine that repeats 5 times across 64 samples, a quarter turn late.
  constexpr int kSize = 64;
  constexpr int kCycles = 5;
  const fx::Fft fft(kSize);
  float re[kSize];
  float im[kSize] = {};
  for (int n = 0; n < kSize; ++n) {
    re[n] = static_cast<float>(std::cos(kTwoPi * kCycles * n / kSize - kTwoPi / 4));
  }
  fft.forward(re, im);

  for (int k = 0; k < kSize; ++k) {
    const float size = std::sqrt(re[k] * re[k] + im[k] * im[k]);
    // Half the wave shows at its frequency and half at the mirror image.
    const bool expected = k == kCycles || k == kSize - kCycles;
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, expected ? kSize / 2.0f : 0.0f, size);
  }
  // Being a quarter turn late puts it in the imaginary part, negative.
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 0.0f, re[kCycles]);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, -kSize / 2.0f, im[kCycles]);
}

static void test_matches_the_definition() {
  // Against the sum the transform is defined by, on noise, at several sizes.
  for (int size : {2, 4, 8, 32, 128}) {
    const fx::Fft fft(static_cast<std::size_t>(size));
    float inRe[128];
    float inIm[128];
    float re[128];
    float im[128];
    uint32_t seed = 12345u + static_cast<uint32_t>(size);
    for (int n = 0; n < size; ++n) {
      re[n] = inRe[n] = noise(seed);
      im[n] = inIm[n] = noise(seed);
    }
    fft.forward(re, im);

    for (int k = 0; k < size; ++k) {
      double sumRe = 0.0;
      double sumIm = 0.0;
      for (int n = 0; n < size; ++n) {
        const double angle = -kTwoPi * k * n / size;
        sumRe += inRe[n] * std::cos(angle) - inIm[n] * std::sin(angle);
        sumIm += inRe[n] * std::sin(angle) + inIm[n] * std::cos(angle);
      }
      TEST_ASSERT_FLOAT_WITHIN(1e-3f, static_cast<float>(sumRe), re[k]);
      TEST_ASSERT_FLOAT_WITHIN(1e-3f, static_cast<float>(sumIm), im[k]);
    }
  }
}

static void test_keeps_the_energy_at_full_size() {
  // Parseval: the squares of the output add up to size times those of the
  // input. Checked at the largest size, which uses the whole table.
  constexpr std::size_t kSize = fx::Fft::kMaxSize;
  static const fx::Fft fft(kSize);
  static float re[kSize];
  static float im[kSize];
  uint32_t seed = 99u;
  double before = 0.0;
  for (std::size_t n = 0; n < kSize; ++n) {
    re[n] = noise(seed);
    im[n] = 0.0f;
    before += re[n] * re[n];
  }
  fft.forward(re, im);
  double after = 0.0;
  for (std::size_t k = 0; k < kSize; ++k) after += re[k] * re[k] + im[k] * im[k];

  TEST_ASSERT_FLOAT_WITHIN(static_cast<float>(before * kSize * 1e-4),
                           static_cast<float>(before * kSize), static_cast<float>(after));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_size_is_a_power_of_two_within_limits);
  RUN_TEST(test_a_single_spike_holds_every_frequency_equally);
  RUN_TEST(test_a_constant_is_all_in_entry_zero);
  RUN_TEST(test_a_wave_lands_in_its_own_entry);
  RUN_TEST(test_matches_the_definition);
  RUN_TEST(test_keeps_the_energy_at_full_size);
  return UNITY_END();
}
