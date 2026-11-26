// The keys the simulator reads, as the emulated GPIO pins that Panel_sdl
// turns them into. A pin reads low while its key is held.
#pragma once

#include <cstdint>

namespace sim {

constexpr uint8_t kPinLeft = 39;   // Left arrow, button A. Panel_sdl maps it itself.
constexpr uint8_t kPinRight = 37;  // Right arrow, button B. Likewise.
constexpr uint8_t kPinShake = 40;  // S, which shakes the watch. Mapped in sim_main.cpp.

}  // namespace sim
