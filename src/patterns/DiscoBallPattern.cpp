#include "patterns/DiscoBallPattern.h"

#include <cmath>
#include <cstdint>

#include "fx/color.h"

using fx::Vec3;

namespace {

constexpr float kPi = 3.14159265359f;
constexpr float kTwoPi = 2.0f * kPi;

constexpr float kBallSize = 0.34f;   // ball radius, as a fraction of the screen's width
constexpr float kTilt = 0.28f;       // radians we look up at the ball from below
constexpr float kGrout = 0.014f;     // gap between tiles, in ball radii
constexpr float kWobble = 0.03f;     // radians each mirror may sit off true
constexpr float kSpotReach = 0.68f;  // screen radii per radian a beam is off straight back
constexpr float kGlintMin = 0.25f;   // flashes weaker than this get no star

// How the ball spins, and how a finger plays it. See fx::Turntable.
fx::TurntableConfig spinConfig() {
  fx::TurntableConfig c;
  c.motorSpeed = 0.55f;   // about one turn every 11 seconds
  c.spinUpTime = 0.35f;   // back up to speed within a second of letting go
  c.spinDownTime = 1.6f;  // a flick's boost fades over about 5 seconds
  c.gripTime = 0.25f;     // with gripDecel, a resting finger stops it in
  c.gripDecel = 0.6f;     // about 0.4 s
  c.maxSpeed = 3.5f;      // a hard flick: about 6x
  c.fingerWindow = 0.08f;
  return c;
}

// Directions are in view space: x right, y up, z toward the viewer.
struct Light {
  Vec3 dir;  // toward the light
  Vec3 colour;
};

// Spotlights aimed at the ball. Their reflections flash on the mirrors and
// land as spots on the walls.
const Light kLights[] = {
    {fx::normalize({-0.50f, 0.62f, 0.60f}), {1.00f, 0.95f, 0.88f}},   // warm white
    {fx::normalize({0.72f, 0.30f, 0.62f}), {0.40f, 0.85f, 1.00f}},    // cyan
    {fx::normalize({-0.22f, -0.72f, 0.66f}), {1.00f, 0.40f, 0.85f}},  // pink
};

// The room as the mirrors see it: dim grey with soft pools of coloured light.
const Vec3 kAmbient = {0.12f, 0.12f, 0.15f};
const Light kGlows[] = {
    {fx::normalize({-0.70f, 0.45f, 0.55f}), {0.70f, 0.16f, 0.58f}},  // magenta, up left
    {fx::normalize({0.75f, 0.05f, 0.65f}), {0.10f, 0.36f, 0.85f}},   // blue, right
    {fx::normalize({0.05f, -0.85f, 0.50f}), {0.80f, 0.46f, 0.10f}},  // amber, the floor
    {fx::normalize({0.00f, 0.25f, -1.00f}), {0.22f, 0.09f, 0.45f}},  // violet, behind
};

const Vec3 kGroutColour = {0.06f, 0.06f, 0.08f};

// Integer hash (lowbias32), for variation that stays with each tile.
uint32_t hash32(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7feb352dU;
  x ^= x >> 15;
  x *= 0x846ca68bU;
  x ^= x >> 16;
  return x;
}

// A repeatable pseudo-random number in [0, 1).
float random01(uint32_t seed) { return (hash32(seed) >> 8) * (1.0f / 16777216.0f); }

float pow4(float v) {
  v *= v;
  return v * v;
}

float pow64(float v) { return pow4(pow4(pow4(v))); }

uint8_t toByte(float v) {
  return v <= 0.0f ? 0 : (v >= 1.0f ? 255 : static_cast<uint8_t>(v * 255.0f + 0.5f));
}

uint16_t toRgb565(Vec3 c) { return fx::rgb565(toByte(c.x), toByte(c.y), toByte(c.z)); }

int toPixel(float v) { return static_cast<int>(std::lround(v)); }

// Adds light to one pixel, so a glint brightens whatever is under it.
void addLight(M5Canvas& canvas, int x, int y, Vec3 light) {
  if (x < 0 || y < 0 || x >= canvas.width() || y >= canvas.height()) return;
  const uint16_t c = canvas.readPixel(x, y);
  int r = (c >> 11) + static_cast<int>(light.x * 31.0f + 0.5f);
  int g = ((c >> 5) & 0x3F) + static_cast<int>(light.y * 63.0f + 0.5f);
  int b = (c & 0x1F) + static_cast<int>(light.z * 31.0f + 0.5f);
  r = r > 31 ? 31 : r;
  g = g > 63 ? 63 : g;
  b = b > 31 ? 31 : b;
  canvas.drawPixel(x, y, static_cast<uint16_t>((r << 11) | (g << 5) | b));
}

// Adds the same light at four quarter turns of (dx, dy) about (x, y).
void addLight4(M5Canvas& canvas, int x, int y, int dx, int dy, Vec3 light) {
  addLight(canvas, x + dx, y + dy, light);
  addLight(canvas, x - dy, y + dx, light);
  addLight(canvas, x - dx, y - dy, light);
  addLight(canvas, x + dy, y - dx, light);
}

}  // namespace

