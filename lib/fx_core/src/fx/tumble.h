// Loose squares inside a round screen: they fall the way they are pulled,
// land on the rim and on each other, and tumble into a pile. No hardware or
// graphics dependencies, so it unit-tests on the host.
#pragma once

#include <cstdint>

namespace fx {

// Distances are in pixels with y downwards, speeds in pixels a second.
struct TumbleConfig {
  float width = 466.0f;    // the screen; the squares stay inside its circle
  float height = 466.0f;
  float side = 32.0f;      // of every square
  float fill = 1.0f / 3.0f;  // the share of the round screen the squares cover
  float gravity = 1800.0f;   // how fast a pull of 1 g speeds a square up
  float bounce = 0.5f;     // share of its speed a square keeps on a hard landing
  float friction = 0.35f;  // how much squares grip the rim and each other
  // A shake stirs the squares up like the snow in a snow globe (setShake).
  float swirl = 240.0f;    // about how fast the liquid flows just after a hard shake
  float drift = 70.0f;     // the fastest stirred-up squares sink through it
  float stirTime = 7.0f;   // seconds a full stir takes to die away
};

// The squares and what holds them in.
//  - Each is a rigid square that can turn, so one landing on a corner topples
//    and one pushed off a pile rolls down it.
//  - The rim of the round screen is the only wall.
//  - The pull is whatever setPull() last said, so turning the watch sends the
//    pile round the rim.
//  - A shake, from setShake(), stirs the squares up as if they were the snow
//    in a snow globe: they lift off the pile, swirl round in the liquid and
//    twirl as they drift slowly back down. The swirl dies away over
//    `stirTime`, and the squares then fall and pile up as before.
//  - A pile that has come to rest stays perfectly still, and costs next to
//    nothing, until the watch is turned or shaken.
class Tumble {
 public:
  static constexpr int kMaxSquares = 64;
  // Places where squares touch that are handled in one step. A settled pile
  // of 64 has well under this many; any beyond it are left for the next step.
  static constexpr int kMaxContacts = 320;

  struct Square {
    float x = 0.0f;      // its middle
    float y = 0.0f;
    float angle = 0.0f;  // radians, turning +x toward +y
    float vx = 0.0f;
    float vy = 0.0f;
    float spin = 0.0f;   // radians a second
  };

  // Lays the squares out as a block in the middle of the screen, at rest
  // except for the slightest turn, and pulled straight down the screen. As
  // many as cover `fill` of the screen, up to kMaxSquares. `seed` decides the
  // turns, and so how the block breaks up.
  void begin(const TumbleConfig& config, uint32_t seed = 1);

  // Which way the squares are pulled and how hard, in g: x to the right and
  // y down the screen. (0, 1) is the watch held upright. A pull of more than
  // kMaxPull is cut down to that, and one that is not a number is ignored.
  void setPull(float x, float y);
  static constexpr float kMaxPull = 2.5f;

  // How hard the watch is being shaken, in g, as fx::ShakeMeter measures it.
  // Holds until the next call. The harder and the longer the shake, the more
  // it stirs the squares up, up to a full stir after a second or so of hard
  // shaking. A shake of kShakeThreshold or less stirs nothing, so turning the
  // watch still just tumbles the pile. One that is not a number is ignored.
  void setShake(float shake);
  static constexpr float kShakeThreshold = 0.6f;

  // How stirred up the squares are: 0 when nothing has been shaken lately, 1
  // just after a hard shake. It falls steadily to 0 over `stirTime`.
  float stir() const { return stir_; }

  // Advances by `dt` seconds. A long step is cut short and taken in several
  // goes, so a hitch does not throw squares through each other.
  void step(float dt);

  int count() const { return count_; }
  const Square& square(int index) const { return squares_[index]; }

  // The four corners of a square, in order round it: x then y of each. Drawn
  // `inset` pixels inside its real edge, which leaves a gap between
  // neighbours.
  void corners(int index, float inset, float out[8]) const;

  // The middle of the screen and how far the rim is from it.
  float centreX() const { return centreX_; }
  float centreY() const { return centreY_; }
  float rimRadius() const { return rim_; }

  // How many places squares touched the rim or each other in the last step.
  int contactCount() const { return contactCount_; }

