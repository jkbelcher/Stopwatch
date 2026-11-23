#include "app/App.h"

#include "patterns/registry.h"
#include "platform/Platform.h"

namespace {
constexpr uint32_t kFrameIntervalMs = 16;  // cap at roughly 60 fps
constexpr uint32_t kNameShownMs = 1500;    // how long the pattern name stays up

// Sound is captured at the rate the watch's audio codec is set up for. It
// gives patterns frequencies up to 8 kHz.
constexpr uint32_t kAudioSampleRate = 16000;
// Samples taken from the microphone at a time, and how many lots a frame.
// Together they cover far more than a frame's worth of sound.
constexpr size_t kAudioChunk = 256;
constexpr int kAudioChunksPerFrame = 8;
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
  platform::logf("pattern %u: %s", static_cast<unsigned>(index_), pattern_->name());
  setListening(pattern_->usesAudio());
  pattern_->begin(canvas_.width(), canvas_.height());
  selectedAtMs_ = platform::millis();
}

// Runs the microphone only while the active pattern uses sound, since
// listening costs power. Patterns that don't use it are left with silence.
void App::setListening(bool wanted) {
  if (wanted && !listening_) {
    audio_.reset(kAudioSampleRate);
    listening_ = platform::micStart(kAudioSampleRate);
    platform::logf(listening_ ? "microphone on" : "microphone would not start");
  } else if (!wanted && listening_) {
    platform::micStop();
    audio_.reset(kAudioSampleRate);
    listening_ = false;
    platform::logf("microphone off");
  }
  micMissing_ = wanted && !listening_;
}

// Passes on what the microphone has captured since the last frame.
void App::hear() {
  int16_t samples[kAudioChunk];
  for (int i = 0; i < kAudioChunksPerFrame; ++i) {
    const size_t count = platform::micRead(samples, kAudioChunk);
    if (count == 0) break;
    audio_.push(samples, count);
  }
}

void App::drawPatternName() {
  canvas_.setFont(&fonts::Font4);
  canvas_.setTextDatum(middle_center);
  canvas_.setTextColor(TFT_WHITE);
  canvas_.drawString(pattern_->name(), canvas_.width() / 2, canvas_.height() * 4 / 5);
}

// Says why a pattern that uses sound is not reacting to any.
void App::drawNoMicrophone() {
  canvas_.setFont(&fonts::Font4);
  canvas_.setTextDatum(middle_center);
  canvas_.setTextColor(TFT_WHITE, TFT_BLACK);
  canvas_.drawString("No microphone", canvas_.width() / 2, canvas_.height() / 2);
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

  if (listening_) hear();

  const uint32_t now = platform::millis();
  const FrameInfo info = {
      now - startMs_,
      (now - lastFrameMs_) * 0.001f,
      frame_,
      {input.touching, input.touchX, input.touchY},
      audio_,
  };
  lastFrameMs_ = now;

  pattern_->render(canvas_, info);
  if (micMissing_) drawNoMicrophone();
  if (now - selectedAtMs_ < kNameShownMs) drawPatternName();
  platform::present(canvas_);
  ++frame_;

  const uint32_t spent = platform::millis() - now;
  platform::delay(spent < kFrameIntervalMs ? kFrameIntervalMs - spent : 1);
}
