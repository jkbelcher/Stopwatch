// 3D vectors and rotations with no hardware or graphics dependencies, for
// patterns that light or project 3D shapes.
#pragma once

#include <cmath>

namespace fx {

struct Vec3 {
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
};

constexpr Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
constexpr Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
constexpr Vec3 operator-(Vec3 v) { return {-v.x, -v.y, -v.z}; }
constexpr Vec3 operator*(Vec3 v, float s) { return {v.x * s, v.y * s, v.z * s}; }
constexpr Vec3 operator*(float s, Vec3 v) { return v * s; }
inline Vec3& operator+=(Vec3& a, Vec3 b) { return a = a + b; }

constexpr float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

inline float length(Vec3 v) { return std::sqrt(dot(v, v)); }

// v scaled to length 1, or v unchanged if it has no length.
inline Vec3 normalize(Vec3 v) {
  const float len = length(v);
  return len > 0.0f ? v * (1.0f / len) : v;
}

// The direction in which a ray travelling along `d` leaves a mirror whose
// unit normal is `n`.
constexpr Vec3 reflect(Vec3 d, Vec3 n) { return d - n * (2.0f * dot(d, n)); }

// A 3x3 matrix stored by rows. `m * v` transforms v; `a * b` applies b first.
struct Mat3 {
  Vec3 row[3];
};

constexpr Vec3 operator*(const Mat3& m, Vec3 v) {
  return {dot(m.row[0], v), dot(m.row[1], v), dot(m.row[2], v)};
}

inline Mat3 operator*(const Mat3& a, const Mat3& b) {
  const Vec3 col0 = {b.row[0].x, b.row[1].x, b.row[2].x};
  const Vec3 col1 = {b.row[0].y, b.row[1].y, b.row[2].y};
  const Vec3 col2 = {b.row[0].z, b.row[1].z, b.row[2].z};
  Mat3 m;
  for (int i = 0; i < 3; ++i) {
    m.row[i] = {dot(a.row[i], col0), dot(a.row[i], col1), dot(a.row[i], col2)};
  }
  return m;
}

// Rotation by `angle` radians about the x axis, turning +y toward +z.
inline Mat3 rotationX(float angle) {
  const float c = std::cos(angle);
  const float s = std::sin(angle);
  return {{{1.0f, 0.0f, 0.0f}, {0.0f, c, -s}, {0.0f, s, c}}};
}

// Rotation by `angle` radians about the y axis, turning +z toward +x.
inline Mat3 rotationY(float angle) {
  const float c = std::cos(angle);
  const float s = std::sin(angle);
  return {{{c, 0.0f, s}, {0.0f, 1.0f, 0.0f}, {-s, 0.0f, c}}};
}

}  // namespace fx
