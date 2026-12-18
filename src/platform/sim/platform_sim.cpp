// Platform implementation for the desktop simulator. Built only by the `sim`
// environment.
#include <M5GFX.h>  // also brings in SDL

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <optional>
#include <string>

#include "platform/Platform.h"
#include "platform/sim/demo_beat.h"
#include "platform/sim/sim_keys.h"

namespace {

// Matches the watch panel: 466 x 466, round.
constexpr int kPanelSize = 466;

// When the simulator started, for STOPWATCH_SHAKE.
uint32_t startMs = 0;

// The window can be turned a quarter turn at a time with the R and L keys,
// which is M5GFX's doing. It keeps how far to itself, so this lets it out.
class SimPanel : public lgfx::Panel_sdl {
 public:
  // Clockwise, in degrees. It moves smoothly from one quarter turn to the
  // next.
  int turnDegrees() const { return static_cast<int>(monitor.frame_angle); }
};

class SimDisplay : public lgfx::LGFX_Device {
 public:
  SimDisplay() {
    auto panelCfg = panel_.config();
    panelCfg.memory_width = panelCfg.panel_width = kPanelSize;
    panelCfg.memory_height = panelCfg.panel_height = kPanelSize;
    panelCfg.bus_shared = false;
    panel_.config(panelCfg);
    panel_.setWindowTitle("Stopwatch simulator");

    auto touchCfg = touch_.config();
    touchCfg.x_min = 0;
    touchCfg.x_max = kPanelSize - 1;
    touchCfg.y_min = 0;
    touchCfg.y_max = kPanelSize - 1;
    touchCfg.bus_shared = false;
    touch_.config(touchCfg);
    panel_.touch(&touch_);

    setPanel(&panel_);
  }

  int turnDegrees() const { return panel_.turnDegrees(); }

