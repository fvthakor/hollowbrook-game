#include "world/city_layout.hpp"
#include "core/rng.hpp"
#include "world/building_kit.hpp"
#include "world/city_gen.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <unordered_map>
#include <cstdint>

namespace pf {

namespace {

constexpr float kPi = 3.14159265f;
constexpr uint32_t Rgb(int r, int g, int b, int a = 255) {
  return (static_cast<uint32_t>(r) << 24) | (static_cast<uint32_t>(g) << 16) | (static_cast<uint32_t>(b) << 8) |
         static_cast<uint32_t>(a);
}

struct Rect {
  float x0, x1, z0, z1;
};

bool Inside(const Rect& r, float x, float z, float margin) {
  return x > r.x0 - margin && x < r.x1 + margin && z > r.z0 - margin && z < r.z1 + margin;
}

void Solid(CityLayout& c, float x0, float x1, float y0, float y1, float z0, float z1, uint32_t rgba,
           uint8_t flags = kSolidBoth) {
  SolidBox s;
  s.c = {(x0 + x1) * 0.5f, (y0 + y1) * 0.5f, (z0 + z1) * 0.5f};
  s.h = {(x1 - x0) * 0.5f, (y1 - y0) * 0.5f, (z1 - z0) * 0.5f};
  s.rgba = rgba;
  s.flags = flags;
  c.solids.push_back(s);
}

void Bench(CityLayout& c, float x, float z, bool alongX) {
  const uint32_t wood = Rgb(150, 104, 66), iron = Rgb(52, 56, 62);
  if (alongX) {
    Solid(c, x - 0.9f, x + 0.9f, 0.42f, 0.5f, z - 0.25f, z + 0.25f, wood);
    Solid(c, x - 0.9f, x + 0.9f, 0.5f, 0.95f, z + 0.2f, z + 0.28f, wood);
    Solid(c, x - 0.8f, x - 0.7f, 0.0f, 0.42f, z - 0.2f, z + 0.25f, iron);
    Solid(c, x + 0.7f, x + 0.8f, 0.0f, 0.42f, z - 0.2f, z + 0.25f, iron);
  } else {
    Solid(c, x - 0.25f, x + 0.25f, 0.42f, 0.5f, z - 0.9f, z + 0.9f, wood);
    Solid(c, x + 0.2f, x + 0.28f, 0.5f, 0.95f, z - 0.9f, z + 0.9f, wood);
    Solid(c, x - 0.2f, x + 0.25f, 0.0f, 0.42f, z - 0.8f, z - 0.7f, iron);
    Solid(c, x - 0.2f, x + 0.25f, 0.0f, 0.42f, z + 0.7f, z + 0.8f, iron);
  }
}

HouseStyle Style(int i) {
  HouseStyle s;
  switch (i % 7) {
    case 0: s.wall = Rgb(214, 172, 120); s.roof = Rgb(142, 60, 48); s.door = Rgb(52, 110, 112); s.fabric = Rgb(74, 108, 140); break;
    case 1: s.wall = Rgb(128, 152, 162); s.roof = Rgb(72, 80, 96); s.door = Rgb(184, 74, 58); s.fabric = Rgb(176, 96, 84); break;
    case 2: s.wall = Rgb(196, 124, 92); s.roof = Rgb(88, 66, 58); s.door = Rgb(238, 226, 200); s.fabric = Rgb(98, 130, 98); break;
    case 3: s.wall = Rgb(124, 150, 112); s.roof = Rgb(112, 74, 52); s.door = Rgb(236, 200, 96); s.fabric = Rgb(150, 98, 130); break;
    case 4: s.wall = Rgb(234, 218, 172); s.roof = Rgb(62, 104, 88); s.door = Rgb(150, 62, 52); s.fabric = Rgb(84, 118, 150); break;
    case 5: s.wall = Rgb(156, 108, 76); s.roof = Rgb(62, 46, 40); s.door = Rgb(228, 190, 92); s.fabric = Rgb(170, 70, 60); break;
    default: s.wall = Rgb(206, 96, 74); s.roof = Rgb(70, 74, 84); s.door = Rgb(60, 92, 120); s.fabric = Rgb(210, 170, 92); break;
  }
  s.trim = Rgb(244, 238, 226);
  return s;
}



// ---------------------------------------------------------------------------------------------------
// Hand-built clusters, authored in a local frame and merged into the city at a translation.
// ---------------------------------------------------------------------------------------------------
// Central bus station: plaza, shelter, route board, the coach, a two-row parking area and Marcus's spot.
void BuildStationCluster(CityLayout& c) {
  MissionSites& m = c.mission;
  const uint32_t steel = Rgb(54, 58, 66), glassDark = Rgb(36, 52, 64);

  c.roads.push_back({-28.0f, -22.0f, -11.0f, 12.5f, true, false, false, true});  // station plaza + parking area
  c.roads.push_back({-11.0f, -3.0f, -6.5f, 3.0f, true, false, false, true});     // link to the spine road

  // ---- the coach that brought you in, parked at the plaza edge
  Solid(c, -27.0f, -17.0f, 0.35f, 3.1f, -21.6f, -19.0f, Rgb(42, 120, 142));
  Solid(c, -27.1f, -16.9f, 1.55f, 2.5f, -21.65f, -18.95f, glassDark, kSolidRender);
  Solid(c, -27.0f, -17.0f, 0.9f, 1.1f, -21.65f, -18.95f, Rgb(236, 190, 70), kSolidRender);
  for (float wx : {-25.0f, -19.0f}) {
    Solid(c, wx - 0.5f, wx + 0.5f, 0.0f, 0.9f, -21.7f, -21.4f, steel, kSolidRender);
    Solid(c, wx - 0.5f, wx + 0.5f, 0.0f, 0.9f, -19.2f, -18.9f, steel, kSolidRender);
  }

  // ---- shelter with the real model bench, route board and sign post
  for (float px : {-25.0f, -15.0f})
    for (float pz : {-13.0f, -10.0f}) Solid(c, px - 0.1f, px + 0.1f, 0.0f, 2.7f, pz - 0.1f, pz + 0.1f, steel);
  Solid(c, -25.4f, -14.6f, 2.7f, 2.9f, -13.4f, -9.6f, Rgb(46, 100, 120), kSolidRender);
  Solid(c, -25.0f, -15.0f, 0.5f, 2.4f, -13.1f, -13.0f, Rgb(184, 214, 226), kSolidRender);
  Solid(c, -12.7f, -12.5f, 0.0f, 3.3f, -15.1f, -14.9f, steel);
  Solid(c, -13.6f, -11.6f, 2.4f, 3.3f, -15.2f, -14.8f, Rgb(40, 96, 168), kSolidRender);
  Solid(c, -13.3f, -11.9f, 2.55f, 2.75f, -15.22f, -14.78f, Rgb(244, 244, 240), kSolidRender);
  c.decor.push_back({DecorKind::Bench, {-20.0f, 0.0f, -11.2f}, kPi, 1.15f});
  Solid(c, -21.1f, -18.9f, 0.0f, 0.95f, -11.7f, -10.7f, steel, kSolidCollide);
  c.decor.push_back({DecorKind::PhoneBooth, {-27.0f, 0.0f, -14.0f}, kPi * 0.5f, 1.0f});
  Solid(c, -27.6f, -26.0f, 0.0f, 2.3f, -14.6f, -13.4f, steel, kSolidCollide);
  c.decor.push_back({DecorKind::TrashCan, {-12.4f, 0.0f, -8.4f}, 0.0f, 1.1f});
  Solid(c, -12.8f, -12.0f, 0.0f, 0.85f, -8.8f, -8.0f, steel, kSolidCollide);
  for (float lx : {-26.5f, -12.0f}) {
    c.decor.push_back({DecorKind::Lamp, {lx, 0.0f, -7.2f}, 0.0f, 0.62f});
    Solid(c, lx - 0.2f, lx + 0.2f, 0.0f, 3.7f, -7.4f, -7.0f, steel, kSolidCollide);
  }

  // ---- parking area: two rows of six bays facing the aisle
  const int stationFirst = static_cast<int>(c.bays.size());
  for (int row = 0; row < 2; ++row) {
    for (int i = 0; i < 6; ++i) {
      ParkingBay bay;
      bay.center = {row == 0 ? -25.0f : -14.0f, 0.0f, -4.0f + 2.8f * i};
      bay.headingRad = row == 0 ? -kPi * 0.5f : kPi * 0.5f;
      bay.lot = 0;
      c.bays.push_back(bay);
    }
  }
  auto stationBay = [&](int row, int i) { return stationFirst + row * 6 + i; };
  c.parkedCars.push_back({"city_taxi", stationBay(0, 1)});
  c.parkedCars.push_back({"pickup_truck", stationBay(0, 3)});
  c.parkedCars.push_back({"convertible", stationBay(1, 0)});
  c.parkedCars.push_back({"sedan", stationBay(1, 2)});  // Marcus's car
  c.parkedCars.push_back({"muscle_car", stationBay(1, 4)});

  m.playerStart = {8.25f, 0.2f, -90.0f};
  c.playerSpawn = m.playerStart;
  m.stationMarker = {-19.5f, 0.0f, -15.5f};
  m.marcusPos = {-18.6f, 0.0f, 1.6f};
  m.marcusYaw = kPi;
  m.keysPos = {-16.9f, 0.95f, 1.6f};
}


// Old harbor: yard at the foot of the pier, a warehouse, stacked cargo and the pier itself (local frame: pier base at z=86).
void BuildHarborCluster(CityLayout& c) {
  MissionSites& m = c.mission;
  constexpr float kLakeZ = 86.0f;
  constexpr float kPierDeckY = CityLayout::kPierDeckY;
  const uint32_t steel = Rgb(54, 58, 66);
  (void)steel;

  // ---- old harbor: yard at the foot of the pier, a warehouse and stacked cargo
  c.roads.push_back({-26.0f, 76.0f, -6.5f, 85.9f, true, false, false, true});
  c.roads.push_back({6.5f, 76.0f, 9.0f, 85.9f, true, false, false, true});
  Solid(c, 9.0f, 22.0f, 0.0f, 4.6f, 77.0f, 85.5f, Rgb(122, 98, 78));
  Solid(c, 8.6f, 22.4f, 4.6f, 5.0f, 76.6f, 85.8f, Rgb(70, 64, 62), kSolidRender);
  Solid(c, 8.9f, 9.0f, 0.0f, 3.0f, 80.0f, 83.0f, Rgb(40, 40, 46), kSolidRender);  // roller door
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j <= i; ++j) {
      const float x0 = -24.0f + 1.5f * j + 0.75f * (2 - i), z0 = 78.0f + 1.4f * i;
      Solid(c, x0, x0 + 1.4f, 0.0f, 1.3f, z0, z0 + 1.3f, (i + j) % 2 ? Rgb(176, 132, 84) : Rgb(70, 98, 132));
    }
  Solid(c, -20.0f, -17.5f, 0.0f, 2.4f, 82.5f, 84.5f, Rgb(176, 90, 60));  // shipping container end
  Solid(c, -20.0f, -14.0f, 0.0f, 2.6f, 84.0f, 85.8f, Rgb(176, 90, 60));
  c.decor.push_back({DecorKind::PhoneBooth, {-8.0f, 0.0f, 84.5f}, 0.0f, 1.0f});
  Solid(c, -8.6f, -7.0f, 0.0f, 2.3f, 83.9f, 85.1f, steel, kSolidCollide);
  c.decor.push_back({DecorKind::Lamp, {3.0f, 0.0f, 100.0f}, kPi, 0.62f});
  Solid(c, 2.8f, 3.2f, 0.05f, 3.7f, 99.8f, 100.2f, steel, kSolidCollide);
  c.decor.push_back({DecorKind::Lamp, {-3.0f, 0.0f, 112.0f}, 0.0f, 0.62f});
  Solid(c, -3.2f, -2.8f, 0.05f, 3.7f, 111.8f, 112.2f, steel, kSolidCollide);
  for (int i = 0; i < 4; ++i) c.decor.push_back({DecorKind::Cone, {-5.0f + 3.3f * i, 0.0f, 77.2f}, 0.0f, 1.0f});

