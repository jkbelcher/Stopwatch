#include <unity.h>

#include <cmath>

#include "fx/plinko.h"

namespace {

constexpr float kDt = 1.0f / 60.0f;

// The board as the watch has it.
fx::PlinkoConfig boardConfig() { return fx::PlinkoConfig(); }

// A row of `count` balls across the top, as the pattern drops them.
void dropRow(fx::Plinko& board, int count, uint32_t seed) {
  board.clear(seed);
  for (int i = 0; i < count; ++i) {
    board.addBall(233.0f + (i - (count - 1) * 0.5f) * 28.0f, 100.0f);
  }
}

void run(fx::Plinko& board, float seconds) {
  for (float t = 0.0f; t < seconds; t += kDt) board.step(kDt);
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_the_pins_are_inside_the_round_screen() {
  fx::Plinko board;
  board.begin(boardConfig());
  TEST_ASSERT_TRUE(board.pinCount() > 20);
  for (int i = 0; i < board.pinCount(); ++i) {
    const float dx = board.pin(i).x - 233.0f;
    const float dy = board.pin(i).y - 233.0f;
    TEST_ASSERT_TRUE(std::sqrt(dx * dx + dy * dy) + boardConfig().pinRadius < 233.0f);
  }
}

static void test_the_pins_are_below_where_the_balls_start() {
  fx::Plinko board;
  board.begin(boardConfig());
  for (int i = 0; i < board.pinCount(); ++i) {
    TEST_ASSERT_TRUE(board.pin(i).y >= boardConfig().firstRowY);
    TEST_ASSERT_TRUE(board.pin(i).y <= boardConfig().lastRowY);
  }
}

// A ball that falls between two pins of one row meets a pin in the next.
static void test_the_rows_are_staggered() {
  fx::Plinko board;
  const fx::PlinkoConfig c = boardConfig();
  board.begin(c);
  bool onCentreInFirstRow = false;
  bool onCentreInSecondRow = false;
  for (int i = 0; i < board.pinCount(); ++i) {
    const fx::Plinko::Pin& p = board.pin(i);
    const bool onCentre = std::fabs(p.x - 233.0f) < 0.5f;
    if (std::fabs(p.y - c.firstRowY) < 0.5f && onCentre) onCentreInFirstRow = true;
    if (std::fabs(p.y - (c.firstRowY + c.rowSpacing)) < 0.5f && onCentre) onCentreInSecondRow = true;
  }
  TEST_ASSERT_TRUE(onCentreInFirstRow);
  TEST_ASSERT_FALSE(onCentreInSecondRow);
}

// The gaps have to be wider than a ball, or one could get stuck.
static void test_a_ball_fits_between_any_two_pins() {
  fx::Plinko board;
  const fx::PlinkoConfig c = boardConfig();
  board.begin(c);
  for (int i = 0; i < board.pinCount(); ++i) {
    for (int j = i + 1; j < board.pinCount(); ++j) {
      const float dx = board.pin(i).x - board.pin(j).x;
      const float dy = board.pin(i).y - board.pin(j).y;
      const float gap = std::sqrt(dx * dx + dy * dy) - 2.0f * c.pinRadius;
      TEST_ASSERT_TRUE(gap > 2.0f * c.ballRadius + 4.0f);
    }
  }
}

static void test_a_ball_starts_at_rest_where_it_is_put() {
  fx::Plinko board;
  board.begin(boardConfig());
  const int i = board.addBall(200.0f, 100.0f);
  TEST_ASSERT_EQUAL_INT(0, i);
  TEST_ASSERT_EQUAL_INT(1, board.ballCount());
  TEST_ASSERT_EQUAL_FLOAT(200.0f, board.ball(0).x);
  TEST_ASSERT_EQUAL_FLOAT(100.0f, board.ball(0).y);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, board.ball(0).vy);
  TEST_ASSERT_FALSE(board.finished());
}

static void test_a_ball_clear_of_the_pins_falls_freely() {
  fx::Plinko board;
  const fx::PlinkoConfig c = boardConfig();
  board.begin(c);
  board.addBall(1000.0f, 0.0f);  // far to the side of every pin
  run(board, 0.5f);
  const fx::Plinko::Ball& b = board.ball(0);
  TEST_ASSERT_EQUAL_FLOAT(1000.0f, b.x);
  TEST_ASSERT_FLOAT_WITHIN(6.0f, 0.5f * c.gravity * 0.25f, b.y);
  TEST_ASSERT_EQUAL_UINT32(0, board.hits());
}

static void test_a_ball_hits_a_pin_and_lights_it() {
  fx::Plinko board;
  board.begin(boardConfig());
  const fx::Plinko::Pin first = board.pin(0);
  board.addBall(first.x + 6.0f, first.y - 80.0f);

  int lit = -1;
  for (int frame = 0; frame < 60 && lit < 0; ++frame) {
    board.step(kDt);
    for (int i = 0; i < board.pinCount(); ++i) {
      if (board.pin(i).glow > 0.0f) lit = i;
    }
  }
  TEST_ASSERT_EQUAL_INT(0, lit);
  TEST_ASSERT_EQUAL_INT(0, board.pin(0).hitBy);
  TEST_ASSERT_TRUE(board.hits() >= 1);
  // Landing to the right of the pin's middle sends it right.
  TEST_ASSERT_TRUE(board.ball(0).vx > 0.0f);
}

static void test_a_lit_pin_fades() {
  fx::Plinko board;
  const fx::PlinkoConfig c = boardConfig();
  board.begin(c);
  const fx::Plinko::Pin first = board.pin(0);
  board.addBall(first.x + 6.0f, first.y - 80.0f);
  while (board.pin(0).glow <= 0.0f) board.step(kDt);
  const float bright = board.pin(0).glow;

  board.step(kDt);
  board.step(kDt);
  TEST_ASSERT_TRUE(board.pin(0).glow < bright);
  run(board, 4.0f);  // long after the ball has gone
  TEST_ASSERT_EQUAL_FLOAT(0.0f, board.pin(0).glow);
}

static void test_a_ball_never_ends_a_step_inside_a_pin() {
  fx::Plinko board;
  const fx::PlinkoConfig c = boardConfig();
  board.begin(c);
  dropRow(board, 12, 7);
  for (int frame = 0; frame < 600; ++frame) {
    board.step(kDt);
    for (int b = 0; b < board.ballCount(); ++b) {
      for (int p = 0; p < board.pinCount(); ++p) {
        const float dx = board.ball(b).x - board.pin(p).x;
        const float dy = board.ball(b).y - board.pin(p).y;
        // A ball pushed clear of one pin can be left just touching the next.
        TEST_ASSERT_TRUE(std::sqrt(dx * dx + dy * dy) > c.ballRadius + c.pinRadius - 4.0f);
      }
    }
  }
}

static void test_the_balls_bounce_on_the_way_down() {
  fx::Plinko board;
  board.begin(boardConfig());
  dropRow(board, 8, 3);
  run(board, 10.0f);
  TEST_ASSERT_TRUE(board.hits() >= 16);  // a couple of pins each, at the very least
}

// Whatever the seed, every ball ends up off the bottom: none gets stuck.
static void test_every_ball_falls_off_the_bottom() {
  fx::Plinko board;
  const fx::PlinkoConfig c = boardConfig();
  board.begin(c);
  for (uint32_t seed = 1; seed <= 40; ++seed) {
    dropRow(board, 12, seed);
    run(board, 12.0f);
    TEST_ASSERT_TRUE(board.finished());
    for (int i = 0; i < board.ballCount(); ++i) {
      TEST_ASSERT_TRUE(board.ball(i).gone);
      TEST_ASSERT_TRUE(board.ball(i).y > c.height);
    }
  }
}

// A drop is over soon enough to be worth watching again.
static void test_a_drop_takes_a_few_seconds() {
  fx::Plinko board;
  board.begin(boardConfig());
  for (uint32_t seed = 1; seed <= 20; ++seed) {
    dropRow(board, 12, seed);
    float seconds = 0.0f;
    while (!board.finished() && seconds < 30.0f) {
      board.step(kDt);
      seconds += kDt;
    }
    TEST_ASSERT_TRUE(seconds > 1.0f);
    TEST_ASSERT_TRUE(seconds < 8.0f);
  }
}

static void test_a_ball_dropped_square_on_a_pin_does_not_balance_there() {
  fx::Plinko board;
  board.begin(boardConfig());
  const fx::Plinko::Pin first = board.pin(0);
  board.addBall(first.x, first.y - 60.0f);
  run(board, 10.0f);
  TEST_ASSERT_TRUE(board.finished());
}

static void test_the_same_seed_gives_the_same_drop() {
  fx::Plinko a;
  fx::Plinko b;
  a.begin(boardConfig());
  b.begin(boardConfig());
  dropRow(a, 6, 11);
  dropRow(b, 6, 11);
  run(a, 1.5f);
  run(b, 1.5f);
  for (int i = 0; i < 6; ++i) {
    TEST_ASSERT_EQUAL_FLOAT(a.ball(i).x, b.ball(i).x);
    TEST_ASSERT_EQUAL_FLOAT(a.ball(i).y, b.ball(i).y);
  }
}

static void test_another_seed_gives_another_drop() {
  fx::Plinko a;
  fx::Plinko b;
  a.begin(boardConfig());
  b.begin(boardConfig());
  dropRow(a, 6, 11);
  dropRow(b, 6, 12);
  run(a, 1.5f);
  run(b, 1.5f);
  float apart = 0.0f;
  for (int i = 0; i < 6; ++i) apart += std::fabs(a.ball(i).x - b.ball(i).x);
  TEST_ASSERT_TRUE(apart > 1.0f);
}

static void test_clear_takes_the_balls_off_and_puts_the_lights_out() {
  fx::Plinko board;
  board.begin(boardConfig());
  dropRow(board, 12, 5);
  run(board, 1.0f);
  TEST_ASSERT_TRUE(board.hits() > 0);

  board.clear(6);
  TEST_ASSERT_EQUAL_INT(0, board.ballCount());
  TEST_ASSERT_EQUAL_UINT32(0, board.hits());
  for (int i = 0; i < board.pinCount(); ++i) {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, board.pin(i).glow);
    TEST_ASSERT_EQUAL_INT(-1, board.pin(i).hitBy);
  }
}

