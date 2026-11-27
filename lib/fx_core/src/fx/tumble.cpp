#include "fx/tumble.h"

#include <cmath>

namespace fx {

namespace {

constexpr float kPi = 3.14159265f;

// A step is taken in at least kLeastGoes goes, none longer than kLongestStep.
// A pile settles far better in several short goes, each with a few passes
// over the contacts, than in one long go with as many passes in all: in one
// go of 8 passes about one pile in seven never quite settles, as the weight of
// the top rows does not reach the bottom ones, and it takes 32 to settle them
// all. A slower screen takes the same 4 goes, each a little longer, so a slow
// frame does not make the next one slower still, until kLongestStep is
// reached.
constexpr int kLeastGoes = 4;
constexpr float kLongestStep = 1.0f / 120.0f;

// The most time one call to step() advances, so a hitch does not turn into a
// long burst of work.
constexpr float kMaxStep = 0.05f;

// How many times a go goes over the contacts, sharing the pushes out. More
// makes a deep pile firmer and costs more.
constexpr int kIterations = 4;

// How many more times a go goes over the contacts after something has
// bounced, so that a bounce does not knock a square into another or through
// the rim. A go with no bounce, as in a pile at rest, skips them.
constexpr int kReboundIterations = 4;

// A pile that has come to rest is put to sleep: held still, and not worked
// out at all, until the watch is turned or shaken. Awake, a settled pile can
// sway very slightly for a long time, and now and then slump. It sleeps once
// no corner has moved faster than kSleepSpeed, in pixels a second, for
// kSleepTime seconds, and wakes when the pull has changed by more than
// kWakePull, in g, since it fell asleep: more than the sensor's noise, and
// less than any tilt that could make it slide.
constexpr float kSleepSpeed = 4.0f;
constexpr float kSleepTime = 0.5f;
constexpr float kWakePull = 0.05f;

// A corner this close to the rim, in pixels, touches it already, and is let
// move no further than up to it. Without that a corner only touches once it
// is past the rim, and a square knocked hard toward it, by the pull or by its
// neighbours, can sink half its side through before it is pushed back.
constexpr float kRimMargin = 16.0f;

// Squares that touch are left sunk this far into each other, in pixels, so
// that a square at rest keeps touching what it rests on from step to step.
constexpr float kSlop = 0.5f;

// The share of any deeper overlap that a step takes out, and the fastest it
// may move squares to do so.
constexpr float kCorrection = 0.3f;
constexpr float kMaxEaseSpeed = 600.0f;

// Only a landing faster than this bounces. A square at rest "lands" on every
// step at the speed the pull gave it during that step, and must not bounce.
constexpr float kBounceSpeed = 110.0f;

constexpr float kMaxSpeed = 3000.0f;
constexpr float kMaxSpin = 40.0f;

// The squares start this far apart, as a share of a side, and turning no
// faster than this, in radians a second.
constexpr float kStartGap = 0.06f;
constexpr float kStartSpin = 0.5f;

// The snow globe.
//
// A shake adds this much stir for each g it is over the threshold, each
// second: shaking hard, at around 2.5 g, stirs fully in under a second.
constexpr float kStirPerShake = 0.7f;

// While the stir is above this the squares float in the liquid, sinking at
// TumbleConfig::drift. Below it they are let go bit by bit, and by a stir of
// 0 they fall freely again.
constexpr float kFloatUntil = 0.3f;

// How quickly a floating square takes up the movement of the liquid around
// it: in 1 / kDrag seconds it has taken up most of it.
constexpr float kDrag = 4.0f;

// How long the squares' weight takes to follow a change in the pull, in
// seconds. A turn of the watch is followed; a shake, back and forth several
// times a second, is not.
constexpr float kSteadyTime = 0.15f;

// The liquid's flow is the sum of one whirl round the middle of the screen
// and three waves of eddies running across it, which keep the squares from
// all going round together. They are measured with the rim at 1.
constexpr float kWhirl = 0.28f;
struct Wave {
  float number;  // how many radians it goes through across one rim radius
  float speed;   // how fast it runs, radians a second
  float size;
};
constexpr Wave kWaves[3] = {
    {2.7f, 0.9f, 0.15f},
    {3.6f, -1.2f, 0.11f},
    {4.5f, 1.05f, 0.08f},
};

// How fast squares twirl as they drift, at most and at least, radians a
// second.
constexpr float kMostTwirl = 2.2f;
constexpr float kLeastTwirl = 0.6f;

// Each square also wanders about on its own, which spreads them out instead
// of carrying them round in clumps: as fast as this share of the flow, along
// a loop that it goes round at between these speeds, radians a second.
constexpr float kWander = 0.7f;
constexpr float kSlowestWander = 0.6f;
constexpr float kFastestWander = 1.4f;

// While the watch is being shaken every square is jostled about, as hard as
// this share of TumbleConfig::swirl for each g of shake over the threshold.
// It is a random walk, so it is given per square root of a second, which
// keeps it the same at any frame rate.
constexpr float kJostle = 3.0f;

float clampTo(float v, float limit) { return v > limit ? limit : (v < -limit ? -limit : v); }

}  // namespace

void Tumble::begin(const TumbleConfig& config, uint32_t seed) {
  config_ = config;
  seed_ = seed;
  centreX_ = config_.width * 0.5f;
  centreY_ = config_.height * 0.5f;
  rim_ = (config_.width < config_.height ? config_.width : config_.height) * 0.5f;
  if (!(rim_ > 0.0f)) rim_ = 0.0f;

  const float side = config_.side > 1.0f ? config_.side : 1.0f;
  half_ = side * 0.5f;
  invInertia_ = 6.0f / (side * side);  // a square of mass 1

  float fill = config_.fill;
  if (!(fill > 0.0f)) fill = 0.0f;
  if (fill > 1.0f) fill = 1.0f;
  const float wanted = fill * kPi * rim_ * rim_ / (side * side);
  count_ = wanted < kMaxSquares ? static_cast<int>(std::lround(wanted)) : kMaxSquares;

  // A block as near square as the number allows, the last row centred.
  const int columns = count_ > 0 ? static_cast<int>(std::ceil(std::sqrt(static_cast<float>(count_)))) : 1;
  const int rows = (count_ + columns - 1) / columns;
  const float pitch = side * (1.0f + kStartGap);
  uint32_t random = seed * 2654435761u + 1u;
  for (int i = 0; i < count_; ++i) {
    const int row = i / columns;
    const int column = i % columns;
    const int inRow = row == rows - 1 ? count_ - row * columns : columns;
    Square& s = squares_[i];
    s = Square();
    s.x = centreX_ + (column - (inRow - 1) * 0.5f) * pitch;
    s.y = centreY_ + (row - (rows - 1) * 0.5f) * pitch;
    random = random * 1664525u + 1013904223u;
    s.spin = (static_cast<float>(random >> 8) / 8388608.0f - 1.0f) * kStartSpin;
    bodies_[i] = Body();
  }

  pullX_ = 0.0f;
  pullY_ = 1.0f;
  contactCount_ = 0;
  memoryCount_ = 0;
  lastH_ = 0.0f;

  random_ = random;
  asleep_ = false;
  calm_ = 0.0f;
  steadyX_ = pullX_;
  steadyY_ = pullY_;
  shake_ = 0.0f;
  stir_ = 0.0f;
  flowTime_ = 0.0f;
}

void Tumble::setShake(float shake) {
  if (!std::isfinite(shake)) return;
  shake_ = shake > 0.0f ? shake : 0.0f;
}

float Tumble::nextRandom() {
  random_ = random_ * 1664525u + 1013904223u;
  return static_cast<float>(random_ >> 8) / 16777216.0f;  // 0 to 1
}

// A new stir from still liquid: it goes round one way or the other, the
// eddies run new ways, and each square twirls its own way as it drifts.
void Tumble::startSwirl() {
  whirl_ = nextRandom() < 0.5f ? 1.0f : -1.0f;
  const float turn = nextRandom() * 2.0f * kPi;
  for (int i = 0; i < 3; ++i) {
    const float angle = turn + static_cast<float>(i) * (2.0f * kPi / 3.0f);
    waveX_[i] = std::cos(angle);
    waveY_[i] = std::sin(angle);
  }
  flowTime_ = nextRandom() * 30.0f;
  for (int i = 0; i < count_; ++i) {
    const float r = nextRandom() * 2.0f - 1.0f;
    twirl_[i] = (r < 0.0f ? -kLeastTwirl : kLeastTwirl) + r * (kMostTwirl - kLeastTwirl);
    Wander& w = wander_[i];
    w.speedX = kSlowestWander + nextRandom() * (kFastestWander - kSlowestWander);
    w.speedY = kSlowestWander + nextRandom() * (kFastestWander - kSlowestWander);
    w.phaseX = nextRandom() * 2.0f * kPi;
    w.phaseY = nextRandom() * 2.0f * kPi;
  }
}

// The stir dies away steadily and the shake tops it up, to no more than a
// full stir, which a hard shake keeps it at.
void Tumble::stirUp(float h) {
  if (stir_ > 0.0f) {
    const float time = config_.stirTime > 0.01f ? config_.stirTime : 0.01f;
    stir_ -= h / time;
    if (stir_ < 0.0f) stir_ = 0.0f;
    flowTime_ += h;
  }
  const float over = shake_ - kShakeThreshold;
  if (over > 0.0f) {
    if (stir_ <= 0.0f) startSwirl();
    stir_ += kStirPerShake * over * h;
    if (stir_ > 1.0f) stir_ = 1.0f;
  }
}

// How the liquid flows at (x, y), with 1 for about the fastest it goes. It
// goes round inside the rim and never through it. It is worked out from a
// stream function, which keeps the liquid from bunching up or thinning out
// anywhere: the flow runs along the lines on which the function is level, and
// the function is level all round the rim.
void Tumble::flow(float x, float y, float* ux, float* uy) const {
  const float scale = rim_ > 0.0f ? 1.0f / rim_ : 0.0f;
  const float px = (x - centreX_) * scale;
  const float py = (y - centreY_) * scale;
  const float inside = 1.0f - px * px - py * py;  // 0 on the rim

  // The function is inside * g, where g is the whirl plus the waves.
  float g = kWhirl * whirl_;
  float gx = 0.0f;  // and how g changes along x and y
  float gy = 0.0f;
  for (int i = 0; i < 3; ++i) {
    const Wave& w = kWaves[i];
    const float phase = w.number * (px * waveX_[i] + py * waveY_[i]) + w.speed * flowTime_;
    g += w.size * std::sin(phase);
    const float slope = w.size * w.number * std::cos(phase);
    gx += slope * waveX_[i];
    gy += slope * waveY_[i];
  }
  const float dx = -2.0f * px * g + inside * gx;
  const float dy = -2.0f * py * g + inside * gy;
  *ux = dy;
  *uy = -dx;
}

void Tumble::setPull(float x, float y) {
  const float size2 = x * x + y * y;
  if (!(size2 >= 0.0f) || std::isinf(size2)) return;  // not a number
  if (size2 > kMaxPull * kMaxPull) {
    const float scale = kMaxPull / std::sqrt(size2);
    x *= scale;
    y *= scale;
  }
  pullX_ = x;
  pullY_ = y;
}

void Tumble::corners(int index, float inset, float out[8]) const {
  const Square& s = squares_[index];
  const float half = half_ > inset ? half_ - inset : 0.0f;
  const float ux = std::cos(s.angle) * half;
  const float uy = std::sin(s.angle) * half;
  out[0] = s.x + ux - uy;
  out[1] = s.y + uy + ux;
  out[2] = s.x - ux - uy;
  out[3] = s.y - uy + ux;
  out[4] = s.x - ux + uy;
  out[5] = s.y - uy - ux;
  out[6] = s.x + ux + uy;
  out[7] = s.y + uy - ux;
}

void Tumble::step(float dt) {
  if (!(dt > 0.0f)) return;
  if (dt > kMaxStep) dt = kMaxStep;
  int goes = static_cast<int>(std::ceil(dt / kLongestStep));
  if (goes < kLeastGoes) goes = kLeastGoes;
  const float h = dt / static_cast<float>(goes);
  for (int i = 0; i < goes; ++i) subStep(h);
}

void Tumble::subStep(float h) {
  stirUp(h);

  // The flow dies away faster than the stir, so the squares have stopped
  // swirling and are sinking well before they are let go.
  const float swirl = stir_ * stir_;
  const float flowSpeed = config_.swirl * swirl;

  // Stirred up, the squares float: the liquid drags them along with its flow
  // and holds up their weight. While it swirls hard it holds up all of it;
  // as it calms down they sink faster, up to `drift`.
  float lift = stir_ < kFloatUntil ? stir_ / kFloatUntil : 1.0f;
  lift = lift * lift * (3.0f - 2.0f * lift);
  float sink = config_.gravity > 0.0f ? config_.drift * kDrag / config_.gravity : 1.0f;
  if (!(sink < 1.0f)) sink = 1.0f;
  if (sink < 0.0f) sink = 0.0f;
  const float weight = 1.0f - lift * (1.0f - sink * (1.0f - swirl));
  const float hold = lift > 0.0f ? 1.0f - std::exp(-kDrag * lift * h) : 0.0f;

  // What the liquid holds up is the squares' weight, which is the pull with
  // the shake taken out. The shake itself still throws them about.
  const float follow = 1.0f - std::exp(-h / kSteadyTime);
  steadyX_ += (pullX_ - steadyX_) * follow;
  steadyY_ += (pullY_ - steadyY_) * follow;

  const bool shaken = stir_ > 0.0f || shake_ > kShakeThreshold;
  if (asleep_) {
    const bool turned = std::fabs(pullX_ - restPullX_) + std::fabs(pullY_ - restPullY_) > kWakePull;
    if (!shaken && !turned) return;
    asleep_ = false;
    calm_ = 0.0f;
  }

  const float held = 1.0f - weight;
  const float gx = (pullX_ - steadyX_ * held) * config_.gravity * h;
  const float gy = (pullY_ - steadyY_ * held) * config_.gravity * h;
  const float over = shake_ - kShakeThreshold;
  const float jostle = over > 0.0f ? kJostle * config_.swirl * over * std::sqrt(h) : 0.0f;
  for (int i = 0; i < count_; ++i) {
    Square& s = squares_[i];
    s.vx += gx;
    s.vy += gy;
    if (jostle > 0.0f) {
      s.vx += jostle * (nextRandom() * 2.0f - 1.0f);
      s.vy += jostle * (nextRandom() * 2.0f - 1.0f);
    }
    if (hold > 0.0f) {
      float ux = 0.0f;
      float uy = 0.0f;
      if (flowSpeed > 0.0f) {
        flow(s.x, s.y, &ux, &uy);
        const Wander& w = wander_[i];
        ux += kWander * std::sin(w.speedX * flowTime_ + w.phaseX);
        uy += kWander * std::sin(w.speedY * flowTime_ + w.phaseY);
      }
      s.vx += (flowSpeed * ux - s.vx) * hold;
      s.vy += (flowSpeed * uy - s.vy) * hold;
      s.spin += (twirl_[i] * swirl - s.spin) * hold;
    }
    bodies_[i] = Body();
    bodies_[i].cos = std::cos(s.angle);
    bodies_[i].sin = std::sin(s.angle);
  }

  findContacts(h);
  prepare(h);
  for (int i = 0; i < kIterations; ++i) solve();
  if (rebound()) {
    for (int i = 0; i < kReboundIterations; ++i) solve();
  }
  remember();
  lastH_ = h;

  bool sound = true;
  const float reach = half_ * 1.41422f;  // from a square's middle to a corner
  float fastest = 0.0f;
  for (int i = 0; i < count_; ++i) {
    Square& s = squares_[i];
    s.vx = clampTo(s.vx, kMaxSpeed);
    s.vy = clampTo(s.vy, kMaxSpeed);
    s.spin = clampTo(s.spin, kMaxSpin);
    const float speed = std::fabs(s.vx) + std::fabs(s.vy) + std::fabs(s.spin) * reach;
    if (speed > fastest) fastest = speed;
    s.x += (s.vx + bodies_[i].easeX) * h;
    s.y += (s.vy + bodies_[i].easeY) * h;
    s.angle += (s.spin + bodies_[i].easeSpin) * h;
    if (s.angle > kPi) s.angle -= 2.0f * kPi;
    if (s.angle < -kPi) s.angle += 2.0f * kPi;
    if (!std::isfinite(s.x + s.y + s.angle)) sound = false;
  }
  calm_ = (!shaken && fastest < kSleepSpeed) ? calm_ + h : 0.0f;
  if (calm_ >= kSleepTime) {
    asleep_ = true;
    restPullX_ = pullX_;
    restPullY_ = pullY_;
    for (int i = 0; i < count_; ++i) {
      squares_[i].vx = 0.0f;
      squares_[i].vy = 0.0f;
      squares_[i].spin = 0.0f;
    }
  }
  // Should the sums ever go wrong, start again rather than draw nonsense.
  if (!sound) {
    const float px = pullX_;
    const float py = pullY_;
    begin(config_, seed_);
    pullX_ = px;
    pullY_ = py;
  }
}

void Tumble::findContacts(float h) {
  contactCount_ = 0;
  memoryCursor_ = 0;
  // Two squares further apart than two half-diagonals cannot touch.
  const float reach2 = 8.0f * half_ * half_;
  for (int a = 0; a < count_; ++a) {
    touchRim(a, h);
    const Square& sa = squares_[a];
    for (int b = a + 1; b < count_; ++b) {
      const float dx = squares_[b].x - sa.x;
      const float dy = squares_[b].y - sa.y;
      if (dx * dx + dy * dy < reach2) touchSquares(a, b);
    }
  }
}

// The rim curves round the squares, so the part of a square that reaches
// furthest out is always a corner: a square touches the rim where a corner
// is at or beyond it, or within kRimMargin of it, or heading out fast enough
// to get there within the step. A corner short of the rim touches it with
// the gap it has left, which it may close but not go past.
void Tumble::touchRim(int a, float h) {
  const Square& s = squares_[a];
  const float dx = s.x - centreX_;
  const float dy = s.y - centreY_;
  const float reach = half_ * 1.41422f;  // from its middle to a corner
  const float travel = (std::fabs(s.vx) + std::fabs(s.vy) + std::fabs(s.spin) * reach) * h;
  const float clear = rim_ - reach - travel - kRimMargin;
  if (clear > 0.0f && dx * dx + dy * dy < clear * clear) return;

  const float ux = bodies_[a].cos * half_;
  const float uy = bodies_[a].sin * half_;
  for (int k = 0; k < 4; ++k) {
    const float i = (k == 0 || k == 3) ? 1.0f : -1.0f;
    const float j = k < 2 ? 1.0f : -1.0f;
    const float px = s.x + i * ux - j * uy;
    const float py = s.y + i * uy + j * ux;
    const float rx = px - centreX_;
    const float ry = py - centreY_;
    const float distance = std::sqrt(rx * rx + ry * ry);
    if (!(distance > 0.0f)) continue;
    const float nx = rx / distance;
    const float ny = ry / distance;
    const float gap = rim_ - distance;
    if (gap > kRimMargin) {
      const float out = (s.vx - s.spin * (py - s.y)) * nx + (s.vy + s.spin * (px - s.x)) * ny;
      if (out * h <= gap) continue;
    }
    addContact(a, -1, k, px, py, nx, ny, -gap);
  }
}

// Two squares overlap unless there is a gap between them along one of their
// four edge directions. If there is none, the direction along which they
// overlap least gives the face they meet on. The edge of the other square
// that faces it, cut down to the part that lies over that face, touches it at
// its ends: one place if a corner has dug in, two if the edges lie together.
void Tumble::touchSquares(int a, int b) {
  const Square& sa = squares_[a];
  const Square& sb = squares_[b];
  const float h = half_;
  const float dx = sb.x - sa.x;
  const float dy = sb.y - sa.y;

  // The edge directions: two of `a`, then two of `b`.
  const float ax[4] = {bodies_[a].cos, -bodies_[a].sin, bodies_[b].cos, -bodies_[b].sin};
  const float ay[4] = {bodies_[a].sin, bodies_[a].cos, bodies_[b].sin, bodies_[b].cos};

  // The squares are the same size, so the room the two take up is the same
  // along all four directions.
  const float room = h * (1.0f + std::fabs(ax[0] * ax[2] + ay[0] * ay[2]) +
                          std::fabs(ax[0] * ax[3] + ay[0] * ay[3]));
  int best = -1;
  float bestGap = 0.0f;
  float along[4];
  for (int i = 0; i < 4; ++i) {
    along[i] = dx * ax[i] + dy * ay[i];
    const float gap = std::fabs(along[i]) - room;
    if (gap > 0.0f) return;
    // A later direction has to be clearly better, or the choice would flicker
    // between two that are nearly as good.
    if (best < 0 || gap > 0.95f * bestGap + 0.01f * h) {
      best = i;
      bestGap = gap;
    }
  }

  // The face is on `owner`, and (nx, ny) points out of it toward the other.
  const bool faceOnA = best < 2;
  const bool positive = along[best] >= 0.0f;
  const float toward = (positive == faceOnA) ? 1.0f : -1.0f;
  const float nx = ax[best] * toward;
  const float ny = ay[best] * toward;
  const Square& owner = faceOnA ? sa : sb;
  const Square& other = faceOnA ? sb : sa;
  const int o = faceOnA ? 2 : 0;  // where the other square's directions are

  // The edge of the other square that faces back along (nx, ny) most squarely.
  const float k1 = nx * ax[o] + ny * ay[o];
  const float k2 = nx * ax[o + 1] + ny * ay[o + 1];
  float mx;
  float my;
  int edge;
  if (std::fabs(k1) > std::fabs(k2)) {
    const float sign = k1 > 0.0f ? -1.0f : 1.0f;
    mx = ax[o] * sign;
    my = ay[o] * sign;
    edge = k1 > 0.0f ? 0 : 1;
  } else {
    const float sign = k2 > 0.0f ? -1.0f : 1.0f;
    mx = ax[o + 1] * sign;
    my = ay[o + 1] * sign;
    edge = k2 > 0.0f ? 2 : 3;
  }
  const float ex = other.x + mx * h - owner.x;  // the edge's middle, from the owner's
  const float ey = other.y + my * h - owner.y;
  float vx[2] = {ex + my * h, ex - my * h};  // its two ends
  float vy[2] = {ey - mx * h, ey + mx * h};

  // Cut it down to the part over the face, which runs h either way along
  // (tx, ty).
  const float tx = -ny;
  const float ty = nx;
  const float s[2] = {vx[0] * tx + vy[0] * ty, vx[1] * tx + vy[1] * ty};
  if ((s[0] < -h && s[1] < -h) || (s[0] > h && s[1] > h)) return;
  const float wx = vx[1] - vx[0];
  const float wy = vy[1] - vy[0];
  const float span = s[1] - s[0];
  for (int i = 0; i < 2; ++i) {
    const float limit = s[i] < -h ? -h : (s[i] > h ? h : s[i]);
    if (limit == s[i] || span == 0.0f) continue;
    const float f = (limit - s[0]) / span;
    vx[i] = ex + my * h + wx * f;
    vy[i] = ey - mx * h + wy * f;
  }

  const int face = best * 2 + (positive ? 0 : 1);
  const float out = faceOnA ? 1.0f : -1.0f;  // contacts point out of `a`
  for (int i = 0; i < 2; ++i) {
    const float depth = h - (vx[i] * nx + vy[i] * ny);
    if (depth < 0.0f) continue;
    // Half way between the two surfaces.
    const float px = owner.x + vx[i] + nx * depth * 0.5f;
    const float py = owner.y + vy[i] + ny * depth * 0.5f;
    addContact(a, b, (face << 3) | (edge << 1) | i, px, py, nx * out, ny * out, depth);
  }
}

void Tumble::addContact(int a, int b, int feature, float px, float py, float nx, float ny, float overlap) {
  if (contactCount_ >= kMaxContacts) return;
  Contact& c = contacts_[contactCount_++];
  const uint32_t pair = static_cast<uint32_t>(a * (kMaxSquares + 1) + (b + 1));
  c.a = static_cast<int16_t>(a);
  c.b = static_cast<int16_t>(b);
  c.key = (pair << 6) | static_cast<uint32_t>(feature);
  c.nx = nx;
  c.ny = ny;
  c.rax = px - squares_[a].x;
  c.ray = py - squares_[a].y;
  c.rbx = b >= 0 ? px - squares_[b].x : 0.0f;
  c.rby = b >= 0 ? py - squares_[b].y : 0.0f;
  c.overlap = overlap;
  c.pushN = 0.0f;
  c.pushT = 0.0f;
  c.pushE = 0.0f;

  // Contacts are found in the same order every step, so the last step's are
  // looked through once, in step with this one's.
  while (memoryCursor_ < memoryCount_ && (memory_[memoryCursor_].key >> 6) < pair) ++memoryCursor_;
  for (int i = memoryCursor_; i < memoryCount_ && (memory_[i].key >> 6) == pair; ++i) {
    if (memory_[i].key == c.key) {
      c.pushN = memory_[i].pushN;
      c.pushT = memory_[i].pushT;
      break;
    }
  }
}

// Works out, for each contact, how much a push there changes the speed the
// two are closing at, and what speed apart it should aim for. Then starts
// from the pushes of the step before.
void Tumble::prepare(float h) {
  const float carry = lastH_ > 0.0f ? h / lastH_ : 0.0f;
  for (int i = 0; i < contactCount_; ++i) {
    Contact& c = contacts_[i];
    const Square& sa = squares_[c.a];
    const float tx = -c.ny;
    const float ty = c.nx;

    const float rnA = c.rax * c.ny - c.ray * c.nx;
    const float rtA = c.rax * ty - c.ray * tx;
    float kn = 1.0f + invInertia_ * rnA * rnA;
    float kt = 1.0f + invInertia_ * rtA * rtA;
    float dvx = sa.spin * c.ray - sa.vx;
    float dvy = -sa.spin * c.rax - sa.vy;
    if (c.b >= 0) {
      const Square& sb = squares_[c.b];
      const float rnB = c.rbx * c.ny - c.rby * c.nx;
      const float rtB = c.rbx * ty - c.rby * tx;
      kn += 1.0f + invInertia_ * rnB * rnB;
      kt += 1.0f + invInertia_ * rtB * rtB;
      dvx += sb.vx - sb.spin * c.rby;
      dvy += sb.vy + sb.spin * c.rbx;
    }
    c.massN = 1.0f / kn;
    c.massT = 1.0f / kt;

    // Short of the rim, a corner may close the gap within the step and no
    // more, whether by moving or by being eased out of another square.
    c.bias = c.overlap < 0.0f ? c.overlap / h : 0.0f;
    c.ease = c.overlap > kSlop ? kCorrection * (c.overlap - kSlop) / h : c.bias;
    if (c.ease > kMaxEaseSpeed) c.ease = kMaxEaseSpeed;
    const float closing = -(dvx * c.nx + dvy * c.ny);
    c.bounces = closing > kBounceSpeed;

    c.pushN *= carry;
    c.pushT *= carry;
    c.carried = c.pushN;
    c.leastN = 0.0f;
    c.bounced = 0.0f;
  }

  for (int i = 0; i < contactCount_; ++i) {
    const Contact& c = contacts_[i];
    const float px = c.pushN * c.nx - c.pushT * c.ny;
    const float py = c.pushN * c.ny + c.pushT * c.nx;
    Square& sa = squares_[c.a];
    sa.vx -= px;
    sa.vy -= py;
    sa.spin -= invInertia_ * (c.rax * py - c.ray * px);
    if (c.b >= 0) {
      Square& sb = squares_[c.b];
      sb.vx += px;
      sb.vy += py;
      sb.spin += invInertia_ * (c.rbx * py - c.rby * px);
    }
  }
}

// One pass over the contacts. At each, pushes the two apart just hard enough
// to stop them closing, never pulling them together, and drags against their
// sliding by no more than the grip allows. Then does the same again with the
// movement that works an overlap out. Bouncing is left to rebound().
void Tumble::solve() {
  const float grip = config_.friction;
  for (int i = 0; i < contactCount_; ++i) {
    Contact& c = contacts_[i];
    Square& sa = squares_[c.a];
    Square* sb = c.b >= 0 ? &squares_[c.b] : nullptr;
    const float tx = -c.ny;
    const float ty = c.nx;

    float dvx = sa.spin * c.ray - sa.vx;
    float dvy = -sa.spin * c.rax - sa.vy;
    if (sb != nullptr) {
      dvx += sb->vx - sb->spin * c.rby;
      dvy += sb->vy + sb->spin * c.rbx;
    }

    // Apart.
    float push = c.massN * (c.bias - (dvx * c.nx + dvy * c.ny));
    float total = c.pushN + push;
    if (total < c.leastN) total = c.leastN;
    push = total - c.pushN;
    c.pushN = total;
    float px = push * c.nx;
    float py = push * c.ny;
    float spinA = invInertia_ * (c.rax * py - c.ray * px);
    sa.vx -= px;
    sa.vy -= py;
    sa.spin -= spinA;
    dvx += px - spinA * c.ray;
    dvy += py + spinA * c.rax;
    if (sb != nullptr) {
      const float spinB = invInertia_ * (c.rbx * py - c.rby * px);
      sb->vx += px;
      sb->vy += py;
      sb->spin += spinB;
      dvx += px - spinB * c.rby;
      dvy += py + spinB * c.rbx;
    }

    // Along.
    const float limit = grip * c.pushN;
    push = c.massT * -(dvx * tx + dvy * ty);
    total = c.pushT + push;
    if (total > limit) total = limit;
    if (total < -limit) total = -limit;
    push = total - c.pushT;
    c.pushT = total;
    px = push * tx;
    py = push * ty;
    spinA = invInertia_ * (c.rax * py - c.ray * px);
    sa.vx -= px;
    sa.vy -= py;
    sa.spin -= spinA;
    if (sb != nullptr) {
      sb->vx += px;
      sb->vy += py;
      sb->spin += invInertia_ * (c.rbx * py - c.rby * px);
    }

    // Out of each other. Contacts with no overlap to work out take part too,
    // so that easing one pair apart does not press another together.
    Body& ba = bodies_[c.a];
    Body* bb = c.b >= 0 ? &bodies_[c.b] : nullptr;
    dvx = ba.easeSpin * c.ray - ba.easeX;
    dvy = -ba.easeSpin * c.rax - ba.easeY;
    if (bb != nullptr) {
      dvx += bb->easeX - bb->easeSpin * c.rby;
      dvy += bb->easeY + bb->easeSpin * c.rbx;
    }
    push = c.massN * (c.ease - (dvx * c.nx + dvy * c.ny));
    total = c.pushE + push;
    if (total < 0.0f) total = 0.0f;
    push = total - c.pushE;
    c.pushE = total;
    px = push * c.nx;
    py = push * c.ny;
    ba.easeX -= px;
    ba.easeY -= py;
    ba.easeSpin -= invInertia_ * (c.rax * py - c.ray * px);
    if (bb != nullptr) {
      bb->easeX += px;
      bb->easeY += py;
      bb->easeSpin += invInertia_ * (c.rbx * py - c.rby * px);
    }
  }
}

// The bounce. solve() works the contacts out as if nothing bounced, each one
// stopping whatever was closing on it. Then each that was hit hard pushes back
// with `bounce` times the push it took to stop the landing. Pushing back by a
// share of that push, rather than aiming for a speed apart, keeps a square
// squeezed between two others from being shot out of the pile: a speed apart
// at two places that face almost opposite ways can only be had by moving very
// fast the third way, and that would make energy out of nothing. Says whether
// anything bounced.
bool Tumble::rebound() {
  const float share = config_.bounce;
  if (!(share > 0.0f)) return false;
  bool any = false;
  for (int i = 0; i < contactCount_; ++i) {
    Contact& c = contacts_[i];
    if (!c.bounces) continue;
    float landing = c.pushN - c.carried;  // this step's push, over the step before's
    if (!(landing > 0.0f)) continue;
    float push = share * landing;
    // A corner stopped short of the rim was only kept from going past it, and
    // is still closing the gap. It bounces from the whole landing, and from
    // where it is, as it would have from the rim.
    if (c.overlap < 0.0f) push -= (1.0f + share) * c.massN * c.bias;
    c.pushN += push;
    c.leastN = c.pushN;  // the passes that follow may not take the bounce back
    c.bounced = push;
    any = true;
    const float px = push * c.nx;
    const float py = push * c.ny;
    Square& sa = squares_[c.a];
    sa.vx -= px;
    sa.vy -= py;
    sa.spin -= invInertia_ * (c.rax * py - c.ray * px);
    if (c.b >= 0) {
      Square& sb = squares_[c.b];
      sb.vx += px;
      sb.vy += py;
      sb.spin += invInertia_ * (c.rbx * py - c.rby * px);
    }
  }
  return any;
}

void Tumble::remember() {
  for (int i = 0; i < contactCount_; ++i) {
    memory_[i].key = contacts_[i].key;
    // Without the bounce, or the next step would bounce again from it.
    memory_[i].pushN = contacts_[i].pushN - contacts_[i].bounced;
    memory_[i].pushT = contacts_[i].pushT;
  }
  memoryCount_ = contactCount_;
}

}  // namespace fx
