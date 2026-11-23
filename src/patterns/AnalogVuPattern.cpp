#include "patterns/AnalogVuPattern.h"

#include <cmath>
#include <cstdint>

#include "fx/audio.h"
#include "fx/color.h"

namespace {

constexpr float kDegToRad = 0.01745329252f;

// ---------------------------------------------------------------- sound ---

// The scale, in decibels. It is evenly spaced, so each 10 dB is a tenfold
// step on the watts scale above it: 0 dB is 100 W and -40 dB is 0.01 W. The
// watts are for show; nothing here knows how loud a watt is.
constexpr float kScaleLowDb = -40.0f;
constexpr float kScaleHighDb = 3.0f;

// The needle's stops, just off each end of the scale.
constexpr float kRestDb = -43.5f;
constexpr float kPegDb = 5.0f;

// How the meter finds its range. The level it calls 0 dB follows the sound,
// so the needle is busy whether the room is quiet or loud, but it stops at
// `quietest`, in decibels below the loudest the microphone can capture.
fx::AutoGainConfig gainConfig() {
  fx::AutoGainConfig c;
  c.quietest = -30.0f;
  c.riseTime = 0.2f;  // a steady beat settles with its hits just over 0 dB
  c.fallRate = 1.5f;
  return c;
}

// The circuit that drives the needle. Like the amplifier's, it answers a loud
// moment at once and lets go slowly, so the needle shows peaks that would be
// over before a plain VU meter had moved.
fx::LevelMeterConfig driveConfig() {
  fx::LevelMeterConfig c;
  c.floor = kRestDb;
  c.fallRate = 34.0f;  // decibels a second
  return c;
}

// The needle itself: quick, with a small swing past the reading.
fx::NeedleConfig needleConfig() {
  fx::NeedleConfig c;
  c.min = kRestDb;
  c.max = kPegDb;
  c.frequency = 5.0f;  // reaches a new reading in about 0.14 s
  c.damping = 0.7f;    // and overshoots it by about 5%
  c.bounce = 0.3f;
  return c;
}

// --------------------------------------------------------------- layout ---

// Positions are in pixels on a 466-pixel panel and scaled to the canvas.
constexpr float kDesignSize = 466.0f;
constexpr float kCentre = kDesignSize / 2.0f;

// The needle turns about a point hidden behind the black panel that covers
// the bottom of the face. Scale radii are measured from that point.
constexpr float kPivotY = 372.0f;
constexpr float kPanelTop = 336.0f;
constexpr float kSweepDeg = 45.0f;  // from the middle of the scale to either end
constexpr float kDegPerDb = 2.0f * kSweepDeg / (kScaleHighDb - kScaleLowDb);

constexpr float kWattsArc = 228.0f;       // the upper scale's line
constexpr float kWattsLabel = 265.0f;     // its numbers, above its ticks
constexpr float kDecibelsArc = 198.0f;    // the lower scale's line
constexpr float kDecibelsLabel = 166.0f;  // its numbers, below its ticks
constexpr float kNeedleTip = 238.0f;

constexpr float kMajorTick = 15.0f;
constexpr float kMiddleTick = 11.0f;
constexpr float kMinorTick = 7.0f;

constexpr float kWattsTitleY = 76.0f;
constexpr float kDecibelsTitleY = 262.0f;
constexpr float kPanelTitleY = 404.0f;

// The glow of the lamp: brightest behind the middle of the scales, fading
// toward the rim in rings.
constexpr float kGlowY = 205.0f;
constexpr int kRings = 40;
constexpr float kGlowReach = kCentre + (kCentre - kGlowY);  // to the far rim

// Seconds the lamp takes to change colour after a tap.
constexpr float kLampFadeTime = 0.3f;

// -------------------------------------------------------------- colours ---

struct Lamp {
  fx::Rgb glow;       // the face at its brightest,
  fx::Rgb face;       // most of the way out,
  fx::Rgb rim;        // and at the edge
  fx::Rgb ink;        // scales, numbers and the needle
  fx::Rgb over;       // the stretch of scale above 0 dB
  fx::Rgb lettering;  // lit words on the black panel
};

// The blue of a hi-fi power meter, with the green lettering that goes with it.
constexpr Lamp kBlue = {{96, 204, 255}, {26, 154, 238}, {0, 84, 176},
                        {4, 8, 16},      {4, 8, 16},     {70, 235, 150}};

// A filament bulb behind a cream face, as on a studio VU meter.
constexpr Lamp kWarm = {{255, 236, 172}, {250, 206, 120}, {176, 108, 36},
                        {30, 18, 8},     {196, 34, 20},   {255, 186, 92}};

// The watts scale: a numbered tick for each tenfold step, and between them
// ticks for these multiples of it, crowding together toward the next.
constexpr int kWattsSteps[] = {2, 3, 4, 5, 6, 8};
constexpr int kDecades = 4;
const char* const kWattsNames[kDecades + 1] = {".01", ".1", "1", "10", "100"};
const char* const kDecibelNames[kDecades + 1] = {"-40", "-30", "-20", "-10", "0"};

float smoothstep(float t) { return t * t * (3.0f - 2.0f * t); }

}  // namespace

