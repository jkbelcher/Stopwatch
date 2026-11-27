#include <unity.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "fx/tumble.h"

namespace {

constexpr float kDt = 1.0f / 60.0f;
constexpr float kPi = 3.14159265f;

// The pile as the watch has it. It is big, so there is only the one.
fx::Tumble pile;

fx::TumbleConfig watchConfig() { return fx::TumbleConfig(); }

// Where a whole pile goes is chaotic. The slightest difference in rounding,
// from another compiler, maths library or optimisation, soon sends the
// squares somewhere else, so a test that passes for one seed on one computer
// can fail for that same seed on another. The tests of a whole pile therefore
// try several seeds, with limits that leave room for any: each held, with a
// margin, for every seed from 1 to 1000, built both with -O0 and with -O2.
// To try more seeds, as after changing the physics:
//   TUMBLE_SEEDS=200 pio test -e test -f test_tumble
uint32_t seedCount() {
  const char* text = std::getenv("TUMBLE_SEEDS");
  const int n = text != nullptr ? std::atoi(text) : 0;
  return n > 0 ? static_cast<uint32_t>(n) : 4;
}

// The seed being tried, to name in a failure.
char seedName[24] = "";

// Lays out the watch's pile from `seed`.
void beginSeed(uint32_t seed) {
  std::snprintf(seedName, sizeof(seedName), "seed %u", static_cast<unsigned>(seed));
  pile.begin(watchConfig(), seed);
}

// One square alone on the screen.
fx::TumbleConfig oneSquare() {
  fx::TumbleConfig c;
  c.fill = c.side * c.side / (kPi * 233.0f * 233.0f);
  return c;
}

void run(float seconds) {
  for (float t = 0.0f; t < seconds; t += kDt) pile.step(kDt);
}

float fastest() {
  float speed = 0.0f;
  for (int i = 0; i < pile.count(); ++i) {
    const float v = std::hypot(pile.square(i).vx, pile.square(i).vy);
    if (v > speed) speed = v;
  }
  return speed;
}

// The middle of all the squares, from the middle of the screen.
void middle(float* x, float* y) {
  *x = 0.0f;
  *y = 0.0f;
  for (int i = 0; i < pile.count(); ++i) {
    *x += pile.square(i).x - pile.centreX();
    *y += pile.square(i).y - pile.centreY();
  }
  *x /= static_cast<float>(pile.count());
  *y /= static_cast<float>(pile.count());
}

// How far round from the way the squares are pulled, (pullX, pullY), a place
// (x, y) from the middle of the screen lies, in degrees.
float degreesFrom(float x, float y, float pullX, float pullY) {
  return std::fabs(std::atan2(x * pullY - y * pullX, x * pullX + y * pullY)) * 180.0f / kPi;
}

// How many squares are above the middle of the screen.
int above() {
  int n = 0;
  for (int i = 0; i < pile.count(); ++i) {
    if (pile.square(i).y < pile.centreY()) ++n;
  }
  return n;
}

// Shakes the watch, held upright, for `seconds`: thrown from side to side as
// hard as `shake` says, then held still again.
void shake(float seconds, float shake = 2.5f) {
  for (float t = 0.0f; t < seconds; t += kDt) {
    pile.setPull(shake * 0.6f * std::sin(2.0f * kPi * 5.0f * t), 1.0f);
    pile.setShake(shake);
    pile.step(kDt);
  }
  pile.setPull(0.0f, 1.0f);
  pile.setShake(0.0f);
}

// How far the corner that sticks out most is beyond the rim. Negative if all
// are inside.
float furthestOut() {
  float out = -1000.0f;
  for (int i = 0; i < pile.count(); ++i) {
    float c[8];
    pile.corners(i, 0.0f, c);
    for (int k = 0; k < 4; ++k) {
      const float d = std::hypot(c[k * 2] - pile.centreX(), c[k * 2 + 1] - pile.centreY()) - pile.rimRadius();
      if (d > out) out = d;
    }
  }
  return out;
}

// How far the corner that has dug deepest into another square is inside it.
float deepestOverlap() {
  const float half = pile.config().side * 0.5f;
  float deepest = 0.0f;
  for (int i = 0; i < pile.count(); ++i) {
    float c[8];
    pile.corners(i, 0.0f, c);
    for (int j = 0; j < pile.count(); ++j) {
      if (j == i) continue;
      const fx::Tumble::Square& s = pile.square(j);
      const float cosA = std::cos(s.angle);
      const float sinA = std::sin(s.angle);
      for (int k = 0; k < 4; ++k) {
        const float dx = c[k * 2] - s.x;
        const float dy = c[k * 2 + 1] - s.y;
        const float along = std::fabs(dx * cosA + dy * sinA);
        const float across = std::fabs(-dx * sinA + dy * cosA);
        const float depth = half - (along > across ? along : across);
        if (depth > deepest) deepest = depth;
      }
    }
  }
  return deepest;
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_the_squares_cover_about_a_third_of_the_screen() {
  pile.begin(watchConfig());
  const float side = watchConfig().side;
  const float covered = pile.count() * side * side / (kPi * 233.0f * 233.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.02f, 1.0f / 3.0f, covered);
}

static void test_the_squares_start_as_a_tidy_block_in_the_middle() {
  pile.begin(watchConfig());
  float x;
  float y;
  middle(&x, &y);
  TEST_ASSERT_FLOAT_WITHIN(3.0f, 0.0f, x);
  TEST_ASSERT_FLOAT_WITHIN(3.0f, 0.0f, y);
  TEST_ASSERT_TRUE(furthestOut() < 0.0f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, deepestOverlap());
  for (int i = 0; i < pile.count(); ++i) {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, pile.square(i).angle);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, pile.square(i).vx);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, pile.square(i).vy);
  }
}

