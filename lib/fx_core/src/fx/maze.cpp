#include "fx/maze.h"

#include <cmath>

namespace fx {

namespace {

// The marble moves in steps of at most this many seconds, so at its fastest
// it goes well under a tenth of a tile at a time and cannot pass a wall.
constexpr float kSubStep = 1.0f / 240.0f;
// Knocks into a wall slower than this, in tiles a second, do not bounce, so
// a marble pressed against a wall rests there instead of buzzing.
constexpr float kBounceSpeed = 0.6f;
// A pull weaker than this, in g, is no reading at all (or the watch falling),
// and says nothing about whether the board is flat.
constexpr float kNoPull = 0.2f;

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

}  // namespace

// ------------------------------------------------------------------ board ---

void MazeBoard::load(const MazeLevel& level) {
  *this = MazeBoard();
  start_ = {kMazeTiles * 0.5f, kMazeTiles * 0.5f};
  for (int row = 0; row < kMazeTiles; ++row) {
    const char* text = level.rows[row];
    if (text == nullptr) continue;
    for (int col = 0; col < kMazeTiles && text[col] != '\0'; ++col) {
      const Spot middle{col + 0.5f, row + 0.5f};
      switch (text[col]) {
        case '#':
          walls_[row] |= 1u << col;
          break;
        case 'O':
          if (holeCount_ < kMaxHoles) holes_[holeCount_++] = middle;
          break;
        case 'S':
          start_ = middle;
          break;
        case 'G':
          goal_ = middle;
          hasGoal_ = true;
          break;
        default:
          break;
      }
    }
  }
}

bool MazeBoard::wall(int col, int row) const {
  if (col < 0 || col >= kMazeTiles || row < 0 || row >= kMazeTiles) return false;
  return (walls_[row] >> col) & 1u;
}

// ------------------------------------------------------------------- game ---

MarbleMaze::MarbleMaze(const MazeConfig& config) : MarbleMaze(&mazeLevel(0), mazeLevelCount(), config) {}

MarbleMaze::MarbleMaze(const MazeLevel* levels, int count, const MazeConfig& config)
    : config_(config), levels_(levels), levelCount_(levels != nullptr && count > 0 ? count : 0) {
  newGame();
}

void MarbleMaze::newGame() {
  marbles_ = config_.marbles > 0 ? config_.marbles : 1;
  paused_ = false;
  startLevel(0);
}

void MarbleMaze::startLevel(int level) {
  level_ = level;
  if (levelCount_ > 0) {
    board_.load(levels_[level]);
  } else {
    board_ = MazeBoard();
  }
  levelTime_ = 0.0f;
  place();
}

void MarbleMaze::place() {
  x_ = board_.start().x;
  y_ = board_.start().y;
  vx_ = 0.0f;
  vy_ = 0.0f;
  sincePlaced_ = 0.0f;
  enter(Phase::Ready);
}

void MarbleMaze::enter(Phase phase) {
  phase_ = phase;
  phaseTime_ = 0.0f;
}

bool MarbleMaze::waiting() const {
  if (paused_) return true;
  return (phase_ == Phase::Ready || phase_ == Phase::Rolling) && !flat_;
}

float MarbleMaze::drop() const {
  if (phase_ == Phase::Falling) return clampf(phaseTime_ / kFallTime, 0.0f, 1.0f);
  if (phase_ == Phase::Finishing) return clampf(phaseTime_ / kFinishTime, 0.0f, 1.0f);
  return 0.0f;
}

void MarbleMaze::update(float dt, const Vec3& pull, bool tapped) {
  if (!(dt > 0.0f)) dt = 0.0f;  // negative or NaN
  if (dt > kMaxStep) dt = kMaxStep;

  readFlat(pull);

  if (tapped) {
    switch (phase_) {
      case Phase::GameOver:
        if (phaseTime_ >= kTapGuard) {
          newGame();
          return;
        }
        break;
      case Phase::Champion:
        if (phaseTime_ >= kChampionTapTime) {
          newGame();
          return;
        }
        break;
      default:
        paused_ = !paused_;
        if (!paused_ && phase_ == Phase::Rolling) {
          vx_ = 0.0f;
          vy_ = 0.0f;
          enter(Phase::Ready);
        }
        break;
    }
  }

  advance(dt);
}

void MarbleMaze::readFlat(const Vec3& pull) {
  if (!std::isfinite(pull.x) || !std::isfinite(pull.y) || !std::isfinite(pull.z)) return;

  float px = pull.x;
  float py = pull.y;
  const float along = std::sqrt(px * px + py * py);
  if (along > config_.maxPull) {
    px *= config_.maxPull / along;
    py *= config_.maxPull / along;
  }
  pullX_ = px;
  pullY_ = py;

  const float size = length(pull);
  if (size < kNoPull) return;
  const float facing = pull.z / size;
  const bool was = flat_;
  if (!flat_ && facing >= kFlat) flat_ = true;
  if (flat_ && facing < kNotFlat) flat_ = false;

  // Laid flat again mid-roll: start from rest, after a moment to settle.
  if (!was && flat_ && phase_ == Phase::Rolling && !paused_) {
    vx_ = 0.0f;
    vy_ = 0.0f;
    enter(Phase::Ready);
  }
}

void MarbleMaze::advance(float dt) {
  if (paused_) return;

  switch (phase_) {
    case Phase::Ready:
      if (!flat_) return;
      levelTime_ += dt;
      sincePlaced_ += dt;
      phaseTime_ += dt;
      if (phaseTime_ >= kReadyTime) enter(Phase::Rolling);
      return;

    case Phase::Rolling: {
      if (!flat_) return;
      levelTime_ += dt;
      sincePlaced_ += dt;
      phaseTime_ += dt;
      float left = dt;
      while (left > 0.0f) {
        const float h = left < kSubStep ? left : kSubStep;
        roll(h, pullX_, pullY_);
        if (checkHoles()) return;
        left -= h;
      }
      return;
    }

    case Phase::Falling:
    case Phase::Finishing: {
      levelTime_ += dt;
      sincePlaced_ += dt;
      phaseTime_ += dt;
      // The marble slides to the middle of the hole in the first half of
      // the drop, slowing as it gets there.
      const float s = clampf(2.0f * drop(), 0.0f, 1.0f);
      const float e = s * (2.0f - s);
      x_ = fromX_ + (intoX_ - fromX_) * e;
      y_ = fromY_ + (intoY_ - fromY_) * e;
      const float total = phase_ == Phase::Falling ? kFallTime : kFinishTime;
      if (phaseTime_ < total) return;
      if (phase_ == Phase::Falling) {
        --marbles_;
        if (marbles_ > 0) {
          place();
        } else {
          enter(Phase::GameOver);
        }
      } else if (level_ + 1 < levelCount_) {
        startLevel(level_ + 1);
      } else {
        enter(Phase::Champion);
      }
      return;
    }

    case Phase::GameOver:
      phaseTime_ += dt;
      if (phaseTime_ >= kGameOverTime) newGame();
      return;

    case Phase::Champion:
      phaseTime_ += dt;
      return;
  }
}

void MarbleMaze::roll(float h, float px, float py) {
  vx_ += px * config_.gravity * h;
  vy_ += py * config_.gravity * h;

  const float speed = std::sqrt(vx_ * vx_ + vy_ * vy_);
  if (speed > 0.0f) {
    // Rolling resistance takes a little speed off, never more than there
    // is, so a marble on a board close to level does not creep.
    float slowed = speed - config_.rollingResistance * h;
    if (slowed < 0.0f) slowed = 0.0f;
    slowed /= 1.0f + config_.drag * h;
    if (slowed > config_.maxSpeed) slowed = config_.maxSpeed;
    vx_ *= slowed / speed;
    vy_ *= slowed / speed;
  }

  x_ += vx_ * h;
  y_ += vy_ * h;
  collide();
}

void MarbleMaze::collide() {
  const float r = config_.marbleRadius;
  const float middle = kMazeTiles * 0.5f;
  const float limit = config_.rim - r;

  // Twice round, since being pushed out of one wall can push the marble
  // into another, or into the rim.
  for (int pass = 0; pass < 2; ++pass) {
    const int col0 = static_cast<int>(std::floor(x_ - r));
    const int col1 = static_cast<int>(std::floor(x_ + r));
    const int row0 = static_cast<int>(std::floor(y_ - r));
    const int row1 = static_cast<int>(std::floor(y_ + r));
    for (int row = row0; row <= row1; ++row) {
      for (int col = col0; col <= col1; ++col) {
        if (!board_.wall(col, row)) continue;
        float nx = x_ - clampf(x_, static_cast<float>(col), col + 1.0f);
        float ny = y_ - clampf(y_, static_cast<float>(row), row + 1.0f);
        const float d2 = nx * nx + ny * ny;
        if (d2 >= r * r) continue;
        float depth = 0.0f;
        if (d2 > 1e-12f) {
          const float d = std::sqrt(d2);
          nx /= d;
          ny /= d;
          depth = r - d;
        } else {
          // Its middle is inside the wall: out by the nearest side.
          float nearest = x_ - col;
          nx = -1.0f;
          ny = 0.0f;
          if (col + 1.0f - x_ < nearest) {
            nearest = col + 1.0f - x_;
            nx = 1.0f;
          }
          if (y_ - row < nearest) {
            nearest = y_ - row;
            nx = 0.0f;
            ny = -1.0f;
          }
          if (row + 1.0f - y_ < nearest) {
            nearest = row + 1.0f - y_;
            nx = 0.0f;
            ny = 1.0f;
          }
          depth = nearest + r;
        }
        x_ += nx * depth;
        y_ += ny * depth;
        hit(nx, ny);
      }
    }

    const float dx = x_ - middle;
    const float dy = y_ - middle;
    const float d2 = dx * dx + dy * dy;
    if (d2 > limit * limit) {
      const float d = std::sqrt(d2);
      x_ = middle + dx / d * limit;
      y_ = middle + dy / d * limit;
      hit(-dx / d, -dy / d);
    }
  }
}

// The marble has touched something whose surface faces (nx, ny).
void MarbleMaze::hit(float nx, float ny) {
  const float in = vx_ * nx + vy_ * ny;
  if (in >= 0.0f) return;  // already moving away
  const float keep = -in > kBounceSpeed ? config_.bounce : 0.0f;
  vx_ -= (1.0f + keep) * in * nx;
  vy_ -= (1.0f + keep) * in * ny;
}

bool MarbleMaze::checkHoles() {
  const auto over = [this](MazeBoard::Spot spot, float radius) {
    const float dx = x_ - spot.x;
    const float dy = y_ - spot.y;
    return dx * dx + dy * dy < radius * radius;
  };
  const auto dropInto = [this](MazeBoard::Spot spot, Phase phase) {
    fromX_ = x_;
    fromY_ = y_;
    intoX_ = spot.x;
    intoY_ = spot.y;
    vx_ = 0.0f;
    vy_ = 0.0f;
    enter(phase);
  };

  if (board_.hasGoal() && over(board_.goal(), config_.goalRadius)) {
    dropInto(board_.goal(), Phase::Finishing);
    return true;
  }
  for (int i = 0; i < board_.holeCount(); ++i) {
    if (over(board_.hole(i), config_.holeRadius)) {
      dropInto(board_.hole(i), Phase::Falling);
      return true;
    }
  }
  return false;
}

}  // namespace fx
