#include <unity.h>

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "fx/audio.h"

namespace {

constexpr double kTwoPi = 6.283185307179586;
constexpr float kRate = 16000.0f;
constexpr int kWindow = static_cast<int>(fx::AudioAnalyzer::kWindow);
constexpr int kBins = static_cast<int>(fx::AudioAnalyzer::kBins);

// The octave bands a spectrum display would use: centred on 62.5 Hz, 125 Hz
// and so on up to 8 kHz.
constexpr int kOctaves = 8;
constexpr float kOctavesLowHz = 44.19f;                  // 62.5 / sqrt(2)
constexpr float kOctavesHighHz = kOctavesLowHz * 256.0f;

fx::AudioAnalyzer& freshAnalyzer() {
  static fx::AudioAnalyzer audio;
  audio.reset(kRate);
  return audio;
}

// Feeds `count` samples of a sine wave, a few at a time as a microphone would.
// `amplitude` and `offset` are fractions of full scale.
void playTone(fx::AudioAnalyzer& audio, double hz, double amplitude, int count,
              double offset = 0.0) {
  int16_t chunk[48];
  for (int done = 0; done < count;) {
    int length = 0;
    for (; length < 48 && done < count; ++length, ++done) {
      const double value = amplitude * std::sin(kTwoPi * hz * done / kRate) + offset;
      chunk[length] = static_cast<int16_t>(std::lround(value * 32767.0));
    }
    audio.push(chunk, static_cast<std::size_t>(length));
  }
}

void playSilence(fx::AudioAnalyzer& audio, int count) { playTone(audio, 0.0, 0.0, count); }

float totalPower(const fx::AudioAnalyzer& audio) {
  float sum = 0.0f;
  for (int k = 0; k < kBins; ++k) sum += audio.spectrum()[k];
  return sum;
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_power_in_decibels() {
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.0f, fx::powerToDb(1.0f));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, -3.01f, fx::powerToDb(0.5f));
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, -20.0f, fx::powerToDb(0.01f));
  // Silence has a floor rather than minus infinity.
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, -120.0f, fx::powerToDb(0.0f));
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, -120.0f, fx::powerToDb(-1.0f));
}

static void test_starts_silent() {
  const fx::AudioAnalyzer& audio = freshAnalyzer();
  TEST_ASSERT_EQUAL_FLOAT(kRate, audio.sampleRate());
  TEST_ASSERT_EQUAL_FLOAT(31.25f, audio.binHz());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, audio.rms());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, audio.peak());
  for (int k = 0; k < kBins; ++k) TEST_ASSERT_EQUAL_FLOAT(0.0f, audio.spectrum()[k]);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, audio.bandPower(20.0f, 8000.0f));
}

static void test_level_of_a_full_scale_sine() {
  fx::AudioAnalyzer& audio = freshAnalyzer();
  playTone(audio, 1000.0, 1.0, 4 * kWindow);
  TEST_ASSERT_FLOAT_WITHIN(0.005f, 0.7071f, audio.rms());
  TEST_ASSERT_FLOAT_WITHIN(0.005f, 1.0f, audio.peak());
}

static void test_level_follows_amplitude() {
  fx::AudioAnalyzer& audio = freshAnalyzer();
  playTone(audio, 1000.0, 0.1, 4 * kWindow);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.07071f, audio.rms());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.1f, audio.peak());
}

static void test_tone_lands_in_its_spectrum_entry() {
  fx::AudioAnalyzer& audio = freshAnalyzer();
  playTone(audio, 1000.0, 1.0, 4 * kWindow);  // exactly entry 32 at 31.25 Hz each
  const float* spectrum = audio.spectrum();

  int loudest = 0;
  for (int k = 1; k < kBins; ++k) {
    if (spectrum[k] > spectrum[loudest]) loudest = k;
  }
  TEST_ASSERT_EQUAL_INT(32, loudest);

  // The taper spreads it over three entries: two thirds of the power in the
  // middle and a sixth each side. A full-scale sine has power 0.5.
  TEST_ASSERT_FLOAT_WITHIN(0.002f, 0.5f * 2.0f / 3.0f, spectrum[32]);
  TEST_ASSERT_FLOAT_WITHIN(0.002f, 0.5f / 6.0f, spectrum[31]);
  TEST_ASSERT_FLOAT_WITHIN(0.002f, 0.5f / 6.0f, spectrum[33]);
  TEST_ASSERT_TRUE(spectrum[29] < 1e-6f);
  TEST_ASSERT_TRUE(spectrum[35] < 1e-6f);
}

