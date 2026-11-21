// Colour helpers with no hardware or graphics-library dependencies, so they
// build and unit-test on the host.
#pragma once

#include <cstdint>

namespace fx {

// Packs 8-bit channels into RGB565 (rrrrrggg gggbbbbb).
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Converts HSV to RGB565. Hue wraps, so any value is valid (1.0 is one full
// turn). Saturation and value are clamped to 0..1.
uint16_t hsv565(float hue, float saturation, float value);

}  // namespace fx
