#include "patterns/StarFieldPattern.h"

#include <cmath>

#include "fx/audio.h"
#include "fx/color.h"

namespace {

constexpr float kTwoPi = 6.28318530718f;

// The share of the stars that pulse with the bass.
constexpr float kPulsingShare = 0.15f;

// Flight. Distances are in the units of StarFieldPattern::Star: the far end is
// 1 away.
constexpr float kSpeed = 0.35f;       // distance closed each second
constexpr float kNear = 0.04f;        // a star this close has gone past
constexpr float kEdgeMargin = 16.0f;  // pixels past the panel's edge before a star is gone
constexpr float kMaxStep = 0.1f;      // seconds; the longest step flown at once
constexpr float kWarmUp = 5.0f;       // seconds flown before the first frame
constexpr uint32_t kSeed = 0x9E3779B9u;

// Looks. Sizes are radii in pixels.
constexpr float kFarSize = 0.5f;   // a star's size at the far end; it grows as 1 / distance
constexpr float kNearSize = 4.0f;  // the largest it gets
constexpr float kFadeIn = 0.45f;   // distance a new star closes while fading in from black

// The bass, and how the pulsing stars follow it.
constexpr float kBassLowHz = 40.0f;
constexpr float kBassHighHz = 160.0f;
constexpr float kBassRange = 10.0f;      // decibels under the loudest bass of late that still pulse
constexpr float kPulseGrowth = 1.0f;     // a full pulse adds this much of a star's own size,
constexpr float kPulseSize = 4.0f;       // and this many pixels, so far stars swell visibly too
constexpr float kPulseRiseTime = 0.08f;  // seconds; the average's time constant as a pulse swells
constexpr float kPulseFallTime = 0.25f;  // seconds; and as it dies away

fx::AutoGainConfig bassGainConfig() {
  fx::AutoGainConfig c;
  c.quietest = -50.0f;  // bass this faint never pulses
  return c;
}

fx::EmaConfig pulseConfig() {
  fx::EmaConfig c;
  c.riseTime = kPulseRiseTime;
  c.fallTime = kPulseFallTime;
  return c;
}

// A grey from 0 (black) to 1 (white). The levels go in steps of 8 so that the
// three channels agree: RGB565 has a spare bit of green, which would tint the
// faintest greys green.
uint16_t grey(float level) {
  if (!(level > 0.0f)) return 0;
  if (level > 1.0f) level = 1.0f;
  const int steps = static_cast<int>(level * 31.0f + 0.5f);
  const uint8_t v = static_cast<uint8_t>(steps << 3);
  return fx::rgb565(v, v, v);
}

// A star grows smoothly rather than a pixel at a time: it is a solid core the
// whole part of its radius, inside a rim one pixel wide that is as bright as
// the fraction left over. The rim is drawn as a disc for the core to cover.
void drawRim(M5Canvas& canvas, int x, int y, float radius, float light) {
  const int whole = static_cast<int>(radius);
  const uint16_t rim = grey(light * (radius - static_cast<float>(whole)));
  if (rim != 0) canvas.fillCircle(x, y, whole + 1, rim);
}

void drawCore(M5Canvas& canvas, int x, int y, float radius, float light) {
  const uint16_t core = grey(light);
  if (core != 0) canvas.fillCircle(x, y, static_cast<int>(radius), core);
}

}  // namespace

StarFieldPattern::StarFieldPattern() : bassGain_(bassGainConfig()), pulse_(pulseConfig()) {}

void StarFieldPattern::begin(int width, int height) {
  float radius = 0.5f * static_cast<float>(width < height ? width : height);
  if (radius < 1.0f) radius = 1.0f;
  const float edge = (radius + kEdgeMargin) / radius;
  edgeSquared_ = edge * edge;

  const int pulsing = static_cast<int>(std::lround(kStars * kPulsingShare));
  seed_ = kSeed;
  for (int i = 0; i < kStars; ++i) {
    spawn(stars_[i]);
    stars_[i].pulses = i < pulsing;  // the stars keep this as they start again
  }
  // Fly on for a while, so the field opens full rather than all at the far end.
  for (float t = 0.0f; t < kWarmUp; t += kMaxStep) fly(kMaxStep);

  bassGain_.reset();
  pulse_.reset();
}