static void test_the_board_holds_only_so_many_balls() {
  fx::Plinko board;
  board.begin(boardConfig());
  for (int i = 0; i < fx::Plinko::kMaxBalls; ++i) {
    TEST_ASSERT_EQUAL_INT(i, board.addBall(100.0f, 100.0f));
  }
  TEST_ASSERT_EQUAL_INT(-1, board.addBall(100.0f, 100.0f));
  TEST_ASSERT_EQUAL_INT(fx::Plinko::kMaxBalls, board.ballCount());
}

static void test_a_long_step_does_not_carry_a_ball_through_a_pin() {
  fx::Plinko board;
  board.begin(boardConfig());
  const fx::Plinko::Pin first = board.pin(0);
  board.addBall(first.x + 6.0f, first.y - 80.0f);
  for (int i = 0; i < 10; ++i) board.step(2.0f);  // as after a long hitch
  TEST_ASSERT_TRUE(board.hits() >= 1);
}

static void test_a_bad_step_is_harmless() {
  fx::Plinko board;
  board.begin(boardConfig());
  board.addBall(200.0f, 100.0f);
  board.step(0.0f);
  board.step(-1.0f);
  board.step(std::nanf(""));
  TEST_ASSERT_EQUAL_FLOAT(200.0f, board.ball(0).x);
  TEST_ASSERT_EQUAL_FLOAT(100.0f, board.ball(0).y);
}

