#include "patterns/MarbleMazePattern.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "fx/color.h"

namespace {

using Phase = fx::MarbleMaze::Phase;
using Run = MarbleMazePattern::Run;

constexpr float kPi = 3.14159265f;
constexpr float kTwoPi = 6.28318530718f;

// The board: wooden walls on dark teal felt.
constexpr fx::Rgb kFloor{20, 60, 70};
constexpr fx::Rgb kFloorShadow{8, 30, 36};
constexpr fx::Rgb kHoleLit{46, 98, 106};  // the far side of a hole, lit from the top left
constexpr fx::Rgb kHoleDeep{2, 6, 8};
constexpr fx::Rgb kWood{198, 136, 74};
constexpr fx::Rgb kWoodLight{238, 186, 120};
constexpr fx::Rgb kWoodDark{136, 84, 42};
constexpr fx::Rgb kGold{244, 192, 64};
constexpr fx::Rgb kGoldDark{150, 100, 20};
constexpr fx::Rgb kSteelDark{92, 100, 112};
constexpr fx::Rgb kSteel{158, 166, 178};
constexpr fx::Rgb kSteelLight{212, 218, 228};
constexpr fx::Rgb kShine{255, 255, 255};
constexpr fx::Rgb kBlack{0, 0, 0};

// The frame round the board, which is never dimmed.
constexpr uint16_t kFrame = fx::rgb565(104, 60, 28);
constexpr uint16_t kFrameLight = fx::rgb565(150, 96, 50);
constexpr uint16_t kFrameDark = fx::rgb565(44, 24, 10);
constexpr uint16_t kSocket = fx::rgb565(54, 30, 12);
constexpr uint16_t kCream = fx::rgb565(250, 232, 190);
constexpr uint16_t kSoftCream = fx::rgb565(190, 176, 146);

// How bright the board is while play waits, or after the last marble.
constexpr float kDimmed = 0.35f;
// Seconds "LEVEL n" shows across the board as a level begins.
constexpr float kBannerTime = 1.6f;
// Seconds a new marble takes to drop onto the board.
constexpr float kDropInTime = 0.35f;

uint16_t shade(fx::Rgb c, float f) { return fx::rgb565(fx::mix(kBlack, c, f)); }

float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
float blend(float a, float b, float t) { return a + (b - a) * t; }
float easeOut(float t) {
  t = clamp01(t);
  return 1.0f - (1.0f - t) * (1.0f - t);
}
// Overshoots a little before settling, like something that springs into place.
float easeOutBack(float t) {
  t = clamp01(t) - 1.0f;
  return 1.0f + 2.70158f * t * t * t + 1.70158f * t * t;
}
// Comes to rest the way a dropped thing bounces.
float easeOutBounce(float t) {
  t = clamp01(t);
  if (t < 1.0f / 2.75f) return 7.5625f * t * t;
  if (t < 2.0f / 2.75f) {
    t -= 1.5f / 2.75f;
    return 7.5625f * t * t + 0.75f;
  }
  if (t < 2.5f / 2.75f) {
    t -= 2.25f / 2.75f;
    return 7.5625f * t * t + 0.9375f;
  }
  t -= 2.625f / 2.75f;
  return 7.5625f * t * t + 0.984375f;
}
// Up and back down: 0 at either end, 1 halfway.
float arc(float t) {
  t = clamp01(t);
  return 4.0f * t * (1.0f - t);
}

int iround(float v) { return static_cast<int>(std::lround(v)); }

// A ring a scanline at a time, which is far cheaper than fillArc's test of
// every pixel.
void fillRing(M5Canvas& canvas, int cx, int cy, int inner, int outer, uint16_t colour) {
  for (int dy = -outer; dy <= outer; ++dy) {
    const int xo = static_cast<int>(std::sqrt(static_cast<float>(outer * outer - dy * dy)));
    if (std::abs(dy) >= inner) {
      canvas.drawFastHLine(cx - xo, cy + dy, 2 * xo + 1, colour);
      continue;
    }
    const int xi = static_cast<int>(std::sqrt(static_cast<float>(inner * inner - dy * dy)));
    canvas.drawFastHLine(cx - xo, cy + dy, xo - xi + 1, colour);
    canvas.drawFastHLine(cx + xi, cy + dy, xo - xi + 1, colour);
  }
}

struct Steel {
  uint16_t dark;
  uint16_t mid;
  uint16_t light;
  uint16_t shine;

