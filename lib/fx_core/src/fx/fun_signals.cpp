#include "fx/fun_signals.h"

#include <algorithm>
#include <cmath>
#include "fx/audio.h"

namespace fx {
namespace {

float unit(float x) { return std::fmin(1.f, std::fmax(0.f, x)); }
float decay(float dt, float seconds) { return std::exp(-dt / seconds); }
float follow(float old, float value, float dt, float seconds) {
  return value + (old - value) * decay(dt, seconds);
}

}  // namespace

void FunSignals::reset() { *this = FunSignals{}; }

void FunSignals::clearAudio() {
  kicks_ = drums_ = ticks_ = bursts_ = Rhythm{};
  drumMean_ = tickMean_ = lastDrum_ = lastTick_ = 0;
  backingTime_ = beatPeriod_ = beatAge_ = 0;
  beat_ = laugh_ = bassMean_ = bassPeak_ = voiceMean_ = voicePeak_ = width_ = 0;
  timbre_ = previousTimbre_ = 0;
  bright_ = voiced_ = false;
  brightRun_ = 0;
}

void FunSignals::Rhythm::hit(float minGap, float maxGap, float jitter) {
  if (age < minGap) return;
  if (age > maxGap || count == 0) {
    count = 1;
    period = 0;
  } else if (count == 1 || std::fabs(age - period) > jitter) {
    count = 2;
    period = age;
  } else {
    if (count < 10) ++count;
    period += .35f * (age - period);
  }
  age = 0;
}

void FunSignals::strike(Rhythm& rhythm, float jitter) {
  rhythm.hit(.32f, .78f, jitter);
  if (rhythm.count < 4) return;
  // Use the strongest cadence.
  const float strength = unit(.5f + .17f * (rhythm.count - 4));
  if (strength < beat_) return;
  beat_ = strength;
  beatPeriod_ = rhythm.period;
  beatAge_ = 0;
}

void FunSignals::listen(float dt, const AudioAnalyzer& audio) {
  const float low = std::sqrt(audio.bandPower(35, 115));
  const float mid = std::sqrt(audio.bandPower(175, 1050));
  const float upper = std::sqrt(audio.bandPower(1050, 3600));
  const float hiss = std::sqrt(audio.bandPower(3600, 7600));

  // Track kicks, harmonics and hi-hats separately.
  kicks_.age += dt;
  drums_.age += dt;
  ticks_.age += dt;
  beatAge_ += dt;
  bassPeak_ *= decay(dt, .20f);
  if (low > .002f && low > mid * 1.5f && low > 1.55f * bassMean_ &&
      low > 1.22f * bassPeak_ && kicks_.age >= .32f) {
    strike(kicks_, .075f);
  }
  bassPeak_ = std::fmax(low, bassPeak_);
  bassMean_ = follow(bassMean_, low, dt, .46f);

  const float body = std::sqrt(audio.bandPower(330, 1050));
  const float drum = std::sqrt(audio.bandPower(85, 260));
  const bool thump = drum > .00065f && drum > 1.4f * lastDrum_;
  const bool tick = hiss > .0007f && hiss > 2.45f * tickMean_ && hiss > 1.6f * lastTick_;
  const bool backed = backingTime_ > .08f;
  const bool kick = drum > .8f * body && drum > 3.f * drumMean_ &&
                    hiss > .00055f && std::fmax(hiss, lastTick_) > 1.55f * tickMean_;

  // Accept softer kicks only at the expected time.
  constexpr float jitter = .036f;
  const bool locked = drums_.count >= 3;
  const bool onTime = locked && std::fabs(drums_.age - drums_.period) <= jitter;
  const bool early = locked && drums_.age < drums_.period - .045f;
  if (thump && !early && drums_.age >= .32f &&
      (kick || (backed && drum > 2.f * drumMean_) || (onTime && drum > 1.5f * drumMean_))) {
    strike(drums_, jitter);
  }
  if (tick && backed && ticks_.age >= .32f) strike(ticks_, jitter);

  drumMean_ = follow(drumMean_, drum, dt, .3f);
  tickMean_ = follow(tickMean_, hiss, dt, .3f);
  lastDrum_ = drum;
  lastTick_ = hiss;
  const bool backing = body > .00035f && body > .17f * voiceMean_;
  backingTime_ = backing ? std::fmin(.1f, backingTime_ + dt) : 0;
  beat_ *= decay(dt, beatAge_ < beatPeriod_ * 1.2f ? 1.7f : .32f);

  // Require a rise above the room level and a drop from the peak.
  bursts_.age += dt;
  const float lower = std::sqrt(audio.bandPower(120, 330));
  const float voice = body + upper;
  const bool tonal = body > .0015f && upper > .025f * body && body > .07f * upper &&
                     voice > 1.1f * low && hiss < .95f * voice;
  const bool bright = voice > 5.f * lower;
  if (!voiced_ && tonal && voice > (bright ? 1.45f : 1.75f) * voiceMean_) {
    voiced_ = true;
    width_ = voicePeak_ = 0;
  }
  if (voiced_) {
    if (tonal && voice > voicePeak_) {
      voicePeak_ = voice;
      bright_ = bright;
      timbre_ = upper / (voice + 1e-7f);
    }
    if (width_ > .21f) {
      voiced_ = false;
      bursts_.count = 0;
    } else if (voice < .52f * voicePeak_) {
      voiced_ = false;
      if (width_ >= .03f) {
        if (std::fabs(timbre_ - previousTimbre_) > (bright_ ? .28f : .24f)) bursts_.count = 0;
        previousTimbre_ = timbre_;
        bursts_.hit(.11f, .31f, .055f);
        // Require a longer run for lower voices.
        if (bursts_.age == 0) brightRun_ = bright_ ? std::min(brightRun_ + 1, bursts_.count) : 0;
        if ((brightRun_ >= 3 || bursts_.count >= 6) && bursts_.age == 0) {
          laugh_ = std::fmax(laugh_, unit(.42f + .16f * (bursts_.count - 3)));
        }
      }
    } else {
      width_ += dt;
    }
  }
  voiceMean_ = follow(voiceMean_, voice, dt, .32f);
  laugh_ *= decay(dt, bursts_.age < .29f ? 1.45f : .36f);
}

void FunSignals::motion(float dt, Vec3 g) {
  if (!(dt > 0) || !std::isfinite(dt)) return;
  steps_.age += dt;
  if (!std::isfinite(g.x) || !std::isfinite(g.y) || !std::isfinite(g.z)) {
    move_ *= decay(dt, .36f);
    if (steps_.age > 1.25f) {
      steps_ = Rhythm{};
      haveGravity_ = ready_ = false;
      direction_ = {};
      amplitude_ = 0;
    }
    return;
  }

  // Count each bounce once along its main axis.
  if (!haveGravity_) {
    rest_ = g;
    haveGravity_ = true;
  }
  rest_ += (g - rest_) * (1 - decay(dt, .4f));
  const Vec3 delta = g - rest_;
  const float size = length(delta);
  if (size > .085f && (length(direction_) < .5f || steps_.age > 1.35f)) {
    direction_ = normalize(delta);
    ready_ = true;
  }
  const float stroke = dot(delta, direction_);
  if (stroke < -.06f) ready_ = true;
  if (stroke > .075f && ready_) {
    ready_ = false;
    if (steps_.age < .32f) steps_.count = 0;  // fast shaking
    else steps_.hit(.32f, 1.25f, .095f);
    if (steps_.count >= 3) {
      move_ = std::fmax(move_, unit(.55f + .16f * (steps_.count - 3)) *
                              unit((amplitude_ - .05f) / .21f));
    }
    amplitude_ = 0;
  }
  amplitude_ = std::fmax(amplitude_, size);
  move_ *= decay(dt, steps_.age < steps_.period * 1.2f ? 2.2f : .36f);
}

float FunSignals::score() const {
  const float ratio = steps_.period / std::fmax(.001f, beatPeriod_);
  const bool inTime = std::fabs(ratio - 1) < .13f || std::fabs(ratio - 2) < .23f ||
                      std::fabs(ratio - .5f) < .07f;
  const float sync = inTime ? std::fmin(beat_, move_) : 0;
  return 100 * unit(.78f * laugh_ + .46f * beat_ + .33f * move_ + .14f * sync);
}

}  // namespace fx