DiscoBallPattern::DiscoBallPattern() : spin_(spinConfig()) {
  const float rowHeight = kPi / kRows;
  const float inset = 0.5f * kGrout;  // each tile gives up half of each gap
  int count = 0;

  for (int r = 0; r < kRows; ++r) {
    const float bottom = -0.5f * kPi + r * rowHeight;
    const float mid = bottom + 0.5f * rowHeight;
    const float cosMid = std::cos(mid);

    // As many square tiles as fit around the row, so fewer toward the poles.
    int tiles = static_cast<int>(std::lround(kTwoPi * cosMid / rowHeight));
    if (tiles < 3) tiles = 3;
    const float width = kTwoPi / tiles;
    // The gap is the same size everywhere, up to a fifth of a polar tile.
    const float lonInset = std::fmin(inset / cosMid, 0.2f * width);

    Row& row = rows_[r];
    row.first = count;
    row.count = tiles < kMaxTiles - count ? tiles : kMaxTiles - count;
    row.sinBottom = std::sin(bottom + inset);
    row.cosBottom = std::cos(bottom + inset);
    row.sinTop = std::sin(bottom + rowHeight - inset);
    row.cosTop = std::cos(bottom + rowHeight - inset);
    row.sinMid = std::sin(mid);
    row.cosMid = cosMid;
    row.sinHalf = std::sin(0.5f * width - lonInset);
    row.cosHalf = std::cos(0.5f * width - lonInset);

    const float offset = random01(0x10000U + r) * width;  // rows don't line up
    for (int i = 0; i < row.count; ++i) {
      Tile& tile = tiles_[count];
      const float lon = offset + (i + 0.5f) * width;
      tile.sinLon = std::sin(lon);
      tile.cosLon = std::cos(lon);

      // Nudge the true normal a little east-west and north-south.
      const Vec3 centre = {cosMid * tile.sinLon, row.sinMid, cosMid * tile.cosLon};
      const Vec3 east = {tile.cosLon, 0.0f, -tile.sinLon};
      const Vec3 north = {-row.sinMid * tile.sinLon, cosMid, -row.sinMid * tile.cosLon};
      const uint32_t seed = 3U * static_cast<uint32_t>(count);
      const float alongEast = kWobble * (2.0f * random01(seed) - 1.0f);
      const float alongNorth = kWobble * (2.0f * random01(seed + 1) - 1.0f);
      tile.normal = fx::normalize(centre + east * alongEast + north * alongNorth);
      tile.shade = 0.7f + 0.5f * random01(seed + 2);
      ++count;
    }
  }
  tileCount_ = count;
}

void DiscoBallPattern::begin(int width, int height) {
  const float size = static_cast<float>(width < height ? width : height);
  cx_ = 0.5f * width;
  cy_ = 0.5f * height;
  screenRadius_ = 0.5f * size;
  radius_ = kBallSize * size;
  spin_.reset();
  glintCount_ = 0;
}

void DiscoBallPattern::render(M5Canvas& canvas, const FrameInfo& frame) {
  // Sliding a finger sideways by the ball's radius turns the ball's front by
  // a radian, so the mirrors under the finger keep up with it.
  spin_.update(frame.dt, frame.touch.down, frame.touch.x / radius_);

  // From the ball's frame to the view: spin about the hanging axis, then tip
  // the front upward, since we look up at the ball from below.
  const fx::Mat3 view = fx::rotationX(-kTilt) * fx::rotationY(spin_.angle());

  canvas.fillScreen(TFT_BLACK);
  drawSpots(canvas, view);
  drawChain(canvas);
  drawBall(canvas, view);
  drawGlints(canvas);
}