// The lamp's colours as they are this frame, packed for the screen.
struct AnalogVuPattern::Colors {
  uint16_t ring[kRings];  // the face, from the middle of the glow outward
  uint16_t ink;
  uint16_t over;
  uint16_t lettering;
};

AnalogVuPattern::AnalogVuPattern()
    : gain_(gainConfig()), drive_(driveConfig()), needle_(needleConfig()) {}

void AnalogVuPattern::begin(int width, int height) {
  size_ = width < height ? width : height;
  left_ = (width - size_) / 2;
  top_ = (height - size_) / 2;

  gain_.reset();
  drive_.reset();
  needle_.reset();
  taps_.reset();
  warmth_ = warm_ ? 1.0f : 0.0f;  // the lamp stays as it was left
}

// A length on the 466-pixel layout, in canvas pixels.
int AnalogVuPattern::px(float design) const {
  return static_cast<int>(std::lround(design * static_cast<float>(size_) / kDesignSize));
}

// Where a point on the scales is: `radius` from the needle's pivot, at the
// angle the needle has when it reads `db`.
int AnalogVuPattern::scaleX(float radius, float db) const {
  const float angle = ((db - kScaleLowDb) * kDegPerDb - kSweepDeg) * kDegToRad;
  return left_ + px(kCentre + radius * std::sin(angle));
}

int AnalogVuPattern::scaleY(float radius, float db) const {
  const float angle = ((db - kScaleLowDb) * kDegPerDb - kSweepDeg) * kDegToRad;
  return top_ + px(kPivotY - radius * std::cos(angle));
}

void AnalogVuPattern::render(M5Canvas& canvas, const FrameInfo& frame) {
  listen(frame);

  if (taps_.update(frame.dt, frame.touch.down)) warm_ = !warm_;
  const float step = frame.dt / kLampFadeTime;
  warmth_ += warm_ ? step : -step;
  warmth_ = warmth_ < 0.0f ? 0.0f : (warmth_ > 1.0f ? 1.0f : warmth_);

  // Work out this frame's colours once.
  const float t = smoothstep(warmth_);
  const fx::Rgb glow = fx::mix(kBlue.glow, kWarm.glow, t);
  const fx::Rgb face = fx::mix(kBlue.face, kWarm.face, t);
  const fx::Rgb rim = fx::mix(kBlue.rim, kWarm.rim, t);
  Colors colors;
  for (int i = 0; i < kRings; ++i) {
    const float out = (static_cast<float>(i) + 0.5f) / kRings;  // 0 middle, 1 rim
    constexpr float kFaceAt = 0.42f;
    colors.ring[i] = fx::rgb565(out < kFaceAt
                                    ? fx::mix(glow, face, smoothstep(out / kFaceAt))
                                    : fx::mix(face, rim, (out - kFaceAt) / (1.0f - kFaceAt)));
  }
  colors.ink = fx::rgb565(fx::mix(kBlue.ink, kWarm.ink, t));
  colors.over = fx::rgb565(fx::mix(kBlue.over, kWarm.over, t));
  colors.lettering = fx::rgb565(fx::mix(kBlue.lettering, kWarm.lettering, t));

  canvas.fillScreen(TFT_BLACK);
  drawFace(canvas, colors);
  drawScales(canvas, colors);
  drawNeedle(canvas, colors);
  drawPanel(canvas, colors);
}

