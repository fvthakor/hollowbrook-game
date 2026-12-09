#include "core/math.hpp"
#include <algorithm>

namespace pf {

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;
}

float Clamp(float v, float lo, float hi) {
  return std::max(lo, std::min(hi, v));
}

float LengthXZ(const Vec3& v) {
  return std::sqrt(v.x * v.x + v.z * v.z);
}

float DistXZ(const Vec3& a, const Vec3& b) {
  return std::hypot(a.x - b.x, a.z - b.z);
}

float WrapAngleRad(float rad) {
  float r = std::fmod(rad + kPi, kTwoPi);
  if (r < 0.0f) r += kTwoPi;
  return r - kPi;
}

float MoveTowardsAngle(float current, float target, float maxDelta) {
  const float diff = WrapAngleRad(target - current);
  if (std::abs(diff) <= maxDelta) return WrapAngleRad(target);
  return WrapAngleRad(current + (diff > 0.0f ? maxDelta : -maxDelta));
}

}  // namespace pf