void StarFieldPattern::render(M5Canvas& canvas, const FrameInfo& frame) {
  const int cx = canvas.width() / 2;
  const int cy = canvas.height() / 2;
  const float radius = static_cast<float>(cx < cy ? cx : cy);  // the round panel's edge

  // A hitch would otherwise fling every star past at once.
  float dt = frame.dt;
  if (!(dt > 0.0f)) dt = 0.0f;
  if (dt > kMaxStep) dt = kMaxStep;

  fly(dt);
  const float pulse = followBass(frame.audio, dt);

  canvas.fillScreen(TFT_BLACK);
  // Two passes, each from the farthest star to the nearest: all the rims, then
  // all the cores. A rim is fainter than its core, so a near star's rim drawn
  // over a far star's core would cut a dark ring into it.
  for (int pass = 0; pass < 2; ++pass) {
    for (const Star& star : stars_) {
      const float scale = radius / star.z;  // pixels per unit across, at its distance
      const int x = cx + static_cast<int>(std::lround(star.x * scale));
      const int y = cy + static_cast<int>(std::lround(star.y * scale));

      // Nearer is bigger, in proportion, up to a point...
      float size = kFarSize / star.z;
      if (size > kNearSize) size = kNearSize;
      if (star.pulses) size += (size * kPulseGrowth + kPulseSize) * pulse;
      // ...and brighter, fading in from black at the far end so no star pops in.
      const float light = (1.0f - star.z) / kFadeIn;

      if (pass == 0) {
        drawRim(canvas, x, y, size, light);
      } else {
        drawCore(canvas, x, y, size, light);
      }
    }
  }
}

// A new star at the far end, anywhere across the view and spread evenly over
// it, except right in the middle: a star heading that close to dead ahead
// would reach kNear while still on the panel and vanish in plain sight.
void StarFieldPattern::spawn(Star& star) {
  constexpr float kInnerSquared = (1.5f * kNear) * (1.5f * kNear);
  const float across = std::sqrt(kInnerSquared + random01() * (1.0f - kInnerSquared));
  const float angle = kTwoPi * random01();
  star.x = across * std::cos(angle);
  star.y = across * std::sin(angle);
  star.z = 1.0f;
}

void StarFieldPattern::fly(float dt) {
  const float closed = kSpeed * dt;
  for (Star& star : stars_) {
    star.z -= closed;
    // Gone once it has flown past, or out past the edge of the panel.
    const float across = star.x * star.x + star.y * star.y;
    if (star.z <= kNear || across > edgeSquared_ * star.z * star.z) spawn(star);
  }

  // Keep the farthest first, so that nearer stars are drawn over the ones
  // behind them; a faint star drawn last would punch a hole in a bright one.
  // They all close at the same speed, so the order only changes where a star
  // has started again at the far end, and insertion sort puts that right
  // cheaply.
  for (int i = 1; i < kStars; ++i) {
    const Star star = stars_[i];
    int j = i;
    for (; j > 0 && stars_[j - 1].z < star.z; --j) stars_[j] = stars_[j - 1];
    stars_[j] = star;
  }
}

// How hard the bass is playing, smoothed into a pulse: 0 at rest, 1 for bass
// as loud as it has been lately.
float StarFieldPattern::followBass(const fx::AudioAnalyzer& audio, float dt) {
  const float level = fx::powerToDb(audio.bandPower(kBassLowHz, kBassHighHz));
  const float loudest = bassGain_.update(dt, level);
  float drive = 1.0f + (level - loudest) / kBassRange;
  if (drive < 0.0f) drive = 0.0f;
  if (drive > 1.0f) drive = 1.0f;
  return pulse_.update(dt, drive);
}

// xorshift32: the same sequence every time, so the field always opens alike.
float StarFieldPattern::random01() {
  seed_ ^= seed_ << 13;
  seed_ ^= seed_ >> 17;
  seed_ ^= seed_ << 5;
  return static_cast<float>(seed_ >> 8) * (1.0f / 16777216.0f);  // 0 to just under 1
}
