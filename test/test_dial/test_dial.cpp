#include <unity.h>

#include <cmath>

#include "fx/dial.h"

namespace {

constexpr float kDegToRad = 0.01745329252f;

// The ring starts at 135 degrees (lower left), runs 270 degrees clockwise over
// the top and ends at 45 degrees (lower right). The gap is at the bottom.
fx::DialConfig dialConfig() {
  fx::DialConfig c;
  c.startAngle = 135.0f;
  c.sweep = 270.0f;
  c.ringInner = 0.55f;
  c.buttonRadius = 0.32f;
  return c;
}

// A dial with no finger on it, ready for a touch.
fx::Dial freshDial(float level) {
  fx::Dial dial(dialConfig());
  dial.reset(level);
  dial.update(false, 0.0f, 0.0f);
  return dial;
}

// A finger at `angle` degrees clockwise from 3 o'clock, `distance` radii out.
bool touchAt(fx::Dial& dial, float angle, float distance = 0.85f) {
  return dial.update(true, std::cos(angle * kDegToRad) * distance,
                     std::sin(angle * kDegToRad) * distance);
}

bool lift(fx::Dial& dial) { return dial.update(false, 0.0f, 0.0f); }

}  // namespace

void setUp() {}
void tearDown() {}

static void test_touching_the_ring_sets_the_level_there() {
  fx::Dial dial = freshDial(0.5f);
  touchAt(dial, 135.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, dial.level());
  lift(dial);

  touchAt(dial, 270.0f);  // straight up: half way round
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.5f, dial.level());
  lift(dial);

  touchAt(dial, 45.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 1.0f, dial.level());
  lift(dial);

  touchAt(dial, 0.0f);  // 3 o'clock: 225 of the 270 degrees
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 225.0f / 270.0f, dial.level());
}

static void test_dragging_follows_the_finger() {
  fx::Dial dial = freshDial(0.0f);
  for (float angle = 135.0f; angle <= 270.0f; angle += 5.0f) touchAt(dial, angle);
  TEST_ASSERT_TRUE(dial.turning());
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.5f, dial.level());

  // The level stays where the finger left it.
  lift(dial);
  TEST_ASSERT_FALSE(dial.turning());
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.5f, dial.level());
}

static void test_a_touch_in_the_gap_goes_to_the_nearer_end() {
  fx::Dial dial = freshDial(0.5f);
  touchAt(dial, 70.0f);  // just past the bright end
  TEST_ASSERT_EQUAL_FLOAT(1.0f, dial.level());
  lift(dial);

  touchAt(dial, 110.0f);  // just before the dim end
  TEST_ASSERT_EQUAL_FLOAT(0.0f, dial.level());
}

static void test_dragging_across_the_gap_stops_at_the_end() {
  // Off the bright end, through the gap and on up the dim side.
  fx::Dial dial = freshDial(0.5f);
  for (float angle = 0.0f; angle <= 200.0f; angle += 5.0f) {
    touchAt(dial, angle);
  }
  TEST_ASSERT_EQUAL_FLOAT(1.0f, dial.level());

  // And the other way, off the dim end.
  lift(dial);
  touchAt(dial, 180.0f);
  for (float angle = 180.0f; angle >= 0.0f; angle -= 5.0f) {
    touchAt(dial, angle);
  }
  TEST_ASSERT_EQUAL_FLOAT(0.0f, dial.level());
}

static void test_coming_back_out_of_the_gap_carries_on() {
  fx::Dial dial = freshDial(0.5f);
  for (float angle = 0.0f; angle <= 80.0f; angle += 5.0f) touchAt(dial, angle);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, dial.level());
  for (float angle = 80.0f; angle >= 0.0f; angle -= 5.0f) touchAt(dial, angle);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 225.0f / 270.0f, dial.level());
}

static void test_a_ring_touch_keeps_turning_when_it_drifts_inwards() {
  fx::Dial dial = freshDial(0.0f);
  touchAt(dial, 180.0f, 0.85f);
  touchAt(dial, 200.0f, 0.45f);  // inside the ring now
  touchAt(dial, 270.0f, 0.25f);  // over the button, but it is not a button touch
  TEST_ASSERT_TRUE(dial.turning());
  TEST_ASSERT_FALSE(dial.buttonDown());
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.5f, dial.level());
  TEST_ASSERT_FALSE(lift(dial));
}

