#include "app/App.h"

#include <cstring>

#include "patterns/registry.h"
#include "platform/Platform.h"

namespace {
constexpr uint32_t kFrameIntervalMs = 16;  // cap at roughly 60 fps

// Sound is captured at the rate the watch's audio codec is set up for. It
// gives patterns frequencies up to 8 kHz.
constexpr uint32_t kAudioSampleRate = 16000;
// Samples taken from the microphone at a time, and how many lots a frame.
// Together they cover far more than a frame's worth of sound.
constexpr size_t kAudioChunk = 256;
constexpr int kAudioChunksPerFrame = 8;

// The name the brightness is saved under, as a percentage.
constexpr char kBrightnessKey[] = "brightness";

// The name the user's name is saved under.
constexpr char kNameKey[] = "name";
}  // namespace

App& app() {
  static App instance;
  return instance;
}

bool App::begin() {
  auto& display = platform::display();
  const int w = display.width();
  const int h = display.height();

  savedBrightness_ = fx::clampBrightness(
      platform::loadSetting(kBrightnessKey, fx::kDefaultBrightnessPercent));
  applyBrightness(savedBrightness_);

  char savedName[sizeof(name_)];
  if (!platform::loadText(kNameKey, savedName, sizeof(savedName)) || !fx::cleanName(savedName, name_)) {
    fx::cleanName(fx::kDefaultName, name_);
  }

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
  nameTap_.reset();  // a finger that is down as the pattern changes is not a tap
  pattern_->begin(canvas_.width(), canvas_.height());
}

// Runs the microphone only while the active pattern uses sound, since
// listening costs power. Patterns that don't use it are left with silence.
void App::setListening(bool wanted) {
  if (wanted && !listening_) {
    audio_.reset(kAudioSampleRate);
    audioFill_ = 0;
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
    // SDL can return a partial block. Keep the analyzer current for all
    // patterns and deliver every complete 16 ms block to rhythm detectors.
    size_t offset = 0;
    while (offset < count) {
      const size_t space = kAudioChunk - audioFill_;
      const size_t take = count - offset < space ? count - offset : space;
      audio_.push(samples + offset, take);
      offset += take;
      audioFill_ += take;
      if (audioFill_ == kAudioChunk) {
        pattern_->audioBlock(static_cast<float>(kAudioChunk) / kAudioSampleRate, audio_);
        audioFill_ = 0;
      }
    }
  }
}

void App::applyBrightness(int percent) {
  if (percent == shownBrightness_) return;
  shownBrightness_ = percent;
  platform::setBrightness(fx::panelBrightness(percent));
}

// The pattern waits while the brightness screen is up, so the microphone is
// switched off until it closes.
void App::showBrightness() {
  if (!ready_ || screen_ != Screen::Pattern) return;
  screen_ = Screen::Brightness;
  setListening(false);
  brightness_.open(canvas_.width(), canvas_.height(), savedBrightness_);
  platform::logf("brightness screen open at %d%%", savedBrightness_);
}

// Saves the level only now, and only if it changed, because every save wears
// the flash a little.
void App::closeBrightness() {
  if (screen_ != Screen::Brightness) return;
  screen_ = Screen::Pattern;
  nameTap_.reset();

  const int chosen = brightness_.percent();
  applyBrightness(chosen);
  if (chosen != savedBrightness_) {
    savedBrightness_ = chosen;
    platform::saveSetting(kBrightnessKey, chosen);
    platform::logf("brightness saved at %d%%", chosen);
  }
  if (pattern_ != nullptr) setListening(pattern_->usesAudio());
}

// The pattern waits while a name is typed, as it does for brightness.
void App::showNameEditor(const char* typed) {
  if (!ready_ || screen_ != Screen::Pattern) return;
  screen_ = Screen::NameEdit;
  setListening(false);
  nameEdit_.open(canvas_.width(), canvas_.height());
  nameEdit_.type(typed);
  platform::logf("name screen open");
}

// With nothing typed there is nothing to save, so the name stays as it was.
void App::closeNameEditor(bool save) {
  if (screen_ != Screen::NameEdit) return;
  screen_ = Screen::Pattern;
  nameTap_.reset();
  if (save) setName(nameEdit_.text());
  if (pattern_ != nullptr) setListening(pattern_->usesAudio());
}

// Saves only a name that is new, because every save wears the flash a little.
void App::setName(const char* name) {
  char cleaned[sizeof(name_)];
  if (!fx::cleanName(name, cleaned) || std::strcmp(cleaned, name_) == 0) return;

  std::memcpy(name_, cleaned, sizeof(name_));
  platform::saveText(kNameKey, name_);
  platform::logf("name saved: %s", name_);

  // A Name pattern starts again, to show the new name from the beginning.
  if (pattern_ != nullptr && pattern_->usesName()) pattern_->begin(canvas_.width(), canvas_.height());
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

  const uint32_t now = platform::millis();
  const float dt = (now - lastFrameMs_) * 0.001f;
  lastFrameMs_ = now;

  const platform::Input input = platform::pollInput();
  const fx::ButtonEvent a = buttonA_.update(dt, input.buttonA);
  const fx::ButtonEvent b = buttonB_.update(dt, input.buttonB);
  const TouchInfo touch = {input.touching, input.touchX, input.touchY};

  switch (screen_) {
    case Screen::Brightness: {
      // Here touch and short presses set the level, and the panel follows.
      // B, the upper button, is brighter and A is dimmer.
      const int step = (b == fx::ButtonEvent::Click ? 1 : 0) - (a == fx::ButtonEvent::Click ? 1 : 0);
      const bool done = brightness_.update(touch, step);
      applyBrightness(brightness_.percent());
      if (done || b == fx::ButtonEvent::Hold) closeBrightness();
      break;
    }
    case Screen::NameEdit:
      // Here touch types. A press of A cancels and a press of B saves, whether
      // short or long.
      nameEdit_.update(dt, touch);
      if (a != fx::ButtonEvent::None) {
        closeNameEditor(false);
      } else if (b != fx::ButtonEvent::None) {
        closeNameEditor(true);
      }
      break;
    case Screen::Pattern: {
      const bool nameTapped = pattern_->usesName() && nameTap_.update(dt, touch.down);
      if (b == fx::ButtonEvent::Hold) {
        showBrightness();
      } else if (b == fx::ButtonEvent::Click) {
        // Only the buttons switch patterns. Touch always goes to the pattern
        // that is showing, so touching the screen to see whether a pattern
        // reacts never changes it.
        selectPattern(index_ + 1);
      } else if (a == fx::ButtonEvent::Click) {
        selectPattern(index_ + allPatterns().size() - 1);
      } else if (nameTapped) {
        showNameEditor();
      }
      break;
    }
  }

  switch (screen_) {
    case Screen::Brightness:
      brightness_.render(canvas_);
      break;
    case Screen::NameEdit:
      nameEdit_.render(canvas_);
      break;
    case Screen::Pattern: {
      if (listening_) hear();

      // Upright and still, for a pattern that does not ask and for a watch
      // with no sensor to ask.
      fx::Vec3 gravity = {0.0f, 1.0f, 0.0f};
      if (pattern_->usesMotion()) platform::readGravity(&gravity);

      const FrameInfo info = {now - startMs_, dt, frame_, touch, audio_, name_, gravity};
      pattern_->render(canvas_, info);
      if (micMissing_) drawNoMicrophone();
      break;
    }
  }
  platform::present(canvas_);
  ++frame_;

  const uint32_t spent = platform::millis() - now;
  platform::delay(spent < kFrameIntervalMs ? kFrameIntervalMs - spent : 1);
}