// Every lit mirror throws a beam, and those heading away from the viewer land
// as spots on the walls behind the ball. The walls are seen as if through a
// fisheye: a spot's distance from the centre grows with its beam's angle from
// straight back.
void DiscoBallPattern::drawSpots(M5Canvas& canvas, const fx::Mat3& view) const {
  const float reach = kSpotReach * screenRadius_;
  const float nearest = radius_ + 2.0f;  // any nearer and the ball hides it
  const float farthest = screenRadius_;

  for (int i = 0; i < tileCount_; ++i) {
    const Tile& tile = tiles_[i];
    const Vec3 normal = view * tile.normal;
    for (const Light& light : kLights) {
      const float facing = fx::dot(normal, light.dir);
      if (facing < 0.2f) continue;  // the light misses or only grazes this mirror

      const Vec3 beam = fx::reflect(-light.dir, normal);
      const float sideways = std::sqrt(beam.x * beam.x + beam.y * beam.y);
      if (sideways < 1e-3f) continue;
      const float distance = reach * std::atan2(sideways, -beam.z);
      if (distance < nearest || distance > farthest) continue;

      // A bright core in a dim ring, larger toward the edge where the beam
      // meets the wall at a slant. (A radius-1 circle is a plus sign, so the
      // small core is a square.)
      const int x = toPixel(cx_ + beam.x / sideways * distance);
      const int y = toPixel(cy_ - beam.y / sideways * distance);
      const Vec3 colour = light.colour * ((0.55f + 0.45f * facing) * tile.shade);
      const bool large = distance > 0.85f * screenRadius_;
      canvas.fillCircle(x, y, large ? 3 : 2, toRgb565(colour * 0.4f));
      if (large) {
        canvas.fillCircle(x, y, 2, toRgb565(colour));
      } else {
        canvas.fillRect(x - 1, y - 1, 3, 3, toRgb565(colour));
      }
    }
  }
}

// The chain the ball hangs from, down from the top of the screen.
void DiscoBallPattern::drawChain(M5Canvas& canvas) const {
  constexpr int kLink = 10;
  const int x = toPixel(cx_);
  const int end = toPixel(cy_ - radius_) + kLink;  // the ball covers the rest
  const uint16_t steel = fx::rgb565(105, 105, 120);
  const uint16_t shine = fx::rgb565(175, 175, 190);

  for (int y = 0, link = 0; y < end; y += kLink - 2, ++link) {
    if (link % 2 == 0) {  // a link seen face on
      canvas.drawRoundRect(x - 3, y, 7, kLink + 2, 3, steel);
      canvas.drawFastVLine(x - 3, y + 2, kLink - 2, shine);
    } else {  // a link seen edge on
      canvas.fillRect(x - 1, y, 3, kLink + 2, steel);
      canvas.drawFastVLine(x - 1, y + 1, kLink, shine);
    }
  }
}

