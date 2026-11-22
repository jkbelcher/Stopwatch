#pragma once

#include "patterns/Pattern.h"
#include "fx/turntable.h"
#include "fx/vec3.h"

// A mirror ball turning under club lights, throwing spots of light around the
// room. It plays like a DJ's turntable: rest a finger on the screen to drag it
// to a stop, flick right (the way its front turns) to spin it faster for a
// while, or flick left for a backspin. Shows flat-shaded 3D drawn with
// triangles, and light added onto what is already in the canvas.
class DiscoBallPattern : public Pattern {
 public:
  DiscoBallPattern();

  const char* name() const override { return "Disco Ball"; }
  bool usesTouch() const override { return true; }
  void begin(int width, int height) override;
  void render(M5Canvas& canvas, const FrameInfo& frame) override;

 private:
  static constexpr int kRows = 24;  // rows of tiles from pole to pole
  // Rows hold fewer tiles toward the poles; this comfortably bounds the total.
  static constexpr int kMaxTiles = kRows * kRows * 4 / 3 + 4 * kRows;
  static constexpr int kMaxGlints = 4;

  // A band of tiles around the ball. Angles are kept as sines and cosines.
  struct Row {
    int first;  // index of its first tile
    int count;  // tiles around the ball
    float sinBottom, cosBottom;  // latitude of the tiles' lower edges,
    float sinTop, cosTop;        // upper edges
    float sinMid, cosMid;        // and centres
    float sinHalf, cosHalf;      // half a tile's width, in longitude
  };

  // One mirror, in the ball's own frame: y runs up the hanging axis.
  struct Tile {
    fx::Vec3 normal;       // which way it faces, a little off true
    float sinLon, cosLon;  // longitude of its centre
    float shade;           // how bright this mirror is, around 1
  };

  // A tile flashing a light at the viewer this frame; it gets a star.
  struct Glint {
    float x, y;
    float strength;  // 0 to 1
    fx::Vec3 colour;
  };

  void drawSpots(M5Canvas& canvas, const fx::Mat3& view) const;
  void drawChain(M5Canvas& canvas) const;
  void drawBall(M5Canvas& canvas, const fx::Mat3& view);
  void addGlint(const Glint& glint);
  void drawGlints(M5Canvas& canvas) const;

  fx::Turntable spin_;
  Row rows_[kRows];
  Tile tiles_[kMaxTiles];
  int tileCount_ = 0;
  Glint glints_[kMaxGlints];
  int glintCount_ = 0;
  float cx_ = 0.0f;
  float cy_ = 0.0f;
  float radius_ = 1.0f;        // the ball, in pixels
  float screenRadius_ = 1.0f;  // the visible round panel, in pixels
};
