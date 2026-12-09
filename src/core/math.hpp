#pragma once
#include <cmath>
#include <cstdint>

namespace pf {

struct Vec3 {
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;

  constexpr Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
  constexpr Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
  constexpr Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
};

float Clamp(float v, float lo, float hi);
float LengthXZ(const Vec3& v);
float DistXZ(const Vec3& a, const Vec3& b);
float WrapAngleRad(float rad);
float MoveTowardsAngle(float current, float target, float maxDelta);

}  // namespace pf
