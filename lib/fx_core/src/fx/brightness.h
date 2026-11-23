// Screen brightness as people set it, a percentage, and as the panel takes it.
// No hardware or graphics dependencies, so it unit-tests on the host.
#pragma once

#include <cstdint>

namespace fx {

// What a watch that has never been adjusted uses. It comes out close to the
// level the display library picks when left alone.
constexpr int kDefaultBrightnessPercent = 70;

// How far one press of a button moves it.
constexpr int kBrightnessStepPercent = 10;

// Brings any number, such as one read back from storage, into 0..100.
int clampBrightness(int percent);

// The panel's own level, 0..255, for a percentage.
//  - 0% is dim but still readable, never off: a black screen would leave no
//    way to see how to turn it back up.
//  - The curve is squared, which gives the dim end the finer steps the eye
//    needs there.
uint8_t panelBrightness(int percent);

// One press brighter (`direction` > 0) or dimmer (< 0): to the next multiple
// of the step in that direction, stopping at 0 and 100.
int stepBrightness(int percent, int direction);

}  // namespace fx