static void test_the_number_of_squares_follows_the_fill_and_has_a_limit() {
  fx::TumbleConfig c = watchConfig();
  c.fill = 0.0f;
  pile.begin(c);
  TEST_ASSERT_EQUAL_INT(0, pile.count());
  pile.step(kDt);  // and nothing to move is harmless

  pile.begin(oneSquare());
  TEST_ASSERT_EQUAL_INT(1, pile.count());

  c.fill = 1.0f;
  c.side = 8.0f;
  pile.begin(c);
  TEST_ASSERT_EQUAL_INT(fx::Tumble::kMaxSquares, pile.count());
}

static void test_a_square_falls_freely_the_way_it_is_pulled() {
  const fx::TumbleConfig c = oneSquare();
  pile.begin(c);
  run(0.25f);
  const fx::Tumble::Square& s = pile.square(0);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 233.0f, s.x);
  TEST_ASSERT_FLOAT_WITHIN(8.0f, 233.0f + 0.5f * c.gravity * 0.25f * 0.25f, s.y);

  pile.begin(c);
  pile.setPull(-0.5f, 0.0f);
  run(0.25f);
  TEST_ASSERT_FLOAT_WITHIN(4.0f, 233.0f - 0.25f * c.gravity * 0.25f * 0.25f, pile.square(0).x);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 233.0f, pile.square(0).y);
}

static void test_with_no_pull_nothing_moves() {
  pile.begin(oneSquare());
  pile.setPull(0.0f, 0.0f);
  run(1.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 233.0f, pile.square(0).x);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 233.0f, pile.square(0).y);
}

static void test_a_square_bounces_off_the_rim_but_not_as_high() {
  pile.begin(oneSquare());
  bool landed = false;
  float highestAfter = 1000.0f;
  for (int frame = 0; frame < 240; ++frame) {
    pile.step(kDt);
    if (pile.contactCount() > 0) landed = true;
    if (landed && pile.square(0).y < highestAfter) highestAfter = pile.square(0).y;
  }
  const float floor = 466.0f - 16.0f;
  TEST_ASSERT_TRUE(landed);
  TEST_ASSERT_TRUE(highestAfter < floor - 10.0f);  // it came back up
  TEST_ASSERT_TRUE(highestAfter > 233.0f + 60.0f);  // well short of where it fell from
}

// Landing must not make energy: nothing ends up higher than it started. A
// square caught between others as the block lands used to be shot out of it.
static void test_landing_does_not_throw_squares_higher_than_they_fell_from() {
  for (uint32_t seed = 1; seed <= seedCount(); ++seed) {
    beginSeed(seed);
    float top = 1000.0f;
    for (int i = 0; i < pile.count(); ++i) {
      if (pile.square(i).y < top) top = pile.square(i).y;
    }
    float highest = 1000.0f;
    for (int frame = 0; frame < 180; ++frame) {
      pile.step(kDt);
      for (int i = 0; i < pile.count(); ++i) {
        if (pile.square(i).y < highest) highest = pile.square(i).y;
      }
    }
    TEST_ASSERT_TRUE_MESSAGE(highest > top - 4.0f, seedName);
  }
}

