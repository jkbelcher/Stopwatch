#pragma once

#include <vector>

#include "patterns/Pattern.h"

// Every pattern the app can show, in selection order. To add a pattern, create
// its class under src/patterns/ and add one line in registry.cpp.
const std::vector<Pattern*>& allPatterns();
