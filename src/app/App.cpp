#include "app/App.h"

#include "patterns/registry.h"
#include "platform/Platform.h"

namespace {
constexpr uint32_t kFrameIntervalMs = 16;  // cap at roughly 60 fps
constexpr uint32_t kNameShownMs = 1500;    // how long the pattern name stays up
}  // namespace

App& app() {
  static App instance;
  return instance;
}

bool App::begin() {
  auto& display = platform::display();
  const int w = display.width();
  const int h = display.height();

  // A full-screen 16-bit canvas is too big for internal RAM on the device,
  // so it lives in PSRAM. On the simulator this is ordinary heap memory.
  canvas_.setColorDepth(16);
  canvas_.setPsram(true);
  if (canvas_.createSprite(w, h) == nullptr) {
    display.fillScreen(TFT_BLACK);
    display.setTextDatum(middle_center);
    display.drawString("Canvas allocation failed", w / 2, h / 2);
    platform::logf("canvas %dx%d allocation failed", w, h);
    return false;
  }

  startMs_ = platform::millis();
  lastFrameMs_ = startMs_;
  ready_ = true;
  selectPattern(0);
  platform::logf("ready: %dx%d, %u patterns", w, h, static_cast<unsigned>(allPatterns().size()));
  return true;
}

void App::selectPattern(size_t index) {
  const auto& patterns = allPatterns();
  if (!ready_ || patterns.empty()) return;

  index_ = index % patterns.size();
  pattern_ = patterns[index_];
  pattern_->begin(canvas_.width(), canvas_.height());
  selectedAtMs_ = platform::millis();
  platform::logf("pattern %u: %s", static_cast<unsigned>(index_), pattern_->name());
}

void App::drawPatternName() {
  canvas_.setFont(&fonts::Font4);
  canvas_.setTextDatum(middle_center);
  canvas_.setTextColor(TFT_WHITE);
  canvas_.drawString(pattern_->name(), canvas_.width() / 2, canvas_.height() * 4 / 5);
}

void App::update() {
  if (!ready_ || pattern_ == nullptr) {
    platform::delay(50);
    return;
  }

  // Only the buttons switch patterns. Touch always goes to the pattern that
  // is showing, so touching the screen to see whether a pattern reacts never
  // changes it.
  const platform::Input input = platform::pollInput();
  if (input.next) {
    selectPattern(index_ + 1);
  } else if (input.prev) {
    selectPattern(index_ + allPatterns().size() - 1);
  }

  const uint32_t now = platform::millis();
  const FrameInfo info = {
      now - startMs_,
      (now - lastFrameMs_) * 0.001f,
      frame_,
      {input.touching, input.touchX, input.touchY},
  };
  lastFrameMs_ = now;

  pattern_->render(canvas_, info);
  if (now - selectedAtMs_ < kNameShownMs) drawPatternName();
  platform::present(canvas_);
  ++frame_;

  const uint32_t spent = platform::millis() - now;
  platform::delay(spent < kFrameIntervalMs ? kFrameIntervalMs - spent : 1);
}
