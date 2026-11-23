#include "patterns/VuMeterPattern.h"

#include <cmath>
#include <cstdint>
#include <cstdio>

#include "fx/audio.h"
#include "fx/color.h"

namespace {

// ---------------------------------------------------------------- sound ---

// The octave bands: 44 Hz to 11.3 kHz in eight equal steps puts their centres
// on 62.5 Hz, 125 Hz and so on. The top one stops where the microphone does.
constexpr float kLowestHz = 44.19f;  // 62.5 / sqrt(2)
constexpr float kHighestHz = kLowestHz * 256.0f;

// How the display finds its range. The level it calls 0 dB follows the sound,
// so the meters are busy whether the room is quiet or loud, but it stops at
// `quietest`, in decibels below the loudest the microphone can capture. Sound
// more than about 24 dB fainter than that leaves the display dark. Lower it
// and the meters pick up quieter sound, and eventually the microphone's own
// hiss; raise it if they flicker in a silent room.
fx::AutoGainConfig gainConfig() {
  fx::AutoGainConfig c;
  c.quietest = -30.0f;
  c.riseTime = 0.2f;  // a steady beat settles with its hits just over 0 dB
  c.fallRate = 1.5f;
  return c;
}

// The spectrum: each row of segments is 2 dB above the one below, with the
// top row at +2 dB. An octave holds only part of the sound, so its bar sits
// lower than the VU meter does and reaches the top rows on its loudest hits.
constexpr int kRows = 12;
constexpr float kRowStepDb = 2.0f;
constexpr float kTopRowDb = 2.0f;

float rowDb(int row) { return kTopRowDb - kRowStepDb * static_cast<float>(kRows - 1 - row); }

fx::LevelMeterConfig bandConfig() {
  fx::LevelMeterConfig c;
  c.floor = rowDb(0) - kRowStepDb;  // just off the bottom of the display
  c.fallRate = 32.0f;               // top to bottom in two thirds of a second
  c.peakHoldTime = 0.5f;
  c.peakFallRate = 16.0f;
  return c;
}

// The VU meter: the level each segment lights at. Like a real VU scale it is
// stretched out around 0 dB, where the sound spends most of its time.
constexpr float kLevelDb[] = {-24.0f, -20.0f, -16.0f, -13.0f, -10.0f, -8.0f, -7.0f,
                              -6.0f,  -5.0f,  -4.0f,  -3.0f,  -2.0f,  -1.0f, 0.0f,
                              1.0f,   2.0f,   3.0f,   4.0f,   5.0f,   6.0f};
constexpr int kLevelSegments = sizeof(kLevelDb) / sizeof(kLevelDb[0]);

fx::LevelMeterConfig levelConfig() {
  fx::LevelMeterConfig c;
  c.floor = kLevelDb[0] - 4.0f;  // just off the bottom of the scale
  c.fallRate = 18.0f;            // steadier than the spectrum
  c.peakHoldTime = 1.0f;
  c.peakFallRate = 12.0f;
  return c;
}

// The overload lamp comes on when the sound reaches the loudest the microphone
// can capture, where the tops of the waves are cut off and the meters read
// low. It stays on long enough to be seen.
constexpr float kOverloadPeak = 0.98f;
constexpr float kOverloadShownFor = 0.5f;  // seconds

// --------------------------------------------------------------- layout ---

// Positions are in pixels on a 466-pixel panel and scaled to the canvas.
constexpr int kDesignSize = 466;

// The spectrum and the VU meter under it are both this wide.
constexpr int kGridLeft = 85;
constexpr int kGridWidth = 296;
constexpr int kGridRight = kGridLeft + kGridWidth;

// The spectrum: a column of kRows segments for each octave.
constexpr int kGridTop = 100;
constexpr int kColumnPitch = 38;
constexpr int kColumnWidth = 30;
constexpr int kRowPitch = 15;
constexpr int kRowHeight = 11;
constexpr int kGridBottom = kGridTop + (kRows - 1) * kRowPitch + kRowHeight;

// The VU meter: one row of segments.
constexpr int kLevelTop = 314;
constexpr int kLevelHeight = 20;
constexpr int kLevelPitch = 15;
constexpr int kLevelWidth = 11;

constexpr int kTitleY = 77;
constexpr int kFrequencyY = kGridBottom + 14;
constexpr int kScaleY = kLevelTop + kLevelHeight + 13;
constexpr int kLegendGap = 9;  // between the segments and the legends beside them

// The overload lamp, alone at the bottom. The space between it and the VU
// meter's scale is where the app shows the pattern's name.
constexpr int kOverloadY = 405;
constexpr int kOverloadRadius = 5;
constexpr int kOverloadGap = 7;  // between the lamp and its legend

// -------------------------------------------------------------- colours ---

// A segment's colour when lit, and when dark: unlit LEDs still show faintly.
struct Lamp {
  uint16_t lit;
  uint16_t dark;
};

constexpr Lamp kGreen = {fx::rgb565(70, 255, 90), fx::rgb565(8, 40, 14)};
constexpr Lamp kAmber = {fx::rgb565(255, 200, 0), fx::rgb565(46, 34, 0)};
constexpr Lamp kRed = {fx::rgb565(255, 50, 40), fx::rgb565(56, 10, 8)};

constexpr uint16_t kLegend = fx::rgb565(150, 150, 142);  // printed on the panel
constexpr uint16_t kLegendRed = fx::rgb565(235, 80, 70);

// Green while there is room to spare, amber near 0 dB and red over it.
const Lamp& spectrumLamp(float db) { return db >= 0.0f ? kRed : (db >= -6.0f ? kAmber : kGreen); }
const Lamp& levelLamp(float db) { return db > 0.0f ? kRed : (db >= -3.0f ? kAmber : kGreen); }

const char* const kFrequencyNames[] = {"63", "125", "250", "500", "1k", "2k", "4k", "8k"};
constexpr int kFrequencyNameCount = sizeof(kFrequencyNames) / sizeof(kFrequencyNames[0]);

// The segments of the VU meter that have their level printed under them.
struct ScaleMark {
  int segment;
  const char* text;
};
constexpr ScaleMark kScaleMarks[] = {{1, "-20"}, {4, "-10"}, {8, "-5"},
                                     {13, "0"},  {16, "+3"}, {19, "+6"}};

}  // namespace

