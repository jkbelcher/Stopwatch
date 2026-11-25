// An on-screen keyboard laid out for a round screen: where each key is, and
// which key a finger is on. No hardware or graphics dependencies, so it
// unit-tests on the host.
#pragma once

namespace fx {

enum class KeyKind : unsigned char {
  Char,       // types `ch`
  Shift,      // capital or small for the next letter
  Backspace,  // removes the last character
};

// One key. Positions are measured from the centre of the screen in radii,
// with y downwards, so the layout fits any size of round screen.
struct Key {
  KeyKind kind;
  char ch;   // for Char: a small letter, or the space, hyphen or apostrophe
  float x;   // centre
  float y;
  float w;   // full width and height
  float h;
};

// Three rows of letters as on a typewriter, with Shift and Backspace at the
// ends of the third, then a row with hyphen, space and apostrophe. Every key
// lies wholly inside the screen's circle, below a strip left free at the top
// for the text being typed.
int keyCount();
const Key& key(int index);

// The key at a point, as an index for key(), or -1 if the point is not on the
// keyboard. A touch just outside a key still counts as that key, since a
// fingertip is wider than the keys are.
int keyAt(float x, float y);

}  // namespace fx
