// Colour helpers with no hardware or graphics-library dependencies, so they
// build and unit-test on the host.
#pragma once

#include <cstdint>

namespace fx {

// Packs 8-bit channels into RGB565 (rrrrrggg gggbbbbb).
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// A colour with 8 bits a channel, for working out colours that are then
// packed for the screen. Mixing packed colours would lose too much.
struct Rgb {
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

constexpr uint16_t rgb565(Rgb c) { return rgb565(c.r, c.g, c.b); }

// The colour `t` of the way from `a` to `b`: 0 is `a`, 1 is `b`. `t` is
// clamped to 0..1.
Rgb mix(Rgb a, Rgb b, float t);

// Converts HSV to RGB565. Hue wraps, so any value is valid (1.0 is one full
// turn). Saturation and value are clamped to 0..1.
uint16_t hsv565(float hue, float saturation, float value);

}  // namespace fx