void DiscoBallPattern::drawBall(M5Canvas& canvas, const fx::Mat3& view) {
  const Vec3 towardScene = {0.0f, 0.0f, -1.0f};  // the direction we look in

  canvas.fillCircle(toPixel(cx_), toPixel(cy_), toPixel(radius_), toRgb565(kGroutColour));
  glintCount_ = 0;

  for (int r = 0; r < kRows; ++r) {
    const Row& row = rows_[r];
    for (int i = row.first; i < row.first + row.count; ++i) {
      const Tile& tile = tiles_[i];

      // Skip mirrors whose centre is round the back.
      const Vec3 centre =
          view * Vec3{row.cosMid * tile.sinLon, row.sinMid, row.cosMid * tile.cosLon};
      if (centre.z <= 0.0f) continue;

      // The tile's corners on the sphere, then on screen.
      const float sinLeft = tile.sinLon * row.cosHalf - tile.cosLon * row.sinHalf;
      const float cosLeft = tile.cosLon * row.cosHalf + tile.sinLon * row.sinHalf;
      const float sinRight = tile.sinLon * row.cosHalf + tile.cosLon * row.sinHalf;
      const float cosRight = tile.cosLon * row.cosHalf - tile.sinLon * row.sinHalf;
      const Vec3 corners[4] = {
          {row.cosBottom * sinLeft, row.sinBottom, row.cosBottom * cosLeft},
          {row.cosBottom * sinRight, row.sinBottom, row.cosBottom * cosRight},
          {row.cosTop * sinRight, row.sinTop, row.cosTop * cosRight},
          {row.cosTop * sinLeft, row.sinTop, row.cosTop * cosLeft},
      };
      int px[4];
      int py[4];
      for (int k = 0; k < 4; ++k) {
        const Vec3 p = view * corners[k];
        px[k] = toPixel(cx_ + radius_ * p.x);
        py[k] = toPixel(cy_ - radius_ * p.y);
      }

      // A mirror shows whatever a ray from the eye meets after bouncing off it.
      const Vec3 seen = fx::reflect(towardScene, view * tile.normal);
      Vec3 colour = kAmbient;
      for (const Light& glow : kGlows) {
        const float k = fx::dot(seen, glow.dir);
        if (k > 0.0f) colour += glow.colour * pow4(k);
      }
      colour = colour * tile.shade;

      // When that ray meets a spotlight, the mirror flashes.
      Glint glint = {cx_ + radius_ * centre.x, cy_ - radius_ * centre.y, 0.0f, {}};
      for (const Light& light : kLights) {
        const float k = fx::dot(seen, light.dir);
        if (k <= 0.0f) continue;
        const float flash = pow64(k);
        colour += light.colour * (1.6f * flash);
        if (flash > glint.strength) {
          glint.strength = flash;
          glint.colour = light.colour;
        }
      }

      const uint16_t fill = toRgb565(colour);
      canvas.fillTriangle(px[0], py[0], px[1], py[1], px[2], py[2], fill);
      canvas.fillTriangle(px[0], py[0], px[2], py[2], px[3], py[3], fill);
      if (glint.strength > kGlintMin) addGlint(glint);
    }
  }
}

// Keeps the brightest few flashes.
void DiscoBallPattern::addGlint(const Glint& glint) {
  if (glintCount_ < kMaxGlints) {
    glints_[glintCount_++] = glint;
    return;
  }
  int weakest = 0;
  for (int i = 1; i < kMaxGlints; ++i) {
    if (glints_[i].strength < glints_[weakest].strength) weakest = i;
  }
  if (glint.strength > glints_[weakest].strength) glints_[weakest] = glint;
}

// A star over each flashing mirror: long rays up, down and sideways that
// thin toward their tips, short diagonal ones, and a soft halo.
void DiscoBallPattern::drawGlints(M5Canvas& canvas) const {
  for (int g = 0; g < glintCount_; ++g) {
    const Glint& glint = glints_[g];
    const int x = toPixel(glint.x);
    const int y = toPixel(glint.y);
    const Vec3 tint =
        (glint.colour * 0.35f + Vec3{0.65f, 0.65f, 0.65f}) * (0.6f + 0.6f * glint.strength);

    const int ray = toPixel(14.0f + 36.0f * glint.strength);
    for (int i = 1; i <= ray; ++i) {
      const float left = 1.0f - static_cast<float>(i) / (ray + 1);  // 1 at the centre
      const Vec3 light = tint * (left * std::sqrt(left));
      addLight4(canvas, x, y, i, 0, light);
      if (5 * i < 3 * ray) {
        addLight4(canvas, x, y, i, 1, light * 0.5f);
        addLight4(canvas, x, y, i, -1, light * 0.5f);
      }
      if (3 * i < ray) addLight4(canvas, x, y, i, i, light * 0.8f);
    }

    const int halo = toPixel(3.0f + 5.0f * glint.strength);
    for (int dy = -halo; dy <= halo; ++dy) {
      for (int dx = -halo; dx <= halo; ++dx) {
        const float k = 1.0f - std::sqrt(static_cast<float>(dx * dx + dy * dy)) / (halo + 0.5f);
        if (k > 0.0f) addLight(canvas, x + dx, y + dy, tint * (k * k));
      }
    }
  }
}