static void test_spectrum_adds_up_to_the_power() {
  // On an entry, between entries, and two tones at once.
  fx::AudioAnalyzer& onEntry = freshAnalyzer();
  playTone(onEntry, 1000.0, 1.0, 4 * kWindow);
  TEST_ASSERT_FLOAT_WITHIN(0.003f, 0.5f, totalPower(onEntry));
  TEST_ASSERT_FLOAT_WITHIN(0.003f, onEntry.rms() * onEntry.rms(), totalPower(onEntry));

  fx::AudioAnalyzer& between = freshAnalyzer();
  playTone(between, 1015.0, 1.0, 4 * kWindow);
  TEST_ASSERT_FLOAT_WITHIN(0.003f, 0.5f, totalPower(between));

  fx::AudioAnalyzer& quiet = freshAnalyzer();
  playTone(quiet, 3210.0, 0.2, 4 * kWindow);
  TEST_ASSERT_FLOAT_WITHIN(0.0002f, 0.02f, totalPower(quiet));
}

static void test_constant_offset_is_not_sound() {
  fx::AudioAnalyzer& audio = freshAnalyzer();
  playTone(audio, 0.0, 0.0, static_cast<int>(kRate), 0.5);  // a second of +0.5
  TEST_ASSERT_TRUE(audio.rms() < 1e-4f);
  TEST_ASSERT_TRUE(audio.peak() < 1e-4f);
  TEST_ASSERT_TRUE(totalPower(audio) < 1e-6f);

  // A tone riding on an offset measures as the tone alone.
  playTone(audio, 1000.0, 0.25, static_cast<int>(kRate), 0.5);
  TEST_ASSERT_FLOAT_WITHIN(0.002f, 0.25f * 0.7071f, audio.rms());
  TEST_ASSERT_FLOAT_WITHIN(0.004f, 0.25f, audio.peak());
}

static void test_bass_gets_past_the_offset_filter() {
  fx::AudioAnalyzer& audio = freshAnalyzer();
  playTone(audio, 62.5, 1.0, static_cast<int>(kRate));
  TEST_ASSERT_TRUE(audio.rms() > 0.65f);
}

static void test_band_power_finds_the_tone() {
  fx::AudioAnalyzer& audio = freshAnalyzer();
  playTone(audio, 1000.0, 1.0, 4 * kWindow);
  TEST_ASSERT_FLOAT_WITHIN(0.003f, 0.5f, audio.bandPower(707.0f, 1414.0f));
  TEST_ASSERT_TRUE(audio.bandPower(354.0f, 707.0f) < 1e-5f);
  TEST_ASSERT_TRUE(audio.bandPower(1414.0f, 2828.0f) < 1e-5f);
}

static void test_neighbouring_bands_add_up() {
  fx::AudioAnalyzer& audio = freshAnalyzer();
  playTone(audio, 1015.0, 1.0, 4 * kWindow);

  // Edges that fall part-way through entries, including inside the tone.
  const float edges[] = {900.0f, 990.0f, 1003.0f, 1011.0f, 1040.0f, 1200.0f};
  float pieces = 0.0f;
  for (int i = 0; i + 1 < 6; ++i) pieces += audio.bandPower(edges[i], edges[i + 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, audio.bandPower(900.0f, 1200.0f), pieces);

  // A band wide enough for everything holds everything.
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, totalPower(audio), audio.bandPower(-100.0f, 1e9f));
}

static void test_band_narrower_than_an_entry_takes_its_share() {
  fx::AudioAnalyzer& audio = freshAnalyzer();
  playTone(audio, 1000.0, 1.0, 4 * kWindow);
  // Entry 32 spans 984.375 to 1015.625 Hz; a 10 Hz band inside it is 0.32 of it.
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, audio.spectrum()[32] * 0.32f, audio.bandPower(995.0f, 1005.0f));
}