  explicit Steel(float f)
      : dark(shade(kSteelDark, f)), mid(shade(kSteel, f)), light(shade(kSteelLight, f)), shine(shade(kShine, f)) {}
};

// A steel ball lit from the top left, squashed to `rx` by `ry`.
void drawBall(M5Canvas& canvas, float x, float y, float rx, float ry, const Steel& s) {
  canvas.fillEllipse(iround(x), iround(y), iround(rx), iround(ry), s.dark);
  canvas.fillEllipse(iround(x - rx * 0.12f), iround(y - ry * 0.12f), iround(rx * 0.84f), iround(ry * 0.84f), s.mid);
  canvas.fillEllipse(iround(x - rx * 0.26f), iround(y - ry * 0.26f), iround(rx * 0.52f), iround(ry * 0.52f), s.light);
  const int shine = iround(rx * 0.2f) > 1 ? iround(rx * 0.2f) : 1;
  canvas.fillCircle(iround(x - rx * 0.38f), iround(y - ry * 0.4f), shine, s.shine);
}

// Text with a dark edge, so that it reads over anything.
void edgedText(M5Canvas& canvas, const char* text, int x, int y, uint16_t colour, uint16_t edge) {
  static const int8_t kAround[8][2] = {{-2, 0}, {2, 0}, {0, -2}, {0, 2}, {-1, -1}, {1, 1}, {-1, 1}, {1, -1}};
  canvas.setTextColor(edge);
  for (const auto& d : kAround) canvas.drawString(text, x + d[0], y + d[1]);
  canvas.setTextColor(colour);
  canvas.drawString(text, x, y);
}

// Finds the runs of tiles along each line that pass `test(along, across)`.
template <typename Test>
int collectRuns(Run* out, Test test) {
  int count = 0;
  for (int across = 0; across < fx::kMazeTiles; ++across) {
    int along = 0;
    while (along < fx::kMazeTiles) {
      if (!test(along, across)) {
        ++along;
        continue;
      }
      const int from = along;
      while (along < fx::kMazeTiles && test(along, across)) ++along;
      if (count < MarbleMazePattern::kMaxRuns) {
        out[count++] = {static_cast<uint8_t>(from), static_cast<uint8_t>(along - 1), static_cast<uint8_t>(across)};
      }
    }
  }
  return count;
}

}  // namespace

// The board's colours, dimmed by `f` while play waits.
struct MarbleMazePattern::Palette {
  float f;
  uint16_t floor;
  uint16_t floorShadow;
  uint16_t holeLit;
  uint16_t holeDeep;
  uint16_t wood;
  uint16_t woodLight;
  uint16_t woodDark;
  uint16_t gold;
  uint16_t goldDark;

  explicit Palette(float f)
      : f(f),
        floor(shade(kFloor, f)),
        floorShadow(shade(kFloorShadow, f)),
        holeLit(shade(kHoleLit, f)),
        holeDeep(shade(kHoleDeep, f)),
        wood(shade(kWood, f)),
        woodLight(shade(kWoodLight, f)),
        woodDark(shade(kWoodDark, f)),
        gold(shade(kGold, f)),
        goldDark(shade(kGoldDark, f)) {}
};

void MarbleMazePattern::begin(int width, int height) {
  cx_ = width / 2;
  cy_ = height / 2;
  outerRadius_ = cx_ < cy_ ? cx_ : cy_;
  unit_ = outerRadius_ / 233.0f;
  const int side = width < height ? width : height;
  tile_ = static_cast<int>(side * 0.86f / fx::kMazeTiles);
  if (tile_ < 4) tile_ = 4;
  boardRadius_ = iround(game_.config().rim * tile_);
  originX_ = cx_ - iround(fx::kMazeTiles * 0.5f * tile_);
  originY_ = cy_ - iround(fx::kMazeTiles * 0.5f * tile_);

  game_.newGame();
  tap_.reset();
  builtLevel_ = -1;
  confettiFlying_ = false;
  random_ = 0x9E3779B9u;
}

int MarbleMazePattern::px(float x) const { return originX_ + iround(x * tile_); }
int MarbleMazePattern::py(float y) const { return originY_ + iround(y * tile_); }

// Whether a tile is a wall that reaches inside the rim, and so is drawn.
bool MarbleMazePattern::shown(int col, int row) const {
  if (!game_.board().wall(col, row)) return false;
  const float middle = fx::kMazeTiles * 0.5f;
  const float nx = std::fmin(std::fmax(middle, static_cast<float>(col)), col + 1.0f) - middle;
  const float ny = std::fmin(std::fmax(middle, static_cast<float>(row)), row + 1.0f) - middle;
  const float rim = game_.config().rim;
  return nx * nx + ny * ny < rim * rim;
}

