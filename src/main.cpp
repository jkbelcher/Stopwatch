// Entry points shared by the device and the simulator. On the device the
// Arduino core calls setup() and loop(); on the desktop they are called from
// src/platform/sim/sim_main.cpp.
#include "app/App.h"
#include "platform/Platform.h"

void setup() {
  platform::begin();
  app().begin();
}

void loop() { app().update(); }
