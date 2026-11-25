#include "fx/name.h"

namespace fx {

namespace {

bool isSmall(char c) { return c >= 'a' && c <= 'z'; }
bool isCapital(char c) { return c >= 'A' && c <= 'Z'; }
bool isLetter(char c) { return isSmall(c) || isCapital(c); }
bool isPrintable(char c) { return c >= 0x20 && c <= 0x7E; }

}  // namespace

bool cleanName(const char* text, char* out) {
  int length = 0;
  if (text != nullptr) {
    for (const char* p = text; *p != '\0' && length < kMaxNameLength; ++p) {
      if (!isPrintable(*p)) continue;
      if (*p == ' ' && length == 0) continue;
      out[length++] = *p;
    }
  }
  while (length > 0 && out[length - 1] == ' ') --length;
  out[length] = '\0';
  return length > 0;
}

void NameEntry::clear() {
  length_ = 0;
  text_[0] = '\0';
  shift_ = true;
}

// True where a word begins: at the start, and after anything but a letter.
bool NameEntry::startsWord() const { return length_ == 0 || !isLetter(text_[length_ - 1]); }

bool NameEntry::press(const Key& key) {
  switch (key.kind) {
    case KeyKind::Char:
      return type(key.ch);
    case KeyKind::Shift:
      toggleShift();
      return true;
    case KeyKind::Backspace:
      return backspace();
  }
  return false;
}

bool NameEntry::type(char c) {
  if (full() || !isPrintable(c)) return false;
  if (c == ' ' && length_ == 0) return false;

  if (isLetter(c)) {
    const char small = isCapital(c) ? static_cast<char>(c - 'A' + 'a') : c;
    c = shift_ ? static_cast<char>(small - 'a' + 'A') : small;
  }
  text_[length_++] = c;
  text_[length_] = '\0';
  shift_ = startsWord();
  return true;
}

bool NameEntry::backspace() {
  if (length_ == 0) return false;
  text_[--length_] = '\0';
  shift_ = startsWord();
  return true;
}

}  // namespace fx
