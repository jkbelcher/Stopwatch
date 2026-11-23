// Measuring sound: how loud it is and which frequencies are in it. No hardware
// or graphics dependencies; the samples come from wherever the caller gets them.
#pragma once

#include <cstddef>
#include <cstdint>

#include "fx/fft.h"

namespace fx {

// Power in decibels: 1 is 0 dB, and each halving takes off about 3 dB.
// Silence comes out as -120 dB rather than minus infinity.
float powerToDb(float power);

// Keeps the most recent stretch of sound (the "window": kWindow samples, 32 ms
// at 16 kHz) and measures it when asked.
//
// Measuring is lazy. Nothing is worked out until a getter is called, and the
// answer is then kept until more sound arrives, so a caller that only wants
// the loudness never pays for a spectrum.
//
// Samples are scaled so that the largest value a 16-bit sample can hold is 1.
// "Power" means the mean of the squared samples, so it is 1 for a full-scale
// square wave and 0.5 (about -3 dB) for a full-scale sine.
class AudioAnalyzer {
 public:
  static constexpr std::size_t kWindow = 512;        // samples measured
  static constexpr std::size_t kBins = kWindow / 2;  // entries in spectrum()

  AudioAnalyzer();

  // Forgets everything heard so far, leaving silence, and sets the rate of the
  // samples to come.
  void reset(float sampleRate);

  // Adds newly captured samples, oldest first. Any constant offset in them is
  // filtered out on the way in, so it never registers as sound.
  void push(const int16_t* samples, std::size_t count);

  float sampleRate() const { return sampleRate_; }

  // How loud the window is: its root-mean-square, 0 to about 1.
  float rms() const;

  // The largest sample in the window, ignoring sign: 0 to about 1.
  float peak() const;

  // The window's power split by frequency. Entry k covers the frequencies
  // within half a binHz() of k * binHz(), up to half the sample rate. For a
  // steady sound the entries add up to rms() squared. A pure tone spreads over
  // about three neighbouring entries.
  const float* spectrum() const;

  // The width of one spectrum() entry, in Hz.
  float binHz() const { return sampleRate_ / kWindow; }

  // The power between two frequencies. Entries only partly inside the band
  // count in proportion, so bands narrower than an entry still work, and
  // neighbouring bands add up to the band that spans them both.
  float bandPower(float lowHz, float highHz) const;

  // Splits lowHz..highHz into `count` bands that each span the same musical
  // interval (the same ratio of frequencies), and writes the power in each to
  // `out`, lowest band first. Eight bands from 44 Hz to 11.3 kHz are the
  // octaves centred on 62.5 Hz, 125 Hz and so on up to 8 kHz.
  void bands(float* out, std::size_t count, float lowHz, float highHz) const;

 private:
  void measureLevel() const;
  void measureSpectrum() const;

  Fft fft_;
  float taper_[kWindow];    // fades the window's ends out before the transform
  float powerScale_ = 0.0f;
  float sampleRate_ = 16000.0f;

  float samples_[kWindow];  // the window, as a ring
  std::size_t next_ = 0;    // where the next sample goes, so also the oldest
  float offsetKeep_ = 0.0f;  // the offset filter, and what it remembers
  float offsetGain_ = 1.0f;
  float lastIn_ = 0.0f;
  float lastOut_ = 0.0f;

  // Answers kept from the last time each was worked out.
  mutable bool levelFresh_ = false;
  mutable bool spectrumFresh_ = false;
  mutable float rms_ = 0.0f;
  mutable float peak_ = 0.0f;
  mutable float power_[kBins];
  mutable float re_[kWindow];  // working space for the transform
  mutable float im_[kWindow];
};

}  // namespace fx
