#include "patterns/NamePlinkoPattern.h"

#include <cmath>
#include <cstring>

#include "fx/color.h"

namespace {

// Sizes are in pixels on the watch's 466 pixel screen and scale with others.
constexpr float kWatchSize = 466.0f;

// Where the name waits, as fractions of the screen: the height of the row,
// and the most width it may take, which fits inside the circle up there.
constexpr float kStartY = 0.22f;
constexpr float kStartSpan = 0.70f;

// The name is set in large letters if it fits in that width, else small ones.
constexpr float kLargeGap = 5.0f;      // extra room between letters
constexpr float kSmallGap = 4.0f;
constexpr float kLargeRadius = 17.0f;  // how big a letter is to the pins
constexpr float kSmallRadius = 11.0f;

constexpr float kFadeTime = 0.25f;  // seconds the name takes to appear
constexpr float kHoldTime = 1.1f;   // seconds it waits to be read, fade included
constexpr float kRestTime = 0.4f;   // seconds the board is empty between rounds
// A round ends by now whatever happens, so the pattern cannot stop for good.
constexpr float kDropLimit = 12.0f;

// The longest step taken in one frame. fx::Plinko has the same limit.
constexpr float kMaxStep = 0.05f;

constexpr float kHueStepPerRound = 0.13f;
constexpr float kPinValue = 0.38f;  // how bright an unlit pin is

}  // namespace

void NamePlinkoPattern::begin(int width, int height) {
  scale_ = (width < height ? width : height) / kWatchSize;

  config_ = fx::PlinkoConfig();
  config_.width = static_cast<float>(width);
  config_.height = static_cast<float>(height);
  config_.firstRowY = height * 0.36f;
  config_.lastRowY = height * 0.945f;
  config_.pinSpacing *= scale_;
  config_.rowSpacing *= scale_;
  config_.pinRadius *= scale_;
  config_.edgeMargin *= scale_;
  config_.gravity *= scale_;
  config_.nudge *= scale_;

  phase_ = Phase::Start;
  phaseTime_ = 0.0f;
}

// Puts the letters of `name` at the top, set as a word so that it can be
// read, ready to fall. A space keeps its place but is not a ball.
void NamePlinkoPattern::startRound(M5Canvas& canvas, const char* name) {
  int length = static_cast<int>(std::strlen(name));
  if (length > fx::Plinko::kMaxBalls) length = fx::Plinko::kMaxBalls;
  nameLength_ = length > 0 ? length : 1;

  // How wide each letter is in a font, and the whole name with its gaps.
  float widths[fx::Plinko::kMaxBalls];
  const auto measure = [&](const lgfx::IFont* font, float gap) {
    canvas.setFont(font);
    float total = gap * static_cast<float>(nameLength_ - 1);
    for (int i = 0; i < length; ++i) {
      const char text[2] = {name[i], '\0'};
      widths[i] = static_cast<float>(canvas.textWidth(text));
      total += widths[i];
    }
    return total;
  };

  const float span = config_.width * kStartSpan;
  float gap = kLargeGap * scale_;
  float total = measure(&fonts::DejaVu40, gap);
  small_ = total > span;
  if (small_) {
    gap = kSmallGap * scale_;
    total = measure(&fonts::DejaVu24, gap);
  }
  // A name too wide even then is closed up to fit.
  const float squeeze = total > span ? span / total : 1.0f;

  config_.ballRadius = (small_ ? kSmallRadius : kLargeRadius) * scale_;
  board_.begin(config_);
  board_.clear(round_ * 2654435761u + 1u);

  float left = config_.width * 0.5f - total * squeeze * 0.5f;
  for (int i = 0; i < length; ++i) {
    const float x = left + widths[i] * squeeze * 0.5f;
    left += (widths[i] + gap) * squeeze;
    if (name[i] == ' ') continue;
    const int ball = board_.addBall(x, config_.height * kStartY);
    if (ball < 0) break;
    letter_[ball] = name[i];
    place_[ball] = static_cast<uint8_t>(i);
  }

  phase_ = Phase::Hold;
  phaseTime_ = 0.0f;
  ++round_;
}

void NamePlinkoPattern::render(M5Canvas& canvas, const FrameInfo& frame) {
  float dt = frame.dt;
  if (!(dt > 0.0f)) dt = 0.0f;
  if (dt > kMaxStep) dt = kMaxStep;

  if (phase_ == Phase::Start) startRound(canvas, frame.name);
  phaseTime_ += dt;
  switch (phase_) {
    case Phase::Start:
      break;
    case Phase::Hold:
      if (phaseTime_ >= kHoldTime) {
        phase_ = Phase::Drop;
        phaseTime_ = 0.0f;
      }
      break;
    case Phase::Drop:
      board_.step(dt);
      if (board_.finished() || phaseTime_ >= kDropLimit) {
        phase_ = Phase::Rest;
        phaseTime_ = 0.0f;
      }
      break;
    case Phase::Rest:
      if (phaseTime_ >= kRestTime) startRound(canvas, frame.name);
      break;
  }

  canvas.fillScreen(TFT_BLACK);

  // Each letter keeps one colour all the way down. The colours run through
  // the rainbow along the name and move round a little every round.
  const float firstHue = round_ * kHueStepPerRound;
  const auto hueOf = [&](int ball) { return firstHue + place_[ball] / static_cast<float>(nameLength_); };

  const int pinRadius = static_cast<int>(std::lround(config_.pinRadius));
  for (int i = 0; i < board_.pinCount(); ++i) {
    const fx::Plinko::Pin& p = board_.pin(i);
    // Grey when unlit; the colour of the letter that hit it while it glows.
    const bool lit = p.glow > 0.0f && p.hitBy >= 0;
    const uint16_t color = lit ? fx::hsv565(hueOf(p.hitBy), 0.8f * p.glow, kPinValue + (1.0f - kPinValue) * p.glow)
                               : fx::hsv565(0.0f, 0.0f, kPinValue);
    canvas.fillCircle(static_cast<int>(std::lround(p.x)), static_cast<int>(std::lround(p.y)),
                      pinRadius + (p.glow > 0.5f ? 1 : 0), color);
  }

  const float shown = phase_ == Phase::Hold && phaseTime_ < kFadeTime ? phaseTime_ / kFadeTime : 1.0f;
  canvas.setFont(small_ ? &fonts::DejaVu24 : &fonts::DejaVu40);
  canvas.setTextDatum(middle_center);
  for (int i = 0; i < board_.ballCount(); ++i) {
    const fx::Plinko::Ball& b = board_.ball(i);
    if (b.gone) continue;
    const char text[2] = {letter_[i], '\0'};
    canvas.setTextColor(fx::hsv565(hueOf(i), 0.75f, shown));
    canvas.drawString(text, static_cast<int>(std::lround(b.x)), static_cast<int>(std::lround(b.y)));
  }
}