  // sea wall along the shore so nothing (cars included) gets shoved into the lake from the yard
  Solid(c, -28.0f, -3.2f, 0.0f, 0.7f, 85.45f, 86.0f, Rgb(120, 118, 112));
  Solid(c, 3.2f, 24.0f, 0.0f, 0.7f, 85.45f, 86.0f, Rgb(120, 118, 112));

  m.harborMarker = {0.0f, 0.0f, 80.0f};
  m.packagePos = {6.8f, 0.9f, 79.5f};  // loading dock of Warehouse 12, a few steps from where you park
  m.gangSpawn[0] = {-3.0f, 0.65f, -6.0f};
  m.gangSpawn[1] = {3.0f, 0.65f, 2.0f};
  m.gangHeading = 0.0f;  // +Z: down the spine road towards the harbor
  m.harborRetry = {-3.5f, 0.65f, 80.0f};
  m.harborRetryHeading = kPi;  // nose pointing back up the spine

  // pier
  Solid(c, -3.0f, 3.0f, -0.3f, kPierDeckY, kLakeZ - 3.0f, 126.0f, Rgb(160, 120, 80));
  for (float pz = kLakeZ; pz <= 124.0f; pz += 6.0f) {
    Solid(c, -3.0f, -2.7f, -3.0f, 0.7f, pz, pz + 0.3f, Rgb(98, 70, 46));
    Solid(c, 2.7f, 3.0f, -3.0f, 0.7f, pz, pz + 0.3f, Rgb(98, 70, 46));
    Solid(c, -3.0f, -2.9f, kPierDeckY, 0.9f, pz, pz + 6.0f, Rgb(176, 138, 96), kSolidRender);
    Solid(c, 2.9f, 3.0f, kPierDeckY, 0.9f, pz, pz + 6.0f, Rgb(176, 138, 96), kSolidRender);
  }
  Solid(c, -3.0f, -2.8f, kPierDeckY, 0.9f, kLakeZ, 126.0f, Rgb(176, 138, 96));
  Solid(c, 2.8f, 3.0f, kPierDeckY, 0.9f, kLakeZ, 126.0f, Rgb(176, 138, 96));
  Solid(c, -3.0f, 3.0f, kPierDeckY, 0.9f, 125.8f, 126.0f, Rgb(176, 138, 96));
  Bench(c, 0.0f, 118.0f, true);
  Solid(c, -0.1f, 0.1f, 0.0f, 2.6f, 123.0f, 123.2f, Rgb(54, 56, 62));
  Solid(c, -0.25f, 0.25f, 2.6f, 2.95f, 122.85f, 123.35f, Rgb(255, 220, 140), kSolidRender);
  // rowboat tied up beside the pier
  Solid(c, -7.0f, -4.8f, -0.55f, 0.2f, 100.0f, 105.5f, Rgb(120, 74, 48));
  Solid(c, -6.8f, -5.0f, -0.2f, 0.25f, 100.4f, 105.1f, Rgb(176, 132, 90), kSolidRender);
}


// Finds the safe house door and places the arrival marker and Marcus's waiting spot.
void FinishSafeHouse(CityLayout& c) {
  MissionSites& m = c.mission;

  // ---- safe house: just outside its front door, and Marcus waiting a few steps inside
  const DoorSpec* door = nullptr;
  for (const auto& d : c.doors)
    if (d.building == m.safeHouse) {
      door = &d;
      break;
    }
  if (door) {
    const float ix = std::cos(door->yawOpen), iz = -std::sin(door->yawOpen);  // inward
    m.safeMarker = {door->hinge.x - ix * 3.2f, 0.0f, door->hinge.z - iz * 3.2f};
    m.marcusOutside = {door->hinge.x - ix * 2.0f - iz * 0.9f, 0.0f, door->hinge.z - iz * 2.0f + ix * 0.9f};
    m.marcusInside = {door->hinge.x + ix * 2.2f - iz * 0.9f, 0.0f, door->hinge.z + iz * 2.2f + ix * 0.9f};
    m.marcusInsideYaw = std::atan2(-ix, -iz);
  }
}


// Market lot with 40 bays, a general store and its pumpkin / crate props (local frame: avenue at x=70).
void BuildMarketCluster(CityLayout& c) {
  Rng rng(0x3A11ULL);
  c.roads.push_back({76.5f, -5.0f, 86.0f, 5.0f, true, false, false, true});    // market entrance
  c.roads.push_back({86.0f, -38.0f, 108.5f, 38.0f, true, false, false, true});  // market lot
  AddHouse(c, HouseKind::Store, "Hollow General Store", 117.0f, 0.0f, 3, false, Style(4));

  const int marketFirst = static_cast<int>(c.bays.size());
  for (int row = 0; row < 2; ++row) {
    const float bx = row == 0 ? 90.6f : 104.6f;
    const float heading = row == 0 ? -kPi * 0.5f : kPi * 0.5f;
    for (int g = 0; g < 2; ++g) {
      for (int i = 0; i < 10; ++i) {
        const float z = (g == 0 ? -1.0f : 1.0f) * (7.8f + 2.8f * i);
        ParkingBay bay;
        bay.center = {bx, 0.0f, z};
        bay.headingRad = heading;
        bay.lot = 0;
        c.bays.push_back(bay);
      }
    }
  }
  // bay index = marketFirst + row*20 + g*10 + i   (i = 0..9 going away from the entrance)
  auto marketBay = [&](int row, int g, int i) { return marketFirst + row * 20 + g * 10 + i; };
  // (row, group, index) of the bays that hold a parked car
  const int occupied[][3] = {{0, 0, 0}, {0, 0, 2}, {0, 0, 5}, {0, 0, 7}, {0, 0, 8}, {0, 1, 1}, {0, 1, 4}, {0, 1, 6},
                             {0, 1, 9}, {1, 0, 1}, {1, 0, 3}, {1, 0, 6}, {1, 0, 9}, {1, 1, 0}, {1, 1, 3}, {1, 1, 6},
                             {1, 1, 8}, {1, 1, 9}};
  const char* specs[] = {"hatchback",  "city_taxi", "muscle_car", "convertible", "wedge_coupe", "hatchback",
                         "pickup_truck", "city_taxi", "muscle_car", "convertible", "hatchback",  "wedge_coupe",
                         "city_taxi",  "muscle_car", "hatchback", "convertible", "pickup_truck", "city_taxi"};
  for (int i = 0; i < 18; ++i) c.parkedCars.push_back({specs[i], marketBay(occupied[i][0], occupied[i][1], occupied[i][2])});

  auto dyn = [&](PropKind k, float x, float z, Vec3 half, float mass) {
    c.dynProps.push_back({k, {x, 0.0f, z}, rng.Range(0.0f, 6.28f), half, mass});
  };
  for (float z : {-34.0f, -12.0f, 12.0f, 34.0f}) dyn(PropKind::Lamp, 87.5f, z, {0.16f, 1.7f, 0.16f}, 38.0f);
  for (float z : {-34.0f, 34.0f}) dyn(PropKind::Lamp, 107.5f, z, {0.16f, 1.7f, 0.16f}, 38.0f);
  dyn(PropKind::TrashCan, 112.0f, -6.0f, {0.3f, 0.45f, 0.3f}, 16.0f);
  for (int i = 0; i < 9; ++i) dyn(PropKind::Pumpkin, 109.3f + (i % 3) * 0.7f, 3.0f + (i / 3) * 0.7f, {0.3f, 0.28f, 0.3f}, 6.0f);
  for (int i = 0; i < 4; ++i) dyn(PropKind::Crate, 110.9f + 0.9f * (i % 2), 5.6f + 0.9f * (i / 2), {0.4f, 0.4f, 0.4f}, 14.0f);
}


// Cafe, garage and a four-bay car port along a street (local frame: street centre line at z=50).
void BuildGarageCluster(CityLayout& c) {
  Rng rng(0x6A2AULL);
  c.roads.push_back({37.0f, 56.5f, 47.0f, 69.5f, false, false, false, true});  // workshop apron
  c.mission.workshopMarker = {42.0f, 0.0f, 74.0f};  // paint bay inside the garage (front wall at z=69.5, opening 4.4 m wide)
  c.mission.workshopDutch = {45.6f, 0.0f, 67.5f};   // Dutch waits on the apron
  c.roads.push_back({12.0f, 56.5f, 24.0f, 66.0f, false, false, false, true});  // carport apron
  c.roads.push_back({12.0f, 65.9f, 24.0f, 71.5f, false, false, false, true});  // carport floor
  AddHouse(c, HouseKind::Cafe, "Lakeside Cafe", -40.0f, 73.0f, 2, false, Style(6));
  AddHouse(c, HouseKind::Workshop, "Hollow Garage", 42.0f, 74.0f, 2, false, Style(1));

  // car port (4 covered bays, nose pointing at the back wall)
  const int carportFirst = static_cast<int>(c.bays.size());
  for (int i = 0; i < 4; ++i) {
    ParkingBay bay;
    bay.center = {13.5f + 3.0f * i, 0.0f, 68.6f};
    bay.headingRad = 0.0f;
    bay.halfW = 1.4f;
    bay.lot = 1;
    bay.covered = true;
    c.bays.push_back(bay);
  }
  c.parkedCars.push_back({"pickup_truck", carportFirst + 1});
  c.parkedCars.push_back({"hatchback", carportFirst + 3});
  for (float px = 12.0f; px <= 24.1f; px += 3.0f) {
    Solid(c, px - 0.14f, px + 0.14f, 0.0f, 2.8f, 66.1f - 0.14f, 66.1f + 0.14f, Rgb(120, 86, 58));
    Solid(c, px - 0.14f, px + 0.14f, 0.0f, 2.8f, 71.1f - 0.14f, 71.1f + 0.14f, Rgb(120, 86, 58));
  }
  Solid(c, 11.7f, 24.3f, 2.8f, 3.0f, 65.7f, 71.6f, Rgb(78, 82, 92), kSolidRender);
  Solid(c, 11.7f, 24.3f, 3.0f, 3.2f, 65.9f, 71.4f, Rgb(160, 70, 56), kSolidRender);
  Solid(c, 12.0f, 24.0f, 0.0f, 2.8f, 71.6f, 71.9f, Rgb(176, 160, 132));

  // (the paint bay inside the garage is kept empty so you can drive in)

  auto dyn = [&](PropKind k, float x, float z, Vec3 half, float mass) {
    c.dynProps.push_back({k, {x, 0.0f, z}, rng.Range(0.0f, 6.28f), half, mass});
  };
  for (int i = 0; i < 4; ++i) dyn(PropKind::Cone, 38.0f + 2.6f * i, 63.5f, {0.18f, 0.3f, 0.18f}, 4.0f);
  for (int i = 0; i < 3; ++i) dyn(PropKind::Cone, 13.5f + 3.2f * i, 60.5f, {0.18f, 0.3f, 0.18f}, 4.0f);
  for (int i = 0; i < 5; ++i) dyn(PropKind::Barrel, 34.5f, 72.0f + 1.0f * i, {0.3f, 0.45f, 0.3f}, 28.0f);
}


// Police station with a forecourt for the cruisers (local frame: avenue at x=0).
void BuildPoliceCluster(CityLayout& c) {

  // ---- police station: east of the spine on the green, with a forecourt for the cruisers
  {
    HouseStyle ps;
    ps.wall = Rgb(124, 140, 170);
    ps.trim = Rgb(238, 240, 246);
    ps.roof = Rgb(40, 52, 88);
    ps.door = Rgb(36, 54, 104);
    ps.paint = Rgb(226, 230, 238);
    ps.fabric = Rgb(36, 54, 104);
    c.policeStation = AddHouse(c, HouseKind::Police, "Hollowbrook Police Station", 45.0f, -27.0f, 3, false, ps);
    c.roads.push_back({26.0f, -34.0f, 40.5f, -20.0f, true, false, false, true});  // forecourt
    c.roads.push_back({6.5f, -29.0f, 26.0f, -25.0f, true, false, false, true});   // link to the spine road
    const int first = static_cast<int>(c.bays.size());
    for (float bz : {-32.4f, -29.6f, -24.4f, -21.6f}) {
      ParkingBay bay;
      bay.center = {37.6f, 0.0f, bz};
      bay.headingRad = -kPi * 0.5f;
      bay.lot = 0;
      c.bays.push_back(bay);
    }
    c.parkedCars.push_back({"police_cruiser", first});
    c.parkedCars.push_back({"police_cruiser", first + 1});
    // sign post
    Solid(c, 38.9f, 39.1f, 0.0f, 2.8f, -36.1f, -35.9f, Rgb(54, 58, 66));
    Solid(c, 37.6f, 40.4f, 2.0f, 3.2f, -36.15f, -35.85f, Rgb(244, 244, 248), kSolidRender);
    Solid(c, 37.6f, 40.4f, 2.0f, 2.4f, -36.2f, -35.8f, Rgb(36, 54, 104), kSolidRender);
    c.mission.policeSpawn = {38.0f, 0.25f, -27.0f};
    c.mission.policeSpawnYaw = -kPi * 0.5f;
  }
}

}  // namespace


