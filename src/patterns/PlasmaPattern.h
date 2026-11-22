#pragma once

#include "patterns/Pattern.h"

// Flowing colour field built from summed sine waves. Shows per-cell drawing
// on a coarse grid, which keeps a full-screen field cheap on the device.
class PlasmaPattern : public Pattern {
 public:
  const char* name() const override { return "Plasma"; }
  void render(M5Canvas& canvas, const FrameInfo& frame) override;
};