static void test_a_board_with_no_room_for_pins_has_none() {
  fx::PlinkoConfig c = boardConfig();
  c.width = 4.0f;
  c.height = 4.0f;
  fx::Plinko board;
  board.begin(c);
  TEST_ASSERT_EQUAL_INT(0, board.pinCount());
  TEST_ASSERT_TRUE(board.finished());  // and no balls either
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_pins_are_inside_the_round_screen);
  RUN_TEST(test_the_pins_are_below_where_the_balls_start);
  RUN_TEST(test_the_rows_are_staggered);
  RUN_TEST(test_a_ball_fits_between_any_two_pins);
  RUN_TEST(test_a_ball_starts_at_rest_where_it_is_put);
  RUN_TEST(test_a_ball_clear_of_the_pins_falls_freely);
  RUN_TEST(test_a_ball_hits_a_pin_and_lights_it);
  RUN_TEST(test_a_lit_pin_fades);
  RUN_TEST(test_a_ball_never_ends_a_step_inside_a_pin);
  RUN_TEST(test_the_balls_bounce_on_the_way_down);
  RUN_TEST(test_every_ball_falls_off_the_bottom);
  RUN_TEST(test_a_drop_takes_a_few_seconds);
  RUN_TEST(test_a_ball_dropped_square_on_a_pin_does_not_balance_there);
  RUN_TEST(test_the_same_seed_gives_the_same_drop);
  RUN_TEST(test_another_seed_gives_another_drop);
  RUN_TEST(test_clear_takes_the_balls_off_and_puts_the_lights_out);
  RUN_TEST(test_the_board_holds_only_so_many_balls);
  RUN_TEST(test_a_long_step_does_not_carry_a_ball_through_a_pin);
  RUN_TEST(test_a_bad_step_is_harmless);
  RUN_TEST(test_a_board_with_no_room_for_pins_has_none);
  return UNITY_END();
}
