#include <unity.h>

#include <cmath>

#include "fx/maze.h"

void setUp() {}
void tearDown() {}

namespace {

constexpr float kDt = 1.0f / 60.0f;

#define EMPTY "                         "

// The marble starts in the middle, with a hole five tiles to its right and
// the goal six tiles to its left.
const fx::MazeLevel kOpen = {{
    EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY,
    "      G     S     O      ",
    EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY,
}};

// The marble starts in the middle, with a wall from top to bottom four
// tiles to its right. No holes, no goal.
#define POST "                #        "
const fx::MazeLevel kWall = {{
    POST, POST, POST, POST, POST, POST, POST, POST, POST, POST, POST, POST,
    "            S   #        ",
    POST, POST, POST, POST, POST, POST, POST, POST, POST, POST, POST, POST,
}};

// Nothing but the rim.
const fx::MazeLevel kEmpty = {{
    EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY,
    EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY,
}};

const fx::Vec3 kFlatPull{0.0f, 0.0f, 1.0f};
const fx::Vec3 kUpright{0.0f, 1.0f, 0.0f};

// Lying face up, tilted so that things are pulled (x, y) g along the screen.
fx::Vec3 tilt(float x, float y) { return {x, y, std::sqrt(1.0f - x * x - y * y)}; }

void run(fx::MarbleMaze& game, float seconds, const fx::Vec3& pull) {
  for (float t = 0.0f; t < seconds; t += kDt) game.update(kDt, pull, false);
}

void tap(fx::MarbleMaze& game, const fx::Vec3& pull) { game.update(kDt, pull, true); }

// Lies the board flat until the marble is rolling.
void startRolling(fx::MarbleMaze& game) {
  run(game, fx::MarbleMaze::kReadyTime + 0.1f, kFlatPull);
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Rolling);
}

// Tilts the board until the marble stops rolling, for at most 10 seconds.
void rollUntilStopped(fx::MarbleMaze& game, const fx::Vec3& pull) {
  for (float t = 0.0f; t < 10.0f && game.phase() == fx::MarbleMaze::Phase::Rolling; t += kDt) {
    game.update(kDt, pull, false);
  }
}

float distance(float x0, float y0, float x1, float y1) { return std::hypot(x1 - x0, y1 - y0); }

// Whether the marble's middle can be at (x, y) with `margin` tiles to spare
// from every wall, every hole and the rim.
bool clear(const fx::MazeBoard& board, const fx::MazeConfig& c, float x, float y, float margin) {
  const float middle = fx::kMazeTiles * 0.5f;
  if (distance(x, y, middle, middle) > c.rim - c.marbleRadius - margin) return false;
  for (int i = 0; i < board.holeCount(); ++i) {
    if (distance(x, y, board.hole(i).x, board.hole(i).y) < c.holeRadius + margin) return false;
  }
  const float reach = c.marbleRadius + margin;
  for (int row = static_cast<int>(std::floor(y - reach)); row <= static_cast<int>(std::floor(y + reach)); ++row) {
    for (int col = static_cast<int>(std::floor(x - reach)); col <= static_cast<int>(std::floor(x + reach)); ++col) {
      if (!board.wall(col, row)) continue;
      const float nx = std::fmin(std::fmax(x, static_cast<float>(col)), col + 1.0f);
      const float ny = std::fmin(std::fmax(y, static_cast<float>(row)), row + 1.0f);
      if (distance(x, y, nx, ny) < reach) return false;
    }
  }
  return true;
}

// Whether the marble can get from the start to the goal keeping `margin`
// tiles clear of everything, searched on a grid a tenth of a tile across.
constexpr float kSearchStep = 0.1f;
constexpr int kSearchSize = static_cast<int>(fx::kMazeTiles / kSearchStep) + 1;
bool searched[kSearchSize * kSearchSize];
int searchQueue[kSearchSize * kSearchSize];

bool canFinish(const fx::MazeBoard& board, const fx::MazeConfig& c, float margin) {
  for (bool& s : searched) s = false;
  const int start = static_cast<int>(std::lround(board.start().y / kSearchStep)) * kSearchSize +
                    static_cast<int>(std::lround(board.start().x / kSearchStep));
  int head = 0;
  int tail = 0;
  searched[start] = true;
  searchQueue[tail++] = start;
  while (head < tail) {
    const int at = searchQueue[head++];
    const int i = at % kSearchSize;
    const int j = at / kSearchSize;
    if (distance(i * kSearchStep, j * kSearchStep, board.goal().x, board.goal().y) < c.goalRadius) return true;
    const int di[4] = {1, -1, 0, 0};
    const int dj[4] = {0, 0, 1, -1};
    for (int k = 0; k < 4; ++k) {
      const int ni = i + di[k];
      const int nj = j + dj[k];
      if (ni < 0 || nj < 0 || ni >= kSearchSize || nj >= kSearchSize) continue;
      const int next = nj * kSearchSize + ni;
      if (searched[next]) continue;
      searched[next] = true;
      if (clear(board, c, ni * kSearchStep, nj * kSearchStep, margin)) searchQueue[tail++] = next;
    }
  }
  return false;
}

}  // namespace

