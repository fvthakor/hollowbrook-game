#pragma once
// Building blocks for the big coastal city: towers, mid-rises, art-deco beach hotels, warehouses, suburban houses,
// palms and beach furniture. Everything is boxes (render and/or collide) appended to a CityLayout.
#include "core/rng.hpp"
#include "world/city_layout.hpp"
#include <cstdint>

namespace pf::gen {

constexpr float kPi = 3.14159265f;

constexpr uint32_t Rgb(int r, int g, int b, int a = 255) {
  return (static_cast<uint32_t>(r) << 24) | (static_cast<uint32_t>(g) << 16) | (static_cast<uint32_t>(b) << 8) |
         static_cast<uint32_t>(a);
}

void Solid(CityLayout& c, float x0, float x1, float y0, float y1, float z0, float z1, uint32_t rgba,
           uint8_t flags = kSolidBoth);
void Patch(CityLayout& c, float x0, float x1, float z0, float z1, uint32_t rgba, float y = 0.012f);

// Copies everything from `src` into `dst`, translated by (dx, dz). Building / bay indices are remapped.
void Merge(CityLayout& dst, const CityLayout& src, float dx, float dz);

// Office tower. h is the full height in metres. pal selects a colour scheme.
void Tower(CityLayout& c, Rng& rng, float cx, float cz, float w, float d, float h, int pal);
// 4-9 storey commercial block with shop fronts and awnings.
void Midrise(CityLayout& c, Rng& rng, float cx, float cz, float w, float d, int floors, int pal);
// Pastel beach hotel / apartment with neon trim. frontDir: +1 front faces +z, -1 faces -z, 2 faces +x, -2 faces -x.
void DecoHotel(CityLayout& c, Rng& rng, float cx, float cz, float w, float d, int floors, int pal, int frontDir);
void Warehouse(CityLayout& c, Rng& rng, float cx, float cz, float w, float d, int pal);
void ContainerStack(CityLayout& c, Rng& rng, float cx, float cz, bool alongX, int cols, int rows);
void Crane(CityLayout& c, float cx, float cz, bool alongX);
// Non-enterable detached house. facing as for DecoHotel.
void SuburbHouse(CityLayout& c, Rng& rng, float cx, float cz, int facing, int styleIdx);
void Palm(CityLayout& c, Rng& rng, float x, float z);
void StreetTree(CityLayout& c, Rng& rng, float x, float z);
void Umbrella(CityLayout& c, float x, float z, uint32_t rgba);
void LifeguardTower(CityLayout& c, float x, float z);
void VolleyballCourt(CityLayout& c, float x, float z);
void Kiosk(CityLayout& c, float x, float z, uint32_t rgba, int facing);
void Gazebo(CityLayout& c, float x, float z);
void Fountain(CityLayout& c, float x, float z);

}  // namespace pf::gen