static void test_a_square_comes_to_rest_on_the_rim() {
  pile.begin(oneSquare());
  run(6.0f);
  TEST_ASSERT_TRUE(fastest() < 1.0f);
  TEST_ASSERT_FLOAT_WITHIN(1.5f, 0.0f, furthestOut());  // sitting on it, not through it
  TEST_ASSERT_TRUE(pile.square(0).y > 400.0f);
}

static void test_the_pile_settles_where_it_is_pulled() {
  for (uint32_t seed = 1; seed <= seedCount(); ++seed) {
    beginSeed(seed);
    run(5.0f);
    float x;
    float y;
    middle(&x, &y);
    // Down against the rim, and near enough straight down: it can heap up a
    // little to one side.
    TEST_ASSERT_TRUE_MESSAGE(y > 90.0f, seedName);
    TEST_ASSERT_TRUE_MESSAGE(degreesFrom(x, y, 0.0f, 1.0f) < 30.0f, seedName);

    pile.setPull(-1.0f, 0.0f);  // the watch turned a quarter turn
    run(5.0f);
    middle(&x, &y);
    TEST_ASSERT_TRUE_MESSAGE(std::hypot(x, y) > 90.0f, seedName);
    // It slid round the rim to get there, and its grip on the rim lets it
    // stop short of level, but well over half way round.
    TEST_ASSERT_TRUE_MESSAGE(degreesFrom(x, y, -1.0f, 0.0f) < 45.0f, seedName);
  }
}

// Steps the pile until it comes to rest, for at most `seconds`.
static void runUntilResting(float seconds) {
  for (float t = 0.0f; t < seconds && !pile.resting(); t += kDt) pile.step(kDt);
}

static void test_the_pile_comes_to_rest() {
  for (uint32_t seed = 1; seed <= seedCount(); ++seed) {
    beginSeed(seed);
    // Within seconds of landing: of 1000 seeds the slowest took under 10.
    runUntilResting(12.0f);
    TEST_ASSERT_TRUE_MESSAGE(pile.resting(), seedName);
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(0.0f, fastest(), seedName);

    // And stays there: nothing creeps or shivers on a watch that is held
    // still.
    float x[fx::Tumble::kMaxSquares];
    float y[fx::Tumble::kMaxSquares];
    for (int i = 0; i < pile.count(); ++i) {
      x[i] = pile.square(i).x;
      y[i] = pile.square(i).y;
    }
    run(2.0f);
    TEST_ASSERT_TRUE_MESSAGE(pile.resting(), seedName);
    for (int i = 0; i < pile.count(); ++i) {
      TEST_ASSERT_EQUAL_FLOAT_MESSAGE(x[i], pile.square(i).x, seedName);
      TEST_ASSERT_EQUAL_FLOAT_MESSAGE(y[i], pile.square(i).y, seedName);
    }
  }
}

static void test_a_pile_at_rest_wakes_when_the_watch_is_turned_or_shaken() {
  for (uint32_t seed = 1; seed <= seedCount(); ++seed) {
    beginSeed(seed);
    runUntilResting(12.0f);
    TEST_ASSERT_TRUE_MESSAGE(pile.resting(), seedName);
    const fx::Tumble::Square before = pile.square(0);

    // The sensor is never quite still. So slight a change moves nothing.
    pile.setPull(0.02f, 1.0f);
    run(1.0f);
    TEST_ASSERT_TRUE_MESSAGE(pile.resting(), seedName);
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(before.x, pile.square(0).x, seedName);

    // Turned, it tumbles round to the new bottom.
    pile.setPull(-1.0f, 0.0f);
    pile.step(kDt);
    TEST_ASSERT_FALSE_MESSAGE(pile.resting(), seedName);
    run(1.0f);
    float x;
    float y;
    middle(&x, &y);
    TEST_ASSERT_TRUE_MESSAGE(x < -50.0f, seedName);

    // At rest again, a shake wakes it too.
    runUntilResting(12.0f);
    TEST_ASSERT_TRUE_MESSAGE(pile.resting(), seedName);
    pile.setShake(2.0f);
    pile.step(kDt);
    TEST_ASSERT_FALSE_MESSAGE(pile.resting(), seedName);
    pile.setShake(0.0f);
  }
}