VuMeterPattern::VuMeterPattern() : gain_(gainConfig()), level_(levelConfig()) {
  static_assert(kFrequencyNameCount == kBands, "one name for each octave");
  static_assert(kBands * kColumnPitch - (kColumnPitch - kColumnWidth) == kGridWidth,
                "the spectrum's columns must fill the grid");
  static_assert(kLevelSegments * kLevelPitch - (kLevelPitch - kLevelWidth) == kGridWidth,
                "the VU meter's segments must fill the grid");

  for (fx::LevelMeter& band : bands_) band = fx::LevelMeter(bandConfig());
}

void VuMeterPattern::begin(int width, int height) {
  size_ = width < height ? width : height;
  left_ = (width - size_) / 2;
  top_ = (height - size_) / 2;

  gain_.reset();
  level_.reset();
  for (fx::LevelMeter& band : bands_) band.reset();
  overloadShownFor_ = 0.0f;
}

// A length on the 466-pixel layout, in canvas pixels.
int VuMeterPattern::px(int design) const {
  return static_cast<int>(std::lround(static_cast<float>(design) * size_ / kDesignSize));
}

void VuMeterPattern::render(M5Canvas& canvas, const FrameInfo& frame) {
  listen(frame);

  canvas.fillScreen(TFT_BLACK);
  drawLegends(canvas);
  drawSpectrum(canvas);
  drawLevel(canvas);
  drawOverload(canvas);
}

// Moves the meters on by a frame of sound.
void VuMeterPattern::listen(const FrameInfo& frame) {
  const fx::AudioAnalyzer& audio = frame.audio;

  // Everything is shown against one reference, so the octaves compare
  // honestly with each other and add up to the level on the VU meter.
  const float rms = audio.rms();
  const float levelDb = fx::powerToDb(rms * rms);
  const float reference = gain_.update(frame.dt, levelDb);
  level_.update(frame.dt, levelDb - reference);

  float power[kBands];
  audio.bands(power, kBands, kLowestHz, kHighestHz);
  for (int b = 0; b < kBands; ++b) {
    bands_[b].update(frame.dt, fx::powerToDb(power[b]) - reference);
  }

  if (audio.peak() >= kOverloadPeak) {
    overloadShownFor_ = kOverloadShownFor;
  } else if (overloadShownFor_ > 0.0f) {
    overloadShownFor_ -= frame.dt;
  }
}

