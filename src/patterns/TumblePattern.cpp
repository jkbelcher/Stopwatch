#include "patterns/TumblePattern.h"

#include <cmath>

#include "fx/color.h"
#include "platform/Platform.h"

namespace {

// Sizes are in pixels on the watch's 466 pixel screen and scale with others.
constexpr float kWatchSize = 466.0f;
constexpr float kInset = 1.5f;

// The squares run through these hues from the top of the block to the
// bottom, cyan to pink, so that the mixing shows once they have tumbled.
constexpr float kFirstHue = 0.50f;
constexpr float kLastHue = 0.93f;

}  // namespace

void TumblePattern::begin(int width, int height) {
  platform::waitForJob();  // a step from the last time it showed may still be running
  shown_ = 0;
  const float scale = (width < height ? width : height) / kWatchSize;

  fx::TumbleConfig config;
  config.width = static_cast<float>(width);
  config.height = static_cast<float>(height);
  config.side *= scale;
  config.gravity *= scale;
  config.swirl *= scale;
  config.drift *= scale;
  pile_.begin(config, ++round_);  // it breaks up differently every time
  shake_.reset();
  inset_ = kInset * scale;

  const int count = pile_.count();
  for (int i = 0; i < count; ++i) {
    const float along = count > 1 ? static_cast<float>(i) / static_cast<float>(count - 1) : 0.0f;
    // Every other square a little dimmer, so neighbours of one hue differ.
    color_[i] = fx::hsv565(kFirstHue + (kLastHue - kFirstHue) * along, 0.78f, i % 2 == 0 ? 1.0f : 0.84f);
  }
}

void TumblePattern::stepPile(void* pattern) {
  auto* self = static_cast<TumblePattern*>(pattern);
  self->pile_.step(self->step_);
}

void TumblePattern::render(M5Canvas& canvas, const FrameInfo& frame) {
  // The step started last frame has to be done before the pile is read or
  // told anything new.
  platform::waitForJob();
  shown_ = pile_.count();
  for (int i = 0; i < shown_; ++i) pile_.corners(i, inset_, corners_[i]);

  // What lies along z presses the squares against the glass and moves nothing
  // in the plane of the screen, but shaking the watch along it still stirs
  // them up.
  pile_.setPull(frame.gravity.x, frame.gravity.y);
  pile_.setShake(shake_.update(frame.dt, frame.gravity));
  step_ = frame.dt;
  platform::startJob(stepPile, this);

  canvas.fillScreen(TFT_BLACK);
  for (int i = 0; i < shown_; ++i) {
    const float* c = corners_[i];
    int x[4];
    int y[4];
    for (int k = 0; k < 4; ++k) {
      x[k] = static_cast<int>(std::lround(c[k * 2]));
      y[k] = static_cast<int>(std::lround(c[k * 2 + 1]));
    }
    canvas.fillTriangle(x[0], y[0], x[1], y[1], x[2], y[2], color_[i]);
    canvas.fillTriangle(x[0], y[0], x[2], y[2], x[3], y[3], color_[i]);
  }
}