static void test_settled_squares_rest_on_each_other_not_in_each_other() {
  for (uint32_t seed = 1; seed <= seedCount(); ++seed) {
    beginSeed(seed);
    run(5.0f);
    TEST_ASSERT_TRUE_MESSAGE(deepestOverlap() < 2.0f, seedName);
    TEST_ASSERT_TRUE_MESSAGE(furthestOut() < 2.0f, seedName);
    TEST_ASSERT_TRUE_MESSAGE(pile.contactCount() > pile.count(), seedName);  // a pile, not loose squares
  }
}

static void test_the_squares_never_leave_the_screen() {
  for (uint32_t seed = 1; seed <= seedCount(); ++seed) {
    beginSeed(seed);
    float worst = -1000.0f;
    // The watch turned slowly all the way round, then shaken about.
    for (int frame = 0; frame < 60 * 12; ++frame) {
      const float turn = frame * (2.0f * kPi / (60.0f * 8.0f));
      if (frame < 60 * 8) {
        pile.setPull(std::sin(turn), std::cos(turn));
      } else {
        pile.setPull(frame % 20 < 10 ? 2.5f : -2.5f, frame % 14 < 7 ? 2.0f : -2.0f);
      }
      pile.step(kDt);
      const float out = furthestOut();
      if (out > worst) worst = out;
    }
    TEST_ASSERT_TRUE_MESSAGE(worst < 8.0f, seedName);  // a hard landing sinks in a little for a moment
    run(1.0f);
    TEST_ASSERT_TRUE_MESSAGE(furthestOut() < 4.0f, seedName);
  }
}

static void test_turning_the_watch_makes_the_squares_tumble() {
  for (uint32_t seed = 1; seed <= seedCount(); ++seed) {
    beginSeed(seed);
    run(4.0f);
    float before[fx::Tumble::kMaxSquares];
    for (int i = 0; i < pile.count(); ++i) before[i] = pile.square(i).angle;

    pile.setPull(1.0f, 0.0f);
    run(4.0f);
    float turned = 0.0f;
    for (int i = 0; i < pile.count(); ++i) {
      float change = std::fabs(pile.square(i).angle - before[i]);
      if (change > kPi) change = 2.0f * kPi - change;
      turned += change;
    }
    // On average each square has turned some way: they tumble, rather than
    // slide round the rim as they lay.
    TEST_ASSERT_TRUE_MESSAGE(turned / static_cast<float>(pile.count()) > 0.2f, seedName);
  }
}

static void test_a_hard_pull_is_limited() {
  const fx::TumbleConfig c = oneSquare();
  pile.begin(c);
  pile.setPull(0.0f, 100.0f);
  pile.step(kDt);
  TEST_ASSERT_FLOAT_WITHIN(1.0f, fx::Tumble::kMaxPull * c.gravity * kDt, pile.square(0).vy);
}

static void test_a_pull_that_is_not_a_number_is_ignored() {
  pile.begin(oneSquare());
  pile.setPull(std::nanf(""), 1.0f);
  pile.setPull(1.0f, INFINITY);
  run(0.25f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 233.0f, pile.square(0).x);  // still pulled straight down
  TEST_ASSERT_TRUE(pile.square(0).y > 233.0f + 20.0f);
}

static void test_a_bad_step_is_harmless() {
  pile.begin(oneSquare());
  pile.step(0.0f);
  pile.step(-1.0f);
  pile.step(std::nanf(""));
  TEST_ASSERT_EQUAL_FLOAT(233.0f, pile.square(0).x);
  TEST_ASSERT_EQUAL_FLOAT(233.0f, pile.square(0).y);
}

static void test_long_steps_do_not_lose_the_squares() {
  for (uint32_t seed = 1; seed <= seedCount(); ++seed) {
    beginSeed(seed);
    for (int i = 0; i < 200; ++i) pile.step(2.0f);  // as after one hitch after another
    TEST_ASSERT_TRUE_MESSAGE(furthestOut() < 4.0f, seedName);
    TEST_ASSERT_TRUE_MESSAGE(deepestOverlap() < 4.0f, seedName);
  }
}

static void test_a_slow_screen_shows_the_same_fall() {
  const fx::TumbleConfig c = oneSquare();
  pile.begin(c);
  for (int i = 0; i < 15; ++i) pile.step(1.0f / 60.0f);
  const float fast = pile.square(0).y;
  pile.begin(c);
  for (int i = 0; i < 5; ++i) pile.step(1.0f / 20.0f);
  TEST_ASSERT_FLOAT_WITHIN(6.0f, fast, pile.square(0).y);
}

