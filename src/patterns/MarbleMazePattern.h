#pragma once

#include <cstdint>

#include "fx/maze.h"
#include "fx/tap.h"
#include "patterns/Pattern.h"

// A wooden labyrinth in a round frame. Held flat, face up, the watch is the
// board: tilt it to roll the steel marble to the gold goal without letting it
// drop into a hole. There are three levels and three marbles; the frame shows
// the level at the top and the marbles left at the bottom. Held any other way
// the board dims and a spirit level shows how to get it flat again. A tap
// pauses, so the watch can be put down, and another tap goes on. Finishing
// the third level puts the marble on top of a podium, where it is crowned
// under spotlights and confetti; a tap after that starts again.
class MarbleMazePattern : public Pattern {
 public:
  const char* name() const override { return "Marble Maze"; }
  bool usesMotion() const override { return true; }
  void begin(int width, int height) override;
  void render(M5Canvas& canvas, const FrameInfo& frame) override;

  // Walls are drawn as runs of tiles: tiles `from` to `to` along row or
  // column `at`.
  struct Run {
    uint8_t from;
    uint8_t to;
    uint8_t at;
  };
  static constexpr int kMaxRuns = fx::kMazeTiles * (fx::kMazeTiles + 1) / 2;

 private:
  struct Palette;
  struct Confetti {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float spin = 0.0f;  // radians, for the flutter
    float spinRate = 0.0f;
    uint16_t colour = 0;
  };
  static constexpr int kConfetti = 56;

  bool shown(int col, int row) const;
  void buildRuns();
  int px(float x) const;
  int py(float y) const;

  void drawBoard(M5Canvas& canvas, const Palette& p, uint32_t timeMs) const;
  void drawWalls(M5Canvas& canvas, const Palette& p) const;
  void drawPlayMarble(M5Canvas& canvas, const Palette& p) const;
  void drawFrame(M5Canvas& canvas) const;
  void drawLevelBanner(M5Canvas& canvas) const;
  void drawPaused(M5Canvas& canvas) const;
  void drawHoldFlat(M5Canvas& canvas, const fx::Vec3& pull) const;
  void drawGameOver(M5Canvas& canvas) const;
  void drawChampion(M5Canvas& canvas, float t, float dt);
  void launchConfetti(float x, float y);
  void moveConfetti(float dt, int height);
  float between(float lo, float hi);

  fx::MarbleMaze game_;
  fx::TapDetector tap_;

  // Where the board is on the canvas, in pixels.
  int cx_ = 233;
  int cy_ = 233;
  int tile_ = 16;
  int originX_ = 33;  // the grid's top left corner
  int originY_ = 33;
  int boardRadius_ = 200;  // the rim's inner edge
  int outerRadius_ = 233;  // the panel's edge
  float unit_ = 1.0f;      // canvas pixels per pixel of the 466 pixel panel

  // The walls of the level on show, as runs of tiles.
  int builtLevel_ = -1;
  Run body_[kMaxRuns];  // along rows
  Run top_[kMaxRuns];   // along rows: tiles with open floor above
  Run bottom_[kMaxRuns];
  Run left_[kMaxRuns];  // along columns: tiles with open floor to the left
  Run right_[kMaxRuns];
  int bodyCount_ = 0;
  int topCount_ = 0;
  int bottomCount_ = 0;
  int leftCount_ = 0;
  int rightCount_ = 0;

  // The podium.
  Confetti confetti_[kConfetti];
  bool confettiFlying_ = false;
  uint32_t random_ = 1;
};