namespace {

// Depth inside a rounded box (positive inside), a different radius in each corner.
float RBox(float x, float z, float cx, float cz, float hx, float hz, float rNW, float rNE, float rSE, float rSW) {
  const float px = x - cx, pz = z - cz;
  const float r = pz < 0.0f ? (px < 0.0f ? rNW : rNE) : (px < 0.0f ? rSW : rSE);
  const float qx = std::abs(px) - (hx - r), qz = std::abs(pz) - (hz - r);
  return -(std::hypot(std::max(qx, 0.0f), std::max(qz, 0.0f)) + std::min(std::max(qx, qz), 0.0f) - r);
}

// A gentle, low-frequency wobble (0..18 m) that makes a coast look natural instead of ruler-straight.
float CoastWobble(float x, float z, float phase) {
  return 9.0f + 3.0f * (std::sin(x * 0.031f + z * 0.047f + phase) + std::sin(x * 0.071f - z * 0.053f + 2.0f + phase) +
                        std::sin(z * 0.027f - x * 0.019f + 4.0f + phase));
}

}  // namespace

float CityLayout::LandDepth(float x, float z) {
  // quick reject: nothing but sea outside the world
  if (std::abs(x) > kHalfExtentX + 60.0f || z < kMinZ - 60.0f || z > 700.0f) return -200.0f;

  // main island: downtown in the middle, the straight beach along the south, residential behind (north)
  float d = RBox(x, z, 0.0f, -410.0f, 1150.0f, 740.0f, 420.0f, 380.0f, 200.0f, 180.0f);
  d -= CoastWobble(x, z, 0.0f) * std::clamp((290.0f - z) / 60.0f, 0.0f, 1.0f);
  // marina peninsula sticking out to the south-west
  d = std::max(d, RBox(x, z, -720.0f, 380.0f, 290.0f, 150.0f, 70.0f, 70.0f, 70.0f, 70.0f) - 0.0f);
  // east island (industrial), north-east island (airport), west island (hills and villas)
  d = std::max(d, RBox(x, z, 1750.0f, -550.0f, 400.0f, 450.0f, 160.0f, 160.0f, 160.0f, 160.0f) - CoastWobble(x, z, 1.7f));
  d = std::max(d, RBox(x, z, 1600.0f, -1700.0f, 700.0f, 450.0f, 170.0f, 170.0f, 170.0f, 170.0f) - CoastWobble(x, z, 3.1f));
  d = std::max(d, RBox(x, z, -1800.0f, -550.0f, 450.0f, 450.0f, 220.0f, 220.0f, 220.0f, 220.0f) - CoastWobble(x, z, 4.4f));
  // the lake in Central Park
  d = std::min(d, std::hypot(x, z + 770.0f) - 95.0f);
  return d;
}

float CityLayout::SeabedHeight(float landDepth) {
  if (landDepth >= 0.0f) return kGroundY;
  return kLakeBedY * std::min(1.0f, -landDepth / kBeachRamp);
}

Vec3 CityLayout::NearestLandPoint(float x, float z) {
  const float tx = 0.0f, tz = -40.0f;
  float dx = tx - x, dz = tz - z;
  const float len = std::max(1.0f, std::hypot(dx, dz));
  dx /= len;
  dz /= len;
  float px = x, pz = z;
  for (int i = 0; i < 600 && LandDepth(px, pz) < 8.0f; ++i) {
    px += dx * 2.0f;
    pz += dz * 2.0f;
  }
  return {px, 0.25f, pz};
}

bool CityLayout::IsLandXZ(float x, float z) { return LandDepth(x, z) >= 0.0f; }

bool CityLayout::InBridge(float x, float z, float margin) {
  for (const auto& b : Shared().bridges)
    if (x >= b.x0 - margin && x <= b.x1 + margin && z >= b.z0 - margin && z <= b.z1 + margin) return true;
  return false;
}

bool CityLayout::IsDry(float x, float z, float inland) { return LandDepth(x, z) >= inland || InBridge(x, z, 0.0f); }

Zone CityLayout::ZoneAt(float x, float z) {
  if (x >= 880.0f && x <= 2320.0f && z >= -2170.0f && z <= -1230.0f) return Zone::Airport;
  if (x >= 1330.0f && x <= 2170.0f && z >= -1020.0f && z <= -80.0f) return Zone::Industrial;
  if (x >= -2270.0f && x <= -1330.0f && z >= -1020.0f && z <= -80.0f) return Zone::Residential;  // the west island
  if (z >= 165.0f && x <= -225.0f) return Zone::Marina;
  if (z >= 165.0f && x >= -225.0f) return Zone::OceanBeach;
  if (x >= -350.0f && x <= 350.0f && z >= -955.0f && z <= -585.0f) return Zone::CentralPark;
  if (x >= -440.0f && x <= 440.0f && z >= -385.0f && z < 165.0f) return Zone::Downtown;
  if (x > 440.0f && x <= 1120.0f && z >= -385.0f && z < 165.0f) return Zone::Commercial;
  return Zone::Residential;
}

const char* CityLayout::ZoneName(Zone z) {
  switch (z) {
    case Zone::OceanBeach: return "Ocean Beach";
    case Zone::Downtown: return "Downtown";
    case Zone::Residential: return "Residential District";
    case Zone::CentralPark: return "Central Park";
    case Zone::Marina: return "Marina District";
    case Zone::Industrial: return "Industrial Zone";
    case Zone::Commercial: return "Commercial District";
    case Zone::Airport: return "Airport District";
    default: return "Pacific Bay";
  }
}

bool CityLayout::IsPierXZ(float x, float z) {
  for (int k = 0; k < 2; ++k)
    if (std::abs(x - kPierXs[k]) <= 3.2f && z > kLakeZ - 3.0f && z <= kPierEndZ[k]) return true;
  return false;
}

bool CityLayout::IsWaterXZ(float x, float z) { return !IsLandXZ(x, z) && !IsPierXZ(x, z) && !InBridge(x, z, 0.0f); }

const CityLayout& CityLayout::Shared() {
  static const CityLayout city = Generate();
  return city;
}

float CityLayout::DistToStrip(const RoadStrip& s, float x, float z) {
  const float dx = s.x1 - s.x0, dz = s.z1 - s.z0;
  const float len2 = std::max(1e-3f, dx * dx + dz * dz);
  const float t = std::clamp(((x - s.x0) * dx + (z - s.z0) * dz) / len2, 0.0f, 1.0f);
  return std::hypot(x - (s.x0 + dx * t), z - (s.z0 + dz * t));
}

bool CityLayout::IsStripXZ(float x, float z, float margin) {
  for (const auto& s : Shared().strips)
    if (DistToStrip(s, x, z) <= s.halfWidth + margin) return true;
  return false;
}

// Boulevards are drawn a little higher than the grid pavements (so they cover the crossings cleanly).
float CityLayout::VisualGroundLift(float x, float z) { return IsStripXZ(x, z, kSidewalkWidth) ? 0.085f : 0.05f; }

bool CityLayout::IsRoadXZ(float x, float z) {
  for (const auto& r : Shared().roads) {
    if (x >= r.x0 && x <= r.x1 && z >= r.z0 && z <= r.z1) return true;
  }
  return IsStripXZ(x, z, 0.0f);
}

float CityLayout::GetSurfaceHeightAt(float x, float z) {
  if (IsPierXZ(x, z) && z > kLakeZ) return kPierDeckY;
  if (InBridge(x, z, 0.0f)) return kGroundY;  // the deck is level with the land at both ends
  return SeabedHeight(LandDepth(x, z));
}

std::string CityLayout::GetDistrictName(float x, float z) {
  if (LandDepth(x, z) < -2.0f && !InBridge(x, z, 0.0f)) return "Pacific Bay";
  for (const auto& d : Shared().districts)  // special places inside a district (the bus station)
    if (std::string(d.name) == "Central Bus Station" && x >= d.x0 && x <= d.x1 && z >= d.z0 && z <= d.z1) return d.name;
  return ZoneName(ZoneAt(x, z));
}

