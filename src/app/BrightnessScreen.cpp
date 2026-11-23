#include "app/BrightnessScreen.h"

#include <cmath>
#include <cstdio>

#include "fx/brightness.h"
#include "fx/color.h"

namespace {

constexpr float kDegToRad = 0.01745329252f;

// The ring as drawn, in fractions of the screen's radius. It sits inside the
// band that turns it (see dialConfig), so a finger need not be exactly on it.
constexpr float kRingOuter = 0.93f;
constexpr float kRingInner = 0.81f;
constexpr float kKnobRadius = 0.085f;

// Where the percentage and the label sit, above and below the button.
constexpr float kPercentY = -0.56f;
constexpr float kLabelY = 0.58f;

constexpr uint16_t kTrackColor = fx::rgb565(48, 48, 52);
constexpr uint16_t kLitColor = fx::rgb565(255, 190, 70);
constexpr uint16_t kButtonColor = fx::rgb565(48, 48, 52);
constexpr uint16_t kLabelColor = fx::rgb565(150, 150, 156);

// The ring starts at the lower left, runs over the top and ends at the lower
// right, leaving a gap at the bottom.
fx::DialConfig dialConfig() {
  fx::DialConfig c;
  c.startAngle = 135.0f;
  c.sweep = 270.0f;
  c.ringInner = 0.55f;
  c.buttonRadius = 0.32f;
  return c;
}

}  // namespace

void BrightnessScreen::open(int width, int height, int percent) {
  cx_ = width * 0.5f;
  cy_ = height * 0.5f;
  radius_ = (width < height ? width : height) * 0.5f;
  if (radius_ < 1.0f) radius_ = 1.0f;

  percent_ = fx::clampBrightness(percent);
  dial_ = fx::Dial(dialConfig());
  dial_.reset(percent_ * 0.01f);
}

bool BrightnessScreen::update(const TouchInfo& touch, int step) {
  const bool done = dial_.update(touch.down, (touch.x - cx_) / radius_, (touch.y - cy_) / radius_);
  if (dial_.turning()) {
    percent_ = fx::clampBrightness(static_cast<int>(std::lround(dial_.level() * 100.0f)));
  }
  if (step != 0) {
    percent_ = fx::stepBrightness(percent_, step);
    dial_.setLevel(percent_ * 0.01f);
  }
  return done;
}

void BrightnessScreen::render(M5Canvas& canvas) const {
  const int cx = static_cast<int>(cx_);
  const int cy = static_cast<int>(cy_);
  const int outer = static_cast<int>(radius_ * kRingOuter);
  const int inner = static_cast<int>(radius_ * kRingInner);
  const float middle = (outer + inner) * 0.5f;
  const int halfWidth = (outer - inner) / 2;

  // A point on the middle of the ring, `angle` degrees round.
  const auto onRing = [&](float angle, int& x, int& y) {
    x = cx + static_cast<int>(std::lround(std::cos(angle * kDegToRad) * middle));
    y = cy + static_cast<int>(std::lround(std::sin(angle * kDegToRad) * middle));
  };

  canvas.fillScreen(TFT_BLACK);

  // The whole ring, with rounded ends, then the lit part over it.
  const float level = percent_ * 0.01f;
  const float startAngle = dial_.angleAt(0.0f);
  const float endAngle = dial_.angleAt(1.0f);
  const float litAngle = dial_.angleAt(level);
  int x = 0;
  int y = 0;

  canvas.fillArc(cx, cy, inner, outer, startAngle, endAngle, kTrackColor);
  onRing(endAngle, x, y);
  canvas.fillSmoothCircle(x, y, halfWidth, kTrackColor);
  onRing(startAngle, x, y);
  canvas.fillSmoothCircle(x, y, halfWidth, kLitColor);
  if (litAngle > startAngle) canvas.fillArc(cx, cy, inner, outer, startAngle, litAngle, kLitColor);

  // The knob the finger moves.
  onRing(litAngle, x, y);
  canvas.fillSmoothCircle(x, y, static_cast<int>(radius_ * kKnobRadius), TFT_WHITE);

  char text[8];
  std::snprintf(text, sizeof(text), "%d%%", percent_);
  canvas.setTextDatum(middle_center);
  canvas.setFont(&fonts::DejaVu40);
  canvas.setTextColor(TFT_WHITE);
  canvas.drawString(text, cx, cy + static_cast<int>(radius_ * kPercentY));

  canvas.setFont(&fonts::DejaVu18);
  canvas.setTextColor(kLabelColor);
  canvas.drawString("Brightness", cx, cy + static_cast<int>(radius_ * kLabelY));

  // Done lights up while a finger is on it.
  const bool pressed = dial_.buttonDown();
  const int buttonRadius = static_cast<int>(radius_ * dialConfig().buttonRadius);
  canvas.fillSmoothCircle(cx, cy, buttonRadius, pressed ? TFT_WHITE : kButtonColor);
  canvas.setFont(&fonts::DejaVu24);
  canvas.setTextColor(pressed ? TFT_BLACK : TFT_WHITE);
  canvas.drawString("Done", cx, cy);
}