void MarbleMazePattern::buildRuns() {
  builtLevel_ = game_.level();
  bodyCount_ = collectRuns(body_, [this](int col, int row) { return shown(col, row); });
  topCount_ = collectRuns(top_, [this](int col, int row) { return shown(col, row) && !shown(col, row - 1); });
  bottomCount_ = collectRuns(bottom_, [this](int col, int row) { return shown(col, row) && !shown(col, row + 1); });
  leftCount_ = collectRuns(left_, [this](int row, int col) { return shown(col, row) && !shown(col - 1, row); });
  rightCount_ = collectRuns(right_, [this](int row, int col) { return shown(col, row) && !shown(col + 1, row); });
}

void MarbleMazePattern::render(M5Canvas& canvas, const FrameInfo& frame) {
  const bool tapped = tap_.update(frame.dt, frame.touch.down);
  game_.update(frame.dt, frame.gravity, tapped);
  if (game_.level() != builtLevel_) buildRuns();

  if (game_.phase() == Phase::Champion) {
    drawChampion(canvas, game_.phaseTime(), frame.dt);
    return;
  }
  confettiFlying_ = false;

  const bool over = game_.phase() == Phase::GameOver;
  const Palette p(game_.waiting() || over ? kDimmed : 1.0f);
  canvas.fillScreen(TFT_BLACK);
  drawBoard(canvas, p, frame.timeMs);
  drawPlayMarble(canvas, p);
  drawFrame(canvas);

  const bool playing = game_.phase() == Phase::Ready || game_.phase() == Phase::Rolling;
  if (over) {
    drawGameOver(canvas);
  } else if (game_.paused()) {
    drawPaused(canvas);
  } else if (game_.waiting()) {
    drawHoldFlat(canvas, frame.gravity);
  } else if (playing && game_.levelTime() < kBannerTime) {
    drawLevelBanner(canvas);
  }
}

// ------------------------------------------------------------------ board ---

void MarbleMazePattern::drawBoard(M5Canvas& canvas, const Palette& p, uint32_t timeMs) const {
  const fx::MazeBoard& board = game_.board();
  const fx::MazeConfig& config = game_.config();

  canvas.fillCircle(cx_, cy_, boardRadius_, p.floor);
  drawWalls(canvas, p);

  // Holes: the far side of each catches the light.
  const int hole = iround(config.holeRadius * tile_);
  const int lit = tile_ / 8 > 1 ? tile_ / 8 : 1;
  for (int i = 0; i < board.holeCount(); ++i) {
    const int x = px(board.hole(i).x);
    const int y = py(board.hole(i).y);
    canvas.fillCircle(x, y, hole, p.holeLit);
    canvas.fillCircle(x - lit / 2, y - lit, hole - lit, p.holeDeep);
  }

  // The goal: a gold-rimmed hole that pulses, and flares as the marble goes in.
  if (board.hasGoal()) {
    const int x = px(board.goal().x);
    const int y = py(board.goal().y);
    const int r = iround(config.goalRadius * tile_);
    const float pulse = 0.5f + 0.5f * std::sin(timeMs * 0.004f);
    const uint16_t glow = shade(kGold, p.f * (0.3f + 0.5f * pulse));
    canvas.drawCircle(x, y, r + iround((3.0f + 3.0f * pulse) * unit_), glow);
    canvas.drawCircle(x, y, r + iround((4.0f + 3.0f * pulse) * unit_), glow);
    if (game_.phase() == Phase::Finishing) {
      const float d = game_.drop();
      const uint16_t flare = shade(kGold, p.f * (1.0f - d));
      for (int k = 0; k < 3; ++k) {
        const float spread = clamp01(d * 1.6f - k * 0.25f);
        if (spread <= 0.0f) continue;
        canvas.drawCircle(x, y, r + iround(spread * 70.0f * unit_), flare);
      }
    }
    canvas.fillCircle(x, y, r, p.gold);
    canvas.fillCircle(x, y, r - iround(3.0f * unit_), p.goldDark);
    canvas.fillCircle(x - lit / 2, y - lit, r - iround(5.0f * unit_), p.holeDeep);
  }
}

