#include "app/NameEditScreen.h"

#include <cmath>

#include "fx/color.h"
#include "fx/keyboard.h"

namespace {

// Where things sit above the keyboard, in fractions of the screen's radius
// from its centre. The keyboard's own place is in fx/keyboard.cpp.
constexpr float kHintY = -0.83f;
constexpr float kTextY = -0.59f;
constexpr float kLineY = -0.45f;
constexpr float kLineHalfWidth = 0.62f;
constexpr float kTextMaxWidth = 1.36f;  // the most room the text may take

// The cursor is lit for the first half of each blink.
constexpr float kBlinkTime = 1.0f;

// A finger has to be off the screen this long between keys. It is short, so
// that a double letter typed quickly is two letters.
constexpr float kKeyClearTime = 0.04f;

constexpr uint16_t kKeyColor = fx::rgb565(48, 48, 52);
constexpr uint16_t kLabelColor = fx::rgb565(150, 150, 156);
constexpr uint16_t kFaintColor = fx::rgb565(84, 84, 90);
constexpr uint16_t kAccentColor = fx::rgb565(255, 190, 70);

fx::TapConfig tapConfig() {
  fx::TapConfig c;
  c.clearTime = kKeyClearTime;
  return c;
}

}  // namespace

void NameEditScreen::open(int width, int height) {
  cx_ = width * 0.5f;
  cy_ = height * 0.5f;
  radius_ = (width < height ? width : height) * 0.5f;
  if (radius_ < 1.0f) radius_ = 1.0f;

  entry_.clear();
  tap_ = fx::TapDetector(tapConfig());
  pressed_ = -1;
  blink_ = 0.0f;
}

void NameEditScreen::update(float dt, const TouchInfo& touch) {
  if (dt > 0.0f) blink_ = std::fmod(blink_ + dt, kBlinkTime);

  const bool tapped = tap_.update(dt, touch.down);
  if (!touch.down) pressed_ = -1;
  if (!tapped) return;

  pressed_ = fx::keyAt((touch.x - cx_) / radius_, (touch.y - cy_) / radius_);
  // The cursor shows steadily just after a key, as it does on a phone.
  if (pressed_ >= 0 && entry_.press(fx::key(pressed_))) blink_ = 0.0f;
}

void NameEditScreen::type(const char* text) {
  if (text == nullptr) return;
  for (const char* p = text; *p != '\0'; ++p) entry_.type(*p);
}

void NameEditScreen::drawKey(M5Canvas& canvas, const fx::Key& key, bool pressed) const {
  const float scale = radius_ / 233.0f;  // sizes below are for the watch's screen
  const int gap = 2;                     // each key gives this much on every side
  const int w = static_cast<int>(std::lround(key.w * radius_)) - 2 * gap;
  const int h = static_cast<int>(std::lround(key.h * radius_)) - 2 * gap;
  const int mx = static_cast<int>(std::lround(cx_ + key.x * radius_));
  const int my = static_cast<int>(std::lround(cy_ + key.y * radius_));

  // Shift stays lit while the next letter will be a capital.
  const bool lit = key.kind == fx::KeyKind::Shift && entry_.shift();
  const uint16_t face = pressed ? TFT_WHITE : (lit ? kAccentColor : kKeyColor);
  const uint16_t ink = (pressed || lit) ? TFT_BLACK : TFT_WHITE;
  canvas.fillRoundRect(mx - w / 2, my - h / 2, w, h, static_cast<int>(8 * scale), face);

  const int a = static_cast<int>(std::lround(10 * scale));  // half the size of an arrow
  switch (key.kind) {
    case fx::KeyKind::Shift:  // an arrow pointing up
      canvas.fillTriangle(mx, my - a, mx - a, my, mx + a, my, ink);
      canvas.fillRect(mx - a / 2 + 1, my, a - 2, a - 1, ink);
      break;
    case fx::KeyKind::Backspace:  // an arrow pointing left
      canvas.fillTriangle(mx - a - 1, my, mx - 1, my - a + 1, mx - 1, my + a - 1, ink);
      canvas.fillRect(mx - 1, my - 2, a + 3, 5, ink);
      break;
    case fx::KeyKind::Char:
      if (key.ch == ' ') {
        canvas.setFont(&fonts::DejaVu12);
        canvas.setTextColor(pressed ? TFT_BLACK : kLabelColor);
        canvas.drawString("space", mx, my);
      } else {
        const bool capital = entry_.shift() && key.ch >= 'a' && key.ch <= 'z';
        const char label[2] = {capital ? static_cast<char>(key.ch - 'a' + 'A') : key.ch, '\0'};
        canvas.setFont(&fonts::DejaVu24);
        canvas.setTextColor(ink);
        canvas.drawString(label, mx, my);
      }
      break;
  }
}

void NameEditScreen::render(M5Canvas& canvas) const {
  const int cx = static_cast<int>(cx_);
  const int cy = static_cast<int>(cy_);
  const bool typed = entry_.length() > 0;

  canvas.fillScreen(TFT_BLACK);

  // What the two buttons do here. Saving is faint until there is something
  // to save.
  const int hintY = cy + static_cast<int>(radius_ * kHintY);
  const int hintGap = static_cast<int>(radius_ * 0.07f);
  canvas.setFont(&fonts::DejaVu12);
  canvas.setTextDatum(middle_right);
  canvas.setTextColor(kLabelColor);
  canvas.drawString("A cancel", cx - hintGap, hintY);
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(typed ? TFT_WHITE : kFaintColor);
  canvas.drawString("B save", cx + hintGap, hintY);

  // The name so far, in the largest of the two sizes that fits, with the
  // cursor after it.
  const int textY = cy + static_cast<int>(radius_ * kTextY);
  canvas.setTextDatum(middle_center);
  canvas.setFont(&fonts::DejaVu40);
  if (canvas.textWidth(entry_.text()) > static_cast<int>(radius_ * kTextMaxWidth)) {
    canvas.setFont(&fonts::DejaVu24);
  }
  const int textWidth = typed ? canvas.textWidth(entry_.text()) : 0;
  const int textHeight = canvas.fontHeight();
  canvas.setTextColor(TFT_WHITE);
  if (typed) canvas.drawString(entry_.text(), cx, textY);
  if (blink_ < kBlinkTime * 0.5f && !entry_.full()) {
    const int cursorHeight = textHeight * 3 / 4;
    canvas.fillRect(cx + textWidth / 2 + 3, textY - cursorHeight / 2, 3, cursorHeight, kAccentColor);
  }

  const int lineHalf = static_cast<int>(radius_ * kLineHalfWidth);
  canvas.fillRect(cx - lineHalf, cy + static_cast<int>(radius_ * kLineY), lineHalf * 2, 2, kKeyColor);

  for (int i = 0; i < fx::keyCount(); ++i) drawKey(canvas, fx::key(i), i == pressed_);
}
