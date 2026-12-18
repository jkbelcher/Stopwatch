#include <unity.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include "fx/audio.h"
#include "fx/fun_signals.h"

namespace {

constexpr float kTau = 6.28318530718f;
enum class Sound { Quiet, Kick, Bass, Burst, Speech, Irregular, Single };

float sample(Sound sound, float t, float period) {
  const float u = std::fmod(t, period);
  if (sound == Sound::Quiet) return 0;
  if (sound == Sound::Bass) return .55f * std::sin(kTau * 65 * t);
  if (sound == Sound::Kick || sound == Sound::Irregular || sound == Sound::Single) {
    float age = u;
    if (sound == Sound::Single) age = t;
    if (sound == Sound::Irregular) {
      age = std::fmod(t, 1.1f);
      if (age >= .4f) age -= .4f;
    }
    return .42f * std::exp(-age / .085f) * std::sin(kTau * 65 * age);
  }
  // Voice-like harmonics. Vary syllable length and pitch for the speech proxy.
  const bool speech = sound == Sound::Speech;
  const float width = speech ? .24f : .087f;
  if (u > width) return 0;
  // Integrate pitch so its instantaneous frequency stays in the voice range.
  const float phase = speech ? 160 * u + 35.f / 17 * (std::cos(17 * (t - u)) - std::cos(17 * t))
                             : (380 + 420 * u) * u;
  const float angle = kTau * phase;
  return .25f * std::sin(kTau * .5f * u / width) *
         (std::sin(angle) + .5f * std::sin(2 * angle) + .26f * std::sin(4 * angle));
}

struct Trial {
  fx::AudioAnalyzer audio;
  fx::FunSignals detector;
  int fill = 0;
  float high = 0;
  float laughter = 0, music = 0, dance = 0;

  void play(Sound sound, float period, float seconds, float motionHz = 0, int fps = 50) {
    int16_t samples[800];
    for (int i = 0; i < seconds * fps; ++i) {
      const int first = i * 16000 / fps;
      const int n = (i + 1) * 16000 / fps - first;
      for (int j = 0; j < n; ++j) {
        samples[j] = static_cast<int16_t>(30000 * sample(sound, (first + j) / 16000.f, period));
      }
      for (int j = 0; j < n; ++j) {
        audio.push(samples + j, 1);
        if (++fill == 256) {
          detector.listen(.016f, audio);
          fill = 0;
        }
      }
      const float phase = kTau * motionHz * i / fps;
      const fx::Vec3 g = {.16f * std::cos(phase), 1.f + .34f * std::sin(phase), 0};
      detector.motion(1.f / fps, g);
      const float score = detector.score();
      TEST_ASSERT_TRUE(score >= 0 && score <= 100);
      high = std::max(high, score);
      laughter = std::max(laughter, detector.laughter());
      music = std::max(music, detector.music());
      dance = std::max(dance, detector.dance());
    }
  }
};

}  // namespace

void setUp() {}
void tearDown() {}

static void test_silence_steady_bass_and_irregular_thumps_do_not_score() {
  for (Sound sound : {Sound::Quiet, Sound::Bass, Sound::Irregular, Sound::Single}) {
    Trial trial;
    trial.play(sound, .5f, 6);
    TEST_ASSERT_EQUAL_FLOAT(0, trial.high);
  }
}

static void test_recurring_kicks_at_multiple_tempos_count_as_music_only() {
  for (int bpm : {90, 120, 140, 165}) {
    Trial trial;
    trial.play(Sound::Kick, 60.f / bpm, 6);
    TEST_ASSERT_TRUE(trial.music > .85f);
    TEST_ASSERT_EQUAL_FLOAT(0, trial.laughter);
    TEST_ASSERT_EQUAL_FLOAT(0, trial.dance);
  }
}