static void test_the_same_seed_gives_the_same_tumble() {
  pile.begin(watchConfig(), 7);
  run(2.0f);
  const fx::Tumble::Square first = pile.square(3);
  pile.begin(watchConfig(), 7);
  run(2.0f);
  TEST_ASSERT_EQUAL_FLOAT(first.x, pile.square(3).x);
  TEST_ASSERT_EQUAL_FLOAT(first.y, pile.square(3).y);
  TEST_ASSERT_EQUAL_FLOAT(first.angle, pile.square(3).angle);
}

static void test_another_seed_gives_another_tumble() {
  pile.begin(watchConfig(), 7);
  run(2.0f);
  const fx::Tumble::Square first = pile.square(3);
  pile.begin(watchConfig(), 8);
  run(2.0f);
  TEST_ASSERT_TRUE(std::fabs(first.x - pile.square(3).x) > 0.01f ||
                   std::fabs(first.angle - pile.square(3).angle) > 0.001f);
}

static void test_corners_are_the_corners() {
  pile.begin(oneSquare());
  float c[8];
  pile.corners(0, 0.0f, c);
  for (int k = 0; k < 4; ++k) {
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 16.0f, std::fabs(c[k * 2] - 233.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 16.0f, std::fabs(c[k * 2 + 1] - 233.0f));
  }
  // In order round the square: each is a side away from the next.
  for (int k = 0; k < 4; ++k) {
    const int n = (k + 1) % 4;
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 32.0f, std::hypot(c[n * 2] - c[k * 2], c[n * 2 + 1] - c[k * 2 + 1]));
  }
  pile.corners(0, 2.0f, c);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 14.0f, std::fabs(c[0] - 233.0f));
}

static void test_shaking_stirs_the_squares_up_like_a_snow_globe() {
  for (uint32_t seed = 1; seed <= seedCount(); ++seed) {
    beginSeed(seed);
    run(4.0f);
    // Piled up at the bottom: no more than one or two perched on top reach
    // above the middle of the screen.
    TEST_ASSERT_TRUE_MESSAGE(above() < pile.count() / 8, seedName);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, pile.stir());

    shake(1.0f);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, pile.stir());
    run(1.0f);
    TEST_ASSERT_TRUE_MESSAGE(above() > pile.count() / 8, seedName);  // all over the place
    TEST_ASSERT_TRUE_MESSAGE(fastest() > 50.0f, seedName);           // and swirling round
  }
}

static void test_stirred_squares_drift_back_down_and_settle() {
  for (uint32_t seed = 1; seed <= seedCount(); ++seed) {
    beginSeed(seed);
    run(4.0f);
    shake(1.0f);
    run(3.0f);
    TEST_ASSERT_TRUE_MESSAGE(above() > 0, seedName);  // still on their way down, seconds later

    run(watchConfig().stirTime - 3.0f);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, pile.stir());
    // A pile again at the bottom. Squares that landed lightly may slump once
    // their full weight is back, and then all is still.
    run(3.0f);
    TEST_ASSERT_TRUE_MESSAGE(pile.resting(), seedName);
    float x;
    float y;
    middle(&x, &y);
    TEST_ASSERT_TRUE_MESSAGE(y > 90.0f, seedName);
    TEST_ASSERT_TRUE_MESSAGE(fastest() < 2.0f, seedName);
    TEST_ASSERT_TRUE_MESSAGE(deepestOverlap() < 2.0f, seedName);
    TEST_ASSERT_TRUE_MESSAGE(furthestOut() < 2.0f, seedName);

    float sx[fx::Tumble::kMaxSquares];
    float sy[fx::Tumble::kMaxSquares];
    for (int i = 0; i < pile.count(); ++i) {
      sx[i] = pile.square(i).x;
      sy[i] = pile.square(i).y;
    }
    run(2.0f);
    for (int i = 0; i < pile.count(); ++i) {
      TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.25f, sx[i], pile.square(i).x, seedName);
      TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.25f, sy[i], pile.square(i).y, seedName);
    }
  }
}