// Raised wooden blocks: a shadow to the lower right, then the block, lit
// along its top and left edges and darker along its bottom and right.
void MarbleMazePattern::drawWalls(M5Canvas& canvas, const Palette& p) const {
  const int lip = tile_ / 7 > 2 ? tile_ / 7 : 2;
  const int fall = tile_ / 5 > 2 ? tile_ / 5 : 2;
  const auto length = [this](const Run& r) { return (r.to - r.from + 1) * tile_; };
  const auto across = [this](int i) { return i * tile_; };

  for (int i = 0; i < bodyCount_; ++i) {
    const Run& r = body_[i];
    canvas.fillRect(originX_ + across(r.from) + fall, originY_ + across(r.at) + fall, length(r), tile_, p.floorShadow);
  }
  for (int i = 0; i < bodyCount_; ++i) {
    const Run& r = body_[i];
    canvas.fillRect(originX_ + across(r.from), originY_ + across(r.at), length(r), tile_, p.wood);
  }
  for (int i = 0; i < bottomCount_; ++i) {
    const Run& r = bottom_[i];
    canvas.fillRect(originX_ + across(r.from), originY_ + across(r.at) + tile_ - lip, length(r), lip, p.woodDark);
  }
  for (int i = 0; i < rightCount_; ++i) {
    const Run& r = right_[i];
    canvas.fillRect(originX_ + across(r.at) + tile_ - lip, originY_ + across(r.from), lip, length(r), p.woodDark);
  }
  for (int i = 0; i < topCount_; ++i) {
    const Run& r = top_[i];
    canvas.fillRect(originX_ + across(r.from), originY_ + across(r.at), length(r), lip, p.woodLight);
  }
  for (int i = 0; i < leftCount_; ++i) {
    const Run& r = left_[i];
    canvas.fillRect(originX_ + across(r.at), originY_ + across(r.from), lip, length(r), p.woodLight);
  }
}

void MarbleMazePattern::drawPlayMarble(M5Canvas& canvas, const Palette& p) const {
  const Phase phase = game_.phase();
  if (phase == Phase::GameOver) return;  // the last one is gone
  // A new marble is only put down once play can begin.
  if (phase == Phase::Ready && game_.sincePlaced() <= 0.0f && game_.waiting()) return;

  const float x = originX_ + game_.x() * tile_;
  const float y = originY_ + game_.y() * tile_;
  float r = game_.config().marbleRadius * tile_;
  float f = p.f;
  float lift = tile_ * 0.2f;  // how far the shadow falls from it
  bool shadow = true;

  if (phase == Phase::Falling || phase == Phase::Finishing) {
    // Shrinking into the dark as it drops.
    const float d = game_.drop();
    r *= 1.0f - 0.6f * d;
    f *= 1.0f - 0.85f * d;
    shadow = false;
  } else if (phase == Phase::Ready && game_.sincePlaced() < kDropInTime) {
    // Dropping onto the board from a little above it.
    float h = 1.0f - game_.sincePlaced() / kDropInTime;
    h *= h;
    r *= 1.0f + 0.6f * h;
    lift += tile_ * 0.9f * h;
  }

  if (shadow) canvas.fillCircle(iround(x + lift), iround(y + lift * 1.2f), iround(r), p.floorShadow);
  drawBall(canvas, x, y, r, r, Steel(f));

  // About to roll: a ring closes in on it.
  if (phase == Phase::Ready && !game_.waiting()) {
    const float k = clamp01(game_.phaseTime() / fx::MarbleMaze::kReadyTime);
    const int ring = iround(r + (4.0f + 12.0f * (1.0f - k)) * unit_);
    const uint16_t colour = shade({250, 232, 190}, 1.0f - 0.7f * k);
    canvas.drawCircle(iround(x), iround(y), ring, colour);
    canvas.drawCircle(iround(x), iround(y), ring + 1, colour);
  }
}

