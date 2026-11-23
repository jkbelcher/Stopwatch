#include "fx/audio.h"

#include <cmath>

namespace fx {

namespace {

constexpr float kTwoPi = 6.28318530718f;

// Anything slower than this is treated as offset and filtered out.
constexpr float kOffsetCutoffHz = 20.0f;

constexpr float kSilencePower = 1e-12f;  // -120 dB

}  // namespace

static_assert((AudioAnalyzer::kWindow & (AudioAnalyzer::kWindow - 1)) == 0,
              "the window must be a power of two");
static_assert(AudioAnalyzer::kWindow <= Fft::kMaxSize, "the window is too big for Fft");

float powerToDb(float power) {
  return 10.0f * std::log10(power > kSilencePower ? power : kSilencePower);
}

AudioAnalyzer::AudioAnalyzer() : fft_(kWindow) {
  // A Hann taper. Without it the window's cut-off ends would smear every tone
  // across the whole spectrum.
  float sumOfSquares = 0.0f;
  for (std::size_t i = 0; i < kWindow; ++i) {
    taper_[i] = 0.5f - 0.5f * std::cos(kTwoPi * static_cast<float>(i) / kWindow);
    sumOfSquares += taper_[i] * taper_[i];
  }
  // Makes the entries of spectrum() add up to the power of the sound. The 2
  // is for the mirror-image half of the transform, which is not kept.
  powerScale_ = 2.0f / (kWindow * sumOfSquares);

  reset(sampleRate_);
}

void AudioAnalyzer::reset(float sampleRate) {
  if (sampleRate > 0.0f) sampleRate_ = sampleRate;
  offsetKeep_ = std::exp(-kTwoPi * kOffsetCutoffHz / sampleRate_);
  offsetGain_ = 0.5f * (1.0f + offsetKeep_);

  for (float& sample : samples_) sample = 0.0f;
  next_ = 0;
  lastIn_ = 0.0f;
  lastOut_ = 0.0f;
  levelFresh_ = false;
  spectrumFresh_ = false;
}

void AudioAnalyzer::push(const int16_t* samples, std::size_t count) {
  if (samples == nullptr || count == 0) return;

  for (std::size_t i = 0; i < count; ++i) {
    const float in = static_cast<float>(samples[i]) * (1.0f / 32768.0f);
    // Passes changes and lets a steady level leak away. The gain keeps sound
    // well above the cut-off at the size it came in.
    const float out = offsetGain_ * (in - lastIn_) + offsetKeep_ * lastOut_;
    lastIn_ = in;
    lastOut_ = out;

    samples_[next_] = out;
    next_ = (next_ + 1) % kWindow;
  }
  levelFresh_ = false;
  spectrumFresh_ = false;
}

float AudioAnalyzer::rms() const {
  if (!levelFresh_) measureLevel();
  return rms_;
}

float AudioAnalyzer::peak() const {
  if (!levelFresh_) measureLevel();
  return peak_;
}

const float* AudioAnalyzer::spectrum() const {
  if (!spectrumFresh_) measureSpectrum();
  return power_;
}

void AudioAnalyzer::measureLevel() const {
  float sumOfSquares = 0.0f;
  float peak = 0.0f;
  for (const float sample : samples_) {
    sumOfSquares += sample * sample;
    const float size = std::fabs(sample);
    if (size > peak) peak = size;
  }
  rms_ = std::sqrt(sumOfSquares / kWindow);
  peak_ = peak;
  levelFresh_ = true;
}

void AudioAnalyzer::measureSpectrum() const {
  for (std::size_t i = 0; i < kWindow; ++i) {
    re_[i] = samples_[(next_ + i) % kWindow] * taper_[i];  // oldest first
    im_[i] = 0.0f;
  }
  fft_.forward(re_, im_);

  for (std::size_t k = 0; k < kBins; ++k) {
    power_[k] = (re_[k] * re_[k] + im_[k] * im_[k]) * powerScale_;
  }
  power_[0] *= 0.5f;  // entry 0 has no mirror image
  spectrumFresh_ = true;
}

float AudioAnalyzer::bandPower(float lowHz, float highHz) const {
  // Positions along the spectrum, measured so that entry k covers k to k + 1.
  float low = lowHz / binHz() + 0.5f;
  float high = highHz / binHz() + 0.5f;
  if (!(low > 0.0f)) low = 0.0f;  // also catches NaN
  if (high > static_cast<float>(kBins)) high = static_cast<float>(kBins);
  if (!(high > low)) return 0.0f;

  const float* power = spectrum();
  const std::size_t first = static_cast<std::size_t>(low);
  const std::size_t last = static_cast<std::size_t>(high);
  if (first == last) return power[first] * (high - low);

  float sum = power[first] * (static_cast<float>(first + 1) - low);
  for (std::size_t k = first + 1; k < last; ++k) sum += power[k];
  if (last < kBins) sum += power[last] * (high - static_cast<float>(last));
  return sum;
}

void AudioAnalyzer::bands(float* out, std::size_t count, float lowHz, float highHz) const {
  if (out == nullptr || count == 0) return;
  if (!(lowHz > 0.0f) || !(highHz > lowHz)) {
    for (std::size_t i = 0; i < count; ++i) out[i] = 0.0f;
    return;
  }

  const float step = std::pow(highHz / lowHz, 1.0f / static_cast<float>(count));
  float low = lowHz;
  for (std::size_t i = 0; i < count; ++i) {
    const float high = i + 1 == count ? highHz : low * step;
    out[i] = bandPower(low, high);
    low = high;
  }
}

}  // namespace fx