Vec3 CityLayout::NextRoadWaypoint(const Vec3& from, const Vec3& to) const {
  const int NX = static_cast<int>(gridXs.size()), NZ = static_cast<int>(gridZs.size());
  if (NX < 2 || NZ < 2 || roadNodes.size() < static_cast<size_t>(NX * NZ)) return to;
  auto nearestLine = [](const std::vector<float>& lines, float v, float tol) {
    int best = -1;
    float bd = tol;
    for (size_t i = 0; i < lines.size(); ++i)
      if (std::abs(lines[i] - v) < bd) {
        bd = std::abs(lines[i] - v);
        best = static_cast<int>(i);
      }
    return best;
  };
  auto nearestIdx = [](const std::vector<float>& lines, float v) {
    int best = 0;
    for (size_t i = 1; i < lines.size(); ++i)
      if (std::abs(lines[i] - v) < std::abs(lines[static_cast<size_t>(best)] - v)) best = static_cast<int>(i);
    return best;
  };
  // goal = the junction nearest the target that really has roads (grid junctions in the sea have none)
  int goal = nearestIdx(gridZs, to.z) * NX + nearestIdx(gridXs, to.x);
  if (roadNodes[static_cast<size_t>(goal)].neighbors.empty()) {
    float bestD = 1e30f;
    for (const auto& n : roadNodes) {
      if (n.neighbors.empty()) continue;
      const float d = (n.pos.x - to.x) * (n.pos.x - to.x) + (n.pos.z - to.z) * (n.pos.z - to.z);
      if (d < bestD) {
        bestD = d;
        goal = n.id;
      }
    }
  }
  // hop distance to the goal junction over the street grid
  std::vector<int> dist(roadNodes.size(), -1);
  std::vector<int> queue{goal};
  dist[static_cast<size_t>(goal)] = 0;
  for (size_t qi = 0; qi < queue.size(); ++qi)
    for (int nb : roadNodes[static_cast<size_t>(queue[qi])].neighbors)
      if (dist[static_cast<size_t>(nb)] < 0) {
        dist[static_cast<size_t>(nb)] = dist[static_cast<size_t>(queue[qi])] + 1;
        queue.push_back(nb);
      }
  auto node = [&](int i, int j) { return std::clamp(j, 0, NZ - 1) * NX + std::clamp(i, 0, NX - 1); };
  auto better = [&](int u, int v) {  // the candidate junction that is closer to the goal (unreachable = worst)
    constexpr int kFar = 1 << 28;
    const int du = dist[static_cast<size_t>(u)] < 0 ? kFar : dist[static_cast<size_t>(u)];
    const int dv = dist[static_cast<size_t>(v)] < 0 ? kFar : dist[static_cast<size_t>(v)];
    if (du != dv) return du < dv ? u : v;
    const auto& pu = roadNodes[static_cast<size_t>(u)].pos;
    const auto& pv = roadNodes[static_cast<size_t>(v)].pos;
    return std::hypot(pu.x - to.x, pu.z - to.z) <= std::hypot(pv.x - to.x, pv.z - to.z) ? u : v;
  };
  constexpr float kOnRoad = 9.0f;
  const int ix = nearestLine(gridXs, from.x, kOnRoad), iz = nearestLine(gridZs, from.z, kOnRoad);
  int chosen = -1;
  if (ix >= 0 && iz >= 0) {  // at a junction: take the neighbouring junction nearest the goal
    const int here = node(ix, iz);
    if (here == goal || roadNodes[static_cast<size_t>(here)].neighbors.empty()) return to;
    chosen = roadNodes[static_cast<size_t>(here)].neighbors.front();
    for (int nb : roadNodes[static_cast<size_t>(here)].neighbors) chosen = better(chosen, nb);
  } else if (ix >= 0) {  // on a north-south avenue: the junctions before and after
    int j = 0;
    while (j + 1 < NZ && gridZs[static_cast<size_t>(j + 1)] <= from.z) ++j;
    chosen = better(node(ix, j), node(ix, j + 1));
  } else if (iz >= 0) {  // on an east-west street
    int i = 0;
    while (i + 1 < NX && gridXs[static_cast<size_t>(i + 1)] <= from.x) ++i;
    chosen = better(node(i, iz), node(i + 1, iz));
  } else {  // off the grid (a lot, the yard, a pavement): head for the nearest junction
    chosen = node(nearestIdx(gridXs, from.x), nearestIdx(gridZs, from.z));
  }
  if (dist[static_cast<size_t>(chosen)] < 0) return to;  // cut off from the goal (e.g. across the bay)
  const Vec3& p = roadNodes[static_cast<size_t>(chosen)].pos;
  if (chosen == goal && std::hypot(p.x - from.x, p.z - from.z) < 24.0f) return to;
  return p;
}

int CityLayout::BuildingAt(float x, float z, float margin) const {
  for (size_t i = 0; i < buildings.size(); ++i) {
    const auto& b = buildings[i];
    if (x > b.minX + margin && x < b.maxX - margin && z > b.minZ + margin && z < b.maxZ - margin) {
      return static_cast<int>(i);
    }
  }
  return -1;
}


