// Fast Fourier transform with no hardware or graphics dependencies, so the
// same code runs on the watch, in the simulator and in host unit tests.
#pragma once

#include <cstddef>

namespace fx {

// Splits a stretch of signal into the frequencies it is made of. The size is
// fixed when it is built, so the sines and cosines it needs are worked out
// once and each transform is only additions and multiplications.
class Fft {
 public:
  static constexpr std::size_t kMaxSize = 512;

  // `size` is the number of values transformed at once. It is rounded down to
  // a power of two and kept between 2 and kMaxSize.
  explicit Fft(std::size_t size);

  std::size_t size() const { return size_; }

  // Transforms size() complex values in place: `re` holds the real parts and
  // `im` the imaginary parts. Afterwards entry k is the part of the signal
  // that repeats k times across the stretch. Nothing is scaled, so a constant
  // input of 1 gives size() in entry 0.
  void forward(float* re, float* im) const;

 private:
  std::size_t size_;
  float cos_[kMaxSize / 2];  // cos and sin of 2*pi*k/size
  float sin_[kMaxSize / 2];
};

}  // namespace fx