static void test_bad_band_requests_give_nothing() {
  fx::AudioAnalyzer& audio = freshAnalyzer();
  playTone(audio, 1000.0, 1.0, 4 * kWindow);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, audio.bandPower(2000.0f, 500.0f));  // backwards
  TEST_ASSERT_EQUAL_FLOAT(0.0f, audio.bandPower(1000.0f, 1000.0f));  // empty
  TEST_ASSERT_EQUAL_FLOAT(0.0f, audio.bandPower(9000.0f, 20000.0f));  // above half the rate
  TEST_ASSERT_EQUAL_FLOAT(0.0f, audio.bandPower(NAN, 2000.0f) * 0.0f);  // no crash
  TEST_ASSERT_EQUAL_FLOAT(0.0f, audio.bandPower(500.0f, NAN));

  float out[3] = {1.0f, 1.0f, 1.0f};
  audio.bands(out, 3, 2000.0f, 500.0f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, out[0] + out[1] + out[2]);
  audio.bands(nullptr, 3, 500.0f, 2000.0f);  // no crash
  audio.bands(out, 0, 500.0f, 2000.0f);
}

static void test_octave_bands_sort_tones_by_pitch() {
  const double tones[kOctaves] = {62.5, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 7000.0};
  for (int played = 0; played < kOctaves; ++played) {
    fx::AudioAnalyzer& audio = freshAnalyzer();
    playTone(audio, tones[played], 0.5, 8 * kWindow);

    float bands[kOctaves];
    audio.bands(bands, kOctaves, kOctavesLowHz, kOctavesHighHz);
    int loudest = 0;
    float sum = 0.0f;
    for (int b = 0; b < kOctaves; ++b) {
      if (bands[b] > bands[loudest]) loudest = b;
      sum += bands[b];
    }
    TEST_ASSERT_EQUAL_INT(played, loudest);
    // Nearly all of it is in that band. The two lowest bands are only an
    // entry or three wide, so more of a tone there spills into the next band.
    const float share = played == 0 ? 0.8f : (played == 1 ? 0.9f : 0.97f);
    TEST_ASSERT_TRUE(bands[loudest] > share * sum);
  }
}

static void test_bands_cover_the_range_between_them() {
  fx::AudioAnalyzer& audio = freshAnalyzer();
  playTone(audio, 440.0, 0.8, 4 * kWindow);
  float bands[kOctaves];
  audio.bands(bands, kOctaves, kOctavesLowHz, kOctavesHighHz);
  float sum = 0.0f;
  for (float band : bands) sum += band;
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, audio.bandPower(kOctavesLowHz, kOctavesHighHz), sum);

  float whole = 0.0f;
  audio.bands(&whole, 1, 300.0f, 600.0f);
  TEST_ASSERT_EQUAL_FLOAT(audio.bandPower(300.0f, 600.0f), whole);
}

static void test_window_slides_on_to_new_sound() {
  fx::AudioAnalyzer& audio = freshAnalyzer();
  playTone(audio, 1000.0, 1.0, 4 * kWindow);  // ends where the wave crosses zero
  TEST_ASSERT_TRUE(audio.rms() > 0.7f);

  playSilence(audio, kWindow / 2);  // half the window is still tone
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.5f, audio.rms());

  playSilence(audio, kWindow / 2);
  TEST_ASSERT_TRUE(audio.rms() < 0.01f);
  TEST_ASSERT_TRUE(audio.bandPower(707.0f, 1414.0f) < 1e-4f);
}

