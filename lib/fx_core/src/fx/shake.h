// How hard the watch is being shaken, from the pull FrameInfo::gravity gives
// frame by frame. No hardware or graphics dependencies, so it unit-tests on
// the host.
#pragma once

#include "fx/vec3.h"

namespace fx {

// Tells a shake from a tilt. Tilting or turning the watch moves the pull
// round smoothly; shaking it throws the pull about several times a second.
// The meter keeps a running average of the pull, which follows a tilt or a
// turn, and measures how far the pull strays from it. That distance, in g,
// is the shake:
//  - 0 for a watch held still or tilted slowly,
//  - under 1 while it is turned briskly,
//  - 1.5 to 3 while it is shaken hard.
// It holds near a peak for a moment, so that it does not drop to 0 each time
// a shake changes direction.
class ShakeMeter {
 public:
  // Forgets everything. The next pull is taken as the watch held still.
  void reset();

  // Advances by `dt` seconds with the pull now `pull`, in g, and returns the
  // new shake(). No time passing, or a pull that is not a number, changes
  // nothing.
  float update(float dt, const Vec3& pull);

  float shake() const { return shake_; }

  // The running average: the pull with the shake taken out.
  const Vec3& steady() const { return steady_; }

 private:
  Vec3 steady_;
  float shake_ = 0.0f;
  bool started_ = false;
};

}  // namespace fx
