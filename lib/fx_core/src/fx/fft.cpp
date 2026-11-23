#include "fx/fft.h"

#include <cmath>

namespace fx {

namespace {

constexpr double kTwoPi = 6.283185307179586;

std::size_t usableSize(std::size_t wanted) {
  std::size_t size = 2;
  while (size * 2 <= wanted && size * 2 <= Fft::kMaxSize) size *= 2;
  return size;
}

}  // namespace

Fft::Fft(std::size_t size) : size_(usableSize(size)) {
  for (std::size_t k = 0; k < size_ / 2; ++k) {
    const double angle = kTwoPi * static_cast<double>(k) / static_cast<double>(size_);
    cos_[k] = static_cast<float>(std::cos(angle));
    sin_[k] = static_cast<float>(std::sin(angle));
  }
}

// The classic radix-2 method: put the values in bit-reversed order, then
// combine them in pairs, pairs of pairs, and so on up to the whole stretch.
void Fft::forward(float* re, float* im) const {
  const std::size_t n = size_;

  for (std::size_t i = 1, j = 0; i < n; ++i) {
    std::size_t bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) {
      const float r = re[i];
      re[i] = re[j];
      re[j] = r;
      const float m = im[i];
      im[i] = im[j];
      im[j] = m;
    }
  }

  // `half` is the size of the pieces being joined; `stride` steps through the
  // table to the turn each pair needs.
  for (std::size_t half = 1, stride = n / 2; half < n; half *= 2, stride /= 2) {
    for (std::size_t k = 0; k < half; ++k) {
      const float wr = cos_[k * stride];
      const float wi = -sin_[k * stride];
      for (std::size_t a = k; a < n; a += 2 * half) {
        const std::size_t b = a + half;
        const float tr = re[b] * wr - im[b] * wi;
        const float ti = re[b] * wi + im[b] * wr;
        re[b] = re[a] - tr;
        im[b] = im[a] - ti;
        re[a] += tr;
        im[a] += ti;
      }
    }
  }
}

}  // namespace fx
