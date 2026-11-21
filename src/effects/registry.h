#pragma once

#include <vector>

#include "effects/Effect.h"

// Every effect the app can show, in selection order. To add an effect, create
// its class under src/effects/ and add one line in registry.cpp.
const std::vector<Effect*>& allEffects();