// ------------------------------------------------------------------ board ---

static void test_board_reads_walls_holes_start_and_goal() {
  fx::MazeBoard board;
  board.load(kOpen);
  TEST_ASSERT_EQUAL_INT(1, board.holeCount());
  TEST_ASSERT_EQUAL_FLOAT(18.5f, board.hole(0).x);
  TEST_ASSERT_EQUAL_FLOAT(12.5f, board.hole(0).y);
  TEST_ASSERT_EQUAL_FLOAT(12.5f, board.start().x);
  TEST_ASSERT_TRUE(board.hasGoal());
  TEST_ASSERT_EQUAL_FLOAT(6.5f, board.goal().x);
  TEST_ASSERT_FALSE(board.wall(16, 3));

  board.load(kWall);
  TEST_ASSERT_TRUE(board.wall(16, 0));
  TEST_ASSERT_TRUE(board.wall(16, 24));
  TEST_ASSERT_FALSE(board.wall(15, 12));
  TEST_ASSERT_FALSE(board.wall(-1, 0));
  TEST_ASSERT_FALSE(board.wall(25, 0));
  TEST_ASSERT_FALSE(board.hasGoal());
  TEST_ASSERT_EQUAL_INT(0, board.holeCount());
}

static void test_a_level_without_a_start_starts_in_the_middle() {
  fx::MazeBoard board;
  board.load(kEmpty);
  TEST_ASSERT_EQUAL_FLOAT(12.5f, board.start().x);
  TEST_ASSERT_EQUAL_FLOAT(12.5f, board.start().y);
}

static void test_there_are_five_levels() { TEST_ASSERT_EQUAL_INT(5, fx::mazeLevelCount()); }

// MazeBoard keeps at most kMaxHoles holes and leaves the rest out, which
// would quietly make a level easier.
static void test_every_hole_in_every_level_is_kept() {
  fx::MazeBoard board;
  for (int i = 0; i < fx::mazeLevelCount(); ++i) {
    const fx::MazeLevel& level = fx::mazeLevel(i);
    int written = 0;
    for (const char* row : level.rows) {
      for (int col = 0; col < fx::kMazeTiles && row[col] != '\0'; ++col) written += row[col] == 'O';
    }
    board.load(level);
    TEST_ASSERT_EQUAL_INT(written, board.holeCount());
  }
}

static void test_every_level_starts_clear_and_can_be_finished() {
  const fx::MazeConfig config;
  fx::MazeBoard board;
  for (int i = 0; i < fx::mazeLevelCount(); ++i) {
    board.load(fx::mazeLevel(i));
    TEST_ASSERT_TRUE_MESSAGE(board.hasGoal(), "level has no goal");
    TEST_ASSERT_TRUE_MESSAGE(clear(board, config, board.start().x, board.start().y, 0.3f),
                             "the marble starts too close to something");
    // With almost a third of a tile to spare all the way, so that none of
    // them asks for a perfect line.
    TEST_ASSERT_TRUE_MESSAGE(canFinish(board, config, 0.3f), "level cannot be finished");
  }
}

static void test_each_level_has_more_holes_than_the_last() {
  fx::MazeBoard board;
  int last = -1;
  for (int i = 0; i < fx::mazeLevelCount(); ++i) {
    board.load(fx::mazeLevel(i));
    TEST_ASSERT_GREATER_THAN_INT(last, board.holeCount());
    last = board.holeCount();
  }
}

// ---------------------------------------------------------------- rolling ---

static void test_a_new_game_starts_on_the_first_level_with_every_marble() {
  fx::MarbleMaze game;
  TEST_ASSERT_EQUAL_INT(0, game.level());
  TEST_ASSERT_EQUAL_INT(3, game.marbles());
  TEST_ASSERT_EQUAL_INT(5, game.levelCount());
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Ready);
  TEST_ASSERT_EQUAL_FLOAT(game.board().start().x, game.x());
  TEST_ASSERT_EQUAL_FLOAT(game.board().start().y, game.y());
}

