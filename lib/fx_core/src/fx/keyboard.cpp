#include "fx/keyboard.h"

#include <cmath>

namespace fx {

namespace {

// A letter key, in radii. On the watch's 466 pixel screen that is 42 by 56
// pixels, about 4 by 5 mm.
constexpr float kKeyWidth = 0.18f;
constexpr float kKeyHeight = 0.24f;
constexpr float kWideKey = kKeyWidth * 1.5f;   // Shift, Backspace, hyphen, apostrophe
constexpr float kSpaceKey = kKeyWidth * 5.0f;

// The middle of each row. The ten keys of the top row are the widest thing on
// the keyboard, so the rows sit round the middle of the screen where it is
// widest.
constexpr float kRowY[4] = {-0.22f, 0.02f, 0.26f, 0.50f};

// How far outside a key a touch still counts as that key.
constexpr float kSlack = 0.05f;

constexpr int kKeyCount = 26 + 2 + 3;

struct Layout {
  Key keys[kKeyCount];
  int count = 0;

  void add(KeyKind kind, char ch, float x, int row, float w) {
    keys[count++] = Key{kind, ch, x, kRowY[row], w, kKeyHeight};
  }

  // A row of letter keys, centred on `centre`.
  void addLetters(const char* letters, int row, float centre = 0.0f) {
    int n = 0;
    while (letters[n] != '\0') ++n;
    for (int i = 0; i < n; ++i) {
      add(KeyKind::Char, letters[i], centre + (i - (n - 1) * 0.5f) * kKeyWidth, row, kKeyWidth);
    }
  }

  Layout() {
    addLetters("qwertyuiop", 0);
    addLetters("asdfghjkl", 1);

    // Shift, seven letters and Backspace are as wide together as the top row.
    const float edge = 3.5f * kKeyWidth + kWideKey * 0.5f;
    add(KeyKind::Shift, '\0', -edge, 2, kWideKey);
    addLetters("zxcvbnm", 2);
    add(KeyKind::Backspace, '\0', edge, 2, kWideKey);

    const float beside = (kSpaceKey + kWideKey) * 0.5f;
    add(KeyKind::Char, '-', -beside, 3, kWideKey);
    add(KeyKind::Char, ' ', 0.0f, 3, kSpaceKey);
    add(KeyKind::Char, '\'', beside, 3, kWideKey);
  }
};

const Layout& layout() {
  static const Layout instance;
  return instance;
}

// How far a point is from a key: 0 anywhere on it.
float distanceTo(const Key& k, float x, float y) {
  const float dx = std::fabs(x - k.x) - k.w * 0.5f;
  const float dy = std::fabs(y - k.y) - k.h * 0.5f;
  const float ox = dx > 0.0f ? dx : 0.0f;
  const float oy = dy > 0.0f ? dy : 0.0f;
  return std::sqrt(ox * ox + oy * oy);
}

}  // namespace

int keyCount() { return layout().count; }

const Key& key(int index) {
  const Layout& l = layout();
  if (index < 0) index = 0;
  if (index >= l.count) index = l.count - 1;
  return l.keys[index];
}

int keyAt(float x, float y) {
  const Layout& l = layout();
  int best = -1;
  float bestDistance = kSlack;
  for (int i = 0; i < l.count; ++i) {
    const float d = distanceTo(l.keys[i], x, y);
    if (d <= 0.0f) return i;  // on the key itself: keys never overlap
    if (d < bestDistance) {
      bestDistance = d;
      best = i;
    }
  }
  return best;
}

}  // namespace fx
