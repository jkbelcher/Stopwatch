#pragma once

#include "fx/vec3.h"

namespace fx {
class AudioAnalyzer;

// Three local heuristics. The history is envelopes and timing only.
class FunSignals {
 public:
  void reset();
  void clearAudio();
  void listen(float dt, const AudioAnalyzer& audio);
  void motion(float dt, Vec3 gravity);
  float score() const;  // 0..100, the lamps below are 0..1.
  float laughter() const { return laugh_; }
  float music() const { return beat_; }
  float dance() const { return move_; }

 private:
  // Estimate cadence from consecutive events. A gap outside the allowed
  // range breaks the sequence. Very close echoes count as one event.
  struct Rhythm {
    float age = 10, period = 0;
    int count = 0;
    void hit(float minGap, float maxGap, float jitter);
  };
  void strike(Rhythm& rhythm, float jitter);

  Rhythm kicks_, drums_, ticks_, bursts_, steps_;
  float laugh_ = 0, beat_ = 0, move_ = 0;
  float drumMean_ = 0, tickMean_ = 0, lastDrum_ = 0, lastTick_ = 0;
  float backingTime_ = 0, beatPeriod_ = 0, beatAge_ = 0;
  float bassMean_ = 0, bassPeak_ = 0;
  float voiceMean_ = 0, voicePeak_ = 0, width_ = 0;
  float timbre_ = 0, previousTimbre_ = 0;
  bool voiced_ = false, bright_ = false;
  int brightRun_ = 0;
  bool haveGravity_ = false;
  Vec3 rest_, direction_;
  float amplitude_ = 0;
  bool ready_ = false;
};
}  // namespace fx