// The wooden frame round the board, with the level at the top and the
// marbles left at the bottom.
void MarbleMazePattern::drawFrame(M5Canvas& canvas) const {
  fillRing(canvas, cx_, cy_, boardRadius_, outerRadius_, kFrame);
  canvas.drawCircle(cx_, cy_, boardRadius_, kFrameDark);
  canvas.drawCircle(cx_, cy_, boardRadius_ + 1, kFrameDark);
  canvas.drawCircle(cx_, cy_, boardRadius_ + iround(4.0f * unit_), kFrameLight);

  const int band = (boardRadius_ + outerRadius_) / 2;  // the middle of the frame

  char text[16];
  std::snprintf(text, sizeof(text), "LEVEL %d", game_.level() + 1);
  canvas.setFont(&fonts::DejaVu18);
  canvas.setTextSize(1.0f);
  canvas.setTextDatum(middle_center);
  canvas.setTextColor(kCream);
  canvas.drawString(text, cx_, cy_ - band + iround(2.0f * unit_));

  const int total = game_.config().marbles;
  const float r = 7.0f * unit_;
  const float gap = 22.0f * unit_;
  const Steel steel(1.0f);
  for (int i = 0; i < total; ++i) {
    const float x = cx_ + (i - (total - 1) * 0.5f) * gap;
    const float y = cy_ + band;
    if (i < game_.marbles()) {
      drawBall(canvas, x, y, r, r, steel);
    } else {
      canvas.fillCircle(iround(x), iround(y), iround(r), kSocket);
      canvas.drawCircle(iround(x), iround(y), iround(r), kFrameDark);
    }
  }
}

// -------------------------------------------------------------- overlays ---

void MarbleMazePattern::drawLevelBanner(M5Canvas& canvas) const {
  const float t = game_.levelTime();
  float scale = easeOutBack(t / 0.3f);
  const float out = kBannerTime - t;
  if (out < 0.25f) scale *= clamp01(out / 0.25f);
  if (scale < 0.05f) return;

  char text[16];
  std::snprintf(text, sizeof(text), "LEVEL %d", game_.level() + 1);
  canvas.setFont(&fonts::DejaVu40);
  canvas.setTextSize(scale * unit_);
  canvas.setTextDatum(middle_center);
  edgedText(canvas, text, cx_, cy_, kCream, kFrameDark);
  canvas.setTextSize(1.0f);
}

void MarbleMazePattern::drawPaused(M5Canvas& canvas) const {
  const int w = iround(14.0f * unit_);
  const int h = iround(44.0f * unit_);
  const int gap = iround(14.0f * unit_);
  const int top = cy_ - iround(48.0f * unit_);
  canvas.fillRoundRect(cx_ - gap / 2 - w, top, w, h, iround(4.0f * unit_), kCream);
  canvas.fillRoundRect(cx_ + gap / 2, top, w, h, iround(4.0f * unit_), kCream);

  canvas.setTextDatum(middle_center);
  canvas.setTextSize(unit_);
  canvas.setFont(&fonts::DejaVu24);
  edgedText(canvas, "PAUSED", cx_, cy_ + iround(22.0f * unit_), kCream, TFT_BLACK);
  canvas.setFont(&fonts::DejaVu18);
  edgedText(canvas, "tap to play", cx_, cy_ + iround(54.0f * unit_), kSoftCream, TFT_BLACK);
  canvas.setTextSize(1.0f);
}

// A spirit level: its bubble floats to the high side, and sits in the ring
// in the middle once the watch is flat.
void MarbleMazePattern::drawHoldFlat(M5Canvas& canvas, const fx::Vec3& pull) const {
  const int r = iround(46.0f * unit_);
  const int bubble = iround(11.0f * unit_);
  canvas.fillCircle(cx_, cy_, r, fx::rgb565(14, 36, 24));
  canvas.drawCircle(cx_, cy_, r, fx::rgb565(150, 200, 160));
  canvas.drawCircle(cx_, cy_, r - 1, fx::rgb565(150, 200, 160));
  canvas.drawCircle(cx_, cy_, bubble + iround(4.0f * unit_), fx::rgb565(110, 150, 120));

  float bx = 0.0f;
  float by = 0.0f;
  if (std::isfinite(pull.x) && std::isfinite(pull.y)) {
    const float reach = static_cast<float>(r - bubble - 3);
    bx = -pull.x * reach / 0.6f;
    by = -pull.y * reach / 0.6f;
    const float d = std::sqrt(bx * bx + by * by);
    if (d > reach) {
      bx *= reach / d;
      by *= reach / d;
    }
  }
  canvas.fillCircle(cx_ + iround(bx), cy_ + iround(by), bubble, fx::rgb565(200, 240, 120));
  canvas.fillCircle(cx_ + iround(bx - bubble * 0.35f), cy_ + iround(by - bubble * 0.35f), iround(bubble * 0.3f),
                    TFT_WHITE);

  canvas.setTextDatum(middle_center);
  canvas.setTextSize(unit_);
  canvas.setFont(&fonts::DejaVu24);
  edgedText(canvas, "HOLD FLAT", cx_, cy_ - r - iround(26.0f * unit_), kCream, TFT_BLACK);
  canvas.setFont(&fonts::DejaVu18);
  edgedText(canvas, "to play", cx_, cy_ + r + iround(24.0f * unit_), kSoftCream, TFT_BLACK);
  canvas.setTextSize(1.0f);
}