static void test_it_waits_until_the_board_is_flat() {
  fx::MarbleMaze game(&kEmpty, 1);
  run(game, 2.0f, kUpright);
  TEST_ASSERT_FALSE(game.flat());
  TEST_ASSERT_TRUE(game.waiting());
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Ready);
  TEST_ASSERT_EQUAL_FLOAT(12.5f, game.y());

  // Steeper than kNotFlat allows is still not flat.
  run(game, 1.0f, tilt(0.0f, 0.6f));
  TEST_ASSERT_FALSE(game.flat());

  startRolling(game);
  TEST_ASSERT_TRUE(game.flat());
  TEST_ASSERT_FALSE(game.waiting());
}

static void test_a_level_board_leaves_the_marble_where_it_is() {
  fx::MarbleMaze game(&kEmpty, 1);
  startRolling(game);
  run(game, 3.0f, kFlatPull);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 12.5f, game.x());
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 12.5f, game.y());

  // Nor does the slightest tilt, as from a sensor that is never quite still.
  run(game, 3.0f, tilt(0.005f, -0.005f));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 12.5f, game.x());
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 12.5f, game.y());
}

static void test_the_marble_rolls_the_way_the_board_is_tilted() {
  fx::MarbleMaze game(&kEmpty, 1);
  startRolling(game);
  run(game, 0.5f, tilt(0.0f, -0.1f));  // the top edge lowered
  TEST_ASSERT_LESS_THAN_FLOAT(12.0f, game.y());
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 12.5f, game.x());
  TEST_ASSERT_LESS_THAN_FLOAT(0.0f, game.vy());

  // Tipped further, it gathers speed faster.
  fx::MarbleMaze steeper(&kEmpty, 1);
  startRolling(steeper);
  run(steeper, 0.5f, tilt(0.0f, -0.2f));
  TEST_ASSERT_LESS_THAN_FLOAT(game.y(), steeper.y());
}

static void test_a_wall_stops_the_marble() {
  fx::MarbleMaze game(&kWall, 1);
  startRolling(game);
  run(game, 3.0f, tilt(0.5f, 0.0f));
  const float r = game.config().marbleRadius;
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 16.0f - r, game.x());
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 0.0f, game.vx());
}

static void test_the_rim_keeps_the_marble_on_the_board() {
  fx::MarbleMaze game(&kEmpty, 1);
  startRolling(game);
  const float limit = game.config().rim - game.config().marbleRadius;
  for (float t = 0.0f; t < 5.0f; t += kDt) {
    game.update(kDt, tilt(0.35f, 0.35f), false);
    TEST_ASSERT_LESS_OR_EQUAL_FLOAT(limit + 1e-3f, distance(game.x(), game.y(), 12.5f, 12.5f));
  }
  TEST_ASSERT_FLOAT_WITHIN(1e-2f, limit, distance(game.x(), game.y(), 12.5f, 12.5f));
}

static void test_a_hard_shake_cannot_throw_the_marble_through_a_wall() {
  fx::MarbleMaze game(&kWall, 1);
  startRolling(game);
  const float r = game.config().marbleRadius;
  const float limit = game.config().rim - r;
  for (int i = 0; i < 600; ++i) {
    const float t = i * kDt;
    const fx::Vec3 shaken{3.0f * std::sin(t * 31.0f), 2.0f * std::sin(t * 20.0f + 1.0f), 1.0f};
    game.update(kDt, shaken, false);
    TEST_ASSERT_LESS_OR_EQUAL_FLOAT(16.0f - r + 1e-3f, game.x());
    TEST_ASSERT_LESS_OR_EQUAL_FLOAT(limit + 1e-3f, distance(game.x(), game.y(), 12.5f, 12.5f));
    TEST_ASSERT_LESS_OR_EQUAL_FLOAT(game.config().maxSpeed + 1e-3f, std::hypot(game.vx(), game.vy()));
  }
}

static void test_a_long_step_is_cut_short() {
  fx::MarbleMaze game(&kWall, 1);
  startRolling(game);
  game.update(5.0f, tilt(0.5f, 0.0f), false);
  TEST_ASSERT_LESS_OR_EQUAL_FLOAT(game.config().maxSpeed * fx::MarbleMaze::kMaxStep,
                                  distance(game.x(), game.y(), 12.5f, 12.5f));
  for (int i = 0; i < 50; ++i) game.update(5.0f, tilt(0.5f, 0.0f), false);
  TEST_ASSERT_LESS_OR_EQUAL_FLOAT(16.0f - game.config().marbleRadius + 1e-3f, game.x());
}

