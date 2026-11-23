// Stand-in sound for the simulator. Built only by the `sim` environment.
#pragma once

#include <cstdint>

// A four-bar loop of drums, bass and a few notes, made up as it goes, with
// something happening from the lowest frequencies to the highest. The
// simulator plays it into its pretend microphone when it has no real one to
// listen to, so patterns that use sound have something to show in screenshots
// and on machines without a microphone. It is the same every time.
class DemoBeat {
 public:
  explicit DemoBeat(uint32_t sampleRate);

  // The next sample of the loop.
  int16_t next();

 private:
  // One sound that is struck and dies away.
  struct Voice {
    float age = 10.0f;  // seconds since it was struck; old ones are silent
    float phase = 0.0f;
    float hz = 0.0f;
    float level = 1.0f;
  };

  void startStep();
  float noise();

  float rate_;
  uint32_t samplesPerStep_;
  uint32_t sampleInStep_ = 0;
  uint32_t step_ = 0;  // sixteenth notes into the loop
  Voice kick_, snare_, hat_, bass_, lead_;
  uint32_t noiseState_ = 0x2545F491u;
  float lastNoise_ = 0.0f;
};
