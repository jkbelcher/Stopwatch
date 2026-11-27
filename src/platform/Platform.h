// The only place the app touches hardware. There are two implementations:
//   platform/device/  the real watch, through M5Unified
//   platform/sim/     an SDL2 window on the desktop
// Everything outside src/platform/ should go through this interface, so the
// whole app runs unchanged in the simulator.
#pragma once

#include <M5GFX.h>

#include <cstddef>
#include <cstdint>

#include "fx/vec3.h"

namespace platform {

// The buttons are reported as they are, down or up. The app works out clicks
// and holds from that (fx/button.h), the same way on the watch and in the
// simulator.
struct Input {
  bool buttonA = false;   // device: button A is down.          sim: Left is down
  bool buttonB = false;   // device: button B (top right).      sim: Right is down
  bool touching = false;  // device: a finger is on the screen.  sim: left button held
  int touchX = 0;         // where the finger is, in display pixels, while touching
  int touchY = 0;
};

// Brings up the hardware or opens the simulator window. Call once at start.
void begin();

// The physical display, or the simulator window.
lgfx::LGFX_Device& display();

// Reads the buttons and the touch screen as they are now. Call once per frame.
Input pollInput();

// Copies a finished frame to the display.
void present(M5Canvas& canvas);

// Sets how bright the panel is, 0 (off) to 255. See fx/brightness.h for the
// levels the app uses.
//   device: the AMOLED's own brightness.
//   sim:    noted in the log; the window is not dimmed, so that screenshots
//           do not depend on the setting.
void setBrightness(uint8_t level);

// Settings that outlast a power cycle: whole numbers and short pieces of text,
// each under a short name (15 characters at most).
//   device: the flash's settings area (NVS). Flashing new firmware leaves it
//           alone; erasing the whole flash does not.
//   sim:    .pio/sim-settings.txt. Not used while saving a screenshot, so
//           screenshots always show the defaults.

// The saved value, or `fallback` if nothing has been saved under `key`.
int loadSetting(const char* key, int fallback);

// Saves `value` under `key`. Writing wears the flash a little, so call it when
// a setting has been chosen, not while it is being changed.
void saveSetting(const char* key, int value);

// Copies the text saved under `key` into `out`, which holds `size` characters
// counting the one that ends it. Returns false, leaving `out` empty, if
// nothing has been saved there or it does not fit.
bool loadText(const char* key, char* out, size_t size);

// Saves `text`, a single line, under `key`. It wears the flash as saveSetting
// does.
void saveText(const char* key, const char* text);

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

// The motion sensor: which way loose things inside the watch are pulled, and
// how hard, in g. The axes are the screen's: x to the right, y down the
// screen, z into it. Upright and still it is (0, 1, 0), flat on its back
// (0, 0, 1). That is gravity, and when the watch is shaken, the throw of the
// shake as well. Returns false, leaving `gravity` alone, if there is no
// sensor. The app reads it while a pattern that uses motion is showing.
//   device: the watch's accelerometer.
//   sim:    upright, turned as far as the window is. The R and L keys turn
//           the window a quarter turn, and STOPWATCH_TURN adds to that (see
//           sim_main.cpp). While S is held, or between the times
//           STOPWATCH_SHAKE gives, it is shaken from side to side.
bool readGravity(fx::Vec3* gravity);

uint32_t millis();
void delay(uint32_t ms);

// printf-style logging: USB serial on the device, stdout in the simulator.
void logf(const char* format, ...) __attribute__((format(printf, 1, 2)));

// Work that runs alongside the app, as Tumble's physics does while the frame
// before is drawn and sent to the panel. One job at a time: startJob() waits
// for any job still running first. Nothing the job uses may be touched until
// waitForJob() has returned, which it does at once if no job is running.
//   device: on the ESP32-S3's second core, which the app otherwise leaves
//           idle.
//   sim:    at once, inside startJob(), so runs and screenshots come out the
//           same every time.
void startJob(void (*job)(void*), void* context);
void waitForJob();

}  // namespace platform