  // Whether the pile has come to rest. It is then held perfectly still, and
  // step() does next to nothing, until the watch is turned or shaken.
  bool resting() const { return asleep_; }

  const TumbleConfig& config() const { return config_; }

 private:
  struct Body {
    float cos = 1.0f;  // of its angle, worked out once a step
    float sin = 0.0f;
    // Extra movement for this step only, which works squares that overlap
    // out of each other. Kept apart from their real speed so that it is gone
    // again afterwards: squares forced together ease apart, and do not fly.
    float easeX = 0.0f;
    float easeY = 0.0f;
    float easeSpin = 0.0f;
  };

  // One place where a square touches another, or the rim.
  struct Contact {
    int16_t a = 0;
    int16_t b = 0;       // the other square, or -1 for the rim
    uint32_t key = 0;    // tells it from every other, from step to step
    float nx = 0.0f;     // the way out of `a`, toward `b`
    float ny = 0.0f;
    float rax = 0.0f;    // from the middle of `a` to the place
    float ray = 0.0f;
    float rbx = 0.0f;    // and from the middle of `b`
    float rby = 0.0f;
    float overlap = 0.0f;  // how far the two have sunk into each other
    float massN = 0.0f;
    float massT = 0.0f;
    // The slowest the two may move apart: 0, or below 0 short of the rim,
    // where a corner may close the gap it has left.
    float bias = 0.0f;
    bool bounces = false;  // hit hard enough to bounce
    float ease = 0.0f;    // the speed at which an overlap is worked out
    float pushN = 0.0f;   // the push so far, apart and along
    float pushT = 0.0f;
    float pushE = 0.0f;   // and the push that works the overlap out
    float carried = 0.0f;  // the push apart carried over from the step before
    float leastN = 0.0f;   // the least the push apart may come down to
    float bounced = 0.0f;  // the part of the push apart that is the bounce
  };

  // The push at a contact in the last step, which is where this step starts
  // from. That is what lets a pile sit still instead of sagging and jumping.
  struct Memory {
    uint32_t key = 0;
    float pushN = 0.0f;
    float pushT = 0.0f;
  };

  void subStep(float h);
  void stirUp(float h);
  void startSwirl();
  float nextRandom();
  void flow(float x, float y, float* ux, float* uy) const;
  void findContacts(float h);
  void touchRim(int a, float h);
  void touchSquares(int a, int b);
  void addContact(int a, int b, int feature, float px, float py, float nx, float ny, float overlap);
  void prepare(float h);
  void solve();
  bool rebound();
  void remember();

  TumbleConfig config_;
  Square squares_[kMaxSquares];
  Body bodies_[kMaxSquares];
  Contact contacts_[kMaxContacts];
  Memory memory_[kMaxContacts];
  int count_ = 0;
  int contactCount_ = 0;
  int memoryCount_ = 0;
  int memoryCursor_ = 0;
  float half_ = 16.0f;      // half a side
  float invInertia_ = 0.0f;  // of a square whose mass is 1
  float centreX_ = 233.0f;
  float centreY_ = 233.0f;
  float rim_ = 233.0f;
  float pullX_ = 0.0f;
  float pullY_ = 1.0f;
  float lastH_ = 0.0f;
  bool asleep_ = false;      // the whole pile, at rest; see resting()
  float calm_ = 0.0f;        // seconds no square has moved more than slowly
  float restPullX_ = 0.0f;   // the pull when it fell asleep
  float restPullY_ = 1.0f;
  uint32_t seed_ = 1;
  uint32_t random_ = 1;

  // The snow globe.
  float steadyX_ = 0.0f;  // the pull with any shake taken out
  float steadyY_ = 1.0f;
  float shake_ = 0.0f;
  float stir_ = 0.0f;
  float flowTime_ = 0.0f;   // seconds the liquid has been swirling
  float whirl_ = 1.0f;      // which way it goes round: 1 clockwise, -1 not
  float waveX_[3] = {};     // which way each eddy wave runs, different every stir
  float waveY_[3] = {};
  float twirl_[kMaxSquares] = {};  // how each square spins as it drifts, radians a second
  struct Wander {
    float speedX = 1.0f;  // radians a second
    float speedY = 1.0f;
    float phaseX = 0.0f;
    float phaseY = 0.0f;
  };
  Wander wander_[kMaxSquares];
};

}  // namespace fx