// Moves the needle on by a frame of sound.
void AnalogVuPattern::listen(const FrameInfo& frame) {
  const float rms = frame.audio.rms();
  const float levelDb = fx::powerToDb(rms * rms);
  const float reference = gain_.update(frame.dt, levelDb);
  drive_.update(frame.dt, levelDb - reference);
  needle_.update(frame.dt, drive_.value());
}

// The lit face: everything above the black panel. It is drawn a row at a
// time, each row cut into the stretches that fall in each ring of the glow,
// so that every pixel is written once. Filling whole circles one over another
// would be simpler, and several times too slow for the watch.
void AnalogVuPattern::drawFace(M5Canvas& canvas, const Colors& colors) const {
  const int cx = left_ + size_ / 2;
  const int cy = top_ + size_ / 2;
  const float faceRadius = size_ * 0.5f;
  const float glowY = static_cast<float>(top_ + px(kGlowY));
  const float ringWidth = kGlowReach * static_cast<float>(size_) / kDesignSize / kRings;
  const int bottom = top_ + px(kPanelTop);

  for (int y = top_; y < bottom; ++y) {
    const float fromCentre = static_cast<float>(y - cy) + 0.5f;
    const float halfSquared = faceRadius * faceRadius - fromCentre * fromCentre;
    if (halfSquared <= 0.0f) continue;
    const int half = static_cast<int>(std::sqrt(halfSquared));  // of the face, on this row

    const float fromGlow = std::fabs(static_cast<float>(y) + 0.5f - glowY);
    int ring = static_cast<int>(fromGlow / ringWidth);
    int done = 0;  // pixels drawn so far, each side of the middle
    for (; ring < kRings && done <= half; ++ring) {
      int reach = half + 1;  // the last ring runs to the edge of the face
      if (ring < kRings - 1) {
        const float outer = static_cast<float>(ring + 1) * ringWidth;
        const int edge = static_cast<int>(std::sqrt(outer * outer - fromGlow * fromGlow)) + 1;
        if (edge < reach) reach = edge;
      }
      if (reach <= done) continue;
      if (done == 0) {
        canvas.drawFastHLine(cx - reach + 1, y, 2 * reach - 1, colors.ring[ring]);
      } else {
        canvas.drawFastHLine(cx - reach + 1, y, reach - done, colors.ring[ring]);
        canvas.drawFastHLine(cx + done, y, reach - done, colors.ring[ring]);
      }
      done = reach;
    }
  }
}

// A stretch of a scale's line, drawn as short straight pieces so that it gets
// the smooth edges the library gives lines and not arcs.
void AnalogVuPattern::drawArc(M5Canvas& canvas, float radius, float fromDb, float toDb,
                              float halfWidth, uint16_t color) const {
  constexpr float kPieceDeg = 3.0f;
  const int pieces =
      static_cast<int>(std::ceil((toDb - fromDb) * kDegPerDb / kPieceDeg));
  int x0 = scaleX(radius, fromDb);
  int y0 = scaleY(radius, fromDb);
  for (int i = 1; i <= pieces; ++i) {
    const float db = fromDb + (toDb - fromDb) * static_cast<float>(i) / pieces;
    const int x1 = scaleX(radius, db);
    const int y1 = scaleY(radius, db);
    canvas.drawWideLine(x0, y0, x1, y1, halfWidth, color);
    x0 = x1;
    y0 = y1;
  }
}

void AnalogVuPattern::drawTick(M5Canvas& canvas, float db, float fromRadius, float toRadius,
                               float halfWidth, uint16_t color) const {
  canvas.drawWideLine(scaleX(fromRadius, db), scaleY(fromRadius, db), scaleX(toRadius, db),
                      scaleY(toRadius, db), halfWidth, color);
}

