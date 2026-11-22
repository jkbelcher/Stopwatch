// Spin physics for something a motor turns and a finger can play, like a DJ's
// turntable. No hardware or graphics dependencies, so it unit-tests on the host.
#pragma once

#include <cstddef>

namespace fx {

struct TurntableConfig {
  float motorSpeed = 1.0f;     // the steady speed the motor holds
  float spinUpTime = 0.35f;    // seconds; time constant for regaining speed
  float spinDownTime = 1.5f;   // seconds; time constant for a boost to fade
  float gripTime = 0.25f;      // seconds; time constant of a finger's drag
  float gripDecel = 0.6f;      // rad/s^2 of extra drag, so a stop completes
  float maxSpeed = 8.0f;       // limit on the speed in either direction
  float fingerWindow = 0.08f;  // seconds of finger movement that give its speed
};

// A platter that a motor keeps turning and a finger can play:
//  - The motor holds a steady speed and pulls the platter back to it after any
//    disturbance: quickly when it is slower, slowly when it is faster, so a
//    boost lingers and fades.
//  - A finger resting on the platter drags it to a stop and holds it there. A
//    moving finger drags it along toward the finger's speed.
//  - Lifting a finger that is moving faster than the platter (a flick) leaves
//    the platter turning at the finger's speed, up to maxSpeed. A flick against
//    the motor's direction spins it backwards until the motor takes over.
//
// Angles are in radians and speeds in radians per second, positive in the
// motor's direction. The finger's position is an angle too: how far the
// platter would have turned had it moved exactly with the finger.
class Turntable {
 public:
  explicit Turntable(const TurntableConfig& config = TurntableConfig());

  // Turning at the motor speed from angle 0, with no finger down.
  void reset();

  // Advances by `dt` seconds. `touching` says whether a finger is down and
  // `fingerAngle` where it is; the angle is ignored while not touching.
  // Steps longer than 0.1 s are shortened to that.
  void update(float dt, bool touching, float fingerAngle);

  float angle() const { return angle_; }  // in [0, 2*pi)
  float speed() const { return speed_; }
  bool touched() const { return touching_; }
  // How fast the finger is moving, while one is down; otherwise 0.
  float fingerSpeed() const { return fingerSpeed_; }

 private:
  static constexpr std::size_t kSamples = 16;  // finger positions kept

  struct Sample {
    float time;
    float angle;
  };

  void addSample(float fingerAngle);
  float measureFingerSpeed() const;
  float drag(float speed, float target, float dt) const;
  void release();

  TurntableConfig config_;
  float angle_ = 0.0f;
  float speed_ = 0.0f;
  bool touching_ = false;
  float fingerSpeed_ = 0.0f;
  float touchTime_ = 0.0f;  // seconds since the finger came down
  Sample samples_[kSamples] = {};
  std::size_t sampleCount_ = 0;  // valid entries in samples_
  std::size_t newest_ = 0;       // index of the newest entry
};

}  // namespace fx
