#include <unity.h>

#include <cstring>

#include "fx/name.h"

namespace {

void typeAll(fx::NameEntry& entry, const char* text) {
  for (const char* p = text; *p != '\0'; ++p) entry.type(*p);
}

const fx::Key& keyOf(fx::KeyKind kind, char ch = '\0') {
  for (int i = 0; i < fx::keyCount(); ++i) {
    const fx::Key& k = fx::key(i);
    if (k.kind == kind && (kind != fx::KeyKind::Char || k.ch == ch)) return k;
  }
  TEST_FAIL_MESSAGE("no such key");
  return fx::key(0);
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_it_starts_empty_with_shift_on() {
  fx::NameEntry entry;
  TEST_ASSERT_EQUAL_STRING("", entry.text());
  TEST_ASSERT_EQUAL_INT(0, entry.length());
  TEST_ASSERT_TRUE(entry.shift());
}

static void test_the_first_letter_is_a_capital_and_the_rest_are_small() {
  fx::NameEntry entry;
  typeAll(entry, "justin");
  TEST_ASSERT_EQUAL_STRING("Justin", entry.text());
  TEST_ASSERT_FALSE(entry.shift());
}

static void test_each_word_starts_with_a_capital() {
  fx::NameEntry entry;
  typeAll(entry, "mary-jo o'b");
  TEST_ASSERT_EQUAL_STRING("Mary-Jo O'B", entry.text());
}

static void test_shift_turns_the_next_letter_over_only() {
  fx::NameEntry entry;
  entry.toggleShift();  // off, at the start
  typeAll(entry, "m");
  entry.toggleShift();  // on, in the middle of a word
  typeAll(entry, "cd");
  TEST_ASSERT_EQUAL_STRING("mCd", entry.text());
}

static void test_backspace_removes_the_last_character() {
  fx::NameEntry entry;
  typeAll(entry, "ab");
  TEST_ASSERT_TRUE(entry.backspace());
  TEST_ASSERT_EQUAL_STRING("A", entry.text());
  TEST_ASSERT_FALSE(entry.shift());
  TEST_ASSERT_TRUE(entry.backspace());
  TEST_ASSERT_EQUAL_STRING("", entry.text());
  TEST_ASSERT_TRUE(entry.shift());  // back at the start of a word
  TEST_ASSERT_FALSE(entry.backspace());
}

static void test_typing_stops_when_it_is_full() {
  fx::NameEntry entry;
  typeAll(entry, "abcdefghijklmnop");
  TEST_ASSERT_EQUAL_INT(fx::kMaxNameLength, entry.length());
  TEST_ASSERT_EQUAL_STRING("Abcdefghijkl", entry.text());
  TEST_ASSERT_TRUE(entry.full());
  TEST_ASSERT_FALSE(entry.type('z'));

  entry.backspace();
  TEST_ASSERT_TRUE(entry.type('z'));
  TEST_ASSERT_EQUAL_STRING("Abcdefghijkz", entry.text());
}

static void test_a_space_cannot_come_first() {
  fx::NameEntry entry;
  TEST_ASSERT_FALSE(entry.type(' '));
  TEST_ASSERT_EQUAL_INT(0, entry.length());
  typeAll(entry, "a b");
  TEST_ASSERT_EQUAL_STRING("A B", entry.text());
}

static void test_clear_empties_it() {
  fx::NameEntry entry;
  typeAll(entry, "abc");
  entry.clear();
  TEST_ASSERT_EQUAL_STRING("", entry.text());
  TEST_ASSERT_TRUE(entry.shift());
}

static void test_pressing_keys_types() {
  fx::NameEntry entry;
  TEST_ASSERT_TRUE(entry.press(keyOf(fx::KeyKind::Char, 'a')));
  TEST_ASSERT_TRUE(entry.press(keyOf(fx::KeyKind::Char, 'l')));
  TEST_ASSERT_TRUE(entry.press(keyOf(fx::KeyKind::Char, ' ')));
  TEST_ASSERT_TRUE(entry.press(keyOf(fx::KeyKind::Shift)));  // a small letter next
  TEST_ASSERT_TRUE(entry.press(keyOf(fx::KeyKind::Char, 'x')));
  TEST_ASSERT_TRUE(entry.press(keyOf(fx::KeyKind::Char, 'y')));
  TEST_ASSERT_TRUE(entry.press(keyOf(fx::KeyKind::Backspace)));
  TEST_ASSERT_EQUAL_STRING("Al x", entry.text());
}

static void test_a_key_that_does_nothing_says_so() {
  fx::NameEntry entry;
  TEST_ASSERT_FALSE(entry.press(keyOf(fx::KeyKind::Backspace)));
  TEST_ASSERT_FALSE(entry.press(keyOf(fx::KeyKind::Char, ' ')));
}

static void test_clean_name_keeps_a_good_name() {
  char out[fx::kMaxNameLength + 1];
  TEST_ASSERT_TRUE(fx::cleanName("Mary-Jo O'B", out));
  TEST_ASSERT_EQUAL_STRING("Mary-Jo O'B", out);
}

static void test_clean_name_trims_spaces_at_the_ends() {
  char out[fx::kMaxNameLength + 1];
  TEST_ASSERT_TRUE(fx::cleanName("  Al B  ", out));
  TEST_ASSERT_EQUAL_STRING("Al B", out);
}

static void test_clean_name_cuts_a_long_name() {
  char out[fx::kMaxNameLength + 1];
  TEST_ASSERT_TRUE(fx::cleanName("Bartholomew the Third", out));
  TEST_ASSERT_EQUAL_STRING("Bartholomew", out);  // the space it was cut at goes too
  TEST_ASSERT_TRUE(std::strlen(out) <= static_cast<size_t>(fx::kMaxNameLength));
}

static void test_clean_name_drops_what_cannot_be_shown() {
  char out[fx::kMaxNameLength + 1];
  TEST_ASSERT_TRUE(fx::cleanName("Z\no\xC3\xAB\t!", out));
  TEST_ASSERT_EQUAL_STRING("Zo!", out);
}

static void test_clean_name_refuses_an_empty_name() {
  char out[fx::kMaxNameLength + 1] = "junk";
  TEST_ASSERT_FALSE(fx::cleanName("", out));
  TEST_ASSERT_EQUAL_STRING("", out);
  TEST_ASSERT_FALSE(fx::cleanName("    ", out));
  TEST_ASSERT_FALSE(fx::cleanName("\n", out));
  TEST_ASSERT_FALSE(fx::cleanName(nullptr, out));
  TEST_ASSERT_EQUAL_STRING("", out);
}

static void test_the_default_name_is_a_good_name() {
  char out[fx::kMaxNameLength + 1];
  TEST_ASSERT_TRUE(fx::cleanName(fx::kDefaultName, out));
  TEST_ASSERT_EQUAL_STRING(fx::kDefaultName, out);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_it_starts_empty_with_shift_on);
  RUN_TEST(test_the_first_letter_is_a_capital_and_the_rest_are_small);
  RUN_TEST(test_each_word_starts_with_a_capital);
  RUN_TEST(test_shift_turns_the_next_letter_over_only);
  RUN_TEST(test_backspace_removes_the_last_character);
  RUN_TEST(test_typing_stops_when_it_is_full);
  RUN_TEST(test_a_space_cannot_come_first);
  RUN_TEST(test_clear_empties_it);
  RUN_TEST(test_pressing_keys_types);
  RUN_TEST(test_a_key_that_does_nothing_says_so);
  RUN_TEST(test_clean_name_keeps_a_good_name);
  RUN_TEST(test_clean_name_trims_spaces_at_the_ends);
  RUN_TEST(test_clean_name_cuts_a_long_name);
  RUN_TEST(test_clean_name_drops_what_cannot_be_shown);
  RUN_TEST(test_clean_name_refuses_an_empty_name);
  RUN_TEST(test_the_default_name_is_a_good_name);
  return UNITY_END();
}
