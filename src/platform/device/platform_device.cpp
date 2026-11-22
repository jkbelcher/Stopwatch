// Platform implementation for the real watch. Built only by the `stopwatch`
// environment.
#include <M5Unified.h>

#include <cstdarg>
#include <cstdio>

#include "platform/Platform.h"

namespace platform {

void begin() {
  auto cfg = M5.config();
  M5.begin(cfg);
}

lgfx::LGFX_Device& display() { return M5.Display; }

Input pollInput() {
  M5.update();

  Input input;
  input.next = M5.BtnA.wasClicked();
  input.prev = M5.BtnB.wasClicked();
  if (M5.Touch.getCount() > 0) {
    // M5Unified holds x and y still until the finger has moved a few pixels
    // from where it landed, which keeps a resting finger free of jitter.
    const auto& touch = M5.Touch.getDetail();
    input.tapped = touch.wasClicked();
    input.touching = touch.isPressed();
    input.touchX = touch.x;
    input.touchY = touch.y;
  }
  return input;
}

void present(M5Canvas& canvas) { canvas.pushSprite(&M5.Display, 0, 0); }

uint32_t millis() { return M5.millis(); }

void delay(uint32_t ms) { M5.delay(ms); }

void logf(const char* format, ...) {
  char line[192];
  va_list args;
  va_start(args, format);
  vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  M5.Log.printf("%s\n", line);
}

}  // namespace platform