static void test_only_the_latest_window_counts() {
  // Far more than a window at once: only the end of it is measured.
  static int16_t samples[5 * fx::AudioAnalyzer::kWindow];
  const int total = 5 * kWindow;
  for (int n = 0; n < total; ++n) {
    const bool lastWindow = n >= total - kWindow;
    const double hz = lastWindow ? 2000.0 : 500.0;
    const double amplitude = lastWindow ? 0.1 : 1.0;
    samples[n] = static_cast<int16_t>(
        std::lround(amplitude * std::sin(kTwoPi * hz * n / kRate) * 32767.0));
  }
  fx::AudioAnalyzer& audio = freshAnalyzer();
  audio.push(samples, static_cast<std::size_t>(total));

  TEST_ASSERT_FLOAT_WITHIN(0.002f, 0.0707f, audio.rms());
  TEST_ASSERT_FLOAT_WITHIN(0.0003f, 0.005f, audio.bandPower(1414.0f, 2828.0f));
  TEST_ASSERT_TRUE(audio.bandPower(354.0f, 707.0f) < 1e-5f);
}

static void test_answers_are_kept_until_more_sound_arrives() {
  fx::AudioAnalyzer& audio = freshAnalyzer();
  playTone(audio, 1000.0, 1.0, 4 * kWindow);

  const float* first = audio.spectrum();
  const float entry = first[32];
  const float rms = audio.rms();
  TEST_ASSERT_EQUAL_PTR(first, audio.spectrum());
  TEST_ASSERT_EQUAL_FLOAT(entry, audio.spectrum()[32]);
  TEST_ASSERT_EQUAL_FLOAT(rms, audio.rms());

  playTone(audio, 3000.0, 0.5, 4 * kWindow);
  TEST_ASSERT_TRUE(audio.spectrum()[32] < 1e-5f);
  TEST_ASSERT_TRUE(audio.spectrum()[96] > 0.05f);
  TEST_ASSERT_FLOAT_WITHIN(0.005f, 0.5f * 0.7071f, audio.rms());
}

static void test_empty_pushes_change_nothing() {
  fx::AudioAnalyzer& audio = freshAnalyzer();
  playTone(audio, 1000.0, 1.0, 4 * kWindow);
  const float rms = audio.rms();
  const int16_t sample = 12345;
  audio.push(&sample, 0);
  audio.push(nullptr, 10);
  TEST_ASSERT_EQUAL_FLOAT(rms, audio.rms());
}

static void test_reset_forgets_and_takes_a_new_rate() {
  fx::AudioAnalyzer& audio = freshAnalyzer();
  playTone(audio, 1000.0, 1.0, 4 * kWindow);
  audio.reset(8000.0f);
  TEST_ASSERT_EQUAL_FLOAT(8000.0f, audio.sampleRate());
  TEST_ASSERT_EQUAL_FLOAT(15.625f, audio.binHz());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, audio.rms());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, totalPower(audio));

  // A rate that makes no sense leaves the old one in place.
  audio.reset(0.0f);
  TEST_ASSERT_EQUAL_FLOAT(8000.0f, audio.sampleRate());
  audio.reset(-44100.0f);
  TEST_ASSERT_EQUAL_FLOAT(8000.0f, audio.sampleRate());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_power_in_decibels);
  RUN_TEST(test_starts_silent);
  RUN_TEST(test_level_of_a_full_scale_sine);
  RUN_TEST(test_level_follows_amplitude);
  RUN_TEST(test_tone_lands_in_its_spectrum_entry);
  RUN_TEST(test_spectrum_adds_up_to_the_power);
  RUN_TEST(test_constant_offset_is_not_sound);
  RUN_TEST(test_bass_gets_past_the_offset_filter);
  RUN_TEST(test_band_power_finds_the_tone);
  RUN_TEST(test_neighbouring_bands_add_up);
  RUN_TEST(test_band_narrower_than_an_entry_takes_its_share);
  RUN_TEST(test_bad_band_requests_give_nothing);
  RUN_TEST(test_octave_bands_sort_tones_by_pitch);
  RUN_TEST(test_bands_cover_the_range_between_them);
  RUN_TEST(test_window_slides_on_to_new_sound);
  RUN_TEST(test_only_the_latest_window_counts);
  RUN_TEST(test_answers_are_kept_until_more_sound_arrives);
  RUN_TEST(test_empty_pushes_change_nothing);
  RUN_TEST(test_reset_forgets_and_takes_a_new_rate);
  return UNITY_END();
}
