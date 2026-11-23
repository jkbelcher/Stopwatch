#pragma once

#include "patterns/Pattern.h"
#include "fx/meter.h"
#include "fx/needle.h"
#include "fx/tap.h"

// The power meter from the front of a big hi-fi amplifier: a backlit face
// with a watts scale over a decibel scale, and a thin black needle that swings
// with the sound the microphone hears. The needle moves as a real one does:
// it is thrown up by a loud moment, swings a touch past, and sinks back.
//
// A tap changes the lamp behind the face, between blue and a warm glow.
class AnalogVuPattern : public Pattern {
 public:
  AnalogVuPattern();

  const char* name() const override { return "Analog VU"; }
  bool usesAudio() const override { return true; }
  void begin(int width, int height) override;
  void render(M5Canvas& canvas, const FrameInfo& frame) override;

 private:
  struct Colors;

  void listen(const FrameInfo& frame);
  void drawFace(M5Canvas& canvas, const Colors& colors) const;
  void drawScales(M5Canvas& canvas, const Colors& colors) const;
  void drawNeedle(M5Canvas& canvas, const Colors& colors) const;
  void drawPanel(M5Canvas& canvas, const Colors& colors) const;
  void drawArc(M5Canvas& canvas, float radius, float fromDb, float toDb, float halfWidth,
               uint16_t color) const;
  void drawTick(M5Canvas& canvas, float db, float fromRadius, float toRadius, float halfWidth,
                uint16_t color) const;
  void drawLabel(M5Canvas& canvas, const char* text, float db, float radius) const;
  int px(float design) const;
  int scaleX(float radius, float db) const;
  int scaleY(float radius, float db) const;

  fx::AutoGain gain_;     // how loud "0 dB" is at the moment
  fx::LevelMeter drive_;  // the signal sent to the needle, in decibels above that
  fx::Needle needle_;     // where the needle is, in decibels on the scale
  fx::TapDetector taps_;
  bool warm_ = false;     // which lamp is on; kept while other patterns show
  float warmth_ = 0.0f;   // 0 is blue and 1 is warm; it fades between them
  int left_ = 0;          // where the layout sits in the canvas,
  int top_ = 0;
  int size_ = 1;          // and how big it is, in pixels
};
