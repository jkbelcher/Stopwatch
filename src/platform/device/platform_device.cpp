// Platform implementation for the real watch. Built only by the `stopwatch`
// environment.
#include <M5Unified.h>
#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <cstdarg>
#include <cstdio>

#include "fx/sample_ring.h"
#include "platform/Platform.h"

namespace {

// M5Unified captures sound on a task of its own, into buffers it is lent. It
// is lent the two chunks below. As each one fills, onChunkFilled() moves its
// samples into a queue for the app and lends the chunk straight back, so the
// task always has the other chunk to carry on into and capture has no gaps,
// however long the app spends on a frame.
constexpr size_t kChunkSamples = 256;   // 16 ms at 16 kHz
constexpr size_t kQueueSamples = 2048;  // sound kept waiting for the app: 128 ms

int16_t micChunks[2][kChunkSamples];
fx::SampleRing<kQueueSamples> micQueue;
bool micOn = false;

// Where settings are kept in the flash's settings area (NVS). M5GFX and
// M5Unified keep their own values there under their own names.
constexpr char kSettingsNamespace[] = "stopwatch";

// Runs on M5Unified's capture task, so it has to be quick and never wait.
void onChunkFilled(void*, void* data, size_t length) {
  auto* chunk = static_cast<int16_t*>(data);
  micQueue.write(chunk, length);  // dropped if the app has fallen far behind
  M5.Mic.record(chunk, length);   // at the rate capture is already running at
}

// startJob() hands the job to a task on the other core and gives jobStart;
// the task runs it and gives jobDone, which waitForJob() takes. The
// semaphores also make sure each core sees what the other wrote.
TaskHandle_t jobTask = nullptr;
SemaphoreHandle_t jobStart = nullptr;
SemaphoreHandle_t jobDone = nullptr;
void (*jobToRun)(void*) = nullptr;
void* jobContext = nullptr;
bool jobRunning = false;

void runJobs(void*) {
  for (;;) {
    xSemaphoreTake(jobStart, portMAX_DELAY);
    jobToRun(jobContext);
    xSemaphoreGive(jobDone);
  }
}

}  // namespace

namespace platform {

void begin() {
  auto cfg = M5.config();
  M5.begin(cfg);
}

lgfx::LGFX_Device& display() { return M5.Display; }

Input pollInput() {
  M5.update();

  Input input;
  input.buttonA = M5.BtnA.isPressed();  // already debounced by M5Unified
  input.buttonB = M5.BtnB.isPressed();
  if (M5.Touch.getCount() > 0) {
    // M5Unified holds x and y still until the finger has moved a few pixels
    // from where it landed, which keeps a resting finger free of jitter.
    const auto& touch = M5.Touch.getDetail();
    input.touching = touch.isPressed();
    input.touchX = touch.x;
    input.touchY = touch.y;
  }
  return input;
}

void present(M5Canvas& canvas) { canvas.pushSprite(&M5.Display, 0, 0); }

void setBrightness(uint8_t level) { M5.Display.setBrightness(level); }

int loadSetting(const char* key, int fallback) {
  Preferences settings;
  if (!settings.begin(kSettingsNamespace, false)) return fallback;
  const int value = settings.isKey(key) ? settings.getInt(key, fallback) : fallback;
  settings.end();
  return value;
}

void saveSetting(const char* key, int value) {
  Preferences settings;
  if (!settings.begin(kSettingsNamespace, false) || settings.putInt(key, value) == 0) {
    logf("could not save setting %s", key);
  }
  settings.end();
}

bool loadText(const char* key, char* out, size_t size) {
  if (size == 0) return false;
  out[0] = '\0';

  Preferences settings;
  if (!settings.begin(kSettingsNamespace, false)) return false;
  // Asked for the length first, since reading text that does not fit logs an
  // error. The length counts the character that ends the text.
  bool found = false;
  if (settings.isKey(key)) {
    const size_t length = settings.getStringLength(key);
    found = length > 1 && length <= size && settings.getString(key, out, size) > 0;
  }
  settings.end();
  if (!found) out[0] = '\0';
  return found;
}

void saveText(const char* key, const char* text) {
  Preferences settings;
  if (!settings.begin(kSettingsNamespace, false) || settings.putString(key, text) == 0) {
    logf("could not save setting %s", key);
  }
  settings.end();
}

bool micStart(uint32_t sampleRate) {
  if (micOn) return true;
  if (!M5.Mic.isEnabled()) return false;

  micQueue.clear();
  M5.Mic.setBufferReleaseCallback(nullptr, onChunkFilled);
  // The first request wakes the audio codec and starts the capture task. The
  // codec then takes about a second to settle, and gives silence until it has.
  for (auto& chunk : micChunks) {
    if (!M5.Mic.record(chunk, kChunkSamples, sampleRate)) {
      M5.Mic.end();
      return false;
    }
  }
  micOn = true;
  return true;
}

void micStop() {
  if (!micOn) return;
  // Stops the capture task and I2S, and puts the codec's input back to sleep.
  M5.Mic.end();
  micOn = false;
}

size_t micRead(int16_t* samples, size_t maxSamples) {
  return micOn ? micQueue.read(samples, maxSamples) : 0;
}

bool readGravity(fx::Vec3* gravity) {
  if (!M5.Imu.isEnabled()) return false;
  M5.Imu.update();
  const auto& data = M5.Imu.getImuData();
  // An accelerometer at rest reports the force holding it up, which is the
  // opposite of the pull. In this watch the sensor sits a quarter turn round
  // from the screen: its x runs down the screen (seen on the watch: held
  // upright, it reads -1 g on x), which puts its y to the screen's right if
  // its z comes out of the screen toward the viewer, as M5Unified has it.
  // The sign of each screen axis is set here and nowhere else.
  *gravity = {-data.accel.y, -data.accel.x, data.accel.z};
  return true;
}

uint32_t millis() { return M5.millis(); }

void delay(uint32_t ms) { M5.delay(ms); }

void logf(const char* format, ...) {
  char line[192];
  va_list args;
  va_start(args, format);
  vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  M5.Log.printf("%s\n", line);
}

void startJob(void (*job)(void*), void* context) {
  waitForJob();
  static bool noTask = false;
  if (jobTask == nullptr && !noTask) {
    jobStart = xSemaphoreCreateBinary();
    jobDone = xSemaphoreCreateBinary();
    // The app runs on one core (core 1, the Arduino default); the jobs go on
    // the other, at the app's own priority.
    const BaseType_t otherCore = xPortGetCoreID() == 0 ? 1 : 0;
    if (jobStart != nullptr && jobDone != nullptr) {
      xTaskCreatePinnedToCore(runJobs, "jobs", 8192, nullptr, uxTaskPriorityGet(nullptr), &jobTask, otherCore);
    }
    if (jobTask == nullptr) {
      noTask = true;
      logf("could not start a task for jobs, so they run in line");
    }
  }
  if (jobTask == nullptr) {
    job(context);
    return;
  }
  jobToRun = job;
  jobContext = context;
  jobRunning = true;
  xSemaphoreGive(jobStart);
}

void waitForJob() {
  if (!jobRunning) return;
  xSemaphoreTake(jobDone, portMAX_DELAY);
  jobRunning = false;
}

}  // namespace platform
