#include "patterns/partypack/FunMeterPattern.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "fx/color.h"
#include "patterns/partypack/FunMeterArt.h"

// Read-only, packed artwork. The same data is linked into the simulator
// and the watch. Flash holds the face, three legends and three lit jewels.
#ifdef __APPLE__
asm(".pushsection __TEXT,__const\n.balign 4\n_funMeterArt:\n"
    ".incbin \"src/patterns/partypack/FunMeter.rgb565\"\n.popsection\n");
#else
asm(".pushsection .rodata.funMeterArt,\"a\"\n.balign 4\nfunMeterArt:\n"
    ".incbin \"src/patterns/partypack/FunMeter.rgb565\"\n.popsection\n");
#endif
extern "C" const uint16_t funMeterArt[];

namespace {

using Mode = fx::FunMeter::Mode;
using fx::rgb565;

constexpr int kSize = 466;
constexpr int kLamps[] = {136, 233, 328};
constexpr int kLampSize = 43;
constexpr int kLabelW = 182, kLabelH = 26;
constexpr int kLabels = kSize * kSize;
constexpr int kJewels = kLabels + 3 * kLabelW * kLabelH;

// M5GFX exposes a 468 x 468 canvas on the StopWatch. The simulator and the
// packed artwork use 466 x 466. Keep artwork coordinates independent of the
// destination row width, including when restoring the background each frame.
struct Face {
  uint16_t* pixels;
  int stride, left, top;

  uint16_t* row(int y) const { return pixels + (top + y) * stride + left; }

  void restore(int height) const {
    if (stride == kSize && height == kSize) {
      std::memcpy(pixels, funMeterArt, kSize * kSize * sizeof(uint16_t));
      return;
    }
    std::fill_n(pixels, top * stride, 0);
    for (int y = 0; y < kSize; ++y) {
      auto* dst = row(y);
      std::fill_n(dst - left, left, 0);
      std::memcpy(dst, funMeterArt + y * kSize, kSize * sizeof(uint16_t));
      std::fill_n(dst + kSize, stride - left - kSize, 0);
    }
    std::fill(pixels + (top + kSize) * stride, pixels + height * stride, 0);
  }
};

// M5Canvas stores its 16-bit pixels in display order on both targets.
uint16_t native(uint16_t c) { return __builtin_bswap16(c); }

uint16_t blend(uint16_t from, uint16_t to, int opacity) {
  // Expand 565 into two lanes so adjacent channels never carry into each other.
  constexpr uint32_t mask = 0x07e0f81f;
  uint32_t a = (from | (uint32_t(from) << 16)) & mask;
  uint32_t b = (to | (uint32_t(to) << 16)) & mask;
  uint32_t mix = ((a * (32 - opacity) + b * opacity) >> 5) & mask;
  return static_cast<uint16_t>(mix | (mix >> 16));
}

void lamp(const Face& face, int index, float level) {
  const int strength = std::clamp(int(level * 42 + .5f), 0, 32);
  if (!strength) return;
  const uint16_t* lit = funMeterArt + kJewels + index * kLampSize * kLampSize;
  for (int y = 0; y < kLampSize; ++y) {
    auto* row = face.row(47 + y) + kLamps[index] - 21;
    if (strength == 32) {
      std::memcpy(row, lit, kLampSize * sizeof(uint16_t));
    } else {
      for (int x = 0; x < kLampSize; ++x) {
        row[x] = native(blend(native(row[x]), native(lit[x]), strength));
      }
    }
    lit += kLampSize;
  }
}

void modeLabel(M5Canvas& canvas, const Face& face, Mode mode) {
  const int active = static_cast<int>(mode);
  const uint16_t* label = funMeterArt + kLabels + active * kLabelW * kLabelH;
  for (int y = 0; y < kLabelH; ++y) {
    std::memcpy(face.row(351 + y) + 139, label + y * kLabelW, kLabelW * sizeof(uint16_t));
  }
  for (int i = 0; i < 3; ++i) {
    const int x = face.left + 230 + (i - 1) * 19;
    const int y = face.top + 404;
    canvas.fillSmoothCircle(x, y + 1, 3, rgb565(68, 62, 55));
    canvas.fillSmoothCircle(x, y, 3, rgb565(6, 5, 4));
    canvas.fillSmoothCircle(x, y, 2, i == active ? rgb565(255, 194, 74) : rgb565(70, 60, 46));
    if (i == active) canvas.fillSmoothCircle(x, y - 1, 1, rgb565(255, 225, 152));
  }
}

// The pointer hangs from the top slot in front of the numbers.
void pointer(const Face& face, float value) {
  const float x = kScaleLeft + kScaleWidth * value * .01f;
  const float offset = (x - 233) / 150.f;
  const int end = 247 - int(4 * offset * offset);
  const int anchor = int(std::lround(x));
  for (int col = anchor - 10; col <= anchor + 10; ++col) {
    const float distance = col + .5f - x;
    const float gap = std::fabs(distance);
    const float cast = distance - offset * 4.5f - 1.4f;
    const int shade = int(10.f / (1.f + .17f * cast * cast));
    const int coverage = std::clamp(int((2.75f - gap) * 32), 0, 32);
    // Smooth the highlight at fractional pixel positions.
    const float glint = distance + .93f;
    const int bright = std::clamp(int(32 * (1.95f - gap)), 0, 32);
    uint16_t red = blend(rgb565(112, 10, 3), rgb565(252, 28, 10), bright);
    red = blend(red, rgb565(255, 143, 64), int(26 / (1 + 3.2f * glint * glint)));
    for (int y = 151; y <= end + 2; ++y) {
      auto& p = face.row(y)[col];
      uint16_t color = blend(native(p), rgb565(36, 16, 4), shade);
      if (y <= end) color = blend(color, red, coverage);
      p = native(color);
    }
  }
  // The full height of the carriage stays inside the horizontal slot.
  // The small pin catches the reflection from the overhead bulb.
  for (int y = 144; y <= 157; ++y) {
    for (int col = anchor - 8; col <= anchor + 8; ++col) {
      const float dx = col + .5f - x;
      const float dy = y - 148.6f;
      const float ax = std::fabs(dx);
      const float rim = 6.4f - ax;
      if (rim < 0) continue;
      const float falloff = 1.f - (y - 144) / 14.f;
      uint16_t brass = blend(rgb565(65, 29, 10), rgb565(202, 132, 53), int(32 * falloff));
      if (rim < 1.5f || y == 144 || y == 157) brass = rgb565(49, 20, 5);
      if (rim >= 1.5f && rim < 2.5f) brass = rgb565(247, 175, 74);
      if (y == 145 && rim > .8f) brass = rgb565(252, 192, 97);
      const float neck = 3.8f - std::clamp(dy * .25f, 0.f, 1.6f);
      if (y >= 146 && ax < neck) brass = dx < -1.4f ? rgb565(255, 103, 29) : rgb565(218, 40, 8);
      const float r2 = dx * dx + dy * dy;
      if (r2 < 5) brass = rgb565(103, 41, 6);
      if (r2 < 2.8f) brass = dy < 0 ? rgb565(255, 228, 156) : rgb565(192, 106, 35);
      auto& p = face.row(y)[col];
      p = native(blend(native(p), brass, std::min(32, int(rim * 32))));
    }
  }
}

}  // namespace

