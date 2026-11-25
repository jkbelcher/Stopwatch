#include <unity.h>

#include <cmath>

#include "fx/keyboard.h"

namespace {

// The index of the key that types `ch`, or of the first key of `kind`.
int find(fx::KeyKind kind, char ch = '\0') {
  for (int i = 0; i < fx::keyCount(); ++i) {
    const fx::Key& k = fx::key(i);
    if (k.kind == kind && (kind != fx::KeyKind::Char || k.ch == ch)) return i;
  }
  return -1;
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_it_has_every_letter_once() {
  for (char c = 'a'; c <= 'z'; ++c) {
    int count = 0;
    for (int i = 0; i < fx::keyCount(); ++i) {
      const fx::Key& k = fx::key(i);
      if (k.kind == fx::KeyKind::Char && k.ch == c) ++count;
    }
    TEST_ASSERT_EQUAL_INT(1, count);
  }
}

static void test_it_has_the_other_keys() {
  TEST_ASSERT_TRUE(find(fx::KeyKind::Shift) >= 0);
  TEST_ASSERT_TRUE(find(fx::KeyKind::Backspace) >= 0);
  TEST_ASSERT_TRUE(find(fx::KeyKind::Char, ' ') >= 0);
  TEST_ASSERT_TRUE(find(fx::KeyKind::Char, '-') >= 0);
  TEST_ASSERT_TRUE(find(fx::KeyKind::Char, '\'') >= 0);
}

// The corners of every key have to be inside the round screen.
static void test_every_key_is_on_the_round_screen() {
  for (int i = 0; i < fx::keyCount(); ++i) {
    const fx::Key& k = fx::key(i);
    const float x = std::fabs(k.x) + k.w * 0.5f;
    const float y = std::fabs(k.y) + k.h * 0.5f;
    TEST_ASSERT_TRUE(std::sqrt(x * x + y * y) < 1.0f);
  }
}

// The text being typed is shown above the keyboard.
static void test_the_top_of_the_screen_is_left_free() {
  for (int i = 0; i < fx::keyCount(); ++i) {
    const fx::Key& k = fx::key(i);
    TEST_ASSERT_TRUE(k.y - k.h * 0.5f > -0.4f);
  }
  TEST_ASSERT_EQUAL_INT(-1, fx::keyAt(0.0f, -0.6f));
}

static void test_no_two_keys_overlap() {
  for (int i = 0; i < fx::keyCount(); ++i) {
    for (int j = i + 1; j < fx::keyCount(); ++j) {
      const fx::Key& a = fx::key(i);
      const fx::Key& b = fx::key(j);
      const bool apartX = std::fabs(a.x - b.x) >= (a.w + b.w) * 0.5f - 0.0001f;
      const bool apartY = std::fabs(a.y - b.y) >= (a.h + b.h) * 0.5f - 0.0001f;
      TEST_ASSERT_TRUE(apartX || apartY);
    }
  }
}

static void test_the_middle_of_a_key_is_that_key() {
  for (int i = 0; i < fx::keyCount(); ++i) {
    const fx::Key& k = fx::key(i);
    TEST_ASSERT_EQUAL_INT(i, fx::keyAt(k.x, k.y));
  }
}

static void test_anywhere_on_a_key_is_that_key() {
  for (int i = 0; i < fx::keyCount(); ++i) {
    const fx::Key& k = fx::key(i);
    const float dx = k.w * 0.45f;
    const float dy = k.h * 0.45f;
    TEST_ASSERT_EQUAL_INT(i, fx::keyAt(k.x - dx, k.y - dy));
    TEST_ASSERT_EQUAL_INT(i, fx::keyAt(k.x + dx, k.y - dy));
    TEST_ASSERT_EQUAL_INT(i, fx::keyAt(k.x - dx, k.y + dy));
    TEST_ASSERT_EQUAL_INT(i, fx::keyAt(k.x + dx, k.y + dy));
  }
}

static void test_the_letters_are_where_a_typewriter_has_them() {
  const fx::Key& q = fx::key(find(fx::KeyKind::Char, 'q'));
  const fx::Key& w = fx::key(find(fx::KeyKind::Char, 'w'));
  const fx::Key& a = fx::key(find(fx::KeyKind::Char, 'a'));
  const fx::Key& z = fx::key(find(fx::KeyKind::Char, 'z'));
  const fx::Key& space = fx::key(find(fx::KeyKind::Char, ' '));
  TEST_ASSERT_TRUE(q.x < w.x);
  TEST_ASSERT_EQUAL_FLOAT(q.y, w.y);
  TEST_ASSERT_TRUE(q.y < a.y);
  TEST_ASSERT_TRUE(a.y < z.y);
  TEST_ASSERT_TRUE(z.y < space.y);
  TEST_ASSERT_TRUE(space.w > q.w * 3.0f);
}

static void test_a_touch_just_past_the_end_of_a_row_still_counts() {
  const int p = find(fx::KeyKind::Char, 'p');
  const fx::Key& k = fx::key(p);
  TEST_ASSERT_EQUAL_INT(p, fx::keyAt(k.x + k.w * 0.5f + 0.02f, k.y));
  TEST_ASSERT_EQUAL_INT(-1, fx::keyAt(k.x + k.w * 0.5f + 0.2f, k.y));
}

static void test_a_touch_just_below_the_space_bar_still_counts() {
  const int space = find(fx::KeyKind::Char, ' ');
  const fx::Key& k = fx::key(space);
  TEST_ASSERT_EQUAL_INT(space, fx::keyAt(k.x, k.y + k.h * 0.5f + 0.03f));
  TEST_ASSERT_EQUAL_INT(-1, fx::keyAt(k.x, k.y + k.h * 0.5f + 0.2f));
}

static void test_an_index_out_of_range_is_harmless() {
  TEST_ASSERT_EQUAL_PTR(&fx::key(0), &fx::key(-5));
  TEST_ASSERT_EQUAL_PTR(&fx::key(fx::keyCount() - 1), &fx::key(1000));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_it_has_every_letter_once);
  RUN_TEST(test_it_has_the_other_keys);
  RUN_TEST(test_every_key_is_on_the_round_screen);
  RUN_TEST(test_the_top_of_the_screen_is_left_free);
  RUN_TEST(test_no_two_keys_overlap);
  RUN_TEST(test_the_middle_of_a_key_is_that_key);
  RUN_TEST(test_anywhere_on_a_key_is_that_key);
  RUN_TEST(test_the_letters_are_where_a_typewriter_has_them);
  RUN_TEST(test_a_touch_just_past_the_end_of_a_row_still_counts);
  RUN_TEST(test_a_touch_just_below_the_space_bar_still_counts);
  RUN_TEST(test_an_index_out_of_range_is_harmless);
  return UNITY_END();
}