static void test_a_pull_that_is_not_a_number_is_ignored() {
  fx::MarbleMaze game(&kEmpty, 1);
  startRolling(game);
  run(game, 0.5f, tilt(0.1f, 0.0f));
  run(game, 0.5f, {NAN, 0.0f, 1.0f});
  TEST_ASSERT_TRUE(std::isfinite(game.x()));
  TEST_ASSERT_TRUE(std::isfinite(game.y()));
  TEST_ASSERT_TRUE(game.flat());
}

// ------------------------------------------------------------------ holes ---

static void test_a_hole_costs_a_marble_and_the_next_starts_again() {
  fx::MarbleMaze game(&kOpen, 1);
  startRolling(game);
  rollUntilStopped(game, tilt(0.2f, 0.0f));
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Falling);
  TEST_ASSERT_EQUAL_INT(3, game.marbles());

  run(game, fx::MarbleMaze::kFallTime * 0.6f, kFlatPull);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 18.5f, game.x());  // in the middle of the hole
  TEST_ASSERT_GREATER_THAN_FLOAT(0.5f, game.drop());

  run(game, fx::MarbleMaze::kFallTime * 0.5f, kFlatPull);
  TEST_ASSERT_EQUAL_INT(2, game.marbles());
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Ready);
  TEST_ASSERT_EQUAL_FLOAT(12.5f, game.x());
  TEST_ASSERT_LESS_THAN_FLOAT(fx::MarbleMaze::kFallTime * 0.2f, game.sincePlaced());
}

static void test_losing_the_last_marble_starts_a_new_game() {
  fx::MarbleMaze game(&kOpen, 1);
  for (int i = 0; i < 3; ++i) {
    startRolling(game);
    rollUntilStopped(game, tilt(0.2f, 0.0f));
    run(game, fx::MarbleMaze::kFallTime + 0.1f, kFlatPull);
  }
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::GameOver);
  TEST_ASSERT_EQUAL_INT(0, game.marbles());

  run(game, fx::MarbleMaze::kGameOverTime - 0.2f, kFlatPull);
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::GameOver);
  run(game, 0.3f, kFlatPull);
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Ready);
  TEST_ASSERT_EQUAL_INT(3, game.marbles());
  TEST_ASSERT_EQUAL_INT(0, game.level());
}

static void test_a_tap_after_game_over_starts_again_at_once() {
  fx::MarbleMaze game(&kOpen, 1);
  for (int i = 0; i < 3; ++i) {
    startRolling(game);
    rollUntilStopped(game, tilt(0.2f, 0.0f));
    run(game, fx::MarbleMaze::kFallTime + 0.1f, kFlatPull);
  }
  tap(game, kFlatPull);  // too soon: likely meant for something else
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::GameOver);
  run(game, fx::MarbleMaze::kTapGuard, kFlatPull);
  tap(game, kFlatPull);
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Ready);
  TEST_ASSERT_EQUAL_INT(3, game.marbles());
  TEST_ASSERT_FALSE(game.paused());
}

// ------------------------------------------------------------------- goal ---

static void test_the_goal_moves_on_to_the_next_level_and_then_the_podium() {
  const fx::MazeLevel levels[2] = {kOpen, kOpen};
  fx::MarbleMaze game(levels, 2);
  startRolling(game);
  rollUntilStopped(game, tilt(-0.2f, 0.0f));
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Finishing);
  run(game, fx::MarbleMaze::kFinishTime + 0.05f, kFlatPull);
  TEST_ASSERT_EQUAL_INT(1, game.level());
  TEST_ASSERT_EQUAL_INT(3, game.marbles());
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Ready);
  TEST_ASSERT_LESS_THAN_FLOAT(0.1f, game.levelTime());

  startRolling(game);
  rollUntilStopped(game, tilt(-0.2f, 0.0f));
  run(game, fx::MarbleMaze::kFinishTime + 0.05f, kFlatPull);
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Champion);

  // The podium stays up, whatever the watch does, until a tap after a while.
  run(game, 10.0f, kUpright);
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Champion);
  TEST_ASSERT_FALSE(game.waiting());
  tap(game, kFlatPull);
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Ready);
  TEST_ASSERT_EQUAL_INT(0, game.level());
}

