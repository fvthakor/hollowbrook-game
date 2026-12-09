#pragma once
#include <cstdint>

namespace pf {

class Rng {
 public:
  explicit Rng(uint64_t seed = 0x1986CAFEULL) : state_(seed ? seed : 1ULL) {}

  uint32_t NextU32() {
    uint64_t x = state_;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    state_ = x;
    return static_cast<uint32_t>((x * 0x2545F4914F6CDD1DULL) >> 32);
  }

  float Next01() {
    return static_cast<float>(NextU32() & 0xFFFFFFU) / static_cast<float>(0x1000000U);
  }

  float Range(float lo, float hi) {
    return lo + (hi - lo) * Next01();
  }

  int IntRange(int lo, int hi) {
    if (hi <= lo) return lo;
    return lo + static_cast<int>(NextU32() % static_cast<uint32_t>(hi - lo + 1));
  }

 private:
  uint64_t state_;
};

}  // namespace pf