// ====================================================================================== the big city
CityLayout CityLayout::Generate() {
  CityLayout c;
  Rng rng(0xB0110B2ULL);
  const float R = kRoadHalfWidth, SW = kSidewalkWidth;
  const float off = R + SW * 0.5f;  // centre of the pavement
  constexpr int NX = 41, NZ = 23;  // 110 m blocks over the whole world; the coast decides where roads really exist
  for (int i = 0; i < NX; ++i) c.gridXs.push_back(-2200.0f + 110.0f * static_cast<float>(i));
  for (int j = 0; j < NZ; ++j) c.gridZs.push_back(-2145.0f + 110.0f * static_cast<float>(j));
  const float gx0 = c.gridXs.front(), gx1 = c.gridXs.back(), gz0 = c.gridZs.front(), gz1 = c.gridZs.back();

  // ------------------------------------------------------------------ bridges between the islands
  // (deck rectangles; the coast function is checked at their ends by a test)
  c.bridges = {{-1400.0f, -505.5f, -1110.0f, -484.5f, true, "West Bridge"},
               {1110.0f, -505.5f, 1400.0f, -484.5f, true, "East Bridge"},
               {979.5f, -1290.0f, 1000.5f, -1040.0f, false, "Airport Bridge"},
               {1749.5f, -1290.0f, 1770.5f, -975.0f, false, "Freight Bridge"}};
  // bridge geometry: a solid deck (top at ground level, so the road meets the land with no step), crash rails and pylons
  // standing in the water. Rails and pylons only where there really is water under the deck.
  for (const auto& b : c.bridges) {
    const bool along = !b.eastWest;  // true: the deck runs along z
    Solid(c, b.x0, b.x1, -0.9f, 0.0f, b.z0, b.z1, Rgb(150, 148, 142), kSolidBoth);
    const float lo = along ? b.z0 : b.x0, hi = along ? b.z1 : b.x1;
    const float fixedLo = along ? b.x0 : b.z0, fixedHi = along ? b.x1 : b.z1;
    auto overWater = [&](float t) {
      const float mid = 0.5f * (fixedLo + fixedHi);
      return LandDepth(along ? mid : t, along ? t : mid) < -3.0f;
    };
    for (float t = lo; t < hi; t += 4.0f) {
      const float t1 = std::min(hi, t + 4.0f);
      if (!overWater(0.5f * (t + t1))) continue;
      for (int side = 0; side < 2; ++side) {
        const float f0 = side == 0 ? fixedLo : fixedHi - 0.3f, f1 = side == 0 ? fixedLo + 0.3f : fixedHi;
        if (along) Solid(c, f0, f1, 0.0f, 1.0f, t, t1, Rgb(190, 186, 176), kSolidBoth);
        else Solid(c, t, t1, 0.0f, 1.0f, f0, f1, Rgb(190, 186, 176), kSolidBoth);
      }
    }
    for (float t = lo + 12.0f; t < hi - 8.0f; t += 30.0f) {
      if (!overWater(t)) continue;
      for (int side = 0; side < 2; ++side) {
        const float f = side == 0 ? fixedLo + 3.0f : fixedHi - 3.0f;
        if (along) Solid(c, f - 0.7f, f + 0.7f, kLakeBedY - 0.5f, -0.9f, t - 0.7f, t + 0.7f, Rgb(118, 116, 110), kSolidBoth);
        else Solid(c, t - 0.7f, t + 0.7f, kLakeBedY - 0.5f, -0.9f, f - 0.7f, f + 0.7f, Rgb(118, 116, 110), kSolidBoth);
      }
    }
  }
  auto onBridge = [&](float x, float z) {
    for (const auto& b : c.bridges)
      if (x >= b.x0 && x <= b.x1 && z >= b.z0 && z <= b.z1) return true;
    return false;
  };
  auto dry = [&](float x, float z, float inland) { return LandDepth(x, z) >= inland || onBridge(x, z); };
  // open ground (no street grid): the park and the airport; they get their own roads and paths
  auto noGrid = [&](float x, float z) {
    return (x > -322.0f && x < 322.0f && z > -927.0f && z < -613.0f) || (x > 1040.0f && x < 2260.0f && z > -2110.0f && z < -1400.0f);
  };

  // ------------------------------------------------------------------ roads (avenues N-S, streets E-W), only where there is land
  // A line is cut into the stretches that are at least 14 m inland, so roads stop at the coast and a bay can split one.
  auto landRuns = [&](bool vertical, float fixed, float lo, float hi) {
    std::vector<std::pair<float, float>> runs;
    const int steps = std::max(1, static_cast<int>(std::ceil((hi - lo) / 2.0f)));
    bool in = false;
    float start = lo, lastOk = lo;
    for (int k = 0; k <= steps; ++k) {
      const float t = std::min(hi, lo + 2.0f * static_cast<float>(k));
      const float lx = vertical ? fixed : t, lz = vertical ? t : fixed;
      const bool ok = dry(lx, lz, 14.0f) && !noGrid(lx, lz);
      if (ok) {
        if (!in) { in = true; start = t; }
        lastOk = t;
      } else if (in) {
        in = false;
        if (lastOk - start > 20.0f) runs.push_back({start, lastOk});
      }
    }
    if (in && lastOk - start > 20.0f) runs.push_back({start, lastOk});
    return runs;
  };
  for (int j = 0; j < NZ; ++j) {
    const float zj = c.gridZs[static_cast<size_t>(j)];
    for (const auto& run : landRuns(false, zj, gx0 - R, gx1 + R)) c.roads.push_back({run.first, zj - R, run.second, zj + R, true, true, true, false});
  }
  for (int i = 0; i < NX; ++i) {
    const float xi = c.gridXs[static_cast<size_t>(i)];
    for (const auto& run : landRuns(true, xi, gz0 - R, xi == -330.0f ? 322.0f : gz1 + R)) c.roads.push_back({xi - R, run.first, xi + R, run.second, false, true, true, false});
  }
  std::vector<char> nodeOk(static_cast<size_t>(NX * NZ), 0);  // junction sits on land with room for its pavements
  for (int j = 0; j < NZ; ++j)
    for (int i = 0; i < NX; ++i)
      nodeOk[static_cast<size_t>(j * NX + i)] = dry(c.gridXs[static_cast<size_t>(i)], c.gridZs[static_cast<size_t>(j)], 16.0f) &&
                                                  !noGrid(c.gridXs[static_cast<size_t>(i)], c.gridZs[static_cast<size_t>(j)]);
  auto roadOnLand = [&](float xa, float za, float xb, float zb) {  // the whole stretch between two junctions is dry
    for (int k = 0; k <= 25; ++k) {
      const float t = static_cast<float>(k) / 25.0f;
      if (!dry(xa + (xb - xa) * t, za + (zb - za) * t, 12.0f)) return false;
    }
    return true;
  };

  // traffic graph: every junction, linked to its four neighbours
  auto link = [](std::vector<RoadWayNode>& g, int a, int b) {
    g[static_cast<size_t>(a)].neighbors.push_back(b);
    g[static_cast<size_t>(b)].neighbors.push_back(a);
  };
  for (int j = 0; j < NZ; ++j)
    for (int i = 0; i < NX; ++i)
      c.roadNodes.push_back({j * NX + i, {c.gridXs[static_cast<size_t>(i)], 0.0f, c.gridZs[static_cast<size_t>(j)]}, {}});
  for (int j = 0; j < NZ; ++j)
    for (int i = 0; i < NX; ++i) {
      if (!nodeOk[static_cast<size_t>(j * NX + i)]) continue;
      auto gx = [&](int k) { return c.gridXs[static_cast<size_t>(k)]; };
      auto gz = [&](int k) { return c.gridZs[static_cast<size_t>(k)]; };
      if (i + 1 < NX && nodeOk[static_cast<size_t>(j * NX + i + 1)] && roadOnLand(gx(i), gz(j), gx(i + 1), gz(j)))
        link(c.roadNodes, j * NX + i, j * NX + i + 1);
      if (j + 1 < NZ && nodeOk[static_cast<size_t>((j + 1) * NX + i)] && roadOnLand(gx(i), gz(j), gx(i), gz(j + 1)))
        link(c.roadNodes, j * NX + i, (j + 1) * NX + i);
    }

  // diagonal boulevards: straight roads at an angle that cut through the grid, so the city is not just a chessboard
  c.strips = {{-550.0f, 120.0f, -110.0f, -330.0f, 8.5f, "Westgate Diagonal"},
              {550.0f, 165.0f, 110.0f, -275.0f, 8.5f, "Eastgate Diagonal"},
              {-220.0f, 275.0f, 110.0f, 165.0f, 8.5f, "Seaview Diagonal"},
              {440.0f, 275.0f, 220.0f, 55.0f, 8.5f, "Marina Diagonal"}};
  {
    struct Cut { int a, b; float u; int node; };
    std::vector<Cut> cuts;
    std::vector<std::vector<std::pair<float, int>>> stripHits(c.strips.size());
    auto gridNode = [&](int i, int j) { return j * NX + i; };
    for (size_t si = 0; si < c.strips.size(); ++si) {
      const RoadStrip& st = c.strips[si];
      const float dx = st.x1 - st.x0, dz = st.z1 - st.z0;
      auto handle = [&](float t, float x, float z, int a, int b, float dA, float dB) {
        int node;
        if (dA < 10.0f) { if (!nodeOk[static_cast<size_t>(a)]) return; node = a; }
        else if (dB < 10.0f) { if (!nodeOk[static_cast<size_t>(b)]) return; node = b; }
        else {
          node = static_cast<int>(c.roadNodes.size());
          c.roadNodes.push_back({node, {x, 0.0f, z}, {}});
          cuts.push_back({a, b, dA / (dA + dB), node});
        }
        stripHits[si].push_back({t, node});
      };
      for (int i = 0; i < NX; ++i) {  // crossings with the N-S avenues
        const float gx = c.gridXs[static_cast<size_t>(i)];
        if (std::abs(dx) < 1e-3f) continue;
        const float t = (gx - st.x0) / dx;
        if (t < -1e-4f || t > 1.0001f) continue;
        const float z = st.z0 + t * dz;
        if (z < gz0 - 1.0f || z > gz1 + 1.0f) continue;
        int j = 0;
        while (j + 2 < NZ && c.gridZs[static_cast<size_t>(j + 1)] <= z) ++j;
        handle(t, gx, z, gridNode(i, j), gridNode(i, j + 1), z - c.gridZs[static_cast<size_t>(j)], c.gridZs[static_cast<size_t>(j + 1)] - z);
      }
      for (int j = 0; j < NZ; ++j) {  // crossings with the E-W streets
        const float gz = c.gridZs[static_cast<size_t>(j)];
        if (std::abs(dz) < 1e-3f) continue;
        const float t = (gz - st.z0) / dz;
        if (t < -1e-4f || t > 1.0001f) continue;
        const float x = st.x0 + t * dx;
        if (x < gx0 - 1.0f || x > gx1 + 1.0f) continue;
        int i = 0;
        while (i + 2 < NX && c.gridXs[static_cast<size_t>(i + 1)] <= x) ++i;
        handle(t, x, gz, gridNode(i, j), gridNode(i + 1, j), x - c.gridXs[static_cast<size_t>(i)], c.gridXs[static_cast<size_t>(i + 1)] - x);
      }
    }
    // split each cut grid edge into a chain a -> cuts... -> b
    std::map<std::pair<int, int>, std::vector<Cut>> byEdge;
    for (const auto& ct : cuts) byEdge[{ct.a, ct.b}].push_back(ct);
    auto unlink = [&](int a, int b) {
      auto& na = c.roadNodes[static_cast<size_t>(a)].neighbors;
      auto& nb = c.roadNodes[static_cast<size_t>(b)].neighbors;
      na.erase(std::remove(na.begin(), na.end(), b), na.end());
      nb.erase(std::remove(nb.begin(), nb.end(), a), nb.end());
    };
    auto linked = [&](int a, int b) {
      const auto& na = c.roadNodes[static_cast<size_t>(a)].neighbors;
      return std::find(na.begin(), na.end(), b) != na.end();
    };
    for (auto& [edge, list] : byEdge) {
      std::sort(list.begin(), list.end(), [](const Cut& l, const Cut& r) { return l.u < r.u; });
      unlink(edge.first, edge.second);
      int prev = edge.first;
      const bool aOk = nodeOk[static_cast<size_t>(edge.first)], bOk = nodeOk[static_cast<size_t>(edge.second)];
      for (size_t k = 0; k < list.size(); ++k) {
        if (k > 0 || aOk) link(c.roadNodes, prev, list[k].node);
        prev = list[k].node;
      }
      if (bOk) link(c.roadNodes, prev, edge.second);
    }
    for (auto& hits : stripHits) {
      std::sort(hits.begin(), hits.end());
      for (size_t k = 1; k < hits.size(); ++k) {
        const int a = hits[k - 1].second, b = hits[k].second;
        if (a != b && !linked(a, b)) link(c.roadNodes, a, b);
      }
    }
  }

  // pedestrian graph: four pavement corners at every junction, plus the boardwalk
  for (int j = 0; j < NZ; ++j)
    for (int i = 0; i < NX; ++i) {
      const float x = c.gridXs[static_cast<size_t>(i)], z = c.gridZs[static_cast<size_t>(j)];
      const float cx4[4] = {x - off, x + off, x + off, x - off}, cz4[4] = {z - off, z - off, z + off, z + off};
      for (int k = 0; k < 4; ++k) c.sidewalkNodes.push_back({(j * NX + i) * 4 + k, {cx4[k], 0.0f, cz4[k]}, {}});
    }
  auto sn = [&](int i, int j, int k) { return (j * NX + i) * 4 + k; };
  auto walkLink = [&](int a, int b) {  // pavement link only where both ends and the stretch between are dry
    const Vec3 pa = c.sidewalkNodes[static_cast<size_t>(a)].pos, pb = c.sidewalkNodes[static_cast<size_t>(b)].pos;
    for (int k = 0; k <= 20; ++k) {
      const float t = static_cast<float>(k) / 20.0f;
      {
        const float qx = pa.x + (pb.x - pa.x) * t, qz = pa.z + (pb.z - pa.z) * t;
        if (!dry(qx, qz, 7.0f) || noGrid(qx, qz)) return;
      }
    }
    link(c.sidewalkNodes, a, b);
  };
  for (int j = 0; j < NZ; ++j)
    for (int i = 0; i < NX; ++i) {
      for (int k = 0; k < 4; ++k) walkLink(sn(i, j, k), sn(i, j, (k + 1) % 4));
      if (i + 1 < NX) {
        walkLink(sn(i, j, 1), sn(i + 1, j, 0));
        walkLink(sn(i, j, 2), sn(i + 1, j, 3));
      }
      if (j + 1 < NZ) {
        walkLink(sn(i, j, 2), sn(i, j + 1, 1));
        walkLink(sn(i, j, 3), sn(i, j + 1, 0));
      }
    }
  {
    const int base = static_cast<int>(c.sidewalkNodes.size());
    for (int i = 0; i < NX; ++i) c.sidewalkNodes.push_back({base + i, {c.gridXs[static_cast<size_t>(i)], 0.0f, 291.0f}, {}});
    for (int i = 0; i < NX; ++i) {
      if (i + 1 < NX) walkLink(base + i, base + i + 1);
      walkLink(base + i, sn(i, NZ - 1, 3));
      walkLink(base + i, sn(i, NZ - 1, 2));
    }
  }

  // ------------------------------------------------------------------ reserved rectangles (hand-built clusters)
  std::vector<Rect> reserved;
  auto hit = [&](float x0, float x1, float z0, float z1, float m) {
    for (const auto& r : reserved)
      if (x0 - m < r.x1 && x1 + m > r.x0 && z0 - m < r.z1 && z1 + m > r.z0) return true;
    return false;
  };
  auto cluster = [&](void (*fn)(CityLayout&), float dx, float dz) {
    CityLayout s;
    fn(s);
    gen::Merge(c, s, dx, dz);
  };
  reserved.push_back({-254.0f, -212.0f, -138.0f, -90.0f});  // bus station
  reserved.push_back({340.0f, 396.0f, -152.0f, -66.0f});    // market lot + general store
  reserved.push_back({-54.0f, 74.0f, 56.0f, 94.0f});        // cafe, garage, carport
  reserved.push_back({222.0f, 290.0f, -14.0f, 14.0f});      // police station
  reserved.push_back({-364.0f, -296.0f, 314.0f, 380.0f});   // harbor yard + pier
  reserved.push_back({258.0f, 292.0f, -204.0f, -178.0f});   // the safe house lot

  for (const auto& st : c.strips) {  // keep the boulevards clear of buildings
    const float len = std::hypot(st.x1 - st.x0, st.z1 - st.z0), cr = st.halfWidth + SW + 5.0f;
    for (float d = 0.0f; d <= len; d += 5.0f) {
      const float px = st.x0 + (st.x1 - st.x0) * d / len, pz = st.z0 + (st.z1 - st.z0) * d / len;
      reserved.push_back({px - cr, px + cr, pz - cr, pz + cr});
    }
  }

  cluster(&BuildStationCluster, -220.0f, -110.0f);
  cluster(&BuildHarborCluster, -330.0f, 244.0f);
  cluster(&BuildMarketCluster, 260.0f, -110.0f);
  cluster(&BuildGarageCluster, 0.0f, 5.0f);
  cluster(&BuildPoliceCluster, 220.0f, 27.0f);
  c.mission.playerStart = {-211.75f, 0.2f, -340.0f};
  c.playerSpawn = c.mission.playerStart;
  c.mission.gangSpawn[0] = {-335.5f, 0.65f, 130.0f};  // ~190 m up the avenue: 12-15 s head start
  c.mission.gangSpawn[1] = {-324.5f, 0.65f, 146.0f};
  c.mission.gangHeading = 0.0f;  // +Z: down the avenue towards the harbor
  // the harbor approach: the avenue carries on as a spur road to the yard at the foot of the pier
  c.roads.push_back({-336.5f, 281.5f, -323.5f, 322.0f, false, true, true, false});

  // ------------------------------------------------------------------ ground: beach, boardwalk, quay
  const float hx = kHalfExtentX;
  // (the sand itself is painted by the ground renderer from the coast distance)
  (void)hx;
  gen::Patch(c, -225.0f, 940.0f, 285.0f, 296.0f, Rgb(176, 134, 92), 0.016f);          // boardwalk
  gen::Patch(c, -225.0f, 940.0f, 295.5f, 296.5f, Rgb(120, 90, 62), 0.017f);           // its edge beam
  gen::Patch(c, -470.0f, -225.0f, 283.0f, kLakeZ, Rgb(150, 148, 142), 0.016f);        // concrete quay
  gen::Patch(c, -470.0f, -225.0f, 283.0f, 284.0f, Rgb(96, 96, 96), 0.017f);

  // ------------------------------------------------------------------ blocks
  static const char* const kMap[6] = {"SSSSPPSSSS", "SSSMMMMSSS", "SSXDDDDMXM", "MMMDDDDXMM", "IIIMXXMBBB", "IIIMMBBBBB"};
  const uint32_t lawn = Rgb(112, 150, 78), plaza = Rgb(184, 182, 176), tar = Rgb(88, 90, 96), sandyPlaza = Rgb(222, 208, 176);
  int enterIdx = 0, styleIdx = 0;
  struct Def {
    HouseKind kind;
    const char* name;
  };
  static const Def kEnter[] = {
      {HouseKind::Cottage, "Maple Cottage"}, {HouseKind::Family, "Birch House"},  {HouseKind::Cabin, "Fox Cabin"},
      {HouseKind::Cottage, "Rowan Cottage"}, {HouseKind::Family, "Elm House"},    {HouseKind::Cabin, "Alder Cabin"},
      {HouseKind::Cottage, "Willow Cottage"}, {HouseKind::Family, "Cedar House"}, {HouseKind::Cabin, "Spruce Cabin"},
      {HouseKind::Cottage, "Hazel Cottage"}, {HouseKind::Family, "Linden House"}, {HouseKind::Cabin, "Pine Cabin"},
      {HouseKind::Cottage, "Ash Cottage"},   {HouseKind::Family, "Oak House"},    {HouseKind::Cabin, "Cypress Cabin"},
      {HouseKind::Cottage, "Juniper Cottage"}, {HouseKind::Family, "Aspen House"}, {HouseKind::Cabin, "Larch Cabin"},
      {HouseKind::Cottage, "Sorrel Cottage"}, {HouseKind::Family, "Poplar House"}, {HouseKind::Cabin, "Yew Cabin"},
      {HouseKind::Cottage, "Laurel Cottage"}, {HouseKind::Family, "Beech House"}, {HouseKind::Cabin, "Rowan Cabin"}};
  const int kEnterCount = static_cast<int>(sizeof(kEnter) / sizeof(kEnter[0]));
  int safeHouseIdx = -1;

  auto scatterTrees = [&](float x0, float x1, float z0, float z1, int count, bool palms) {
    for (int a = 0; a < count * 4 && count > 0; ++a) {
      const float x = rng.Range(x0, x1), z = rng.Range(z0, z1);
      if (hit(x - 2, x + 2, z - 2, z + 2, 2.0f)) continue;
      bool close = false;
      for (size_t t = c.trees.size(); t-- > 0 && t + 60 > c.trees.size();) {
        const float dx = c.trees[t].base.x - x, dz = c.trees[t].base.z - z;
        if (dx * dx + dz * dz < 6.0f * 6.0f) {
          close = true;
          break;
        }
      }
      if (close) continue;
      if (palms) gen::Palm(c, rng, x, z);
      else if (rng.Next01() < 0.35f) {
        TreeSpec t;
        t.base = {x, 0.0f, z};
        t.kind = 0;
        t.height = rng.Range(7.0f, 11.0f);
        t.radius = rng.Range(1.8f, 2.8f);
        t.rgba = Rgb(40 + rng.IntRange(0, 14), 90 + rng.IntRange(0, 16), 60 + rng.IntRange(0, 8));
        c.trees.push_back(t);
      } else gen::StreetTree(c, rng, x, z);
      if (--count == 0) break;
    }
  };

  // which kind of block sits at (i,j): the hand-planned original district keeps its map, everything else follows the zone
  auto blockType = [&](int i, int j) -> char {
    if (i >= 15 && i <= 24 && j >= 16 && j <= 21) return kMap[j - 16][i - 15];
    const float bx = 0.5f * (c.gridXs[static_cast<size_t>(i)] + c.gridXs[static_cast<size_t>(i + 1)]);
    const float bz = 0.5f * (c.gridZs[static_cast<size_t>(j)] + c.gridZs[static_cast<size_t>(j + 1)]);
    const float h = static_cast<float>(((i * 73856093) ^ (j * 19349663)) & 1023) / 1023.0f;
    switch (ZoneAt(bx, bz)) {
      case Zone::Downtown: return (std::abs(bx) < 330.0f && bz > -280.0f && bz < 115.0f) ? 'D' : 'M';
      case Zone::Commercial: return 'C';
      case Zone::Residential: return h < 0.5f ? 'S' : (h < 0.8f ? 'A' : 'V');
      case Zone::Marina: return 'W';
      case Zone::OceanBeach: return 'B';
      case Zone::Industrial: return 'F';
      default: return '.';  // the park and the airport are built by hand
    }
  };
  for (int pass = 0; pass < 2; ++pass)  // the original district first, so the enterable houses stay near the start
  for (int j = 0; j < NZ - 1; ++j) {
    for (int i = 0; i < NX - 1; ++i) {
      const bool original = i >= 15 && i <= 24 && j >= 16 && j <= 21;
      if (original != (pass == 0)) continue;
      char type = blockType(i, j);
      if (type == '.') continue;
      const float x0 = c.gridXs[static_cast<size_t>(i)] + R + SW + 4.0f, x1 = c.gridXs[static_cast<size_t>(i + 1)] - R - SW - 4.0f;
      const float z0 = c.gridZs[static_cast<size_t>(j)] + R + SW + 4.0f, z1 = c.gridZs[static_cast<size_t>(j + 1)] - R - SW - 4.0f;
      const float cxm = 0.5f * (x0 + x1), czm = 0.5f * (z0 + z1);
      {  // a block that hangs over the coast or the bay is left out (the sea takes it)
        bool onLand = true;
        for (float bx : {x0 - 4.0f, x1 + 4.0f})
          for (float bz : {z0 - 4.0f, z1 + 4.0f})
            if (LandDepth(bx, bz) < 10.0f || noGrid(bx, bz)) onLand = false;
        if (!onLand) continue;
      }
      // (first pass of the new letters: they reuse the existing block recipes; district detail comes next)
      if (type == 'A' || type == 'C') type = 'M';
      else if (type == 'V') type = 'S';
      else if (type == 'F' || type == 'W') type = 'I';
      if (type == 'S') {
        gen::Patch(c, x0 - 4.0f, x1 + 4.0f, z0 - 4.0f, z1 + 4.0f, lawn, 0.008f);
        const float lotW = (x1 - x0) / 3.0f;
        for (int row = 0; row < 2; ++row)
          for (int l = 0; l < 3; ++l) {
            const float lx = x0 + lotW * (static_cast<float>(l) + 0.5f);
            const float lz = row == 0 ? z0 + 12.0f : z1 - 12.0f;
            const int facing = row == 0 ? -1 : 1;
            const bool enter = (row == 0 && l == 1) || (row == 1 && l == 0 && ((i + j) % 2 == 0));
            if (hit(lx - 9, lx + 9, lz - 9, lz + 9, 1.0f)) continue;
            if (enter && enterIdx < 60) {
              const Def& d = kEnter[enterIdx % kEnterCount];
              const int idx = AddHouse(c, d.kind, d.name, lx, lz, row == 0 ? 2 : 0, ((i + l) % 2) == 1, Style(styleIdx++));
              ++enterIdx;
              (void)idx;
            } else {
              gen::SuburbHouse(c, rng, lx, lz, facing, styleIdx++);
            }
          }
        scatterTrees(x0, x1, z0 + 26.0f, z1 - 26.0f, 9, false);
        if (rng.Next01() < 0.4f) gen::Patch(c, cxm - 5.0f, cxm + 5.0f, czm - 3.0f, czm + 3.0f, Rgb(76, 156, 196), 0.02f);  // pool
      } else if (type == 'D') {
        gen::Patch(c, x0 - 4.0f, x1 + 4.0f, z0 - 4.0f, z1 + 4.0f, plaza, 0.012f);
        for (int sx = 0; sx < 2; ++sx)
          for (int sz = 0; sz < 2; ++sz) {
            const float w = rng.Range(28.0f, 36.0f), d = rng.Range(28.0f, 36.0f);
            const float tx = sx == 0 ? x0 + 19.5f : x1 - 19.5f, tz = sz == 0 ? z0 + 19.5f : z1 - 19.5f;
            if (hit(tx - w * 0.5f, tx + w * 0.5f, tz - d * 0.5f, tz + d * 0.5f, 3.0f)) continue;
            if (rng.Next01() < 0.1f) {
              gen::Fountain(c, tx, tz);
              continue;
            }
            const float cd = std::hypot(tx - 55.0f, tz + 55.0f);
            float h = (38.0f + 82.0f * std::exp(-(cd / 250.0f) * (cd / 250.0f))) * rng.Range(0.7f, 1.15f) + rng.Range(0.0f, 10.0f);
            h = std::min(h, 128.0f);
            gen::Tower(c, rng, tx, tz, w, d, h, rng.IntRange(0, 5));
          }
      } else if (type == 'M') {
        gen::Patch(c, x0 - 4.0f, x1 + 4.0f, z0 - 4.0f, z1 + 4.0f, plaza, 0.012f);
        for (int sx = 0; sx < 2; ++sx)
          for (int sz = 0; sz < 2; ++sz) {
            const float w = rng.Range(30.0f, 38.0f), d = rng.Range(30.0f, 38.0f);
            const float tx = sx == 0 ? x0 + 19.5f : x1 - 19.5f, tz = sz == 0 ? z0 + 19.5f : z1 - 19.5f;
            if (hit(tx - w * 0.5f, tx + w * 0.5f, tz - d * 0.5f, tz + d * 0.5f, 3.0f)) continue;
            if (rng.Next01() < 0.2f) {
              scatterTrees(tx - 12.0f, tx + 12.0f, tz - 12.0f, tz + 12.0f, 3, false);
              continue;
            }
            gen::Midrise(c, rng, tx, tz, w, d, rng.IntRange(4, 9), rng.IntRange(0, 5));
          }
      } else if (type == 'B') {
        gen::Patch(c, x0 - 4.0f, x1 + 4.0f, z0 - 4.0f, z1 + 4.0f, sandyPlaza, 0.012f);
        const float lotW = (x1 - x0) / 3.0f;
        for (int row = 0; row < 2; ++row)
          for (int l = 0; l < 3; ++l) {
            const float tx = x0 + lotW * (static_cast<float>(l) + 0.5f);
            const float d = 26.0f, w = lotW - 3.0f;
            const float tz = row == 0 ? z0 + 3.0f + d * 0.5f : z1 - 3.0f - d * 0.5f;
            if (hit(tx - w * 0.5f, tx + w * 0.5f, tz - d * 0.5f, tz + d * 0.5f, 2.0f)) continue;
            const bool seafront = (j == 21 && row == 1);
            gen::DecoHotel(c, rng, tx, tz, w, d, seafront ? rng.IntRange(2, 4) : rng.IntRange(4, 8), rng.IntRange(0, 5),
                           row == 0 ? -1 : 1);
          }
        gen::Patch(c, cxm - 10.0f, cxm + 10.0f, czm - 4.0f, czm + 4.0f, Rgb(70, 176, 210), 0.02f);  // courtyard pool
        gen::Patch(c, cxm - 11.0f, cxm + 11.0f, czm - 5.0f, czm + 5.0f, Rgb(246, 244, 238), 0.018f);
        for (int u = 0; u < 4; ++u)
          gen::Umbrella(c, cxm - 12.0f + 8.0f * static_cast<float>(u), czm + 8.0f, Rgb(230, 80 + 30 * (u % 3), 90 + 40 * (u % 2)));
        scatterTrees(x0, x1, czm - 9.0f, czm + 9.0f, 5, true);
      } else if (type == 'I') {
        gen::Patch(c, x0 - 4.0f, x1 + 4.0f, z0 - 4.0f, z1 + 4.0f, tar, 0.012f);
        const int pal = i + j;
        if (!hit(x0, x0 + 42.0f, z0, z0 + 28.0f, 1.0f)) gen::Warehouse(c, rng, x0 + 21.0f, z0 + 15.0f, 40.0f, 26.0f, pal);
        if (!hit(x1 - 42.0f, x1, z1 - 28.0f, z1, 1.0f)) gen::Warehouse(c, rng, x1 - 21.0f, z1 - 15.0f, 40.0f, 26.0f, pal + 1);
        if (!hit(x1 - 20.0f, x1, z0, z0 + 22.0f, 1.0f)) gen::ContainerStack(c, rng, x1 - 10.0f, z0 + 12.0f, false, 3, 2);
        if (!hit(x0, x0 + 20.0f, z1 - 22.0f, z1, 1.0f)) gen::ContainerStack(c, rng, x0 + 10.0f, z1 - 12.0f, false, 3, 2);
        if (!hit(cxm - 12.0f, cxm + 12.0f, czm - 6.0f, czm + 6.0f, 1.0f)) gen::ContainerStack(c, rng, cxm, czm, true, 2, 2);
      } else if (type == 'P') {
        gen::Patch(c, x0 - 4.0f, x1 + 4.0f, z0 - 4.0f, z1 + 4.0f, Rgb(98, 152, 72), 0.008f);
        gen::Patch(c, cxm - 2.2f, cxm + 2.2f, z0 - 4.0f, z1 + 4.0f, Rgb(214, 206, 188), 0.014f);
        gen::Patch(c, x0 - 4.0f, x1 + 4.0f, czm - 2.2f, czm + 2.2f, Rgb(214, 206, 188), 0.014f);
        const float pondX = i == 19 ? cxm + 22.0f : cxm - 22.0f;
        gen::Patch(c, pondX - 11.0f, pondX + 11.0f, czm + 8.0f, czm + 24.0f, Rgb(82, 150, 190), 0.02f);
        gen::Patch(c, pondX - 12.0f, pondX + 12.0f, czm + 7.0f, czm + 25.0f, Rgb(186, 178, 160), 0.016f);
        gen::Gazebo(c, i == 19 ? cxm - 22.0f : cxm + 22.0f, czm - 22.0f);
        gen::Fountain(c, cxm, czm);
        for (int b = 0; b < 4; ++b) {
          Bench(c, cxm + (b < 2 ? -9.0f : 9.0f), czm - 4.0f + 8.0f * static_cast<float>(b % 2), false);
        }
        scatterTrees(x0, x1, z0, z1, 46, false);
      } else {  // 'X': a hand-built cluster lives here; the rest is lawn and trees
        gen::Patch(c, x0 - 4.0f, x1 + 4.0f, z0 - 4.0f, z1 + 4.0f, lawn, 0.008f);
        scatterTrees(x0, x1, z0, z1, 14, false);
      }
    }
  }

  // the safe house: a cottage on the quiet east side of town, door facing the street
  safeHouseIdx = AddHouse(c, HouseKind::Cottage, "Safe House", 275.0f, -191.0f, 0, false, Style(0));
  c.mission.safeHouse = safeHouseIdx;
  FinishSafeHouse(c);

  // front gardens: hedges flanking the door path and a mailbox
  for (size_t bi = 0; bi < c.buildings.size(); ++bi) {
    const auto& nm = c.buildings[bi].name;
    if (nm == "Hollow General Store" || nm == "Lakeside Cafe" || nm == "Hollow Garage" || nm == "Hollowbrook Police Station") continue;
    const DoorSpec* door = nullptr;
    for (const auto& d : c.doors) {
      if (d.building == static_cast<int>(bi)) {
        door = &d;
        break;
      }
    }
    if (!door) continue;
    const float ix = std::cos(door->yawOpen), iz = -std::sin(door->yawOpen);  // inward
    const float ox = -ix, oz = -iz;                                             // outward
    const float sx = -oz, sz = ox;                                              // sideways
    const float bx = door->hinge.x + ox * 4.6f, bz = door->hinge.z + oz * 4.6f;
    for (int side = -1; side <= 1; side += 2) {
      const float hx2 = bx + sx * side * 3.4f, hz2 = bz + sz * side * 3.4f;
      const bool alongX = std::abs(sx) > 0.5f;
      const float hl = 1.5f, hw = 0.35f;
      Solid(c, hx2 - (alongX ? hl : hw), hx2 + (alongX ? hl : hw), 0.0f, 0.8f, hz2 - (alongX ? hw : hl),
            hz2 + (alongX ? hw : hl), Rgb(70, 112, 58));
      Solid(c, hx2 - (alongX ? hl : hw) + 0.2f, hx2 + (alongX ? hl : hw) - 0.2f, 0.8f, 0.95f,
            hz2 - (alongX ? hw : hl) + 0.2f, hz2 + (alongX ? hw : hl) - 0.2f,
            side > 0 ? Rgb(220, 120, 60) : Rgb(190, 70, 70), kSolidRender);
    }
    const float mx = door->hinge.x + ox * 8.0f + sx * 2.6f, mz = door->hinge.z + oz * 8.0f + sz * 2.6f;
    Solid(c, mx - 0.05f, mx + 0.05f, 0.0f, 1.0f, mz - 0.05f, mz + 0.05f, Rgb(70, 52, 40));
    Solid(c, mx - 0.2f, mx + 0.2f, 1.0f, 1.25f, mz - 0.14f, mz + 0.14f, Rgb(190, 60, 52), kSolidRender);
  }

  // ------------------------------------------------------------------ street furniture
  // traffic lights on two opposite corners of every junction
  for (int j = 0; j < NZ; ++j)
    for (int i = 0; i < NX; ++i) {
      if (!nodeOk[static_cast<size_t>(j * NX + i)]) continue;
      const float x = c.gridXs[static_cast<size_t>(i)], z = c.gridZs[static_cast<size_t>(j)];
      for (int k = 0; k < 2; ++k) {
        const float sx = k == 0 ? 1.0f : -1.0f, sz = k == 0 ? -1.0f : 1.0f;
        const float lx = x + sx * (R + 0.9f), lz = z + sz * (R + 0.9f);
        c.decor.push_back({DecorKind::TrafficLight, {lx, 0.0f, lz}, sz > 0 ? kPi : 0.0f, 1.0f});
        Solid(c, lx - 0.2f, lx + 0.2f, 0.0f, 3.2f, lz - 0.2f, lz + 0.2f, Rgb(60, 62, 68), kSolidCollide);
      }
    }
  // is there a real road within m of this point? (grid lines only exist where there is land, so check the road list)
  auto roadNear = [&](float x, float z, float m) {
    for (const auto& r : c.roads)
      if (!r.lot && x > r.x0 - m && x < r.x1 + m && z > r.z0 - m && z < r.z1 + m) return true;
    return false;
  };
  auto nearLine = [&](const std::vector<float>& lines, float v, float m) {
    for (float l : lines)
      if (std::abs(v - l) < m) return true;
    return false;
  };
  // street lamps (knock-over props) and trees along the avenues
  const Vec3 lampH{0.16f, 1.7f, 0.16f};
  auto dyn = [&](PropKind k, float x, float z, Vec3 half, float mass) {
    c.dynProps.push_back({k, {x, 0.0f, z}, rng.Range(0.0f, 6.28f), half, mass});
  };
  for (int i = 0; i < NX; ++i) {  // N-S avenues
    const float x = c.gridXs[static_cast<size_t>(i)];
    for (float z = gz0 + 40.0f; z < gz1 - 20.0f; z += 62.0f) {
      if (nearLine(c.gridZs, z, R + 5.0f) || !roadNear(x, z, 1.0f)) continue;
      dyn(PropKind::Lamp, x + (static_cast<int>(z / 62.0f) % 2 ? R + 0.6f : -R - 0.6f), z, lampH, 38.0f);
    }
    for (float z = gz0 + 14.0f; z < gz1 - 10.0f; z += 30.0f) {
      if (nearLine(c.gridZs, z, R + SW + 8.0f) || !roadNear(x, z, 1.0f)) continue;
      for (int side = -1; side <= 1; side += 2) {
        const float tx = x + static_cast<float>(side) * (R + SW + 1.9f);
        if (hit(tx - 2, tx + 2, z - 2, z + 2, 1.0f)) continue;
        if (z > 40.0f && rng.Next01() < 0.8f) gen::Palm(c, rng, tx, z);
        else if (rng.Next01() < 0.7f) gen::StreetTree(c, rng, tx, z);
      }
    }
  }
  for (int j = 0; j < NZ; ++j) {  // E-W streets
    const float z = c.gridZs[static_cast<size_t>(j)];
    for (float x = gx0 + 40.0f; x < gx1 - 20.0f; x += 62.0f) {
      if (nearLine(c.gridXs, x, R + 5.0f) || !roadNear(x, z, 1.0f)) continue;
      dyn(PropKind::Lamp, x, z + (static_cast<int>(x / 62.0f) % 2 ? R + 0.6f : -R - 0.6f), lampH, 38.0f);
    }
    for (float x = gx0 + 14.0f; x < gx1 - 10.0f; x += 30.0f) {
      if (nearLine(c.gridXs, x, R + SW + 8.0f) || !roadNear(x, z, 1.0f)) continue;
      for (int side = -1; side <= 1; side += 2) {
        if (j == NZ - 1 && side > 0) continue;  // beach side handled below
        const float tz = z + static_cast<float>(side) * (R + SW + 1.9f);
        if (hit(x - 2, x + 2, tz - 2, tz + 2, 1.0f)) continue;
        if (z > 40.0f && rng.Next01() < 0.8f) gen::Palm(c, rng, x, tz);
        else if (rng.Next01() < 0.7f) gen::StreetTree(c, rng, x, tz);
      }
    }
  }
  for (const auto& st : c.strips) {  // trees and lamps lining the diagonal boulevards
    const float len = std::hypot(st.x1 - st.x0, st.z1 - st.z0);
    const float ux = (st.x1 - st.x0) / len, uz = (st.z1 - st.z0) / len, nx = -uz, nz = ux;
    int k = 0;
    for (float d = 14.0f; d < len - 10.0f; d += 26.0f, ++k) {
      const float px = st.x0 + ux * d, pz = st.z0 + uz * d;
      for (int side = -1; side <= 1; side += 2) {
        const float tx = px + nx * static_cast<float>(side) * (st.halfWidth + SW + 1.9f);
        const float tz = pz + nz * static_cast<float>(side) * (st.halfWidth + SW + 1.9f);
        if (pz > 40.0f) gen::Palm(c, rng, tx, tz);
        else gen::StreetTree(c, rng, tx, tz);
        if (k % 2 == 0) {
          const float lx = px + nx * static_cast<float>(side) * (st.halfWidth + 1.2f);
          const float lz = pz + nz * static_cast<float>(side) * (st.halfWidth + 1.2f);
          dyn(PropKind::Lamp, lx, lz, lampH, 38.0f);
        }
      }
    }
  }
  for (float x = -225.0f; x < 940.0f; x += 16.0f)  // palms along the boardwalk's sand edge
    if (std::abs(x - kPierXs[1]) > 8.0f) gen::Palm(c, rng, x + rng.Range(-2.0f, 2.0f), 298.5f);
  for (int i = 0, made = 0; i < 4000 && made < 160; ++i) {
    const float tx = rng.Range(gx0 + 20.0f, gx1 - 20.0f), tz = c.gridZs[static_cast<size_t>(rng.IntRange(0, NZ - 1))] + R + 0.9f;
    if (!roadNear(tx, tz, 0.5f)) continue;
    dyn(PropKind::TrashCan, tx, tz, {0.3f, 0.45f, 0.3f}, 16.0f);
    ++made;
  }
  const uint32_t kioskCols[4] = {Rgb(60, 160, 200), Rgb(240, 110, 160), Rgb(250, 190, 60), Rgb(90, 190, 130)};
  for (float x = -200.0f; x < 930.0f; x += 90.0f) {
    Bench(c, x, 289.0f, true);
    gen::Kiosk(c, x + 20.0f, 291.0f, kioskCols[static_cast<size_t>(((static_cast<int>(x) / 90) % 4 + 4) % 4)], 1);
  }

  // ------------------------------------------------------------------ the beach
  for (float x = -200.0f; x < 920.0f; x += 13.0f) {
    if (rng.Next01() < 0.45f) continue;
    if (std::abs(x - kPierXs[1]) < 14.0f) continue;
    const float z = rng.Range(303.0f, 322.0f);
    static const uint32_t ucols[] = {Rgb(230, 70, 70), Rgb(246, 190, 60), Rgb(60, 160, 200), Rgb(240, 110, 160), Rgb(90, 190, 130), Rgb(250, 140, 50)};
    gen::Umbrella(c, x, z, ucols[rng.NextU32() % 6]);
  }
  for (float x : {-150.0f, 0.0f, 150.0f, 330.0f, 480.0f, 700.0f, 860.0f}) gen::LifeguardTower(c, x, 314.0f);
  gen::VolleyballCourt(c, 60.0f, 311.0f);
  gen::VolleyballCourt(c, 400.0f, 311.0f);
  // roadside pole signs along the beach road (polyfork diner and motel signs); the pole is solid
  {
    const float zSign = c.gridZs.back() + R + SW + 4.5f;
    int k = 0;
    for (float x = -217.0f; x < 900.0f; x += 128.0f, ++k) {
      if (LandDepth(x, zSign) < 10.0f || hit(x - 3, x + 3, zSign - 2, zSign + 2, 1.0f)) continue;
      const bool diner = k % 2 == 0;
      c.decor.push_back({diner ? DecorKind::DinerSign : DecorKind::MotelSign, {x, 0.0f, zSign}, 0.0f, 1.4f});
      Solid(c, x - 0.35f, x + 0.35f, 0.0f, diner ? 3.4f : 4.6f, zSign - 0.35f, zSign + 0.35f, Rgb(70, 70, 78), kSolidCollide);
    }
  }
  // stacks of tyres in the industrial zone (polyfork tyre), each stack a solid block
  {
    auto clearOfBuildings = [&](float x, float z, float m) {
      for (const auto& b : c.buildings)
        if (x > b.minX - m && x < b.maxX + m && z > b.minZ - m && z < b.maxZ + m) return false;
      for (const auto& f : c.footprints)
        if (x > f.x0 - m && x < f.x1 + m && z > f.z0 - m && z < f.z1 + m) return false;
      return true;
    };
    int made = 0;
    for (int a = 0; a < 3000 && made < 70; ++a) {
      const float x = rng.Range(1340.0f, 2160.0f), z = rng.Range(-1010.0f, -90.0f);
      if (LandDepth(x, z) < 18.0f || roadNear(x, z, SW + 4.0f) || hit(x - 3, x + 3, z - 3, z + 3, 2.0f) || !clearOfBuildings(x, z, 4.0f)) continue;
      ++made;
      for (int t = 0; t < 3; ++t) c.decor.push_back({DecorKind::Tire, {x - 0.9f + 0.9f * static_cast<float>(t), 0.0f, z}, 0.0f, 1.0f});
      Solid(c, x - 1.25f, x + 1.25f, 0.0f, 0.68f, z - 0.2f, z + 0.2f, Rgb(30, 30, 34), kSolidCollide);
    }
  }
  // a lighthouse at the end of the beach
  {
    const float lx = 548.0f, lz = 314.0f;
    Solid(c, lx - 4.5f, lx + 4.5f, 0.0f, 2.0f, lz - 4.5f, lz + 4.5f, Rgb(150, 146, 138));
    for (int s = 0; s < 8; ++s) {
      const float w = 3.4f - 0.18f * static_cast<float>(s);
      Solid(c, lx - w, lx + w, 2.0f + 4.0f * static_cast<float>(s), 6.0f + 4.0f * static_cast<float>(s), lz - w, lz + w,
            s % 2 ? Rgb(220, 60, 52) : Rgb(246, 244, 238));
    }
    Solid(c, lx - 2.6f, lx + 2.6f, 34.0f, 34.5f, lz - 2.6f, lz + 2.6f, Rgb(54, 56, 62), kSolidRender);
    Solid(c, lx - 1.6f, lx + 1.6f, 34.5f, 37.5f, lz - 1.6f, lz + 1.6f, Rgb(255, 240, 170), kSolidRender);
    Solid(c, lx - 2.2f, lx + 2.2f, 37.5f, 39.0f, lz - 2.2f, lz + 2.2f, Rgb(220, 60, 52), kSolidRender);
  }
  // quay cranes and a pile of cargo beside the harbor
  gen::Crane(c, -450.0f, 311.0f, false);
  gen::Crane(c, -500.0f, 311.0f, false);
  gen::ContainerStack(c, rng, -400.0f, 296.0f, true, 3, 2);
  gen::ContainerStack(c, rng, -540.0f, 300.0f, false, 2, 2);

  // the leisure pier
  {
    const float px = kPierXs[1], end = kPierEndZ[1];
    Solid(c, px - 3.0f, px + 3.0f, -0.3f, kPierDeckY, kLakeZ - 3.0f, end, Rgb(160, 120, 80));
    for (float pz = kLakeZ; pz <= end - 2.0f; pz += 6.0f) {
      Solid(c, px - 3.0f, px - 2.7f, -3.0f, 0.7f, pz, pz + 0.3f, Rgb(98, 70, 46));
      Solid(c, px + 2.7f, px + 3.0f, -3.0f, 0.7f, pz, pz + 0.3f, Rgb(98, 70, 46));
      Solid(c, px - 3.0f, px - 2.9f, kPierDeckY, 0.9f, pz, pz + 6.0f, Rgb(176, 138, 96), kSolidRender);
      Solid(c, px + 2.9f, px + 3.0f, kPierDeckY, 0.9f, pz, pz + 6.0f, Rgb(176, 138, 96), kSolidRender);
    }
    Solid(c, px - 3.0f, px - 2.8f, kPierDeckY, 0.9f, kLakeZ, end, Rgb(176, 138, 96));
    Solid(c, px + 2.8f, px + 3.0f, kPierDeckY, 0.9f, kLakeZ, end, Rgb(176, 138, 96));
    Solid(c, px - 3.0f, px + 3.0f, kPierDeckY, 0.9f, end - 0.2f, end, Rgb(176, 138, 96));
    gen::Kiosk(c, px, end - 5.0f, Rgb(60, 160, 200), 1);
    Bench(c, px - 1.6f, 352.0f, false);
    Bench(c, px + 1.6f, 372.0f, false);
    for (float lz : {340.0f, 366.0f, 386.0f}) {
      Solid(c, px - 2.9f, px - 2.7f, kPierDeckY, 3.6f, lz, lz + 0.2f, Rgb(54, 56, 62));
      Solid(c, px - 3.0f, px - 2.6f, 3.6f, 3.9f, lz - 0.1f, lz + 0.3f, Rgb(255, 220, 140), kSolidRender);
    }
  }

  // ------------------------------------------------------------------ parked cars along the avenues
  {
    static const char* const specs[] = {"hatchback", "city_taxi", "muscle_car", "convertible", "wedge_coupe", "pickup_truck"};
    int made = 0;
    for (int a = 0; a < 20000 && made < 160; ++a) {
      const bool ns = rng.Next01() < 0.5f;
      const int line = ns ? rng.IntRange(1, NX - 2) : rng.IntRange(1, NZ - 2);
      const float along = ns ? rng.Range(gz0 + 20.0f, gz1 - 20.0f) : rng.Range(gx0 + 20.0f, gx1 - 20.0f);
      if (nearLine(ns ? c.gridZs : c.gridXs, along, R + 8.0f)) continue;
      const float lineV = ns ? c.gridXs[static_cast<size_t>(line)] : c.gridZs[static_cast<size_t>(line)];
      const int side = rng.Next01() < 0.5f ? -1 : 1;
      ParkingBay bay;
      const float o = static_cast<float>(side) * (R - 1.4f);
      bay.center = ns ? Vec3{lineV + o, 0.0f, along} : Vec3{along, 0.0f, lineV + o};
      bay.headingRad = ns ? (side > 0 ? 0.0f : kPi) : (side > 0 ? -kPi * 0.5f : kPi * 0.5f);
      bay.halfW = 1.1f;
      bay.halfL = 2.5f;
      bay.lot = 4;
      if (hit(bay.center.x - 3, bay.center.x + 3, bay.center.z - 3, bay.center.z + 3, 0.0f)) continue;
      if (!roadNear(bay.center.x, bay.center.z, -1.0f) || !dry(bay.center.x, bay.center.z, 14.0f) || onBridge(bay.center.x, bay.center.z)) continue;
      bool clash = false;
      for (const auto& b : c.bays)
        if (std::abs(b.center.x - bay.center.x) < 7.0f && std::abs(b.center.z - bay.center.z) < 7.0f) clash = true;
      if (clash) continue;
      c.bays.push_back(bay);
      c.parkedCars.push_back({specs[rng.NextU32() % 6], static_cast<int>(c.bays.size()) - 1});
      ++made;
    }
  }

  // ------------------------------------------------------------------ open country: scattered trees on land away from streets and buildings
  for (int a = 0, made = 0; a < 16000 && made < 3500; ++a) {
    const float x = rng.Range(-kHalfExtentX, kHalfExtentX), z = rng.Range(kMinZ, 300.0f);
    if (LandDepth(x, z) < 12.0f || roadNear(x, z, SW + 12.0f) || hit(x - 3, x + 3, z - 3, z + 3, 2.0f)) continue;
    if (ZoneAt(x, z) == Zone::Airport && z > -1600.0f) continue;
    ++made;
    if (a % 3 == 0) gen::StreetTree(c, rng, x, z);
    else {
      TreeSpec t;
      t.base = {x, 0.0f, z};
      t.kind = 0;
      t.height = rng.Range(8.0f, 13.0f);
      t.radius = rng.Range(2.0f, 3.2f);
      t.rgba = Rgb(40 + rng.IntRange(0, 16), 92 + rng.IntRange(0, 18), 60 + rng.IntRange(0, 10));
      c.trees.push_back(t);
    }
  }

  // ------------------------------------------------------------------ final prune: no tree stands in the sea, on a road/lot or on a boulevard
  // spatial hash of wall-like solids (tall boxes standing on the ground) so trees never grow through buildings
  constexpr float kCell = 64.0f;
  auto cellKey = [&](int ix, int iz) { return static_cast<int64_t>(ix) * 100003 + iz; };
  std::unordered_map<int64_t, std::vector<uint32_t>> wallGrid;
  for (uint32_t i = 0; i < c.solids.size(); ++i) {
    const auto& s = c.solids[i];
    if (!(s.c.y - s.h.y < 1.0f && s.c.y + s.h.y > 2.0f)) continue;
    for (int ix = static_cast<int>(std::floor((s.c.x - s.h.x) / kCell)); ix <= static_cast<int>(std::floor((s.c.x + s.h.x) / kCell)); ++ix)
      for (int iz = static_cast<int>(std::floor((s.c.z - s.h.z) / kCell)); iz <= static_cast<int>(std::floor((s.c.z + s.h.z) / kCell)); ++iz)
        wallGrid[cellKey(ix, iz)].push_back(i);
  }
  c.trees.erase(std::remove_if(c.trees.begin(), c.trees.end(),
                               [&](const TreeSpec& t) {
                                 const float x = t.base.x, z = t.base.z;
                                 if (auto it = wallGrid.find(cellKey(static_cast<int>(std::floor(x / kCell)), static_cast<int>(std::floor(z / kCell)))); it != wallGrid.end())
                                   for (uint32_t i : it->second) {
                                     const auto& s = c.solids[i];
                                     if (std::abs(x - s.c.x) < s.h.x + 1.0f && std::abs(z - s.c.z) < s.h.z + 1.0f) return true;
                                   }
                                 if (LandDepth(x, z) < 1.0f) return true;  // bridges carry no trees
                                 for (const auto& r : c.roads)
                                   {
                                     const float m = (r.sidewalks ? kSidewalkWidth : 0.0f) + 0.5f;
                                     if (x >= r.x0 - m && x <= r.x1 + m && z >= r.z0 - m && z <= r.z1 + m) return true;
                                   }
                                 for (const auto& s : c.strips)
                                   if (DistToStrip(s, x, z) <= s.halfWidth + 0.5f) return true;
                                 return false;
                               }),
                c.trees.end());

  // ------------------------------------------------------------------ districts (names for the HUD and map)
  c.districts = {
      {"Central Bus Station", -258.0f, -210.0f, -140.0f, -90.0f},
      {"Airport District", 1000.0f, 2200.0f, -2050.0f, -1450.0f},
      {"Industrial Zone", 1400.0f, 2100.0f, -900.0f, -200.0f},
      {"Marina District", -900.0f, -300.0f, 180.0f, 330.0f},
      {"Ocean Beach", 100.0f, 900.0f, 180.0f, 330.0f},
      {"Central Park", -300.0f, 300.0f, -930.0f, -610.0f},
      {"Downtown", -300.0f, 300.0f, -280.0f, 100.0f},
      {"Commercial District", 480.0f, 1060.0f, -330.0f, 120.0f},
      {"Residential District", -800.0f, -450.0f, -700.0f, -400.0f},
      {"Residential District", -2100.0f, -1450.0f, -900.0f, -200.0f},
      {"Residential District", 300.0f, 900.0f, -950.0f, -450.0f},
  };
  return c;
}

}  // namespace pf