void FunMeterPattern::begin(int, int) {
  meter_.reset();
  signals_.reset();
  taps_.reset();
  blockPeak_ = sinceAudio_ = 0;
  heardThisFrame_ = false;
}

void FunMeterPattern::audioBlock(float seconds, const fx::AudioAnalyzer& audio) {
  signals_.listen(seconds, audio);
  heardThisFrame_ = true;
  if (meter_.mode() == Mode::RecordPeak) {
    blockPeak_ = std::fmax(blockPeak_, signals_.score());
  }
}

void FunMeterPattern::render(M5Canvas& canvas, const FrameInfo& frame) {
  if (taps_.update(frame.dt, frame.touch.down)) {
    meter_.nextMode();
    signals_.reset();
    sinceAudio_ = 0;
  } else {
    if (heardThisFrame_) {
      sinceAudio_ = 0;
    } else if (sinceAudio_ <= .25f) {
      sinceAudio_ += frame.dt;
      if (sinceAudio_ > .25f) signals_.clearAudio();
    }
    signals_.motion(frame.dt, frame.gravity);
    const float score = signals_.score();
    meter_.update(frame.dt, meter_.mode() == Mode::RecordPeak ? std::fmax(blockPeak_, score) : score);
  }
  blockPeak_ = 0;
  heardThisFrame_ = false;
  const int w = canvas.width(), h = canvas.height();
  if (w < kSize || h < kSize || canvas.getColorDepth() != 16) {
    canvas.fillScreen(TFT_BLACK);
    canvas.setTextDatum(middle_center);
    canvas.setTextColor(TFT_WHITE, TFT_BLACK);
    canvas.drawString("Unsupported meter canvas", w / 2, h / 2);
    return;
  }
  const Face face{static_cast<uint16_t*>(canvas.getBuffer()), w, (w - kSize) / 2, (h - kSize) / 2};
  face.restore(h);
  pointer(face, meter_.needle());
  lamp(face, 0, signals_.laughter());
  lamp(face, 1, signals_.music());
  lamp(face, 2, signals_.dance());
  modeLabel(canvas, face, meter_.mode());
}