static void test_kick_harmonics_with_weak_bass_and_a_louder_melody() {
  for (int bpm : {100, 126, 145}) {
    fx::AudioAnalyzer audio;
    fx::FunSignals detector;
    int16_t samples[256];
    int active = 0;
    for (int i = 0; i < 500; ++i) {
      for (int j = 0; j < 256; ++j) {
        const float t = (i * 256 + j) / 16000.f;
        const float age = std::fmod(t, 60.f / bpm);
        const float kick = std::exp(-age / .066f) *
            (.05f * std::sin(kTau * 62 * age) + std::sin(kTau * 186 * age));
        const float click = std::exp(-age / .009f) * std::sin(kTau * 4120 * age);
        const float lead = std::sin(kTau * 440 * t) + .4f * std::sin(kTau * 660 * t);
        samples[j] = static_cast<int16_t>(600 * (lead + .65f * kick + .45f * click));
      }
      audio.push(samples, 256);
      detector.listen(.016f, audio);
      if (i >= 250 && detector.music() > .1f) ++active;
    }
    TEST_ASSERT_TRUE(active > 225);
    detector.clearAudio();
    TEST_ASSERT_EQUAL_FLOAT(0, detector.music());
  }
}

static void test_kicks_continue_through_gaps_in_the_melody() {
  fx::AudioAnalyzer audio;
  fx::FunSignals detector;
  int16_t samples[256];
  for (int i = 0; i < 625; ++i) {
    for (int j = 0; j < 256; ++j) {
      const float t = (i * 256 + j) / 16000.f;
      const float age = std::fmod(t, 60.f / 126);
      const float kick = std::exp(-age / .065f) * std::sin(kTau * 186 * age);
      const float lead = t < 3.f || age < .38f ? std::sin(kTau * 440 * t) : 0;
      const float hat = std::fmod(age + 30.f / 126, 60.f / 126);
      const float tick = std::exp(-hat / .012f) * std::sin(kTau * 4120 * hat);
      samples[j] = static_cast<int16_t>(600 * (lead + .7f * kick + (t < 5 ? .4f * tick : 0)));
    }
    audio.push(samples, 256);
    detector.listen(.016f, audio);
    if (i > 200) TEST_ASSERT_TRUE(detector.music() > .4f);
    TEST_ASSERT_EQUAL_FLOAT(0, detector.laughter());
  }
}

static void test_short_repeated_voiced_bursts_score_more_with_repetition() {
  for (int fps : {25, 40, 60}) {
    Trial shortRun, longRun;
    shortRun.play(Sound::Burst, .20f, .6f, 0, fps);
    longRun.play(Sound::Burst, .20f, 2.f, 0, fps);
    TEST_ASSERT_TRUE(shortRun.laughter > .3f && shortRun.laughter < .6f);
    TEST_ASSERT_TRUE(longRun.laughter > .9f);
    TEST_ASSERT_EQUAL_FLOAT(0, longRun.music);
    TEST_ASSERT_TRUE(longRun.high > shortRun.high + 25);
  }
}

static void test_quiet_room_noise_does_not_count_as_laughter() {
  for (int level : {0, 240, 500, 1000}) {
    fx::AudioAnalyzer audio;
    fx::FunSignals detector;
    uint32_t random = 517;
    int16_t samples[256];
    for (int i = 0; i < 1125; ++i) {
      for (int j = 0; j < 256; ++j) {
        const float t = (i * 256 + j) / 16000.f;
        random = 1664525u * random + 1013904223u;
        const float noise = static_cast<float>(random >> 8) / 8388608.f - 1.f;
        const float hum = (70 + 8 * std::sin(kTau * 5 * t)) * std::sin(kTau * 500 * t);
        const float room = level ? level * noise : hum + 12 * std::sin(kTau * 1500 * t);
        const float laugh = i < 1000 ? 0 : 3000 * sample(Sound::Burst, t - 16, .2f);
        samples[j] = static_cast<int16_t>(room + laugh);
      }
      audio.push(samples, 256);
      detector.listen(.016f, audio);
      if (i < 1000) TEST_ASSERT_EQUAL_FLOAT(0, detector.laughter());
    }
    TEST_ASSERT_TRUE(detector.laughter() > .3f);
  }
}

static void test_long_syllables_and_a_lone_burst_do_not_score() {
  Trial trial;
  trial.play(Sound::Speech, .38f, 5);
  trial.play(Sound::Burst, .2f, .18f);
  TEST_ASSERT_EQUAL_FLOAT(0, trial.high);
}

