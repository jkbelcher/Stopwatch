// The only place the app touches hardware. There are two implementations:
//   platform/device/  the real watch, through M5Unified
//   platform/sim/     an SDL2 window on the desktop
// Everything outside src/platform/ should go through this interface, so the
// whole app runs unchanged in the simulator.
#pragma once

#include <M5GFX.h>

#include <cstdint>

namespace platform {

struct Input {
  bool next = false;      // device: button A.                 sim: Right
  bool prev = false;      // device: button B.                 sim: Left
  bool tapped = false;    // device: a short tap has just ended. sim: a click
  bool touching = false;  // device: a finger is on the screen.  sim: left button held
  int touchX = 0;         // where the finger is, in display pixels, while touching
  int touchY = 0;
};

// Brings up the hardware or opens the simulator window. Call once at start.
void begin();

// The physical display, or the simulator window.
lgfx::LGFX_Device& display();

// Reads input events that happened since the last call. Call once per frame.
Input pollInput();

// Copies a finished frame to the display.
void present(M5Canvas& canvas);

uint32_t millis();
void delay(uint32_t ms);

// printf-style logging: USB serial on the device, stdout in the simulator.
void logf(const char* format, ...) __attribute__((format(printf, 1, 2)));

}  // namespace platform