void MarbleMazePattern::drawGameOver(M5Canvas& canvas) const {
  canvas.setTextDatum(middle_center);
  canvas.setTextSize(unit_);
  canvas.setFont(&fonts::DejaVu40);
  edgedText(canvas, "GAME OVER", cx_, cy_ - iround(10.0f * unit_), fx::rgb565(255, 128, 96), TFT_BLACK);
  if (game_.phaseTime() >= fx::MarbleMaze::kTapGuard) {
    canvas.setFont(&fonts::DejaVu18);
    edgedText(canvas, "tap to start again", cx_, cy_ + iround(32.0f * unit_), kSoftCream, TFT_BLACK);
  }
  canvas.setTextSize(1.0f);
}

// ---------------------------------------------------------------- podium ---

namespace {

constexpr uint16_t kCrownGold = fx::rgb565(252, 204, 64);
constexpr uint16_t kCrownDark = fx::rgb565(176, 116, 20);

// A crown whose band sits on `base`.
void drawCrown(M5Canvas& canvas, float x, float base, float u) {
  const int half = iround(17.0f * u);
  const int band = iround(8.0f * u);
  const int spike = iround(14.0f * u);
  const int cx = iround(x);
  const int left = cx - half;
  const int right = cx + half;
  const int bandTop = iround(base) - band;
  canvas.fillTriangle(left, bandTop, left, bandTop - spike, left + iround(11.0f * u), bandTop, kCrownGold);
  canvas.fillTriangle(cx - iround(8.0f * u), bandTop, cx, bandTop - spike - iround(4.0f * u), cx + iround(8.0f * u),
                      bandTop, kCrownGold);
  canvas.fillTriangle(right - iround(11.0f * u), bandTop, right, bandTop - spike, right, bandTop, kCrownGold);
  canvas.fillRect(left, bandTop, 2 * half + 1, band, kCrownGold);
  canvas.drawFastHLine(left, iround(base) - 1, 2 * half + 1, kCrownDark);
  const int gem = iround(2.5f * u) > 1 ? iround(2.5f * u) : 1;
  canvas.fillCircle(left, bandTop - spike, gem, fx::rgb565(230, 40, 60));
  canvas.fillCircle(cx, bandTop - spike - iround(4.0f * u), gem + 1, fx::rgb565(60, 140, 255));
  canvas.fillCircle(right, bandTop - spike, gem, fx::rgb565(40, 200, 110));
  canvas.fillCircle(cx, bandTop + band / 2, gem, fx::rgb565(230, 40, 60));
}

}  // namespace

float MarbleMazePattern::between(float lo, float hi) {
  random_ ^= random_ << 13;
  random_ ^= random_ >> 17;
  random_ ^= random_ << 5;
  return lo + (hi - lo) * static_cast<float>(random_ >> 8) * (1.0f / 16777216.0f);
}

void MarbleMazePattern::launchConfetti(float x, float y) {
  const float u = unit_;
  for (Confetti& c : confetti_) {
    c.x = x + between(-20.0f, 20.0f) * u;
    c.y = y + between(-10.0f, 10.0f) * u;
    c.vx = between(-280.0f, 280.0f) * u;
    c.vy = between(-620.0f, -220.0f) * u;
    c.spin = between(0.0f, kTwoPi);
    c.spinRate = between(6.0f, 14.0f);
    c.colour = fx::hsv565(between(0.0f, 1.0f), 0.75f, 1.0f);
  }
  confettiFlying_ = true;
}

// Thrown up, the confetti slows in the air and flutters down; what falls
// off the bottom drifts down again from the top.
void MarbleMazePattern::moveConfetti(float dt, int height) {
  const float u = unit_;
  for (Confetti& c : confetti_) {
    c.vy += 600.0f * u * dt;
    if (c.vy > 90.0f * u) c.vy = 90.0f * u;
    c.vx -= c.vx * 1.6f * dt;
    c.spin += c.spinRate * dt;
    c.x += (c.vx + std::sin(c.spin) * 28.0f * u) * dt;
    c.y += c.vy * dt;
    if (c.y > height + 8.0f * u) {
      c.x = cx_ + between(-200.0f, 200.0f) * u;
      c.y = -between(8.0f, 60.0f) * u;
      c.vx = between(-20.0f, 20.0f) * u;
      c.vy = between(30.0f, 90.0f) * u;
    }
  }
}