 private:
  SimPanel panel_;
  lgfx::Touch_sdl touch_;
};

SimDisplay& simDisplay() {
  static SimDisplay instance;
  return instance;
}

// Settings are kept as "name=value" lines in this file, beside the build
// output, which git already ignores. The path is relative: the simulator is
// run from the project folder.
constexpr char kSettingsPath[] = ".pio/sim-settings.txt";

// Screenshots show the defaults whatever has been saved, and save nothing.
bool settingsInUse() { return std::getenv("STOPWATCH_SHOT") == nullptr; }

// Every value is kept as text; a number is read out of its text when asked for.
std::map<std::string, std::string> readSettings() {
  std::map<std::string, std::string> settings;
  std::FILE* f = std::fopen(kSettingsPath, "r");
  if (f == nullptr) return settings;

  char line[128];
  while (std::fgets(line, sizeof(line), f) != nullptr) {
    line[std::strcspn(line, "\r\n")] = '\0';
    char* equals = std::strchr(line, '=');
    if (equals == nullptr) continue;
    *equals = '\0';
    settings[line] = equals + 1;
  }
  std::fclose(f);
  return settings;
}

void writeSetting(const char* key, const std::string& value) {
  auto settings = readSettings();
  settings[key] = value;

  std::FILE* f = std::fopen(kSettingsPath, "w");
  if (f == nullptr) {
    platform::logf("could not save setting %s to %s", key, kSettingsPath);
    return;
  }
  for (const auto& entry : settings) std::fprintf(f, "%s=%s\n", entry.first.c_str(), entry.second.c_str());
  std::fclose(f);
}

// Blacks out everything outside the inscribed circle, so the simulator and
// its screenshots show what is actually visible on the round panel.
void maskToCircle(M5Canvas& canvas) {
  const int w = canvas.width();
  const int h = canvas.height();
  const float radius = (w < h ? w : h) * 0.5f;
  const float cx = w * 0.5f;
  const float cy = h * 0.5f;

  for (int y = 0; y < h; ++y) {
    const float dy = y + 0.5f - cy;
    const float span2 = radius * radius - dy * dy;
    const int half = span2 > 0.0f ? static_cast<int>(std::sqrt(span2)) : 0;
    const int left = static_cast<int>(cx) - half;
    const int right = static_cast<int>(cx) + half;
    if (left > 0) canvas.drawFastHLine(0, y, left, TFT_BLACK);
    if (right < w) canvas.drawFastHLine(right, y, w - right, TFT_BLACK);
  }
}

// The simulator's microphone is the computer's, through SDL, or else the drum
// loop in DemoBeat. At most one of these two is in use at a time.
SDL_AudioDeviceID micDevice = 0;
std::optional<DemoBeat> demoBeat;
uint32_t micRate = 0;
uint64_t demoStartedUs = 0;
uint64_t demoSamplesPlayed = 0;

// True if the drum loop should stand in for the microphone: when asked for
// with STOPWATCH_MIC=demo, and unless told otherwise when saving a screenshot,
// so that screenshots don't depend on what the room sounds like.
bool wantDemoBeat() {
  const char* choice = std::getenv("STOPWATCH_MIC");
  if (choice != nullptr && *choice != '\0') return std::strcmp(choice, "demo") == 0;
  return std::getenv("STOPWATCH_SHOT") != nullptr;
}

bool openMicrophone(uint32_t sampleRate) {
  if (SDL_WasInit(SDL_INIT_AUDIO) == 0 && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return false;

  SDL_AudioSpec want;
  SDL_zero(want);
  want.freq = static_cast<int>(sampleRate);
  want.format = AUDIO_S16SYS;
  want.channels = 1;
  want.samples = 256;
  // With no callback, SDL queues what it captures until micRead() takes it.
  // No changes to the format are allowed, so SDL converts from whatever the
  // microphone provides.
  micDevice = SDL_OpenAudioDevice(nullptr, SDL_TRUE, &want, nullptr, 0);
  if (micDevice == 0) return false;
  SDL_PauseAudioDevice(micDevice, 0);
  return true;
}

// The most sound kept waiting for the app: a quarter of a second.
uint32_t backlogLimit() { return micRate / 4; }

}  // namespace

namespace platform {

void begin() {
  startMs = static_cast<uint32_t>(lgfx::millis());
  simDisplay().init();
}

lgfx::LGFX_Device& display() { return simDisplay(); }

Input pollInput() {
  lgfx::touch_point_t point;
  const bool touching = simDisplay().getTouch(&point, 1) > 0;

  Input input;
  input.buttonA = !lgfx::gpio_in(sim::kPinLeft);
  input.buttonB = !lgfx::gpio_in(sim::kPinRight);
  input.touching = touching;
  if (touching) {
    input.touchX = point.x;
    input.touchY = point.y;
  }
  return input;
}

void present(M5Canvas& canvas) {
  maskToCircle(canvas);
  canvas.pushSprite(&simDisplay(), 0, 0);
}

void setBrightness(uint8_t level) {
  static int shown = -1;
  if (level == shown) return;
  shown = level;
  logf("brightness %d of 255", level);
}

int loadSetting(const char* key, int fallback) {
  if (!settingsInUse()) return fallback;
  const auto settings = readSettings();
  const auto found = settings.find(key);
  if (found == settings.end()) return fallback;
  return static_cast<int>(std::strtol(found->second.c_str(), nullptr, 10));
}

void saveSetting(const char* key, int value) {
  if (settingsInUse()) writeSetting(key, std::to_string(value));
}

bool loadText(const char* key, char* out, size_t size) {
  if (size == 0) return false;
  out[0] = '\0';
  if (!settingsInUse()) return false;

  const auto settings = readSettings();
  const auto found = settings.find(key);
  if (found == settings.end() || found->second.empty() || found->second.size() >= size) return false;
  std::memcpy(out, found->second.c_str(), found->second.size() + 1);
  return true;
}

void saveText(const char* key, const char* text) {
  if (settingsInUse()) writeSetting(key, text);
}

bool micStart(uint32_t sampleRate) {
  micStop();
  micRate = sampleRate;

  if (!wantDemoBeat()) {
    if (openMicrophone(sampleRate)) return true;
    // A live calibration run should never score the demo loop by accident.
    const char* choice = std::getenv("STOPWATCH_MIC");
    if (choice && std::strcmp(choice, "real") == 0) {
      logf("microphone unavailable (%s)", SDL_GetError());
      return false;
    }
    logf("no microphone to listen to (%s), so playing the demo beat", SDL_GetError());
  }
  demoBeat.emplace(sampleRate);
  demoStartedUs = lgfx::micros();
  demoSamplesPlayed = 0;
  return true;
}

void micStop() {
  if (micDevice != 0) {
    SDL_CloseAudioDevice(micDevice);
    micDevice = 0;
  }
  demoBeat.reset();
}

size_t micRead(int16_t* samples, size_t maxSamples) {
  if (micDevice != 0) {
    if (SDL_GetQueuedAudioSize(micDevice) > backlogLimit() * sizeof(int16_t)) {
      SDL_ClearQueuedAudio(micDevice);  // the app fell behind: start again from now
    }
    const uint32_t bytes = SDL_DequeueAudio(
        micDevice, samples, static_cast<uint32_t>(maxSamples * sizeof(int16_t)));
    return bytes / sizeof(int16_t);
  }

  if (demoBeat) {
    // Hands over as much of the loop as a microphone would have heard by now.
    const uint64_t due = (lgfx::micros() - demoStartedUs) * micRate / 1000000u;
    uint64_t owed = due - demoSamplesPlayed;
    if (owed > backlogLimit()) {  // the app fell behind: skip what it missed
      owed = backlogLimit();
      demoSamplesPlayed = due - owed;
    }
    const size_t count = owed < maxSamples ? static_cast<size_t>(owed) : maxSamples;
    for (size_t i = 0; i < count; ++i) samples[i] = demoBeat->next();
    demoSamplesPlayed += count;
    return count;
  }
  return 0;
}

// The watch is held upright and turned as far as the window has been, so
// what is pulled falls toward the bottom of the computer's screen whichever
// way up the window is.
//
// Space lays it flat on its back instead, or stands it up again. While it is
// flat, holding T, F, G or H tilts it so that things roll toward the top,
// left, bottom or right of the computer's screen. STOPWATCH_TILT=<x>,<y> has
// it lie flat from the start, tilted so that things are pulled (x, y) g
// along its own screen.
bool readGravity(fx::Vec3* gravity) {
  static const float extra = [] {
    const char* turn = std::getenv("STOPWATCH_TURN");
    return turn != nullptr ? std::strtof(turn, nullptr) : 0.0f;
  }();
  const float turn = (static_cast<float>(simDisplay().turnDegrees()) + extra) * (3.14159265f / 180.0f);
  *gravity = {std::sin(turn), std::cos(turn), 0.0f};

  static float baseTiltX = 0.0f;
  static float baseTiltY = 0.0f;
  static bool flat = [] {
    const char* text = std::getenv("STOPWATCH_TILT");
    if (text == nullptr) return false;
    char* end = nullptr;
    baseTiltX = std::strtof(text, &end);
    if (end != text && *end == ',') baseTiltY = std::strtof(end + 1, nullptr);
    return true;
  }();
  static bool spaceWasDown = false;
  const bool spaceDown = !lgfx::gpio_in(sim::kPinFlat);
  if (spaceDown && !spaceWasDown) flat = !flat;
  spaceWasDown = spaceDown;

  // The keys tilt it about 7 degrees, easing over to it as a hand would.
  constexpr float kKeyTilt = 0.12f;
  static float keyTiltX = 0.0f;
  static float keyTiltY = 0.0f;
  static uint32_t lastMs = static_cast<uint32_t>(lgfx::millis());
  const uint32_t nowMs = static_cast<uint32_t>(lgfx::millis());
  const float step = std::fmin(static_cast<float>(nowMs - lastMs) * 0.001f, 0.1f);
  lastMs = nowMs;
  float wantX = (!lgfx::gpio_in(sim::kPinTiltRight) ? 1.0f : 0.0f) - (!lgfx::gpio_in(sim::kPinTiltLeft) ? 1.0f : 0.0f);
  float wantY = (!lgfx::gpio_in(sim::kPinTiltDown) ? 1.0f : 0.0f) - (!lgfx::gpio_in(sim::kPinTiltUp) ? 1.0f : 0.0f);
  const float want = std::sqrt(wantX * wantX + wantY * wantY);
  if (want > 0.0f) {
    wantX *= kKeyTilt / want;
    wantY *= kKeyTilt / want;
  }
  const float ease = 1.0f - std::exp(-step / 0.12f);
  keyTiltX += (wantX - keyTiltX) * ease;
  keyTiltY += (wantY - keyTiltY) * ease;

  if (flat) {
    // The keys go by the computer's screen, so they are turned with the
    // window onto the watch's own screen.
    const float c = std::cos(turn);
    const float s = std::sin(turn);
    const float x = baseTiltX + keyTiltX * c + keyTiltY * s;
    const float y = baseTiltY - keyTiltX * s + keyTiltY * c;
    *gravity = {x, y, std::sqrt(std::fmax(0.0f, 1.0f - x * x - y * y))};
  }

  // STOPWATCH_SHAKE=<from>-<to> shakes it between those times, in seconds
  // since the simulator started.
  static float shakeFrom = 0.0f;
  static float shakeTo = 0.0f;
  static const bool shakeAsked = [] {
    const char* text = std::getenv("STOPWATCH_SHAKE");
    if (text == nullptr) return false;
    char* end = nullptr;
    shakeFrom = std::strtof(text, &end);
    if (end == text || *end != '-') return false;
    shakeTo = std::strtof(end + 1, nullptr);
    return shakeTo > shakeFrom;
  }();
  const float seconds = static_cast<float>(static_cast<uint32_t>(lgfx::millis()) - startMs) * 0.001f;
  // Hold D for a regular bounce. Feed the accelerometer input, leaving
  // detection and scoring identical to the device.
  if (!lgfx::gpio_in(sim::kPinDance)) {
    const float phase = 2.0f * 3.14159265f * 2.0f * seconds;
    gravity->x += 0.16f * std::cos(phase);
    gravity->y += 0.34f * std::sin(phase);
  }
  const bool shaking = !lgfx::gpio_in(sim::kPinShake) || (shakeAsked && seconds >= shakeFrom && seconds < shakeTo);
  if (shaking) {
    // About as hard as a hand shakes a watch: side to side, and up and down,
    // a few times a second.
    constexpr float kTwoPi = 2.0f * 3.14159265f;
    gravity->x += 2.2f * std::sin(kTwoPi * 4.5f * seconds);
    gravity->y += 1.3f * std::sin(kTwoPi * 3.2f * seconds + 1.0f);
  }
  return true;
}

uint32_t millis() { return static_cast<uint32_t>(lgfx::millis()); }

void delay(uint32_t ms) { lgfx::delay(ms); }

void logf(const char* format, ...) {
  va_list args;
  va_start(args, format);
  std::vprintf(format, args);
  va_end(args);
  std::printf("\n");
  std::fflush(stdout);
}

void startJob(void (*job)(void*), void* context) { job(context); }

void waitForJob() {}

}  // namespace platform