static void test_a_stirred_up_square_is_held_up_then_sinks_slowly() {
  // With no flow there is no swirling or jostling, only the float.
  fx::TumbleConfig c = oneSquare();
  c.swirl = 0.0f;
  c.drift = 30.0f;
  pile.begin(c);
  pile.setShake(3.0f);
  run(0.8f);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, pile.stir());
  pile.setShake(0.0f);

  // Just after a hard shake the liquid holds it up almost entirely...
  run(1.0f);
  const fx::Tumble::Square& s = pile.square(0);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 0.0f, s.vx);
  TEST_ASSERT_TRUE(s.vy > 0.0f && s.vy < 0.35f * c.drift);

  // ...and lets it sink faster as the stir dies away, but never fast.
  float fastestFall = 0.0f;
  while (pile.stir() > 0.35f) {
    pile.step(kDt);
    if (s.vy > fastestFall) fastestFall = s.vy;
  }
  TEST_ASSERT_TRUE(s.vy > 0.7f * c.drift);
  TEST_ASSERT_TRUE(fastestFall < 1.05f * c.drift);
  TEST_ASSERT_TRUE(s.y < 400.0f);  // unstirred, it would have landed long ago

  // Once the stir is gone it falls as before.
  run(c.stirTime * 0.35f + 1.0f);
  TEST_ASSERT_TRUE(s.y > 420.0f);
}

static void test_the_stirred_liquid_carries_the_squares_round() {
  for (uint32_t seed = 1; seed <= seedCount(); ++seed) {
    beginSeed(seed);
    pile.setPull(0.0f, 0.0f);  // nothing pulls them anywhere
    pile.setShake(3.0f);
    run(0.5f);
    pile.setShake(0.0f);
    run(1.0f);
    TEST_ASSERT_TRUE_MESSAGE(fastest() > 50.0f, seedName);
    float turned = 0.0f;
    for (int i = 0; i < pile.count(); ++i) turned += std::fabs(pile.square(i).spin);
    TEST_ASSERT_TRUE_MESSAGE(turned / static_cast<float>(pile.count()) > 0.25f, seedName);  // and they twirl
  }
}

static void test_the_stir_rises_with_the_shake_and_dies_away_steadily() {
  const fx::TumbleConfig c = watchConfig();
  pile.begin(c);
  pile.setShake(fx::Tumble::kShakeThreshold + 1.0f);
  run(0.5f);
  const float risen = pile.stir();
  TEST_ASSERT_TRUE(risen > 0.2f && risen < 0.4f);
  run(0.5f);
  TEST_ASSERT_TRUE(pile.stir() > risen);  // more shaking, more stir
  run(2.0f);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, pile.stir());  // and no more than a full stir

  pile.setShake(0.0f);
  run(c.stirTime * 0.5f);
  TEST_ASSERT_FLOAT_WITHIN(0.02f, 0.5f, pile.stir());
  run(c.stirTime * 0.5f + 0.1f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, pile.stir());
}

static void test_a_shake_at_or_under_the_threshold_changes_nothing() {
  pile.begin(watchConfig(), 4);
  run(1.0f);
  const fx::Tumble::Square plain = pile.square(5);

  pile.begin(watchConfig(), 4);
  pile.setShake(fx::Tumble::kShakeThreshold);
  run(1.0f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, pile.stir());
  TEST_ASSERT_EQUAL_FLOAT(plain.x, pile.square(5).x);
  TEST_ASSERT_EQUAL_FLOAT(plain.y, pile.square(5).y);
  TEST_ASSERT_EQUAL_FLOAT(plain.angle, pile.square(5).angle);
}

static void test_a_shake_that_is_not_a_number_is_ignored() {
  pile.begin(watchConfig());
  pile.setShake(std::nanf(""));
  pile.setShake(INFINITY);
  run(0.5f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, pile.stir());

  pile.setShake(2.5f);
  pile.setShake(std::nanf(""));  // the shake before it holds
  run(0.5f);
  TEST_ASSERT_TRUE(pile.stir() > 0.3f);
}

static void test_stirred_squares_never_leave_the_screen() {
  for (uint32_t seed = 1; seed <= seedCount(); ++seed) {
    beginSeed(seed);
    float worst = -1000.0f;
    for (int frame = 0; frame < 60 * 3; ++frame) {
      pile.setPull(frame % 12 < 6 ? 2.5f : -2.5f, frame % 16 < 8 ? 2.5f : -1.5f);
      pile.setShake(4.0f);
      pile.step(kDt);
      const float out = furthestOut();
      if (out > worst) worst = out;
    }
    TEST_ASSERT_TRUE_MESSAGE(worst < 8.0f, seedName);
    pile.setPull(0.0f, 1.0f);
    pile.setShake(0.0f);
    // The stir gone, and time for any slump once the squares have their
    // weight back.
    run(watchConfig().stirTime + 3.0f);
    TEST_ASSERT_TRUE_MESSAGE(furthestOut() < 2.0f, seedName);
    TEST_ASSERT_TRUE_MESSAGE(deepestOverlap() < 2.0f, seedName);
  }
}

