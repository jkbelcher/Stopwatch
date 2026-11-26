// A marble maze, like the wooden labyrinth games: tilt the board to roll a
// steel marble from the start to the goal without letting it drop into one
// of the holes on the way. No hardware or graphics dependencies, so it
// unit-tests on the host.
#pragma once

#include <cstdint>

#include "fx/vec3.h"

namespace fx {

// The board is a square grid of kMazeTiles by kMazeTiles tiles inside a
// round rim. Distances are in tiles, from the top left corner of the grid,
// with y down the screen; speeds are in tiles a second.
constexpr int kMazeTiles = 25;

// One level, as rows of text with one character a tile:
//   '#' a wall, 'O' a hole, 'S' where the marble starts, 'G' the goal, which
//   is a hole the marble is meant to drop into. Anything else is open floor.
// Tiles outside the rim are never reached, whatever they hold.
struct MazeLevel {
  const char* rows[kMazeTiles];
};

// The built-in levels, easiest first.
int mazeLevelCount();
const MazeLevel& mazeLevel(int index);

struct MazeConfig {
  float rim = 12.5f;  // radius of the round rim, from the middle of the grid
  float marbleRadius = 0.7f;
  float holeRadius = 0.95f;  // the marble drops in once its middle is over one
  float goalRadius = 1.0f;
  float gravity = 60.0f;  // tiles/s^2 a pull of 1 g along the board gives the marble
  float maxPull = 0.5f;   // g along the board; more, as in a shake, is cut to this
  // tiles/s^2. A board this close to level leaves a marble at rest where it is.
  float rollingResistance = 0.5f;
  float drag = 0.6f;  // roughly the share of its speed the marble loses a second
  float maxSpeed = 16.0f;
  float bounce = 0.35f;  // share of its speed into a wall the marble keeps
  int marbles = 3;       // tries before the game starts again
};

// A level read into walls, holes, the start and the goal.
class MazeBoard {
 public:
  static constexpr int kMaxHoles = 32;  // any more in a level are left out

  struct Spot {
    float x = 0.0f;
    float y = 0.0f;
  };

  // A level with no 'S' starts the marble in the middle, and one with no
  // 'G' has no goal at all.
  void load(const MazeLevel& level);

  // Whether a tile is a wall. Tiles off the grid are not.
  bool wall(int col, int row) const;

  int holeCount() const { return holeCount_; }
  Spot hole(int index) const { return holes_[index]; }
  Spot start() const { return start_; }
  bool hasGoal() const { return hasGoal_; }
  Spot goal() const { return goal_; }

 private:
  uint32_t walls_[kMazeTiles] = {};  // a bit a column
  Spot holes_[kMaxHoles];
  int holeCount_ = 0;
  Spot start_;
  Spot goal_;
  bool hasGoal_ = false;
};

// The game: levels one after another, a few marbles to finish them with.
//  - The marble rolls the way the board is tilted, bounces off the walls and
//    the rim, and drops into any hole its middle passes over. That costs a
//    marble, and the next one starts the level again. With none left the
//    game is over, and a new one starts from the first level.
//  - Dropping it into the goal moves on to the next level. After the last,
//    the player is the champion.
//  - The board has to be held flat to play, face up: tilted, but by no more
//    than a gentle slope. Held any other way the game waits, and goes on
//    once it is flat again.
//  - A tap pauses the game, so the watch can be put down, and another tap
//    goes on with it.
//  - Whenever the marble is put on the board, or play goes on after a pause
//    or a wait, it is held still for kReadyTime first.
class MarbleMaze {
 public:
  enum class Phase : uint8_t {
    Ready,      // the marble is held still, about to roll
    Rolling,    // the player is steering it
    Falling,    // it is dropping into a hole
    Finishing,  // it is dropping into the goal
    GameOver,   // the last marble is gone; a new game follows
    Champion,   // every level is done
  };

  static constexpr float kReadyTime = 0.8f;
  static constexpr float kFallTime = 0.6f;
  static constexpr float kFinishTime = 0.9f;
  static constexpr float kGameOverTime = 3.0f;  // or a tap, after kTapGuard
  static constexpr float kTapGuard = 0.5f;
  // As champion, a tap after this long starts a new game.
  static constexpr float kChampionTapTime = 4.0f;
  // How flat counts as flat: the share of the pull that goes into the
  // screen. Play starts at kFlat or more (about 32 degrees from level) and
  // waits at under kNotFlat (about 46 degrees).
  static constexpr float kFlat = 0.85f;
  static constexpr float kNotFlat = 0.7f;
  // Longest step update() takes in one go; the rest of a long one is lost.
  static constexpr float kMaxStep = 0.1f;

  // Plays the built-in levels.
  explicit MarbleMaze(const MazeConfig& config = MazeConfig());
  // Plays `count` levels from `levels`, which must outlast the game.
  MarbleMaze(const MazeLevel* levels, int count, const MazeConfig& config = MazeConfig());

  // The first level, every marble, and the first one held at the start.
  // Whether the board is flat carries over; update() reads it afresh before
  // anything moves.
  void newGame();

  // Advances by `dt` seconds. `pull` is FrameInfo::gravity: which way loose
  // things inside the watch are pulled, in g, x right, y down the screen and
  // z into it. `tapped` says a tap began this step.
  void update(float dt, const Vec3& pull, bool tapped);

  Phase phase() const { return phase_; }
  float phaseTime() const { return phaseTime_; }  // seconds in this phase
  float levelTime() const { return levelTime_; }  // seconds on this level
  float sincePlaced() const { return sincePlaced_; }  // since this marble was put down
  bool paused() const { return paused_; }
  bool flat() const { return flat_; }
  // Whether play is stopped for a pause or for the board not being flat.
  bool waiting() const;

  int level() const { return level_; }  // counting from 0
  int levelCount() const { return levelCount_; }
  int marbles() const { return marbles_; }  // left, the one on the board included

  float x() const { return x_; }
  float y() const { return y_; }
  float vx() const { return vx_; }
  float vy() const { return vy_; }
  // How far the marble has dropped into a hole or the goal: 0 when it has
  // not started to, 1 when it is gone.
  float drop() const;

  const MazeBoard& board() const { return board_; }
  const MazeConfig& config() const { return config_; }

 private:
  void startLevel(int level);
  void place();
  void enter(Phase phase);
  void readFlat(const Vec3& pull);
  void roll(float h, float px, float py);
  void collide();
  void hit(float nx, float ny);
  bool checkHoles();
  void advance(float dt);

  MazeConfig config_;
  const MazeLevel* levels_ = nullptr;
  int levelCount_ = 0;
  MazeBoard board_;

  Phase phase_ = Phase::Ready;
  float phaseTime_ = 0.0f;
  float levelTime_ = 0.0f;
  float sincePlaced_ = 0.0f;
  bool paused_ = false;
  bool flat_ = false;
  int level_ = 0;
  int marbles_ = 0;

  float x_ = 0.0f;
  float y_ = 0.0f;
  float vx_ = 0.0f;
  float vy_ = 0.0f;
  float pullX_ = 0.0f;  // along the board, cut to maxPull
  float pullY_ = 0.0f;
  // Where the marble was when it started to drop, and where it drops to.
  float fromX_ = 0.0f;
  float fromY_ = 0.0f;
  float intoX_ = 0.0f;
  float intoY_ = 0.0f;
};

}  // namespace fx
