#pragma once

#include "patterns/Pattern.h"

// Rings of dots orbiting the centre. Shows drawing with shape primitives.
class OrbitsPattern : public Pattern {
 public:
  const char* name() const override { return "Orbits"; }
  void render(M5Canvas& canvas, const FrameInfo& frame) override;
};
