// A queue for handing sound samples from the task that captures them to the
// task that uses them. No hardware or graphics dependencies.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace fx {

// Holds up to `Capacity` samples, which must be a power of two.
//
// One task may write while another reads, with no locks: the writer only ever
// moves `written_` and the reader only ever moves `read_`. More than one
// writer, or more than one reader, is not safe.
//
// When the queue is full, new samples are dropped rather than overwriting the
// ones waiting, because only the reader may discard those.
template <std::size_t Capacity>
class SampleRing {
  static_assert(Capacity >= 2 && (Capacity & (Capacity - 1)) == 0,
                "Capacity must be a power of two");

 public:
  // Writer: adds samples, oldest first. Returns how many fitted.
  std::size_t write(const int16_t* samples, std::size_t count) {
    const uint32_t written = written_.load(std::memory_order_relaxed);
    const uint32_t space =
        static_cast<uint32_t>(Capacity) - (written - read_.load(std::memory_order_acquire));
    if (count > space) count = space;
    for (std::size_t i = 0; i < count; ++i) {
      data_[(written + i) & (Capacity - 1)] = samples[i];
    }
    written_.store(written + static_cast<uint32_t>(count), std::memory_order_release);
    return count;
  }

  // Reader: takes out up to `max` samples, oldest first. Returns how many.
  std::size_t read(int16_t* out, std::size_t max) {
    const uint32_t read = read_.load(std::memory_order_relaxed);
    const uint32_t waiting = written_.load(std::memory_order_acquire) - read;
    if (max > waiting) max = waiting;
    for (std::size_t i = 0; i < max; ++i) {
      out[i] = data_[(read + i) & (Capacity - 1)];
    }
    read_.store(read + static_cast<uint32_t>(max), std::memory_order_release);
    return max;
  }

  // Reader: how many samples are waiting.
  std::size_t size() const {
    return written_.load(std::memory_order_acquire) - read_.load(std::memory_order_relaxed);
  }

  // Empties the queue. Only safe while no other task is using it.
  void clear() {
    written_.store(0, std::memory_order_relaxed);
    read_.store(0, std::memory_order_release);
  }

 private:
  int16_t data_[Capacity] = {};
  // Running totals. They wrap around, which is harmless: only the difference
  // between them and their low bits are ever used.
  std::atomic<uint32_t> written_{0};
  std::atomic<uint32_t> read_{0};
};

}  // namespace fx