static void test_a_slow_screen_stirs_the_same() {
  float stir[2];
  const float dts[2] = {1.0f / 60.0f, 1.0f / 20.0f};
  for (int i = 0; i < 2; ++i) {
    pile.begin(watchConfig());
    pile.setShake(2.0f);
    for (float t = 0.0f; t < 1.0f - 0.001f; t += dts[i]) pile.step(dts[i]);
    pile.setShake(0.0f);
    for (float t = 0.0f; t < 2.0f - 0.001f; t += dts[i]) pile.step(dts[i]);
    stir[i] = pile.stir();
  }
  TEST_ASSERT_FLOAT_WITHIN(0.02f, stir[0], stir[1]);
}

static void test_the_same_seed_gives_the_same_stir() {
  pile.begin(watchConfig(), 7);
  run(2.0f);
  shake(1.0f);
  run(1.0f);
  const fx::Tumble::Square first = pile.square(3);
  pile.begin(watchConfig(), 7);
  run(2.0f);
  shake(1.0f);
  run(1.0f);
  TEST_ASSERT_EQUAL_FLOAT(first.x, pile.square(3).x);
  TEST_ASSERT_EQUAL_FLOAT(first.y, pile.square(3).y);
  TEST_ASSERT_EQUAL_FLOAT(first.angle, pile.square(3).angle);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_squares_cover_about_a_third_of_the_screen);
  RUN_TEST(test_the_squares_start_as_a_tidy_block_in_the_middle);
  RUN_TEST(test_the_number_of_squares_follows_the_fill_and_has_a_limit);
  RUN_TEST(test_a_square_falls_freely_the_way_it_is_pulled);
  RUN_TEST(test_with_no_pull_nothing_moves);
  RUN_TEST(test_a_square_bounces_off_the_rim_but_not_as_high);
  RUN_TEST(test_landing_does_not_throw_squares_higher_than_they_fell_from);
  RUN_TEST(test_a_square_comes_to_rest_on_the_rim);
  RUN_TEST(test_the_pile_settles_where_it_is_pulled);
  RUN_TEST(test_the_pile_comes_to_rest);
  RUN_TEST(test_a_pile_at_rest_wakes_when_the_watch_is_turned_or_shaken);
  RUN_TEST(test_settled_squares_rest_on_each_other_not_in_each_other);
  RUN_TEST(test_the_squares_never_leave_the_screen);
  RUN_TEST(test_turning_the_watch_makes_the_squares_tumble);
  RUN_TEST(test_a_hard_pull_is_limited);
  RUN_TEST(test_a_pull_that_is_not_a_number_is_ignored);
  RUN_TEST(test_a_bad_step_is_harmless);
  RUN_TEST(test_long_steps_do_not_lose_the_squares);
  RUN_TEST(test_a_slow_screen_shows_the_same_fall);
  RUN_TEST(test_the_same_seed_gives_the_same_tumble);
  RUN_TEST(test_another_seed_gives_another_tumble);
  RUN_TEST(test_corners_are_the_corners);
  RUN_TEST(test_shaking_stirs_the_squares_up_like_a_snow_globe);
  RUN_TEST(test_stirred_squares_drift_back_down_and_settle);
  RUN_TEST(test_a_stirred_up_square_is_held_up_then_sinks_slowly);
  RUN_TEST(test_the_stirred_liquid_carries_the_squares_round);
  RUN_TEST(test_the_stir_rises_with_the_shake_and_dies_away_steadily);
  RUN_TEST(test_a_shake_at_or_under_the_threshold_changes_nothing);
  RUN_TEST(test_a_shake_that_is_not_a_number_is_ignored);
  RUN_TEST(test_stirred_squares_never_leave_the_screen);
  RUN_TEST(test_a_slow_screen_stirs_the_same);
  RUN_TEST(test_the_same_seed_gives_the_same_stir);
  return UNITY_END();
}
