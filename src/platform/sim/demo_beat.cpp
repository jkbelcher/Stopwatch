#include "platform/sim/demo_beat.h"

#include <cmath>

namespace {

constexpr float kTwoPi = 6.28318530718f;
constexpr int kStepsPerBar = 16;  // sixteenth notes
constexpr int kBars = 4;
constexpr float kStepsPerSecond = 8.0f;  // 120 beats a minute

// One chord per bar: A minor, F, C, G.
constexpr float kBassHz[kBars] = {110.00f, 87.31f, 130.81f, 98.00f};
constexpr float kChordHz[kBars][4] = {
    {440.00f, 523.25f, 659.26f, 880.00f},
    {349.23f, 440.00f, 523.25f, 698.46f},
    {392.00f, 523.25f, 659.26f, 783.99f},
    {392.00f, 493.88f, 587.33f, 783.99f},
};
// Which note of the chord the lead plays on each step, and where the bass plays.
constexpr int kLeadNote[kStepsPerBar] = {0, 1, 2, 3, 2, 3, 1, 2, 0, 2, 3, 1, 3, 2, 1, 0};
constexpr bool kBassPlays[kStepsPerBar] = {true,  false, false, true,  false, false, true,  false,
                                           true,  false, false, true,  false, true,  false, false};

// Runs a voice's phase on by one sample and returns it.
float turn(float& phase, float hz, float rate) {
  phase += kTwoPi * hz / rate;
  if (phase >= kTwoPi) phase -= kTwoPi;
  return phase;
}

float fade(float age, float seconds) { return std::exp(-age / seconds); }

}  // namespace

DemoBeat::DemoBeat(uint32_t sampleRate)
    : rate_(sampleRate > 0 ? static_cast<float>(sampleRate) : 16000.0f),
      samplesPerStep_(static_cast<uint32_t>(rate_ / kStepsPerSecond)) {
  if (samplesPerStep_ == 0) samplesPerStep_ = 1;
}

float DemoBeat::noise() {
  noiseState_ = noiseState_ * 1664525u + 1013904223u;
  return static_cast<float>(noiseState_ >> 8) * (2.0f / 16777216.0f) - 1.0f;
}

// Strikes whatever plays on the step that is starting.
void DemoBeat::startStep() {
  const int inBar = static_cast<int>(step_ % kStepsPerBar);
  const int bar = static_cast<int>(step_ / kStepsPerBar) % kBars;

  if (inBar % 4 == 0) {  // kick drum on every beat
    kick_.age = 0.0f;
    kick_.phase = 0.0f;
  }
  if (inBar == 4 || inBar == 12) snare_.age = 0.0f;  // snare on beats 2 and 4
  if (inBar % 2 == 0) {  // hi-hat on the eighths, louder off the beat
    hat_.age = 0.0f;
    hat_.level = inBar % 4 == 2 ? 1.0f : 0.45f;
  }
  if (kBassPlays[inBar]) {
    bass_.age = 0.0f;
    bass_.hz = kBassHz[bar] * (inBar == 13 ? 2.0f : 1.0f);  // one note an octave up
  }
  lead_.age = 0.0f;
  lead_.hz = kChordHz[bar][kLeadNote[inBar]];
  lead_.level = inBar % 4 == 0 ? 1.0f : 0.7f;
}

int16_t DemoBeat::next() {
  if (sampleInStep_ == 0) startStep();
  if (++sampleInStep_ >= samplesPerStep_) {
    sampleInStep_ = 0;
    step_ = (step_ + 1) % (kStepsPerBar * kBars);
  }

  const float white = noise();
  float out = 0.0f;

  // Kick: a sine that drops quickly in pitch.
  if (kick_.age < 0.6f) {
    const float hz = 48.0f + 130.0f * fade(kick_.age, 0.03f);
    out += 0.9f * fade(kick_.age, 0.14f) * std::sin(turn(kick_.phase, hz, rate_));
  }
  // Snare: a burst of noise over a short thump.
  if (snare_.age < 0.4f) {
    out += 0.34f * fade(snare_.age, 0.06f) * white;
    out += 0.3f * fade(snare_.age, 0.035f) * std::sin(kTwoPi * 190.0f * snare_.age);
  }
  // Hi-hat: a tick of noise with the low part taken out.
  if (hat_.age < 0.15f) {
    out += 0.24f * hat_.level * fade(hat_.age, 0.018f) * (white - lastNoise_);
  }
  // Bass and lead: plucked notes with a few harmonics.
  if (bass_.age < 0.8f) {
    const float p = turn(bass_.phase, bass_.hz, rate_);
    const float wave = std::sin(p) + 0.5f * std::sin(2.0f * p) + 0.33f * std::sin(3.0f * p) +
                       0.2f * std::sin(4.0f * p);
    out += 0.3f * fade(bass_.age, 0.16f) * wave;
  }
  if (lead_.age < 0.5f) {
    const float p = turn(lead_.phase, lead_.hz, rate_);
    const float wave = std::sin(p) + 0.4f * std::sin(2.0f * p) + 0.25f * std::sin(3.0f * p) +
                       0.15f * std::sin(5.0f * p);
    out += 0.17f * lead_.level * fade(lead_.age, 0.08f) * wave;
  }
  lastNoise_ = white;

  const float step = 1.0f / rate_;
  kick_.age += step;
  snare_.age += step;
  hat_.age += step;
  bass_.age += step;
  lead_.age += step;

  // Moderately loud, with the peaks squashed rather than clipped.
  out = std::tanh(0.6f * out);
  return static_cast<int16_t>(std::lround(out * 30000.0f));
}
