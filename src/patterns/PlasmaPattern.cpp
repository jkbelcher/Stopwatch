#include "patterns/PlasmaPattern.h"

#include <cmath>

#include "fx/color.h"

namespace {
constexpr int kCell = 6;  // pixels per grid cell
}  // namespace

void PlasmaPattern::render(M5Canvas& canvas, const FrameInfo& frame) {
  const float t = frame.timeMs * 0.001f;
  const int w = canvas.width();
  const int h = canvas.height();
  const float cx = w * 0.5f;
  const float cy = h * 0.5f;

  canvas.fillScreen(TFT_BLACK);

  for (int y = 0; y < h; y += kCell) {
    const float v = (y + kCell * 0.5f - cy) / cy;  // -1..1
    for (int x = 0; x < w; x += kCell) {
      const float u = (x + kCell * 0.5f - cx) / cx;  // -1..1
      const float r2 = u * u + v * v;
      if (r2 > 1.05f) continue;  // outside the round panel

      const float n = std::sin(u * 3.1f + t) +
                      std::sin(v * 4.3f - t * 1.3f) +
                      std::sin((u + v) * 2.7f + t * 0.7f) +
                      std::sin(std::sqrt(r2) * 6.0f - t * 2.0f);
      canvas.fillRect(x, y, kCell, kCell, fx::hsv565(n * 0.125f + t * 0.03f, 0.85f, 1.0f));
    }
  }
}