void VuMeterPattern::drawLegends(M5Canvas& canvas) const {
  canvas.setFont(&fonts::DejaVu12);
  canvas.setTextColor(kLegend);
  canvas.setTextDatum(middle_center);
  canvas.drawString("SPECTRUM ANALYZER", left_ + px(kDesignSize / 2), top_ + px(kTitleY));

  canvas.setFont(&fonts::DejaVu9);

  // Decibels up the left of the spectrum, on every other row.
  canvas.setTextDatum(middle_right);
  const int scaleX = left_ + px(kGridLeft - kLegendGap);
  for (int row = 0; row < kRows; row += 2) {
    char text[8];
    snprintf(text, sizeof(text), "%d", static_cast<int>(std::lround(rowDb(row))));
    const int rowTop = kGridTop + (kRows - 1 - row) * kRowPitch;
    canvas.drawString(text, scaleX, top_ + px(rowTop + kRowHeight / 2));
  }
  canvas.drawString("dB", scaleX, top_ + px(kGridTop + kRowHeight / 2));

  // Frequencies under its columns.
  canvas.setTextDatum(middle_center);
  for (int b = 0; b < kBands; ++b) {
    canvas.drawString(kFrequencyNames[b],
                      left_ + px(kGridLeft + b * kColumnPitch + kColumnWidth / 2),
                      top_ + px(kFrequencyY));
  }
  canvas.setTextDatum(middle_left);
  canvas.drawString("Hz", left_ + px(kGridRight + kLegendGap), top_ + px(kFrequencyY));

  // And the VU meter's scale, with the levels over 0 dB in red.
  const int levelY = top_ + px(kLevelTop + kLevelHeight / 2);
  canvas.drawString("dB", left_ + px(kGridRight + kLegendGap), levelY);
  canvas.setTextDatum(middle_right);
  canvas.drawString("VU", left_ + px(kGridLeft - kLegendGap), levelY);

  canvas.setTextDatum(middle_center);
  for (const ScaleMark& mark : kScaleMarks) {
    canvas.setTextColor(kLevelDb[mark.segment] > 0.0f ? kLegendRed : kLegend);
    canvas.drawString(mark.text,
                      left_ + px(kGridLeft + mark.segment * kLevelPitch + kLevelWidth / 2),
                      top_ + px(kScaleY));
  }
}

void VuMeterPattern::drawSpectrum(M5Canvas& canvas) const {
  const int width = px(kColumnWidth);
  const int height = px(kRowHeight);

  for (int b = 0; b < kBands; ++b) {
    const float value = bands_[b].value();
    // The row the peak marker is on: the highest one it has reached. Below
    // the bottom row this is negative, and no row is lit for it.
    int peakRow = static_cast<int>(std::floor((bands_[b].peak() - rowDb(0)) / kRowStepDb));
    if (peakRow >= kRows) peakRow = kRows - 1;
    const int x = left_ + px(kGridLeft + b * kColumnPitch);

    for (int row = 0; row < kRows; ++row) {
      const float db = rowDb(row);
      const bool lit = db <= value || row == peakRow;
      const Lamp& lamp = spectrumLamp(db);
      const int y = top_ + px(kGridTop + (kRows - 1 - row) * kRowPitch);
      canvas.fillRoundRect(x, y, width, height, 2, lit ? lamp.lit : lamp.dark);
    }
  }
}

void VuMeterPattern::drawLevel(M5Canvas& canvas) const {
  const int width = px(kLevelWidth);
  const int height = px(kLevelHeight);
  const int y = top_ + px(kLevelTop);
  const float value = level_.value();
  const float peak = level_.peak();

  // The segment the peak marker is on: the highest one it has reached.
  int peakSegment = -1;
  for (int i = 0; i < kLevelSegments && kLevelDb[i] <= peak; ++i) peakSegment = i;

  for (int i = 0; i < kLevelSegments; ++i) {
    const bool lit = kLevelDb[i] <= value || i == peakSegment;
    const Lamp& lamp = levelLamp(kLevelDb[i]);
    const int x = left_ + px(kGridLeft + i * kLevelPitch);
    canvas.fillRoundRect(x, y, width, height, 2, lit ? lamp.lit : lamp.dark);
  }
}

void VuMeterPattern::drawOverload(M5Canvas& canvas) const {
  static const char kLegendText[] = "OVER";
  canvas.setFont(&fonts::DejaVu9);
  canvas.setTextColor(kLegend);
  canvas.setTextDatum(middle_left);

  // The lamp and its legend, centred as a pair.
  const int radius = px(kOverloadRadius);
  const int gap = px(kOverloadGap);
  const int width = 2 * radius + gap + canvas.textWidth(kLegendText);
  const int lampX = left_ + px(kDesignSize / 2) - width / 2 + radius;
  const int y = top_ + px(kOverloadY);

  canvas.fillCircle(lampX, y, radius, overloadShownFor_ > 0.0f ? kRed.lit : kRed.dark);
  canvas.drawString(kLegendText, lampX + radius + gap, y);
}
