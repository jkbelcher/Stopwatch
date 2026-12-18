// Exercise the real pattern and M5Canvas, including the last frame that
// remains on screen if the renderer accidentally rejects the watch size.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "fx/audio.h"
#include "patterns/OrbitsPattern.h"
#include "patterns/partypack/FunMeterPattern.h"
#include "platform/sim/demo_beat.h"

namespace {
constexpr int kFace = 466;
using Pixels = std::vector<uint16_t>;

void require(bool ok, const char* message) {
  if (ok) return;
  std::fprintf(stderr, "FAIL: %s\n", message);
  std::exit(1);
}

Pixels capture(const M5Canvas& canvas) {
  const auto* p = static_cast<const uint16_t*>(canvas.getBuffer());
  return {p, p + canvas.width() * canvas.height()};
}

void compare(const M5Canvas& sim, const M5Canvas& watch) {
  const auto* src = static_cast<const uint16_t*>(sim.getBuffer());
  const auto* dst = static_cast<const uint16_t*>(watch.getBuffer());
  const int left = (watch.width() - kFace) / 2;
  const int top = (watch.height() - kFace) / 2;
  for (int y = 0; y < watch.height(); ++y) {
    for (int x = 0; x < watch.width(); ++x) {
      const int u = x - left, v = y - top;
      const uint16_t pixel = u >= 0 && v >= 0 && u < kFace && v < kFace ? src[v * kFace + u] : 0;
      require(dst[y * watch.width() + x] == pixel, "Shifted pixels or uncleared border");
    }
  }
}

// Check each lamp separately from the needle.
enum class Source { Quiet, Laugh, Beat, Move };

void checkResponse(int size, Source source, int taps) {
  M5Canvas canvas;
  canvas.setColorDepth(16);
  require(canvas.createSprite(size, size), "Response canvas allocation");
  FunMeterPattern meter;
  meter.begin(size, size);
  fx::AudioAnalyzer audio;
  FrameInfo frame = {0, .016f, 0, {}, audio, "", {0, 1, 0}};
  DemoBeat demo(16000);
  const int pad = (size - kFace) / 2;
  for (int i = 0; i < 36; ++i) {
    frame.touch.down = (taps >= 1 && i == 10) || (taps >= 2 && i == 22);
    meter.render(canvas, frame);
    ++frame.frame;
    frame.timeMs += 16;
  }
  const Pixels rest = capture(canvas);
  auto changed = [&](int x, int y, int width, int height) {
    const auto* now = static_cast<const uint16_t*>(canvas.getBuffer());
    for (int row = 0; row < height; ++row) {
      const int offset = (pad + y + row) * size + pad + x;
      if (!std::equal(now + offset, now + offset + width, rest.data() + offset)) return true;
    }
    return false;
  };
  constexpr float tau = 6.28318530718f;
  bool laugh = false, beat = false, move = false, needle = false;
  for (int i = 0; i < 650; ++i) {
    const bool active = i < 325;
    int16_t samples[256] = {};
    if (active && source == Source::Beat) {
      for (auto& sample : samples) sample = demo.next();
    } else if (active && source == Source::Laugh) {
      // The same short harmonic bursts used in test_fun_signals.
      for (int j = 0; j < 256; ++j) {
        const float u = ((i * 256 + j) % 3200) / 16000.f;
        if (u >= .087f) continue;
        const float a = tau * (380 + 420 * u) * u;
        samples[j] = static_cast<int16_t>(7500 * std::sin(tau * .5f * u / .087f) *
            (std::sin(a) + .5f * std::sin(2 * a) + .26f * std::sin(4 * a)));
      }
    }
    audio.push(samples, 256);
    meter.audioBlock(frame.dt, audio);
    frame.gravity.y = active && source == Source::Move
                          ? 1.f + .34f * std::sin(tau * 2.f * i * frame.dt) : 1.f;
    ++frame.frame;
    frame.timeMs += 16;
    meter.render(canvas, frame);
    if (taps == 1 && source == Source::Beat && !beat && changed(223, 57, 21, 21)) {
      require(changed(110, 177, 265, 44), "Needle lagged the first beat");
    }
    laugh |= changed(126, 57, 21, 21);
    beat |= changed(223, 57, 21, 21);
    move |= changed(318, 57, 21, 21);
    // This stripe crosses the scale beyond the needle's zero position.
    if (active) needle |= changed(110, 177, 265, 44);
  }
  require(laugh == (source == Source::Laugh), "LAUGH response");
  require(beat == (source == Source::Beat), "BEAT response");
  require(move == (source == Source::Move), "MOVE response");
  require(needle == (source != Source::Quiet), "Needle response");
  require(changed(110, 177, 265, 44) == (source != Source::Quiet && taps != 1),
          "Needle must hold only in Average Max and Record Peak");
  require(!changed(110, 47, 245, 43), "Lamps must fade even while holding a reading");
}

// Approximate bass roll-off at the speaker and microphone.
struct HighPass {
  float previous = 0, output = 0;
  float filter(float x, float coefficient) {
    output = coefficient * (output + x - previous);
    previous = x;
    return output;
  }
};

void checkFilteredBeat(int size) {
  M5Canvas canvas;
  canvas.setColorDepth(16);
  require(canvas.createSprite(size, size), "Filtered beat canvas allocation");
  FunMeterPattern meter;
  meter.begin(size, size);
  fx::AudioAnalyzer audio;
  FrameInfo frame = {0, .016f, 0, {}, audio, "", {0, 1, 0}};
  meter.render(canvas, frame);
  const int pad = (size - kFace) / 2;
  const int lamp = (68 + pad) * size + 233 + pad;
  const auto* pixels = static_cast<const uint16_t*>(canvas.getBuffer());
  const auto dark = pixels[lamp];
  const int laugh = (68 + pad) * size + 136 + pad;
  const auto quiet = pixels[laugh];
  DemoBeat beat(16000);
  HighPass speaker, mic;
  int lit = 0;
  for (int i = 0; i < 500; ++i) {
    int16_t samples[256];
    for (auto& sample : samples) {
      const float x = speaker.filter(beat.next(), .936f);
      sample = static_cast<int16_t>(.25f * mic.filter(x, .927f));
    }
    audio.push(samples, 256);
    meter.audioBlock(frame.dt, audio);
    ++frame.frame;
    frame.timeMs += 16;
    meter.render(canvas, frame);
    require(pixels[laugh] == quiet, "LAUGH lit with filtered music");
    if (i >= 250 && pixels[lamp] != dark) ++lit;
  }
  require(lit > 200, "BEAT stayed dark with filtered music");
}

// Only frames without audio count toward the timeout.
void checkAudioTimeout() {
  M5Canvas canvas;
  canvas.setColorDepth(16);
  require(canvas.createSprite(kFace, kFace), "Timeout canvas allocation");
  FunMeterPattern meter;
  meter.begin(kFace, kFace);
  fx::AudioAnalyzer audio;
  FrameInfo frame = {0, .016f, 0, {}, audio, "", {0, 1, 0}};
  auto render = [&](int ms) {
    frame.dt = ms * .001f;
    frame.timeMs += ms;
    ++frame.frame;
    meter.render(canvas, frame);
  };
  render(160);
  frame.touch.down = true;
  render(16);  // Real Time
  frame.touch.down = false;
  render(16);
  const Pixels rest = capture(canvas);
  auto lit = [&]() {
    const auto* now = static_cast<const uint16_t*>(canvas.getBuffer());
    for (int y = 57; y < 78; ++y) {
      const int i = y * kFace + 223;
      if (!std::equal(now + i, now + i + 21, rest.data() + i)) return true;
    }
    return false;
  };
  DemoBeat beat(16000);
  auto feed = [&]() {
    int16_t samples[256];
    for (auto& sample : samples) sample = beat.next();
    audio.push(samples, 256);
    meter.audioBlock(.016f, audio);
  };
  for (int i = 0; i < 400; ++i) {
    feed();
    render(16);
  }
  require(lit(), "BEAT should be on before a slow frame");
  for (int i = 0; i < 8; ++i) feed();
  render(300);
  require(lit(), "A delayed frame discarded its audio");
  for (int i = 0; i < 15; ++i) render(16);
  require(lit(), "Audio cleared before 250 ms");
  render(16);
  require(!lit(), "Audio still active after 256 ms without samples");
  require(capture(canvas) == rest, "Needle lagged the audio timeout");
}
}  // namespace

