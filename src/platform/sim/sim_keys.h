// The keys the simulator reads, as the emulated GPIO pins that Panel_sdl
// turns them into. A pin reads low while its key is held.
#pragma once

#include <cstdint>

namespace sim {

constexpr uint8_t kPinLeft = 39;   // Left arrow, button A. Panel_sdl maps it itself.
constexpr uint8_t kPinRight = 37;  // Right arrow, button B. Likewise.
constexpr uint8_t kPinShake = 40;  // S, which shakes the watch. Mapped in sim_main.cpp.
constexpr uint8_t kPinFlat = 41;   // Space, which lays the watch flat or stands it up. Likewise.
// T, F, G and H tilt the watch while it lies flat, so that things roll
// toward the top, left, bottom or right of the computer's screen. Likewise.
constexpr uint8_t kPinTiltUp = 42;
constexpr uint8_t kPinTiltLeft = 43;
constexpr uint8_t kPinTiltDown = 44;
constexpr uint8_t kPinTiltRight = 45;
constexpr uint8_t kPinDance = 46;  // D, a steady bounce at the demo track's tempo.

}  // namespace sim
