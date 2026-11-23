#pragma once

#include <cstdint>

#include "fx/ema.h"
#include "fx/meter.h"
#include "patterns/Pattern.h"

// Flying through space, after the classic starfield screensaver: white stars
// stream out from the middle of the screen, growing and brightening as they
// come closer, and slip off the edge. One star in five also swells with the
// bass, through a moving average so that it pulses smoothly rather than
// flickering with every wobble in the sound. Touch does nothing.
class StarFieldPattern : public Pattern {
 public:
  StarFieldPattern();

  const char* name() const override { return "Star Field"; }
  bool usesAudio() const override { return true; }
  void begin(int width, int height) override;
  void render(M5Canvas& canvas, const FrameInfo& frame) override;

 private:
  static constexpr int kStars = 300;

  // A star in front of the viewer. Across (x) and up (y) are measured so that
  // 1 is the edge of the view at the far end, where every star starts out.
  struct Star {
    float x = 0.0f;
    float y = 0.0f;
    float z = 1.0f;       // how far away: 1 at the far end, closing on 0
    bool pulses = false;  // swells with the bass
  };

  void spawn(Star& star);
  void fly(float dt);
  float followBass(const fx::AudioAnalyzer& audio, float dt);
  float random01();

  Star stars_[kStars];        // the farthest first
  float edgeSquared_ = 1.0f;  // how far across a star 1 away goes before it is gone, squared
  uint32_t seed_ = 1;
  fx::AutoGain bassGain_;  // how loud the bass has been lately
  fx::Ema pulse_;          // 0 at rest, 1 for bass as loud as it has been lately
};