static void test_dance_needs_repeat_motion_and_gets_a_tempo_bonus() {
  Trial dance, fast, synced, independent;
  dance.play(Sound::Quiet, .5f, 5, 2.f);
  fast.play(Sound::Quiet, .5f, 5, 4.5f);
  synced.play(Sound::Kick, .5f, 6, 2.f);
  independent.play(Sound::Kick, .5f, 6, 1.5f);
  TEST_ASSERT_TRUE(dance.dance > .9f);
  TEST_ASSERT_EQUAL_FLOAT(0, fast.high);
  TEST_ASSERT_TRUE(synced.high > independent.high + 6);
  TEST_ASSERT_TRUE(synced.high > 80);
}

static void test_pause_and_reset_clear_history_and_silence_releases_signals() {
  Trial trial;
  trial.play(Sound::Kick, .5f, 5, 2.f);
  trial.detector.reset();
  TEST_ASSERT_EQUAL_FLOAT(0, trial.detector.music());
  TEST_ASSERT_EQUAL_FLOAT(0, trial.detector.dance());
  trial.play(Sound::Kick, .5f, .45f);
  TEST_ASSERT_EQUAL_FLOAT(0, trial.detector.music());
  trial.play(Sound::Burst, .2f, 2.f);
  TEST_ASSERT_TRUE(trial.detector.laughter() > .6f);
  trial.play(Sound::Quiet, .5f, 3);
  TEST_ASSERT_TRUE(trial.detector.laughter() < .01f);
  trial.play(Sound::Kick, .5f, 4, 2.f);
  trial.detector.clearAudio();
  TEST_ASSERT_EQUAL_FLOAT(0, trial.detector.music());
  TEST_ASSERT_TRUE(trial.detector.dance() > .5f);  // motion still works without sound
}

static void test_bad_readings_do_not_disable_later_motion() {
  for (float bad : {NAN, INFINITY, -INFINITY}) {
    for (int axis = 0; axis < 3; ++axis) {
      fx::FunSignals detector;
      for (int i = 0; i < 300; ++i) {
        const float phase = kTau * 2 * i / 50;
        fx::Vec3 g = {.16f * std::cos(phase), 1.f + .34f * std::sin(phase), 0};
        if (i == 10) {
          if (axis == 0) g.x = bad;
          if (axis == 1) g.y = bad;
          if (axis == 2) g.z = bad;
        }
        detector.motion(i == 30 ? bad : .02f, g);
      }
      TEST_ASSERT_TRUE(detector.dance() > .7f);
    }
  }
}

static void test_missing_motion_fades_and_recovers_without_clearing_music() {
  Trial trial;
  trial.play(Sound::Kick, .5f, 5, 2.f);
  auto& detector = trial.detector;
  TEST_ASSERT_TRUE(detector.dance() > .7f);
  const float beat = detector.music();
  TEST_ASSERT_TRUE(beat > .5f);
  for (int i = 0; i < 150; ++i) detector.motion(.02f, {NAN, 1, 0});
  TEST_ASSERT_TRUE(detector.dance() < .01f);
  TEST_ASSERT_EQUAL_FLOAT(beat, detector.music());
  trial.play(Sound::Kick, .5f, 5, 2.f);
  TEST_ASSERT_TRUE(detector.dance() > .7f);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_silence_steady_bass_and_irregular_thumps_do_not_score);
  RUN_TEST(test_recurring_kicks_at_multiple_tempos_count_as_music_only);
  RUN_TEST(test_kick_harmonics_with_weak_bass_and_a_louder_melody);
  RUN_TEST(test_kicks_continue_through_gaps_in_the_melody);
  RUN_TEST(test_short_repeated_voiced_bursts_score_more_with_repetition);
  RUN_TEST(test_quiet_room_noise_does_not_count_as_laughter);
  RUN_TEST(test_long_syllables_and_a_lone_burst_do_not_score);
  RUN_TEST(test_dance_needs_repeat_motion_and_gets_a_tempo_bonus);
  RUN_TEST(test_pause_and_reset_clear_history_and_silence_releases_signals);
  RUN_TEST(test_bad_readings_do_not_disable_later_motion);
  RUN_TEST(test_missing_motion_fades_and_recovers_without_clearing_music);
  return UNITY_END();
}