int main() {
  M5Canvas sim, watch;
  sim.setColorDepth(16);
  watch.setColorDepth(16);
  require(sim.createSprite(466, 466) && watch.createSprite(468, 468), "Canvas allocation");
  fx::AudioAnalyzer audio;
  FrameInfo frame = {0, .016f, 0, {}, audio, "", {0, 1, 0}};
  OrbitsPattern orbits;
  orbits.render(watch, frame);
  const Pixels previous = capture(watch);
  FunMeterPattern a, b;
  a.begin(466, 466);
  b.begin(468, 468);
  a.render(sim, frame);
  b.render(watch, frame);
  const Pixels first = capture(watch);
  require(previous != first, "Selecting Fun Meter left Orbits frozen on the 468 x 468 canvas");
  compare(sim, watch);

  DemoBeat beat(16000);
  Pixels realTime;
  for (int i = 1; i <= 380; ++i) {
    int16_t samples[256];
    for (auto& sample : samples) sample = beat.next();
    audio.push(samples, 256);
    a.audioBlock(frame.dt, audio);
    b.audioBlock(frame.dt, audio);
    frame.frame = i;
    frame.timeMs = i * 16;
    frame.gravity.y = 1.f + .34f * std::sin(i * .016f * 12.56637f);
    frame.touch.down = i == 10 || i == 350 || i == 370;
    watch.fillScreen(TFT_WHITE);  // Every pixel must be repainted.
    a.render(sim, frame);
    b.render(watch, frame);
    compare(sim, watch);
    if (i == 10) {
      realTime = capture(watch);
      require(realTime != first, "Tap did not switch to Real Time");
    }
    if (i == 330) require(capture(watch) != realTime, "Meter stayed static with music and motion");
    if (i == 350) require(capture(watch) != first && capture(watch) != realTime, "Record Peak");
    if (i == 370) require(capture(watch) == first, "Tap did not return to Average Max");
  }
  orbits.render(watch, frame);
  b.begin(468, 468);
  b.render(watch, frame);
  require(capture(watch) == first, "Reopening Fun Meter did not reset it");
  for (int size : {466, 468}) {
    checkFilteredBeat(size);
    for (Source source : {Source::Quiet, Source::Laugh, Source::Beat, Source::Move}) {
      for (int taps = 0; taps < 3; ++taps) checkResponse(size, source, taps);
    }
  }
  checkAudioTimeout();
  std::puts("PASS: BEAT lamp with bass-filtered music at 466 and 468");
  std::puts("PASS: audio timeout with and without queued blocks");
  std::puts("PASS: isolated lamp and needle responses, all modes at 466 and 468");
  std::puts("PASS: Orbits to Fun Meter, 381 matching frames at 466 and 468, all modes and re-entry");
}
