// Platform implementation for the desktop simulator. Built only by the `sim`
// environment.
#include <M5GFX.h>

#include <cmath>
#include <cstdarg>
#include <cstdio>

#include "platform/Platform.h"

namespace {

// Matches the watch panel: 466 x 466, round.
constexpr int kPanelSize = 466;

// Panel_sdl maps the arrow keys to these emulated GPIO pins (low = pressed).
constexpr uint32_t kPinLeft = 39;
constexpr uint32_t kPinRight = 37;

class SimDisplay : public lgfx::LGFX_Device {
 public:
  SimDisplay() {
    auto panelCfg = panel_.config();
    panelCfg.memory_width = panelCfg.panel_width = kPanelSize;
    panelCfg.memory_height = panelCfg.panel_height = kPanelSize;
    panelCfg.bus_shared = false;
    panel_.config(panelCfg);
    panel_.setWindowTitle("Stopwatch simulator");

    auto touchCfg = touch_.config();
    touchCfg.x_min = 0;
    touchCfg.x_max = kPanelSize - 1;
    touchCfg.y_min = 0;
    touchCfg.y_max = kPanelSize - 1;
    touchCfg.bus_shared = false;
    touch_.config(touchCfg);
    panel_.touch(&touch_);

    setPanel(&panel_);
  }

 private:
  lgfx::Panel_sdl panel_;
  lgfx::Touch_sdl touch_;
};

SimDisplay& simDisplay() {
  static SimDisplay instance;
  return instance;
}

// True once each time `pressed` goes from held to released.
bool released(bool pressed, bool& wasPressed) {
  const bool fired = wasPressed && !pressed;
  wasPressed = pressed;
  return fired;
}

// Blacks out everything outside the inscribed circle, so the simulator and
// its screenshots show what is actually visible on the round panel.
void maskToCircle(M5Canvas& canvas) {
  const int w = canvas.width();
  const int h = canvas.height();
  const float radius = (w < h ? w : h) * 0.5f;
  const float cx = w * 0.5f;
  const float cy = h * 0.5f;

  for (int y = 0; y < h; ++y) {
    const float dy = y + 0.5f - cy;
    const float span2 = radius * radius - dy * dy;
    const int half = span2 > 0.0f ? static_cast<int>(std::sqrt(span2)) : 0;
    const int left = static_cast<int>(cx) - half;
    const int right = static_cast<int>(cx) + half;
    if (left > 0) canvas.drawFastHLine(0, y, left, TFT_BLACK);
    if (right < w) canvas.drawFastHLine(right, y, w - right, TFT_BLACK);
  }
}

}  // namespace

namespace platform {

void begin() { simDisplay().init(); }

lgfx::LGFX_Device& display() { return simDisplay(); }

Input pollInput() {
  static bool touchHeld = false;
  static bool leftHeld = false;
  static bool rightHeld = false;

  lgfx::touch_point_t point;
  const bool touching = simDisplay().getTouch(&point, 1) > 0;

  Input input;
  input.next = released(!lgfx::gpio_in(kPinRight), rightHeld);
  input.prev = released(!lgfx::gpio_in(kPinLeft), leftHeld);
  input.tapped = released(touching, touchHeld);
  input.touching = touching;
  if (touching) {
    input.touchX = point.x;
    input.touchY = point.y;
  }
  return input;
}

void present(M5Canvas& canvas) {
  maskToCircle(canvas);
  canvas.pushSprite(&simDisplay(), 0, 0);
}

uint32_t millis() { return static_cast<uint32_t>(lgfx::millis()); }

void delay(uint32_t ms) { lgfx::delay(ms); }

void logf(const char* format, ...) {
  va_list args;
  va_start(args, format);
  std::vprintf(format, args);
  va_end(args);
  std::printf("\n");
  std::fflush(stdout);
}

}  // namespace platform
