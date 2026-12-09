#pragma once
#include "world/city_layout.hpp"
#include <cstdint>

namespace pf {

enum class HouseKind { Cottage, Cabin, Family, Store, Cafe, Workshop, Police };

struct HouseStyle {
  uint32_t wall = 0xD9C7A3FF;
  uint32_t trim = 0xF2EBDDFF;
  uint32_t roof = 0x8A3B2EFF;
  uint32_t door = 0x5B3A29FF;
  uint32_t paint = 0xEDE3CFFF;  // interior wall paint
  uint32_t fabric = 0x4F6D8AFF;  // sofa / bedding accent
};

// Builds one fully enterable building (walls with real door + window openings, floor,
// furniture, roof) in a local frame, rotated by quarterTurns * 90 degrees and optionally
// mirrored, and appends everything to the layout. door faces local +z.
// Returns the building index.
int AddHouse(CityLayout& city, HouseKind kind, const char* name, float cx, float cz, int quarterTurns,
             bool mirror, const HouseStyle& style);

}  // namespace pf
