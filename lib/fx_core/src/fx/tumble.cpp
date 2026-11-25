#include "fx/tumble.h"

#include <cmath>

namespace fx {

namespace {

constexpr float kPi = 3.14159265f;

// The longest time taken in one go. At 60 frames a second that is one go a
// frame; a slower screen takes two or three shorter ones.
constexpr float kLongestStep = 1.0f / 50.0f;

// The most time one call to step() advances, so a hitch does not turn into a
// long burst of work.
constexpr float kMaxStep = 0.05f;

// How many times a step goes over the contacts, sharing the pushes out. More
// makes a deep pile firmer and costs more.
constexpr int kIterations = 8;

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
  const int goes = static_cast<int>(std::ceil(dt / kLongestStep));
  const float h = dt / static_cast<float>(goes);
  for (int i = 0; i < goes; ++i) subStep(h);
}

void Tumble::subStep(float h) {
  const float gx = pullX_ * config_.gravity * h;
  const float gy = pullY_ * config_.gravity * h;
  for (int i = 0; i < count_; ++i) {
    Square& s = squares_[i];
    s.vx += gx;
    s.vy += gy;
    bodies_[i] = Body();
    bodies_[i].cos = std::cos(s.angle);
    bodies_[i].sin = std::sin(s.angle);
  }

  findContacts();
  prepare(h);
  for (int i = 0; i < kIterations; ++i) solve();
  remember();
  lastH_ = h;

  bool sound = true;
  for (int i = 0; i < count_; ++i) {
    Square& s = squares_[i];
    s.vx = clampTo(s.vx, kMaxSpeed);
    s.vy = clampTo(s.vy, kMaxSpeed);
    s.spin = clampTo(s.spin, kMaxSpin);
    s.x += (s.vx + bodies_[i].easeX) * h;
    s.y += (s.vy + bodies_[i].easeY) * h;
    s.angle += (s.spin + bodies_[i].easeSpin) * h;
    if (s.angle > kPi) s.angle -= 2.0f * kPi;
    if (s.angle < -kPi) s.angle += 2.0f * kPi;
    if (!std::isfinite(s.x + s.y + s.angle)) sound = false;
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

void Tumble::findContacts() {
  contactCount_ = 0;
  memoryCursor_ = 0;
  // Two squares further apart than two half-diagonals cannot touch.
  const float reach2 = 8.0f * half_ * half_;
  for (int a = 0; a < count_; ++a) {
    touchRim(a);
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
// is at or beyond it.
void Tumble::touchRim(int a) {
  const Square& s = squares_[a];
  const float dx = s.x - centreX_;
  const float dy = s.y - centreY_;
  const float clear = rim_ - half_ * 1.41422f;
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
    if (distance >= rim_ && distance > 0.0f) {
      addContact(a, -1, k, px, py, rx / distance, ry / distance, distance - rim_);
    }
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

    c.ease = c.overlap > kSlop ? kCorrection * (c.overlap - kSlop) / h : 0.0f;
    if (c.ease > kMaxEaseSpeed) c.ease = kMaxEaseSpeed;
    const float closing = -(dvx * c.nx + dvy * c.ny);
    c.bounce = closing > kBounceSpeed ? config_.bounce * closing : 0.0f;

    c.pushN *= carry;
    c.pushT *= carry;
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
// to stop them closing, or to bounce them, never pulling them together, and
// drags against their sliding by no more than the grip allows. Then does the
// same again with the movement that works an overlap out.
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
    float push = c.massN * (c.bounce - (dvx * c.nx + dvy * c.ny));
    float total = c.pushN + push;
    if (total < 0.0f) total = 0.0f;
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

void Tumble::remember() {
  for (int i = 0; i < contactCount_; ++i) {
    memory_[i].key = contacts_[i].key;
    memory_[i].pushN = contacts_[i].pushN;
    memory_[i].pushT = contacts_[i].pushT;
  }
  memoryCount_ = contactCount_;
}

}  // namespace fx
