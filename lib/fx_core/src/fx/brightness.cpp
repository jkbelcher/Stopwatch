#include "fx/brightness.h"

namespace fx {

namespace {
// The panel level at 0%.
constexpr int kPanelFloor = 10;
constexpr int kPanelMax = 255;
}  // namespace

int clampBrightness(int percent) { return percent < 0 ? 0 : (percent > 100 ? 100 : percent); }

uint8_t panelBrightness(int percent) {
  const int p = clampBrightness(percent);
  const int range = kPanelMax - kPanelFloor;
  return static_cast<uint8_t>(kPanelFloor + (range * p * p + 5000) / 10000);
}

int stepBrightness(int percent, int direction) {
  const int p = clampBrightness(percent);
  const int step = kBrightnessStepPercent;
  if (direction > 0) return clampBrightness((p / step + 1) * step);
  if (direction < 0) return clampBrightness(((p + step - 1) / step - 1) * step);
  return p;
}

}  // namespace fx