static void test_a_tap_too_soon_leaves_the_podium_up() {
  const fx::MazeLevel levels[1] = {kOpen};
  fx::MarbleMaze game(levels, 1);
  startRolling(game);
  rollUntilStopped(game, tilt(-0.2f, 0.0f));
  run(game, fx::MarbleMaze::kFinishTime + 0.05f, kFlatPull);
  run(game, 1.0f, kFlatPull);
  tap(game, kFlatPull);
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Champion);
  TEST_ASSERT_FALSE(game.paused());
}

// ------------------------------------------------------------------ pause ---

static void test_a_tap_pauses_and_another_goes_on() {
  fx::MarbleMaze game(&kEmpty, 1);
  startRolling(game);
  run(game, 0.3f, tilt(0.0f, -0.1f));
  tap(game, tilt(0.0f, -0.1f));
  TEST_ASSERT_TRUE(game.paused());
  TEST_ASSERT_TRUE(game.waiting());

  // Put down at any angle, nothing moves.
  const float x = game.x();
  const float y = game.y();
  const float level = game.levelTime();
  run(game, 2.0f, kUpright);
  run(game, 2.0f, tilt(0.4f, 0.0f));
  TEST_ASSERT_EQUAL_FLOAT(x, game.x());
  TEST_ASSERT_EQUAL_FLOAT(y, game.y());
  TEST_ASSERT_EQUAL_FLOAT(level, game.levelTime());

  // Going on, the marble starts from rest after a moment.
  tap(game, kFlatPull);
  TEST_ASSERT_FALSE(game.paused());
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Ready);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, game.vx());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, game.vy());
  run(game, fx::MarbleMaze::kReadyTime + 0.05f, kFlatPull);
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Rolling);
}

static void test_a_drop_into_a_hole_waits_for_a_pause_too() {
  fx::MarbleMaze game(&kOpen, 1);
  startRolling(game);
  rollUntilStopped(game, tilt(0.2f, 0.0f));
  tap(game, kFlatPull);
  run(game, 3.0f, kFlatPull);
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Falling);
  TEST_ASSERT_EQUAL_INT(3, game.marbles());
  tap(game, kFlatPull);
  run(game, fx::MarbleMaze::kFallTime, kFlatPull);
  TEST_ASSERT_EQUAL_INT(2, game.marbles());
}

static void test_lifting_the_board_mid_roll_holds_the_marble() {
  fx::MarbleMaze game(&kEmpty, 1);
  startRolling(game);
  run(game, 0.3f, tilt(0.1f, 0.0f));
  const float x = game.x();
  run(game, 2.0f, kUpright);
  TEST_ASSERT_TRUE(game.waiting());
  TEST_ASSERT_EQUAL_FLOAT(x, game.x());

  // Laid flat again, it settles for a moment before rolling on.
  game.update(kDt, kFlatPull, false);
  TEST_ASSERT_TRUE(game.phase() == fx::MarbleMaze::Phase::Ready);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, game.vx());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_board_reads_walls_holes_start_and_goal);
  RUN_TEST(test_a_level_without_a_start_starts_in_the_middle);
  RUN_TEST(test_there_are_five_levels);
  RUN_TEST(test_every_hole_in_every_level_is_kept);
  RUN_TEST(test_every_level_starts_clear_and_can_be_finished);
  RUN_TEST(test_each_level_has_more_holes_than_the_last);
  RUN_TEST(test_a_new_game_starts_on_the_first_level_with_every_marble);
  RUN_TEST(test_it_waits_until_the_board_is_flat);
  RUN_TEST(test_a_level_board_leaves_the_marble_where_it_is);
  RUN_TEST(test_the_marble_rolls_the_way_the_board_is_tilted);
  RUN_TEST(test_a_wall_stops_the_marble);
  RUN_TEST(test_the_rim_keeps_the_marble_on_the_board);
  RUN_TEST(test_a_hard_shake_cannot_throw_the_marble_through_a_wall);
  RUN_TEST(test_a_long_step_is_cut_short);
  RUN_TEST(test_a_pull_that_is_not_a_number_is_ignored);
  RUN_TEST(test_a_hole_costs_a_marble_and_the_next_starts_again);
  RUN_TEST(test_losing_the_last_marble_starts_a_new_game);
  RUN_TEST(test_a_tap_after_game_over_starts_again_at_once);
  RUN_TEST(test_the_goal_moves_on_to_the_next_level_and_then_the_podium);
  RUN_TEST(test_a_tap_too_soon_leaves_the_podium_up);
  RUN_TEST(test_a_tap_pauses_and_another_goes_on);
  RUN_TEST(test_a_drop_into_a_hole_waits_for_a_pause_too);
  RUN_TEST(test_lifting_the_board_mid_roll_holds_the_marble);
  return UNITY_END();
}
