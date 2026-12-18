#pragma once

#include "patterns/Pattern.h"
#include "fx/fun_meter.h"
#include "fx/fun_signals.h"
#include "fx/tap.h"

class FunMeterPattern : public Pattern {
 public:
  const char* name() const override { return "Fun Meter"; }
  bool usesAudio() const override { return true; }
  bool usesMotion() const override { return true; }
  void begin(int width, int height) override;
  void audioBlock(float seconds, const fx::AudioAnalyzer& audio) override;
  void render(M5Canvas& canvas, const FrameInfo& frame) override;

 private:
  fx::FunSignals signals_;
  fx::FunMeter meter_;
  fx::TapDetector taps_;
  float blockPeak_ = 0;
  float sinceAudio_ = 0;
  bool heardThisFrame_ = false;
};
