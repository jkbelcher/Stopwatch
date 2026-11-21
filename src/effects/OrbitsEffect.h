#pragma once

#include "effects/Effect.h"

// Rings of dots orbiting the centre. Shows drawing with shape primitives.
class OrbitsEffect : public Effect {
 public:
  const char* name() const override { return "Orbits"; }
  void render(M5Canvas& canvas, const FrameInfo& frame) override;
};