void AnalogVuPattern::drawLabel(M5Canvas& canvas, const char* text, float db,
                                float radius) const {
  canvas.drawString(text, scaleX(radius, db), scaleY(radius, db));
}

void AnalogVuPattern::drawScales(M5Canvas& canvas, const Colors& colors) const {
  const float size = static_cast<float>(size_) / kDesignSize;
  const float thick = 1.5f * size;
  const float thin = 0.8f * size;

  // Watts, above: ticks point outward from the line.
  drawArc(canvas, kWattsArc, kScaleLowDb, kScaleHighDb, thin, colors.ink);
  for (int decade = 0; decade <= kDecades; ++decade) {
    const float db = kScaleLowDb + 10.0f * static_cast<float>(decade);
    drawTick(canvas, db, kWattsArc, kWattsArc + kMajorTick, thick, colors.ink);
    if (decade == kDecades) break;
    for (int times : kWattsSteps) {
      const float length = times == 5 ? kMiddleTick : kMinorTick;
      const float at = db + 10.0f * std::log10(static_cast<float>(times));
      drawTick(canvas, at, kWattsArc, kWattsArc + length, thin, colors.ink);
    }
  }

  // Above 0 dB, twice the power is the end of the scale. That stretch is
  // marked with a heavy bar: more than the amplifier should be asked for.
  drawArc(canvas, kWattsArc + 3.0f, 0.0f, kScaleHighDb, 3.0f * size, colors.over);
  drawTick(canvas, kScaleHighDb, kWattsArc, kWattsArc + kMajorTick, thick, colors.over);

  // Decibels, below: ticks point inward, one every 2 dB.
  drawArc(canvas, kDecibelsArc, kScaleLowDb, kScaleHighDb, thin, colors.ink);
  for (int db = static_cast<int>(kScaleLowDb); db <= 0; db += 2) {
    const bool major = db % 10 == 0;
    drawTick(canvas, static_cast<float>(db), kDecibelsArc,
             kDecibelsArc - (major ? kMajorTick : kMinorTick), major ? thick : thin, colors.ink);
  }
  drawTick(canvas, kScaleHighDb, kDecibelsArc, kDecibelsArc - kMajorTick, thick, colors.over);

  canvas.setTextSize(1);
  canvas.setTextDatum(middle_center);
  canvas.setTextColor(colors.ink);
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  for (int decade = 0; decade <= kDecades; ++decade) {
    const float db = kScaleLowDb + 10.0f * static_cast<float>(decade);
    drawLabel(canvas, kWattsNames[decade], db, kWattsLabel);
    drawLabel(canvas, kDecibelNames[decade], db, kDecibelsLabel);
  }

  canvas.setFont(&fonts::DejaVu12);
  const int cx = left_ + size_ / 2;
  canvas.drawString("WATTS", cx, top_ + px(kWattsTitleY));
  canvas.drawString("DECIBELS", cx, top_ + px(kDecibelsTitleY));
}

void AnalogVuPattern::drawNeedle(M5Canvas& canvas, const Colors& colors) const {
  const float size = static_cast<float>(size_) / kDesignSize;
  const float db = needle_.position();
  // From the pivot, which the panel will cover, tapering to the tip.
  canvas.drawWedgeLine(scaleX(0.0f, db), scaleY(0.0f, db), scaleX(kNeedleTip, db),
                       scaleY(kNeedleTip, db), 2.6f * size, 0.7f * size, colors.ink);
}

// The black panel across the bottom of the face, hiding the needle's pivot.
void AnalogVuPattern::drawPanel(M5Canvas& canvas, const Colors& colors) const {
  const int panelTop = top_ + px(kPanelTop);
  canvas.fillRect(left_, panelTop, size_, top_ + size_ - panelTop, TFT_BLACK);

  canvas.setTextSize(1);
  canvas.setTextDatum(middle_center);
  canvas.setTextColor(colors.lettering);
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.drawString("POWER OUTPUT", left_ + size_ / 2, top_ + px(kPanelTitleY));
}
