#pragma once

#include <M5GFX.h>

#include "fx/name.h"
#include "fx/tap.h"
#include "patterns/Pattern.h"

// The screen for typing a new name: the text so far at the top, and a
// keyboard below it. It opens empty.
//
// It only keeps and draws what is being typed. The app opens and closes it,
// passes it touch, and saves the result or throws it away: on this screen
// button B saves and button A cancels.
class NameEditScreen {
 public:
  // Starts empty on a canvas of this size. A finger already on the screen is
  // ignored until it lifts.
  void open(int width, int height);

  // Takes this frame's touch. A key is typed as the finger lands on it.
  void update(float dt, const TouchInfo& touch);

  // Types `text` as if on the keys, for showing the screen with something on
  // it.
  void type(const char* text);

  // What has been typed so far. It may be empty.
  const char* text() const { return entry_.text(); }

  void render(M5Canvas& canvas) const;

 private:
  void drawKey(M5Canvas& canvas, const fx::Key& key, bool pressed) const;

  fx::NameEntry entry_;
  fx::TapDetector tap_;
  int pressed_ = -1;     // the key under the finger, or -1
  float blink_ = 0.0f;   // seconds into the cursor's blink
  float cx_ = 0.0f;
  float cy_ = 0.0f;
  float radius_ = 1.0f;
};
