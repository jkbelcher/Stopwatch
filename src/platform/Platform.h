// The only place the app touches hardware. There are two implementations:
//   platform/device/  the real watch, through M5Unified
//   platform/sim/     an SDL2 window on the desktop
// Everything outside src/platform/ should go through this interface, so the
// whole app runs unchanged in the simulator.
#pragma once

#include <M5GFX.h>

#include <cstddef>
#include <cstdint>

namespace platform {

struct Input {
  bool next = false;      // device: button A.                 sim: Right
  bool prev = false;      // device: button B.                 sim: Left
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

// The microphone. Listening costs power, so it only runs between micStart()
// and micStop(); the app runs it while a pattern that uses sound is showing.
//   device: the watch's microphone.
//   sim:    the computer's microphone, or a built-in drum loop (see sim_main.cpp).

// Starts capturing mono sound at `sampleRate` Hz. Returns false if there is no
// microphone or it will not start. Can take a tenth of a second.
bool micStart(uint32_t sampleRate);

// Stops capturing and powers the microphone down. Does nothing if it is off.
void micStop();

// Copies out sound captured since the last call, oldest first: up to
// `maxSamples` signed 16-bit samples. Returns how many, which is 0 when none
// are waiting. Never blocks. Sound left unread for more than a moment is
// dropped rather than piling up.
size_t micRead(int16_t* samples, size_t maxSamples);

uint32_t millis();
void delay(uint32_t ms);

// printf-style logging: USB serial on the device, stdout in the simulator.
void logf(const char* format, ...) __attribute__((format(printf, 1, 2)));

}  // namespace platform
