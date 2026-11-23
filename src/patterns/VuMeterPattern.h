#pragma once

#include "patterns/Pattern.h"
#include "fx/meter.h"

// The level display of a 1980s hi-fi: a spectrum analyzer of LED bars, one
// column for each octave of the sound the microphone hears, above a VU meter
// showing how loud it is overall. Bars jump up with the sound and fall back,
// each leaving a lit segment hanging at its peak for a moment, and a lamp
// warns when the sound is too loud to measure. Shows how a pattern uses
// sound: usesAudio() and FrameInfo::audio.
class VuMeterPattern : public Pattern {
 public:
  VuMeterPattern();

  const char* name() const override { return "VU Meter"; }
  bool usesAudio() const override { return true; }
  void begin(int width, int height) override;
  void render(M5Canvas& canvas, const FrameInfo& frame) override;

 private:
  static constexpr int kBands = 8;  // octaves, centred on 63 Hz up to 8 kHz

  void listen(const FrameInfo& frame);
  void drawLegends(M5Canvas& canvas) const;
  void drawSpectrum(M5Canvas& canvas) const;
  void drawLevel(M5Canvas& canvas) const;
  void drawOverload(M5Canvas& canvas) const;
  int px(int design) const;

  fx::AutoGain gain_;             // how loud "0 dB" is at the moment
  fx::LevelMeter bands_[kBands];  // decibels above that, for each octave
  fx::LevelMeter level_;          // and for the sound as a whole
  float overloadShownFor_ = 0.0f; // seconds the overload lamp has left to show
  int left_ = 0;                  // where the layout sits in the canvas,
  int top_ = 0;
  int size_ = 1;                  // and how big it is, in pixels
};