static void test_the_very_centre_does_not_swing_the_level() {
  fx::Dial dial = freshDial(0.0f);
  touchAt(dial, 180.0f, 0.85f);
  const float before = dial.level();
  touchAt(dial, 0.0f, 0.02f);
  TEST_ASSERT_EQUAL_FLOAT(before, dial.level());
}

static void test_tapping_the_button_reports_it_on_lifting() {
  fx::Dial dial = freshDial(0.4f);
  TEST_ASSERT_FALSE(touchAt(dial, 0.0f, 0.1f));
  TEST_ASSERT_TRUE(dial.buttonDown());
  TEST_ASSERT_FALSE(touchAt(dial, 90.0f, 0.2f));
  TEST_ASSERT_TRUE(lift(dial));

  // Once only, and the level is untouched.
  TEST_ASSERT_FALSE(lift(dial));
  TEST_ASSERT_EQUAL_FLOAT(0.4f, dial.level());
}

static void test_sliding_off_the_button_cancels_the_tap() {
  fx::Dial dial = freshDial(0.4f);
  touchAt(dial, 0.0f, 0.1f);
  touchAt(dial, 0.0f, 0.9f);  // out over the ring
  TEST_ASSERT_FALSE(dial.buttonDown());
  TEST_ASSERT_FALSE(dial.turning());
  TEST_ASSERT_FALSE(lift(dial));
  TEST_ASSERT_EQUAL_FLOAT(0.4f, dial.level());
}

static void test_a_touch_between_ring_and_button_does_nothing() {
  fx::Dial dial = freshDial(0.4f);
  touchAt(dial, 270.0f, 0.45f);
  touchAt(dial, 270.0f, 0.9f);
  touchAt(dial, 270.0f, 0.1f);
  TEST_ASSERT_FALSE(dial.turning());
  TEST_ASSERT_FALSE(dial.buttonDown());
  TEST_ASSERT_FALSE(lift(dial));
  TEST_ASSERT_EQUAL_FLOAT(0.4f, dial.level());
}

static void test_a_finger_already_down_at_reset_is_ignored() {
  fx::Dial dial(dialConfig());
  dial.reset(0.4f);
  touchAt(dial, 270.0f);        // was already there: not a ring touch
  touchAt(dial, 0.0f, 0.1f);    // nor a button press
  TEST_ASSERT_FALSE(lift(dial));
  TEST_ASSERT_EQUAL_FLOAT(0.4f, dial.level());

  // The next touch counts.
  touchAt(dial, 270.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.5f, dial.level());
}

static void test_set_level_is_clamped() {
  fx::Dial dial = freshDial(0.5f);
  dial.setLevel(1.7f);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, dial.level());
  dial.setLevel(-0.3f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, dial.level());
  dial.setLevel(NAN);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, dial.level());
}

static void test_angle_at_gives_the_ends_of_the_ring() {
  fx::Dial dial = freshDial(0.5f);
  TEST_ASSERT_EQUAL_FLOAT(135.0f, dial.angleAt(0.0f));
  TEST_ASSERT_EQUAL_FLOAT(405.0f, dial.angleAt(1.0f));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_touching_the_ring_sets_the_level_there);
  RUN_TEST(test_dragging_follows_the_finger);
  RUN_TEST(test_a_touch_in_the_gap_goes_to_the_nearer_end);
  RUN_TEST(test_dragging_across_the_gap_stops_at_the_end);
  RUN_TEST(test_coming_back_out_of_the_gap_carries_on);
  RUN_TEST(test_a_ring_touch_keeps_turning_when_it_drifts_inwards);
  RUN_TEST(test_the_very_centre_does_not_swing_the_level);
  RUN_TEST(test_tapping_the_button_reports_it_on_lifting);
  RUN_TEST(test_sliding_off_the_button_cancels_the_tap);
  RUN_TEST(test_a_touch_between_ring_and_button_does_nothing);
  RUN_TEST(test_a_finger_already_down_at_reset_is_ignored);
  RUN_TEST(test_set_level_is_clamped);
  RUN_TEST(test_angle_at_gives_the_ends_of_the_ring);
  return UNITY_END();
}
