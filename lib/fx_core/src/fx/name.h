// The name that the Name patterns show, and a new one as it is being typed.
// No hardware or graphics dependencies, so it unit-tests on the host.
#pragma once

#include "fx/keyboard.h"

namespace fx {

// The most characters a name can have. Twelve still fit across the round
// screen at a size that can be read.
constexpr int kMaxNameLength = 12;

// What a watch shows until a name has been typed in.
constexpr char kDefaultName[] = "Name";

// Copies `text` into `out` as a name: without spaces at either end, without
// anything that is not a printable ASCII character, and cut to
// kMaxNameLength. `out` needs room for kMaxNameLength + 1 characters. Returns
// false, leaving `out` empty, if nothing is left.
bool cleanName(const char* text, char* out);

// The text of a new name as it is typed on the keyboard (fx/keyboard.h).
//  - It starts empty.
//  - Letters come out as capitals while shift is on. Shift puts itself on at
//    the start of each word, so "mary-jane o'neil" typed without touching
//    Shift reads "Mary-Jane O'Neil", and off after each letter. The Shift key
//    turns it over for the next letter only.
//  - Typing stops at kMaxNameLength characters, and a space cannot come first.
class NameEntry {
 public:
  NameEntry() { clear(); }

  // Empties the text.
  void clear();

  // Does what pressing `key` does. Returns true if it changed the text or
  // shift.
  bool press(const Key& key);

  // Adds a character; a letter comes out in the case shift gives. Returns
  // false if it was not added.
  bool type(char c);

  // Removes the last character. Returns false if there was none.
  bool backspace();

  void toggleShift() { shift_ = !shift_; }

  // Whether the next letter will be a capital.
  bool shift() const { return shift_; }

  const char* text() const { return text_; }
  int length() const { return length_; }
  bool full() const { return length_ >= kMaxNameLength; }

 private:
  bool startsWord() const;

  char text_[kMaxNameLength + 1];
  int length_ = 0;
  bool shift_ = true;
};

}  // namespace fx
