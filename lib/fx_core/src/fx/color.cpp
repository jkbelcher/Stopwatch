#include "fx/color.h"

#include <cmath>

namespace fx {

namespace {

float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

uint8_t toByte(float v) { return static_cast<uint8_t>(std::lround(clamp01(v) * 255.0f)); }

}  // namespace

Rgb mix(Rgb a, Rgb b, float t) {
  const float k = clamp01(t);
  const auto channel = [k](uint8_t from, uint8_t to) {
    return static_cast<uint8_t>(std::lround(from + (to - from) * k));
  };
  return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b)};
}

uint16_t hsv565(float hue, float saturation, float value) {
  const float h = (hue - std::floor(hue)) * 6.0f;  // 0..6
  const float s = clamp01(saturation);
  const float v = clamp01(value);

  const int sector = static_cast<int>(h) % 6;
  const float f = h - std::floor(h);
  const float p = v * (1.0f - s);
  const float q = v * (1.0f - s * f);
  const float t = v * (1.0f - s * (1.0f - f));

  float r = v, g = t, b = p;
  switch (sector) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    case 5: r = v; g = p; b = q; break;
  }
  return rgb565(toByte(r), toByte(g), toByte(b));
}

}  // namespace fx