// The marble rolls in, hops up the podium to the top step, and is crowned
// under spotlights and confetti; then it hops for joy now and then.
void MarbleMazePattern::drawChampion(M5Canvas& canvas, float t, float dt) {
  const float u = unit_;
  const float cx = static_cast<float>(cx_);
  const float floorY = cy_ + 120.0f * u;
  const float r = 22.0f * u;

  struct Step {
    float left;
    float width;
    float height;
    float delay;  // seconds after the start it begins to rise
    fx::Rgb face;
    fx::Rgb top;
    fx::Rgb dark;
    const char* label;
  };
  const Step steps[3] = {
      {cx - 48.0f * u, 96.0f * u, 112.0f * u, 0.0f, {232, 182, 56}, {255, 226, 128}, {150, 104, 20}, "1"},
      {cx - 144.0f * u, 96.0f * u, 76.0f * u, 0.12f, {172, 182, 198}, {222, 230, 240}, {96, 104, 120}, "2"},
      {cx + 48.0f * u, 96.0f * u, 52.0f * u, 0.24f, {196, 122, 62}, {236, 168, 108}, {120, 66, 28}, "3"},
  };
  const auto stepTop = [&](const Step& s) {
    const float rise = 1.0f - easeOutBack((t - s.delay) / 0.8f);
    return floorY - s.height + rise * 300.0f * u;
  };

  // Where the marble is, and how squashed.
  const float top1 = floorY - steps[0].height;
  const float top2 = floorY - steps[1].height;
  const float onFloor = floorY - r;
  const float onSecond = top2 - r;
  const float onFirst = top1 - r;
  const float startX = cx - 260.0f * u;
  const float hopX = cx - 186.0f * u;
  const float secondX = steps[1].left + steps[1].width * 0.5f;
  float mx = cx;
  float my = onFirst;
  float squash = 0.0f;
  const bool marbleShown = t >= 1.0f;
  if (t < 1.8f) {
    mx = blend(startX, hopX, easeOut((t - 1.0f) / 0.8f));
    my = onFloor;
  } else if (t < 2.3f) {
    const float s = (t - 1.8f) / 0.5f;
    mx = blend(hopX, secondX, s);
    my = blend(onFloor, onSecond, s) - 60.0f * u * arc(s);
  } else if (t < 2.45f) {
    mx = secondX;
    my = onSecond;
    squash = 0.18f * std::sin(kPi * (t - 2.3f) / 0.15f);
  } else if (t < 2.95f) {
    const float s = (t - 2.45f) / 0.5f;
    mx = blend(secondX, cx, s);
    my = blend(onSecond, onFirst, s) - 70.0f * u * arc(s);
  } else if (t < 3.25f) {
    squash = 0.24f * std::sin(kPi * (t - 2.95f) / 0.3f);
  } else if (t > 4.2f) {
    const float hop = std::fmod(t - 4.2f, 1.7f) / 0.5f;
    if (hop < 1.0f) my -= 28.0f * u * arc(hop);
  }
  const float rx = r * (1.0f + squash);
  const float ry = r * (1.0f - squash);
  my += r * squash;  // squashed, it still sits on the step

  canvas.fillScreen(TFT_BLACK);

  // Spotlights from either side above: they sweep the stage, then settle on
  // the winner once it lands.
  const float settle = easeOut((t - 2.8f) / 0.6f);
  for (int i = 0; i < 2; ++i) {
    const float side = i == 0 ? -1.0f : 1.0f;
    const float sweep = cx + std::sin(t * 1.7f + i * kPi) * 140.0f * u;
    const float aimX = blend(sweep, mx, settle);
    const float aimY = blend(floorY, top1, settle);
    const float spread = 52.0f * u;
    canvas.fillTriangle(iround(cx + side * 210.0f * u), iround(cy_ - 250.0f * u), iround(aimX - spread), iround(aimY),
                        iround(aimX + spread), iround(aimY), fx::rgb565(44, 40, 22));
  }

  // The stage.
  canvas.fillRect(0, iround(floorY), canvas.width(), canvas.height() - iround(floorY), fx::rgb565(24, 22, 30));
  canvas.drawFastHLine(0, iround(floorY), canvas.width(), fx::rgb565(72, 66, 88));

  // The podium rises out of it.
  for (const Step& s : steps) {
    const float top = stepTop(s);
    if (top >= floorY) continue;
    const int left = iround(s.left);
    const int width = iround(s.width);
    const int y = iround(top);
    const int h = iround(floorY) - y;
    const int lip = iround(8.0f * u);
    canvas.fillRect(left, y, width, h, shade(s.face, 1.0f));
    canvas.fillRect(left, y, width, lip < h ? lip : h, shade(s.top, 1.0f));
    if (h > lip) canvas.fillRect(left + width - iround(6.0f * u), y + lip, iround(6.0f * u), h - lip, shade(s.dark, 1.0f));
    canvas.drawFastVLine(left, y, h, TFT_BLACK);
    canvas.setTextDatum(middle_center);
    canvas.setTextSize(u);
    canvas.setFont(s.label[0] == '1' ? &fonts::DejaVu40 : &fonts::DejaVu24);
    canvas.setTextColor(shade(s.dark, 1.0f));
    const int labelY = y + lip + iround((s.height - 8.0f * u) * 0.5f);
    if (labelY < floorY) canvas.drawString(s.label, left + width / 2, labelY);
  }

  if (marbleShown) {
    // Its shadow on whatever it is over.
    float under = floorY;
    for (const Step& s : steps) {
      if (mx > s.left && mx < s.left + s.width) under = stepTop(s);
    }
    const float height = clamp01((under - (my + ry)) / (100.0f * u));
    canvas.fillEllipse(iround(mx), iround(under) - 1, iround(r * (0.9f - 0.5f * height)), iround(4.0f * u),
                       fx::rgb565(20, 16, 8));
    drawBall(canvas, mx, my, rx, ry, Steel(1.0f));
  }

  // Landed on top: confetti, then a crown.
  if (t >= 2.95f && !confettiFlying_) launchConfetti(cx, top1);
  if (t >= 3.3f) {
    const float sit = my - ry + 3.0f * u;
    const float fall = (t - 3.3f) / 0.6f;
    const float base = fall < 1.0f ? blend(-40.0f * u, sit, easeOutBounce(fall)) : sit;
    drawCrown(canvas, mx, base, u);
  }

  // Twinkles round the winner.
  if (t >= 3.2f) {
    for (int i = 0; i < 6; ++i) {
      const float a = i * (kTwoPi / 6.0f) + 0.4f;
      const float d = (58.0f + 8.0f * (i % 2)) * u;
      const int x = iround(mx + std::cos(a) * d);
      const int y = iround(my - 14.0f * u + std::sin(a) * d * 0.8f);
      const float glint = std::sin(t * 4.2f + i * 1.7f);
      if (glint <= 0.0f) continue;
      const int size = iround(7.0f * u * glint);
      const uint16_t colour = fx::rgb565(255, 240, 190);
      canvas.drawFastVLine(x, y - size, 2 * size + 1, colour);
      canvas.drawFastHLine(x - size, y, 2 * size + 1, colour);
    }
  }

  if (confettiFlying_) {
    moveConfetti(dt > 0.05f ? 0.05f : (dt > 0.0f ? dt : 0.0f), canvas.height());
    for (const Confetti& c : confetti_) {
      const float w = (1.5f + 5.0f * std::fabs(std::cos(c.spin))) * u;
      canvas.fillRect(iround(c.x - w * 0.5f), iround(c.y - 2.5f * u), iround(w) > 1 ? iround(w) : 1, iround(5.0f * u),
                      c.colour);
    }
  }

  canvas.setTextDatum(middle_center);
  if (t >= 2.95f) {
    const float pop = easeOutBack((t - 2.95f) / 0.35f);
    if (pop > 0.05f) {
      canvas.setFont(&fonts::DejaVu40);
      canvas.setTextSize(pop * u);
      canvas.setTextColor(fx::hsv565(0.12f + 0.03f * std::sin(t * 2.5f), 0.7f, 1.0f));
      canvas.drawString("CHAMPION!", cx_, cy_ - iround(150.0f * u));
    }
  }
  if (t >= fx::MarbleMaze::kChampionTapTime) {
    canvas.setFont(&fonts::DejaVu18);
    canvas.setTextSize(u);
    canvas.setTextColor(shade({250, 232, 190}, 0.55f + 0.3f * std::sin(t * 3.0f)));
    canvas.drawString("tap to play again", cx_, cy_ + iround(170.0f * u));
  }
  canvas.setTextSize(1.0f);
}
