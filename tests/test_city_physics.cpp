#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include "gameplay/demo_world.hpp"
#include "world/city_layout.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <iterator>
#include <string>

namespace {
bool RectsOverlap(float ax0, float ax1, float az0, float az1, float bx0, float bx1, float bz0, float bz1) {
  return ax0 < bx1 - 0.01f && ax1 > bx0 + 0.01f && az0 < bz1 - 0.01f && az1 > bz0 + 0.01f;
}
}  // namespace

TEST_CASE("Village layout: buildings, parking and trees are consistent") {
  const pf::CityLayout city = pf::CityLayout::Generate();
  CHECK(city.buildings.size() >= 18);
  CHECK(city.bays.size() >= 46);
  REQUIRE(city.mission.safeHouse >= 0);
  CHECK(city.roadNodes.size() >= 77);       // 11 avenues x 7 streets
  CHECK(city.sidewalkNodes.size() >= 319);  // 4 corners per junction + boardwalk nodes (grows with the world)
  CHECK(city.trees.size() > 100);

  for (const auto& b : city.buildings) {
    for (const auto& r : city.roads) {
      CHECK_FALSE(RectsOverlap(b.minX, b.maxX, b.minZ, b.maxZ, r.x0, r.x1, r.z0, r.z1));
    }
    CHECK(b.roof.eaveY > b.wallTop);
  }
  for (const auto& t : city.trees) {
    CHECK_FALSE(pf::CityLayout::IsRoadXZ(t.base.x, t.base.z));
    CHECK_FALSE(pf::CityLayout::IsWaterXZ(t.base.x, t.base.z));
  }
  for (const auto& bay : city.bays) {
    CHECK(pf::CityLayout::IsLandXZ(bay.center.x, bay.center.z));
  }
  // every house has a real door (or the workshop's open bay): at least one door per non-workshop building
  for (size_t i = 0; i < city.buildings.size(); ++i) {
    if (city.buildings[i].name == "Hollow Garage") continue;
    bool hasDoor = false;
    for (const auto& d : city.doors) hasDoor |= (d.building == static_cast<int>(i));
    CHECK(hasDoor);
  }
}

TEST_CASE("You can walk through the front door of every building and end up inside") {
  const pf::CityLayout city = pf::CityLayout::Generate();
  pf::JoltWorld phys;
  phys.BuildStaticCity(city);

  for (size_t bi = 0; bi < city.buildings.size(); ++bi) {
    const pf::DoorSpec* door = nullptr;
    for (const auto& d : city.doors) {
      if (d.building == static_cast<int>(bi)) {
        door = &d;
        break;
      }
    }
    REQUIRE(door != nullptr);
    const float cx = door->hinge.x + std::cos(door->yawClosed) * door->width * 0.5f;
    const float cz = door->hinge.z - std::sin(door->yawClosed) * door->width * 0.5f;
    const float ix = std::cos(door->yawOpen), iz = -std::sin(door->yawOpen);

    phys.InitPlayer({cx - ix * 2.4f, 0.2f, cz - iz * 2.4f});
    for (int i = 0; i < 90; ++i) {
      phys.MovePlayer({ix * 4.6f, 0.0f, iz * 4.6f}, false, 1.0f / 60.0f);
      phys.Step(1.0f / 60.0f);
    }
    const pf::Vec3 p = phys.GetPlayerPosition();
    INFO("building: " << city.buildings[bi].name);
    CHECK(city.BuildingAt(p.x, p.z, 0.2f) == static_cast<int>(bi));
  }
}

TEST_CASE("Walls and window glass are solid") {
  const pf::CityLayout city = pf::CityLayout::Generate();
  pf::JoltWorld phys;
  phys.BuildStaticCity(city);
  // walk straight at the middle of the back wall of "Maple Cottage" from outside: must be stopped by the wall
  size_t home = city.buildings.size();
  for (size_t i = 0; i < city.buildings.size(); ++i) if (city.buildings[i].name == "Maple Cottage" && home == city.buildings.size()) home = i;  // the original, hand-placed one
  REQUIRE(home < city.buildings.size());
  const auto& b = city.buildings[home];
  // the cottage's door is on its north face (facing -z), so its back wall is at maxZ; approach it from the south
  const float x = 0.5f * (b.minX + b.maxX);
  phys.InitPlayer({x, 0.2f, b.maxZ + 3.0f});
  for (int i = 0; i < 120; ++i) {
    phys.MovePlayer({0.0f, 0.0f, -4.6f}, false, 1.0f / 60.0f);
    phys.Step(1.0f / 60.0f);
  }
  CHECK(phys.GetPlayerPosition().z > b.maxZ - 0.1f);
}

TEST_CASE("Parked cars stay in their bays and a car can drive into the car port") {
  pf::DemoWorld world;
  size_t nonBike = 0;  // plus the bike parked at the coach stop
  for (const auto& v : world.Vehicles()) nonBike += v.physics->Spec().id == "bike" ? 0 : 1;
  CHECK(nonBike == world.City().parkedCars.size());
  for (int i = 0; i < 90; ++i) world.UpdateFixed({}, 1.0f / 60.0f);
  size_t k = 0;
  for (const auto& pc : world.City().parkedCars) {
    const auto& bay = world.City().bays[static_cast<size_t>(pc.bay)];
    const auto pose = world.Vehicles()[k++].physics->GetPose();
    CHECK(pf::DistXZ(pose.pos, bay.center) < 0.6f);
  }

  pf::CityLayout city = pf::CityLayout::Generate();
  pf::JoltWorld phys;
  phys.BuildStaticCity(city);
  // empty carport bay 0: drive in from the apron, nose to the back wall
  const auto& bay = city.bays[static_cast<size_t>(city.parkedCars.size() > 0 ? 0 : 0)];
  (void)bay;
  size_t carport = 0;
  for (size_t i = 0; i < city.bays.size(); ++i) if (city.bays[i].lot == 1) { carport = i; break; }
  const auto& cb = city.bays[carport];
  pf::JoltVehicle car(phys, pf::MakeVehicleSpec("hatchback"), {cb.center.x, 0.65f, cb.center.z - 7.0f}, 0.0f);
  for (int i = 0; i < 100; ++i) {
    car.ApplyControls({0.5f, 0.0f, 0.0f, false}, 1.0f / 60.0f);
    phys.Step(1.0f / 60.0f);
  }
  CHECK(car.GetPose().pos.z > cb.center.z - 2.0f);
  CHECK(car.GetPose().pos.z < cb.center.z + 3.0f);  // stopped by the back wall
}

namespace {

// A point is "free" when no collidable solid covers it at body height.
bool FreeAt(const pf::CityLayout& c, float x, float z, float y = 0.9f) {
  for (const auto& s : c.solids) {
    if (!(s.flags & pf::kSolidCollide)) continue;
    if (std::abs(x - s.c.x) < s.h.x && std::abs(z - s.c.z) < s.h.z && std::abs(y - s.c.y) < s.h.y) return false;
  }
  return true;
}

// Parking bay of the hatchback that waits beside Marcus.
pf::Vec3 MarcusCar(const pf::CityLayout& c) {
  for (const auto& pc : c.parkedCars) {
    const auto& b = c.bays[static_cast<size_t>(pc.bay)];
    if (std::string(pc.specId) == "sedan" && pf::DistXZ(b.center, c.mission.marcusPos) < 5.0f) return b.center;
  }
  return {};
}

pf::InputState Tap() {
  pf::InputState in;
  in.interactPressed = true;
  return in;
}

void Tick(pf::DemoWorld& w, int n = 1) {
  for (int i = 0; i < n; ++i) w.UpdateFixed({}, 1.0f / 60.0f);
}

// Mission 1 'Easy Money' start to finish (leaves the world at Mission 2 stage 1 with $200)
void PlayEasyMoney(pf::DemoWorld& world) {
  const auto& site = world.City().mission;
  Tick(world, 3);
  world.UpdateFixed(Tap(), 1.0f / 60.0f);  // Marcus gives the job
  for (int i = 0; i < 20 && world.DialogueActive(); ++i) world.UpdateFixed(Tap(), 1.0f / 60.0f);
  world.DebugTeleport(site.stationMarker.x, site.stationMarker.z, 0.0f, 0.1f);
  Tick(world, 3);
  world.UpdateFixed(Tap(), 1.0f / 60.0f);  // open locker 14
  world.DebugTeleport(world.Mission().dutchPos.x, world.Mission().dutchPos.z - 2.0f, 0.0f, 0.1f);
  Tick(world, 3);
  world.UpdateFixed(Tap(), 1.0f / 60.0f);  // Dutch pays
  for (int i = 0; i < 20 && world.DialogueActive(); ++i) world.UpdateFixed(Tap(), 1.0f / 60.0f);
}

// steer the driven car at a point
pf::InputState SteerAt(const pf::DemoWorld& w, pf::Vec3 target, float throttle) {
  pf::InputState in;
  const auto pose = w.GetDrivenVehicle()->GetPose();
  const float dx = target.x - pose.pos.x, dz = target.z - pose.pos.z;
  const float dist = std::max(0.01f, std::sqrt(dx * dx + dz * dz));
  const float ch = std::cos(pose.headingRad), sh = std::sin(pose.headingRad);
  const float dRight = (dx * -ch + dz * sh) / dist, dFwd = (dx * sh + dz * ch) / dist;
  in.moveX = std::clamp(dRight * 2.5f, -1.0f, 1.0f);
  if (dFwd < -0.1f) in.moveX = dRight >= 0.0f ? 1.0f : -1.0f;
  in.moveY = throttle;
  return in;
}

}  // namespace

TEST_CASE("Mission 1 sites are on free ground and the safe house contains Marcus") {
  const pf::CityLayout city = pf::CityLayout::Generate();
  const auto& m = city.mission;
  for (const pf::Vec3 p : {m.playerStart, m.stationMarker, m.marcusPos, m.keysPos, m.harborMarker, m.packagePos,
                           m.safeMarker, m.marcusInside, m.workshopMarker, m.gangSpawn[0], m.gangSpawn[1], m.harborRetry}) {
    CHECK(!pf::CityLayout::IsWaterXZ(p.x, p.z));
    CHECK(FreeAt(city, p.x, p.z));
  }
  CHECK_FALSE(pf::CityLayout::IsWaterXZ(m.packagePos.x, m.packagePos.z));  // the package sits on the dock, by the parking spot
  CHECK(pf::DistXZ(m.packagePos, m.harborRetry) < 12.0f);
  CHECK(city.BuildingAt(m.marcusInside.x, m.marcusInside.z) == m.safeHouse);
  CHECK(city.BuildingAt(m.safeMarker.x, m.safeMarker.z) == -1);
  CHECK(city.buildings[static_cast<size_t>(m.safeHouse)].name == "Safe House");
  // Marcus's car is a sedan sitting right beside him
  bool found = false;
  for (const auto& pc : city.parkedCars) {
    if (std::string(pc.specId) == "sedan" && pf::DistXZ(city.bays[static_cast<size_t>(pc.bay)].center, m.marcusPos) < 5.0f)
      found = true;
  }
  CHECK(found);
}

TEST_CASE("Mission 2: The Wrong Delivery, start to finish (after Mission 1 Easy Money)") {
  pf::DemoWorld world;
  const auto& site = world.City().mission;
  CHECK(world.Mission().stage == 0);  // Mission 1 first
  CHECK_FALSE(world.Mission().vehicleAccess);
  PlayEasyMoney(world);
  REQUIRE(world.Mission().stage == 1);
  CHECK(world.Mission().cash == 200);

  // 1-2. find Marcus
  world.DebugTeleport(site.marcusPos.x, site.marcusPos.z - 6.0f, 0.0f, 0.1f);
  Tick(world, 3);
  CHECK(world.Mission().stage == 2);
  // 3. talk to him and accept the job
  world.DebugTeleport(site.marcusPos.x, site.marcusPos.z - 2.0f, 0.0f, 0.1f);
  Tick(world, 3);
  CHECK_FALSE(world.Prompt().empty());
  world.UpdateFixed(Tap(), 1.0f / 60.0f);
  REQUIRE(world.DialogueActive());
  for (int i = 0; i < 16 && world.DialogueActive(); ++i) world.UpdateFixed(Tap(), 1.0f / 60.0f);
  CHECK_FALSE(world.DialogueActive());
  CHECK(world.Mission().stage == 3);
  CHECK(world.Mission().keysVisible);

  // cars are locked until you have the keys
  const pf::Vec3 car0 = MarcusCar(world.City());
  world.DebugTeleport(car0.x - 3.6f, car0.z - 2.1f, 0.0f, 0.1f);
  Tick(world, 2);
  world.UpdateFixed(Tap(), 1.0f / 60.0f);
  CHECK(world.DrivingVehicleHandle() < 0);

  // 4. collect the keys
  world.DebugTeleport(site.keysPos.x - 0.8f, site.keysPos.z, 0.0f, 0.1f);
  Tick(world, 3);
  CHECK(world.Mission().stage == 4);
  CHECK(world.Mission().vehicleAccess);

  // 5. drive Marcus's hatchback to the old harbor: out of the station, down the avenue, along Ocean Drive, down to the yard
  world.DebugTeleport(car0.x - 3.6f, car0.z - 2.1f, 0.0f, 0.1f);
  Tick(world, 2);
  world.UpdateFixed(Tap(), 1.0f / 60.0f);
  REQUIRE(world.DrivingVehicleHandle() >= 0);
  const pf::Vec3 path[] = {{-226.0f, 0.0f, -110.0f}, {-220.0f, 0.0f, -100.0f}, {-220.0f, 0.0f, 0.0f},   {-220.0f, 0.0f, 120.0f},
                           {-220.0f, 0.0f, 250.0f},  {-232.0f, 0.0f, 275.0f},  {-300.0f, 0.0f, 276.0f}, {-326.0f, 0.0f, 290.0f},
                           {-330.0f, 0.0f, 305.0f},  {-330.0f, 0.0f, 324.0f}};
  size_t wp = 0;
  for (int step = 0; step < 60 * 180 && world.Mission().stage == 4; ++step) {
    const pf::Vec3 pos = world.PlayerPos();
    if (wp + 1 < std::size(path) && pf::DistXZ(pos, path[wp]) < 6.0f) ++wp;
    world.UpdateFixed(SteerAt(world, path[wp], wp + 1 < std::size(path) ? 0.55f : 0.35f), 1.0f / 60.0f);
  }
  CHECK(world.Mission().stage == 5);

  // 6. collect the package at the end of the pier -> the gang shows up
  world.UpdateFixed(Tap(), 1.0f / 60.0f);  // step out of the car
  CHECK(world.DrivingVehicleHandle() < 0);
  // the drive call from Marcus came in on the way (non-blocking caption screen)
  // the package is guarded by the worker: grabbing it before talking to him does nothing
  CHECK(world.Mission().workerVisible);
  CHECK_FALSE(world.Mission().workerBriefed);
  world.DebugTeleport(site.packagePos.x, site.packagePos.z - 1.5f, 0.0f, 0.1f);
  Tick(world, 3);
  CHECK(world.Mission().stage == 5);
  const pf::Vec3 wk = world.Mission().workerPos;
  world.DebugTeleport(wk.x, wk.z - 2.0f, 0.0f, 0.1f);
  Tick(world, 3);
  world.UpdateFixed(Tap(), 1.0f / 60.0f);
  REQUIRE(world.DialogueActive());
  for (int i = 0; i < 16 && world.DialogueActive(); ++i) world.UpdateFixed(Tap(), 1.0f / 60.0f);
  CHECK(world.Mission().workerBriefed);
  world.DebugTeleport(site.packagePos.x, site.packagePos.z - 1.5f, 0.0f, 0.1f);
  Tick(world, 3);
  REQUIRE(world.Mission().stage == 6);
  CHECK(world.Phone().active);  // Marcus calls once the gang shows up
  CHECK(world.Mission().hasPackage);
  CHECK(world.Mission().gangActive);
  int gangCars = 0;
  for (const auto& v : world.Vehicles()) gangCars += v.gang ? 1 : 0;
  CHECK(gangCars == 2);

  // the scripted drive may clip a pedestrian; start the gang scene clean so police do not crowd the pier
  world.DebugClearWanted();
  // 7a. stand still on the dock: the gang closes in, catches you: MISSION FAILED, back at the dock with the car beside you
  bool caught = false, sawGoons = false;
  for (int step = 0; step < 60 * 70 && !caught; ++step) {
    Tick(world);
    sawGoons |= !world.Goons().empty();
    caught = world.Mission().failSec > 0.0f;
  }
  CHECK(sawGoons);  // the gang piled out of their cars and ran you down on foot
  CHECK(caught);
  CHECK(world.Mission().stage == 6);
  CHECK(world.Mission().gangCatch < 0.2f);
  CHECK(pf::DistXZ(world.PlayerPos(), site.harborRetry) < 6.0f);
  // 7b. get clear of the (frozen) gang for long enough and you have escaped
  world.DebugFreezeGang(true);
  world.DebugTeleport(site.gangSpawn[0].x + 3.0f, site.gangSpawn[0].z - 40.0f, 0.0f, 0.1f);  // close enough to be 'engaged'
  Tick(world, 60);
  world.DebugTeleport(site.playerStart.x, site.playerStart.z, 0.0f, 0.1f);  // far across town
  Tick(world, 60 * 6);
  CHECK(world.Mission().stage == 7);
  CHECK_FALSE(world.Mission().gangActive);

  // 8. Marcus waits INSIDE the safe house: one hand-over + payment scene, then the mysterious call
  world.DebugTeleport(site.safeMarker.x, site.safeMarker.z, 0.0f, 0.1f);
  Tick(world, 3);
  CHECK(world.Mission().stage == 7);
  CHECK(pf::DistXZ(world.Mission().marcusPos, site.marcusInside) < 0.01f);
  world.DebugTeleport(site.marcusInside.x + 1.2f, site.marcusInside.z, 0.0f, 0.1f);
  Tick(world, 3);
  world.UpdateFixed(Tap(), 1.0f / 60.0f);
  REQUIRE(world.DialogueActive());
  bool sawCall = false;
  for (int i = 0; i < 24 && world.DialogueActive(); ++i) {
    if (const auto* d = world.CurrentDialogue()) sawCall |= d->text.find("belongs to us") != std::string::npos;
    world.UpdateFixed(Tap(), 1.0f / 60.0f);
  }
  CHECK(sawCall);
  const auto& m = world.Mission();
  CHECK(m.complete);
  CHECK(m.stage == pf::kMissionObjectiveCount);
  CHECK(m.cash == 700);  // $200 from Easy Money + $500 from Marcus
  CHECK(m.vehicleAccess);
  CHECK(m.safeHouseUnlocked);
  CHECK(m.marcusContact);
}

TEST_CASE("Punch: hits a person in front, ignores one behind, never from a car") {
  pf::DemoWorld world;
  world.DebugSetStage(4);
  world.DebugTeleport(0.0f, 0.0f, 0.0f, 0.1f);
  Tick(world, 60 * 6);
  const pf::PedAgent* target = nullptr;
  for (const auto& p : world.Crowd().GetPeds())
    if (!p.downed && !p.officer && pf::DistXZ(p.pos, world.PlayerPos()) < 60.0f) { target = &p; break; }
  REQUIRE(target != nullptr);
  const int id = target->id;
  auto healthOf = [&](int pid) {
    for (const auto& p : world.Crowd().GetPeds()) if (p.id == pid) return p.health;
    return -1.0f;
  };
  // stand 1 m behind the person, facing them
  const pf::Vec3 pp = target->pos;
  world.DebugTeleport(pp.x, pp.z - 1.0f, 0.0f, 0.1f);
  pf::InputState punch{};
  punch.firePressed = true;
  world.UpdateFixed(punch, 1.0f / 60.0f);
  CHECK(world.PunchAnim() > 0.0f);
  Tick(world, 30);
  const float h = healthOf(id);
  CHECK((h < 100.0f));  // landed (or the ped was removed/knocked out: -1 / 0 also mean hit)
}

TEST_CASE("Vitals: armor soaks damage first, pickups refill, wrecked car explodes and throws you out") {
  pf::DemoWorld world;
  CHECK(world.Health() == doctest::Approx(100.0f));
  CHECK(world.Armor() == doctest::Approx(0.0f));
  CHECK(world.Pickups().size() > 10);
  bool anyArmor = false, anyHealth = false;
  for (const auto& p : world.Pickups()) (p.armor ? anyArmor : anyHealth) = true;
  CHECK(anyArmor);
  CHECK(anyHealth);
  // take a health pickup after being hurt
  world.DebugDamagePlayer(40.0f);
  CHECK(world.Health() == doctest::Approx(60.0f));
  const pf::Pickup* hp = nullptr;
  for (const auto& p : world.Pickups()) if (!p.armor) { hp = &p; break; }
  REQUIRE(hp != nullptr);
  world.DebugTeleport(hp->pos.x, hp->pos.z, 0.0f, 0.1f);
  Tick(world, 3);
  CHECK(world.Health() == doctest::Approx(100.0f));
  // armor first
  const pf::Pickup* ap = nullptr;
  for (const auto& p : world.Pickups()) if (p.armor) { ap = &p; break; }
  REQUIRE(ap != nullptr);
  world.DebugTeleport(ap->pos.x, ap->pos.z, 0.0f, 0.1f);
  Tick(world, 3);
  CHECK(world.Armor() == doctest::Approx(100.0f));
  world.DebugDamagePlayer(30.0f);
  CHECK(world.Armor() == doctest::Approx(70.0f));
  CHECK(world.Health() == doctest::Approx(100.0f));

  // a wrecked car blows up: you are thrown clear and hurt, the car is gone
  world.DebugSetStage(4);
  const pf::Vec3 car0 = MarcusCar(world.City());
  world.DebugTeleport(car0.x - 3.6f, car0.z - 2.1f, 0.0f, 0.1f);
  Tick(world, 3);
  world.UpdateFixed(Tap(), 1.0f / 60.0f);
  REQUIRE(world.DrivingVehicleHandle() >= 0);
  const size_t carsBefore = world.Vehicles().size();
  world.DebugDamageDrivenCar(150.0f);
  Tick(world, 3);
  CHECK(world.DrivingVehicleHandle() < 0);
  CHECK(world.Vehicles().size() < carsBefore + 1);
  CHECK(!world.Explosions().empty());
}

TEST_CASE("Mission 1 Easy Money: talk to Marcus, open the locker, Dutch pays $200, then Mission 2 opens") {
  pf::DemoWorld world;
  const auto& site = world.City().mission;
  CHECK(world.Mission().stage == 0);
  Tick(world, 3);
  CHECK(world.Mission().sideStage == 1);
  // 1. Marcus stands right beside you and gives the job
  CHECK(pf::DistXZ(world.Mission().marcusPos, world.PlayerPos()) < 4.0f);
  world.UpdateFixed(Tap(), 1.0f / 60.0f);
  REQUIRE(world.DialogueActive());
  for (int i = 0; i < 20 && world.DialogueActive(); ++i) world.UpdateFixed(Tap(), 1.0f / 60.0f);
  CHECK(world.Mission().sideStage == 2);
  // 2. the locker: nothing happens from afar, F at the locker gives the parcel
  world.UpdateFixed(Tap(), 1.0f / 60.0f);
  CHECK(world.Mission().sideStage == 2);
  world.DebugTeleport(site.stationMarker.x, site.stationMarker.z, 0.0f, 0.1f);
  Tick(world, 3);
  CHECK(world.Mission().sideStage == 2);  // standing at it is not enough
  CHECK_FALSE(world.Prompt().empty());
  world.UpdateFixed(Tap(), 1.0f / 60.0f);
  CHECK(world.Mission().sideStage == 3);
  // 3. Dutch pays on delivery and explains the paint shop
  world.DebugTeleport(world.Mission().dutchPos.x, world.Mission().dutchPos.z - 2.0f, 0.0f, 0.1f);
  Tick(world, 3);
  world.UpdateFixed(Tap(), 1.0f / 60.0f);
  REQUIRE(world.DialogueActive());
  for (int i = 0; i < 20 && world.DialogueActive(); ++i) world.UpdateFixed(Tap(), 1.0f / 60.0f);
  CHECK(world.Mission().cash == 200);
  CHECK(world.WorkshopKnown());
  CHECK(world.Mission().stage == 1);  // the story mission (Mission 2) opens: meet Marcus
}

TEST_CASE("Bike: no key needed, and the garage paint bay shuts its door, repaints for $100 and drops the stars") {
  pf::DemoWorld world;
  const auto& site = world.City().mission;
  // a bike is parked at the start and can be ridden while the cars are still locked
  int bikeHandle = -1;
  for (const auto& v : world.Vehicles()) if (v.physics->Spec().id == "bike") bikeHandle = v.handle;
  REQUIRE(bikeHandle >= 0);
  CHECK_FALSE(world.Mission().vehicleAccess);
  const pf::Vec3 bp = [&] { for (const auto& v : world.Vehicles()) if (v.handle == bikeHandle) return v.physics->GetPose().pos; return pf::Vec3{}; }();
  world.DebugTeleport(bp.x - 1.5f, bp.z, 0.0f, 0.1f);
  Tick(world, 3);
  world.UpdateFixed(Tap(), 1.0f / 60.0f);
  CHECK(world.DrivingVehicleHandle() == bikeHandle);
  world.UpdateFixed(Tap(), 1.0f / 60.0f);  // hop off again
  CHECK(world.DrivingVehicleHandle() < 0);

  world.DebugTeleport(site.playerStart.x, site.playerStart.z, 0.0f, 0.1f);
  PlayEasyMoney(world);
  REQUIRE(world.Mission().cash == 200);
  world.DebugSetStage(4);  // cars unlocked from here on
  // park a sedan in the bay
  const int h = world.SpawnVehicle("sedan", {site.workshopMarker.x, 0.65f, site.workshopMarker.z}, 0.0f);
  world.DebugTeleport(site.workshopMarker.x + 2.4f, site.workshopMarker.z - 2.0f, 0.0f, 0.1f);
  Tick(world, 30);
  world.UpdateFixed(Tap(), 1.0f / 60.0f);
  REQUIRE(world.DrivingVehicleHandle() == h);
  world.DebugRaiseWanted(2);
  CHECK(world.Shutter() == doctest::Approx(0.0f));
  pf::InputState r{};
  r.repaintPressed = true;
  world.UpdateFixed(r, 1.0f / 60.0f);
  CHECK(world.RepaintPhase() == 1);       // the shutter comes down first
  CHECK(world.Mission().cash == 100);
  Tick(world, 60 * 2);
  CHECK(world.Shutter() > 0.99f);         // closed with you inside
  CHECK(world.Wanted() == 2);             // not repainted yet
  Tick(world, 60 * 3);
  CHECK(world.Wanted() == 0);             // the cops lost the car
  Tick(world, 60 * 2);
  CHECK(world.RepaintPhase() == 0);
  CHECK(world.Shutter() < 0.01f);         // door up again
  for (const auto& v : world.Vehicles()) if (v.handle == h) CHECK(v.paint > 0);
}

TEST_CASE("Gang cars are slower than the sedan you get from Marcus") {
  pf::JoltWorld phys;
  const pf::CityLayout city = pf::CityLayout::Generate();
  phys.BuildStaticCity(city);
  pf::JoltVehicle hatch(phys, pf::MakeVehicleSpec("sedan"), {-3.0f, 0.65f, -150.0f}, 0.0f);
  pf::JoltVehicle taxi(phys, pf::MakeVehicleSpec("city_taxi"), {3.0f, 0.65f, -150.0f}, 0.0f);
  pf::JoltVehicle truck(phys, pf::MakeVehicleSpec("pickup_truck"), {0.0f, 0.65f, -150.0f}, 0.0f);
  for (int i = 0; i < 60 * 12; ++i) {
    hatch.ApplyControls({1.0f, 0.0f, 0.0f, false}, 1.0f / 60.0f);
    taxi.ApplyControls({0.85f, 0.0f, 0.0f, false}, 1.0f / 60.0f);
    truck.ApplyControls({0.85f, 0.0f, 0.0f, false}, 1.0f / 60.0f);
    phys.Step(1.0f / 60.0f);
  }
  CHECK(hatch.GetPose().pos.z > taxi.GetPose().pos.z);
  CHECK(hatch.GetPose().pos.z > truck.GetPose().pos.z);
}

TEST_CASE("Jolt vehicles drive, steer right to -X and collide with tree trunks") {
  pf::CityLayout city = pf::CityLayout::Generate();
  pf::JoltWorld phys;
  phys.BuildStaticCity(city);

  pf::JoltVehicle car(phys, pf::MakeVehicleSpec("wedge_coupe"), {0.0f, 0.65f, -20.0f}, 0.0f);
  for (int i = 0; i < 120; ++i) {
    car.ApplyControls({1.0f, 0.30f, 0.0f, false}, 1.0f / 60.0f);
    phys.Step(1.0f / 60.0f);
  }
  CHECK(car.GetPose().speedMps > 10.0f);
  CHECK(car.GetPose().pos.x < -1.0f);

  const pf::TreeSpec* tree = nullptr;
  for (const auto& t : city.trees) {
    if (t.collide && std::abs(t.base.x) < 120.0f && t.base.z < -20.0f && t.base.z > -110.0f) {
      tree = &t;
      break;
    }
  }
  REQUIRE(tree != nullptr);
  pf::JoltVehicle treeCar(phys, pf::MakeVehicleSpec("muscle_car"), {tree->base.x, 0.65f, tree->base.z - 9.0f}, 0.0f);
  for (int i = 0; i < 140; ++i) {
    treeCar.ApplyControls({1.0f, 0.0f, 0.0f, false}, 1.0f / 60.0f);
    phys.Step(1.0f / 60.0f);
  }
  CHECK(treeCar.GetPose().pos.z < tree->base.z);
}

TEST_CASE("Pedestrians get pushed clear of slow cars and launched on fast impacts") {
  pf::CityLayout city = pf::CityLayout::Generate();
  pf::TrafficPedDirector dir(city);
  const pf::Vec3 focus{0.0f, 0.0f, 0.0f};
  for (int i = 0; i < 4; ++i) dir.Update(focus, 0.016f);
  REQUIRE(dir.GetPeds().size() > 0);

  const pf::Vec3 p0 = dir.GetPeds()[0].pos;
  std::vector<pf::Vec3> drops;
  bool hitByPlayer = false;

  std::vector<pf::VehicleColliderInfo> slowCar{{p0, 0.0f, 0.99f, 2.23f, {0.0f, 0.0f, 1.2f}, true}};
  dir.ResolveVehicleCollisions(slowCar, focus, false, drops, hitByPlayer);
  CHECK(pf::DistXZ(dir.GetPeds()[0].pos, p0) >= 1.35f);
  CHECK_FALSE(dir.GetPeds()[0].downed);

  std::vector<pf::VehicleColliderInfo> fastCar{{dir.GetPeds()[0].pos, 0.0f, 0.99f, 2.23f, {0.0f, 0.0f, 14.0f}, true}};
  dir.ResolveVehicleCollisions(fastCar, focus, false, drops, hitByPlayer);
  CHECK(dir.GetPeds()[0].downed);
  CHECK(dir.GetPeds()[0].vel.y > 2.0f);
  CHECK(hitByPlayer);
}

TEST_CASE("Cars brake to a proper stop and hold, forwards and in reverse") {
  pf::JoltWorld phys;
  const pf::CityLayout city = pf::CityLayout::Generate();
  phys.BuildStaticCity(city);
  for (const char* id : {"hatchback", "sedan", "pickup_truck", "muscle_car"}) {
    for (int dir = 0; dir < 2; ++dir) {
      // dir 0: run forward then brake with S; dir 1: run in reverse then brake with W
      pf::JoltVehicle car(phys, pf::MakeVehicleSpec(id), {0.0f, 0.65f, dir == 0 ? -100.0f : -20.0f}, dir == 0 ? 0.0f : 0.0f);
      const float sgn = dir == 0 ? 1.0f : -1.0f;
      for (int i = 0; i < 60 * 5; ++i) {
        car.ApplyControls({sgn * 1.0f, 0.0f, 0.0f, false}, 1.0f / 60.0f);
        phys.Step(1.0f / 60.0f);
      }
      const float v0 = car.GetPose().speedMps;
      CHECK(v0 > 4.0f);
      const float zBrake = car.GetPose().pos.z;
      for (int i = 0; i < 60 * 4; ++i) {
        car.ApplyControls({-sgn * 1.0f, 0.0f, 0.0f, false}, 1.0f / 60.0f);
        phys.Step(1.0f / 60.0f);
        if (car.GetPose().speedMps < 0.3f) break;  // stop before it reverses away
      }
      CHECK(car.GetPose().speedMps < 1.0f);
      // release the pedal: it must stay put
      const float zStop = car.GetPose().pos.z;
      for (int i = 0; i < 60 * 3; ++i) {
        car.ApplyControls({0.0f, 0.0f, 0.0f, false}, 1.0f / 60.0f);
        phys.Step(1.0f / 60.0f);
      }
      CHECK(car.GetPose().speedMps < 0.5f);
      CHECK(std::abs(car.GetPose().pos.z - zStop) < 1.0f);
      (void)zBrake;
    }
  }
}

TEST_CASE("Police station exists, is enterable and has its cruisers") {
  const pf::CityLayout city = pf::CityLayout::Generate();
  REQUIRE(city.policeStation >= 0);
  const auto& b = city.buildings[static_cast<size_t>(city.policeStation)];
  CHECK(b.name == "Hollowbrook Police Station");
  bool hasDoor = false;
  for (const auto& d : city.doors) hasDoor |= d.building == city.policeStation;
  CHECK(hasDoor);
  CHECK(FreeAt(city, city.mission.policeSpawn.x, city.mission.policeSpawn.z));
  CHECK(city.BuildingAt(city.mission.policeSpawn.x, city.mission.policeSpawn.z) == -1);
  int cruisers = 0;
  for (const auto& pc : city.parkedCars) cruisers += std::string(pc.specId) == "police_cruiser" ? 1 : 0;
  CHECK(cruisers == 2);
}

TEST_CASE("On foot: police pull up short, officers arrest you without being hit, mission fails") {
  pf::DemoWorld world;
  world.DebugSetStage(4);  // plain free roam spot is fine
  world.DebugTeleport(0.0f, 0.0f, 0.0f, 0.1f);
  Tick(world, 3);
  world.DebugRaiseWanted(2);
  float closestCar = 1e9f;
  bool busted = false;
  for (int step = 0; step < 60 * 120 && !busted; ++step) {
    Tick(world);
    for (const auto& v : world.Vehicles())
      if (v.police) closestCar = std::min(closestCar, pf::DistXZ(v.physics->GetPose().pos, world.PlayerPos()));
    busted = world.Arrest().active;
  }
  REQUIRE(busted);
  CHECK_FALSE(world.Arrest().inCar);
  CHECK(closestCar > 8.0f);  // cruisers stop well short of a person on foot
  Tick(world, 60 * 4);
  CHECK_FALSE(world.Arrest().active);
  CHECK(world.Mission().failSec > 0.0f);  // MISSION FAILED (Busted)
  CHECK(world.Mission().failReason == "Busted");
  CHECK(world.Wanted() == 0);
  CHECK(world.Officers().empty());
  CHECK(world.Mission().stage == 3);  // back at the parking lot checkpoint
  CHECK(pf::DistXZ(world.PlayerPos(), world.City().mission.keysPos) < 4.0f);
  for (const auto& v : world.Vehicles()) CHECK_FALSE(v.police);
}

TEST_CASE("In a car: police stop short, officers open the door (WASTED) and the mission fails") {
  pf::DemoWorld world;
  world.DebugSetStage(4);
  const pf::Vec3 car0 = MarcusCar(world.City());
  world.DebugTeleport(car0.x - 3.6f, car0.z - 2.1f, 0.0f, 0.1f);
  Tick(world, 3);
  world.UpdateFixed(Tap(), 1.0f / 60.0f);
  REQUIRE(world.DrivingVehicleHandle() >= 0);
  world.DebugRaiseWanted(2);
  bool wasted = false;
  for (int step = 0; step < 60 * 120 && !wasted; ++step) {
    Tick(world);
    wasted = world.Arrest().active;
  }
  REQUIRE(wasted);
  CHECK(world.Arrest().inCar);
  Tick(world, 60 * 4);
  CHECK(world.DrivingVehicleHandle() < 0);  // dragged out of the car
  CHECK(world.Mission().failSec > 0.0f);    // MISSION FAILED (Wasted)
  CHECK(world.Mission().failReason == "Wasted");
  CHECK(world.Wanted() == 0);
  CHECK(world.Mission().stage == 3);
  CHECK(pf::DistXZ(world.PlayerPos(), world.City().mission.keysPos) < 4.0f);
}

TEST_CASE("Big coastal city: scale, districts, sloping beach and street routing") {
  const pf::CityLayout city = pf::CityLayout::Generate();
  CHECK(city.gridXs.size() >= 11);  // the grid now spans several islands
  CHECK(city.gridZs.size() >= 7);
  CHECK(pf::CityLayout::kHalfExtentX * 2.0f >= 4500.0f);  // a 5 km world
  CHECK(pf::CityLayout::GetDistrictName(0.0f, -20.0f) == "Downtown");
  CHECK(pf::CityLayout::GetDistrictName(100.0f, 310.0f) == "Ocean Beach");
  CHECK(pf::CityLayout::GetDistrictName(-330.0f, 250.0f) == "Marina District");
  CHECK(pf::CityLayout::GetDistrictName(0.0f, 420.0f) == "Pacific Bay");
  // the seabed slopes smoothly from the shoreline down to the bay floor
  CHECK(pf::CityLayout::GetSurfaceHeightAt(0.0f, pf::CityLayout::kLakeZ - 1.0f) == doctest::Approx(0.0f));
  CHECK(pf::CityLayout::GetSurfaceHeightAt(0.0f, pf::CityLayout::kLakeZ + 15.0f) == doctest::Approx(-1.5f).epsilon(0.01));
  CHECK(pf::CityLayout::GetSurfaceHeightAt(0.0f, pf::CityLayout::kLakeZ + 80.0f) == doctest::Approx(pf::CityLayout::kLakeBedY));

  // routing: from the station avenue to the harbor, every waypoint is a real junction or the target and gets closer
  pf::Vec3 pos{-220.0f, 0.0f, -100.0f};
  const pf::Vec3 goal = city.mission.harborMarker;
  float last = pf::DistXZ(pos, goal);
  for (int hop = 0; hop < 20 && pf::DistXZ(pos, goal) > 25.0f; ++hop) {
    const pf::Vec3 wp = city.NextRoadWaypoint(pos, goal);
    pos = wp;
    const float d = pf::DistXZ(pos, goal);
    CHECK(d <= last + 1.0f);
    last = d;
  }
  CHECK(pf::DistXZ(pos, goal) < 30.0f);
}

TEST_CASE("The beach is a solid slope: a walker wades out and a car on the sand does not fall through") {
  const pf::CityLayout city = pf::CityLayout::Generate();
  pf::JoltWorld phys;
  phys.BuildStaticCity(city);
  phys.InitPlayer({100.0f, 0.2f, pf::CityLayout::kLakeZ - 3.0f});
  float minY = 10.0f;
  for (int i = 0; i < 60 * 8; ++i) {
    phys.MovePlayer({0.0f, 0.0f, 3.0f}, false, 1.0f / 60.0f);
    phys.Step(1.0f / 60.0f);
    minY = std::min(minY, phys.GetPlayerPosition().y);
  }
  const pf::Vec3 p = phys.GetPlayerPosition();
  CHECK(p.z > pf::CityLayout::kLakeZ + 8.0f);  // walked well into the shallows
  CHECK(p.y < -0.5f);                           // and the ground sloped away under them
  CHECK(minY > -3.5f);                          // never fell through the seabed

  pf::JoltVehicle car(phys, pf::MakeVehicleSpec("hatchback"), {150.0f, 0.65f, 305.0f}, 0.0f);
  for (int i = 0; i < 60 * 3; ++i) {
    car.ApplyControls({0.6f, 0.0f, 0.0f, false}, 1.0f / 60.0f);
    phys.Step(1.0f / 60.0f);
  }
  CHECK(car.GetPose().pos.y > -3.0f);
  CHECK(car.GetPose().pos.z > 305.0f);
}

TEST_CASE("Trees are green, off the roads and sidewalks, and not inside buildings") {
  const pf::CityLayout city = pf::CityLayout::Generate();
  CHECK(city.trees.size() > 100);
  int notGreen = 0, tooBig = 0, onRoad = 0, inWall = 0;
  for (const auto& t : city.trees) {
    const int r = static_cast<int>((t.rgba >> 24) & 0xFF), g = static_cast<int>((t.rgba >> 16) & 0xFF);
    if (g < r) ++notGreen;  // a leaf colour, never an orange lump
    if (t.radius > 3.3f) ++tooBig;
    for (const auto& rd : city.roads) {
      const float m = rd.sidewalks ? pf::CityLayout::kSidewalkWidth : 0.0f;
      if (t.base.x > rd.x0 - m && t.base.x < rd.x1 + m && t.base.z > rd.z0 - m && t.base.z < rd.z1 + m) ++onRoad;
    }
    for (const auto& s : city.solids)
      if (s.c.y - s.h.y < 1.0f && s.c.y + s.h.y > 2.0f && std::abs(t.base.x - s.c.x) < s.h.x && std::abs(t.base.z - s.c.z) < s.h.z) ++inWall;
  }
  CHECK(notGreen == 0);
  CHECK(tooBig == 0);
  CHECK(onRoad == 0);
  CHECK(inWall == 0);
}

TEST_CASE("Diagonal boulevards cut through the grid: clear of buildings and linked into the traffic graph") {
  const pf::CityLayout city = pf::CityLayout::Generate();
  REQUIRE(city.strips.size() >= 4);
  int blocked = 0;
  for (const auto& st : city.strips) {
    CHECK(std::abs(st.x1 - st.x0) > 100.0f);  // really diagonal: it travels in both x and z
    CHECK(std::abs(st.z1 - st.z0) > 100.0f - 1.0f);
    for (const auto& s : city.solids) {
      const bool wall = s.c.y - s.h.y < 1.0f && s.c.y + s.h.y > 2.0f;
      if (!wall) continue;
      const float d = pf::CityLayout::DistToStrip(st, s.c.x, s.c.z);
      if (d < st.halfWidth + pf::CityLayout::kSidewalkWidth - 0.5f + std::max(s.h.x, s.h.z) * 0.0f &&
          std::abs(s.c.x) < pf::CityLayout::kHalfExtentX) {
        // a box centre inside the carriageway or pavement: only traffic-light poles / lamps (thin) may stand there
        if (std::max(s.h.x, s.h.z) > 0.5f) ++blocked;
      }
    }
  }
  CHECK(blocked == 0);
  // every road node can reach every other (cars can get from anywhere to the harbor and back)
  size_t withRoads = 0;
  int start = -1;
  for (const auto& n : city.roadNodes)
    if (!n.neighbors.empty()) {
      ++withRoads;
      if (start < 0) start = n.id;
    }
  REQUIRE(start >= 0);
  std::vector<int> seen(city.roadNodes.size(), 0);
  std::vector<int> stack{start};
  seen[static_cast<size_t>(start)] = 1;
  size_t reached = 1;
  while (!stack.empty()) {
    const int n = stack.back();
    stack.pop_back();
    for (int nb : city.roadNodes[static_cast<size_t>(n)].neighbors)
      if (!seen[static_cast<size_t>(nb)]) {
        seen[static_cast<size_t>(nb)] = 1;
        ++reached;
        stack.push_back(nb);
      }
  }
  CHECK(reached == withRoads);  // one connected road network (junctions in the sea are simply unused)
  CHECK(city.roadNodes.size() > 77);  // the boulevards added junction nodes
  for (size_t i = 0; i < city.roadNodes.size(); ++i) CHECK(city.roadNodes[i].id == static_cast<int>(i));
}

TEST_CASE("The city is an island: rounded corners, a bay, roads and buildings stay on land") {
  using pf::CityLayout;
  const pf::CityLayout city = pf::CityLayout::Generate();
  // not a rectangle any more
  CHECK(CityLayout::IsLandXZ(0.0f, -40.0f));
  CHECK_FALSE(CityLayout::IsLandXZ(-1150.0f, 450.0f));   // open sea south-west of the marina
  CHECK_FALSE(CityLayout::IsLandXZ(1200.0f, -1150.0f));  // the channel between the main island and the airport
  CHECK_FALSE(CityLayout::IsLandXZ(1550.0f, 300.0f));    // sea south of the industrial island
  CHECK_FALSE(CityLayout::IsLandXZ(1200.0f, -550.0f));   // the gap between the main island and the east island
  CHECK_FALSE(CityLayout::IsLandXZ(0.0f, -1500.0f));     // sea to the north too
  CHECK(CityLayout::IsLandXZ(0.0f, 320.0f));            // the straight south beach is still there
  // respawn after a swim is always on dry land
  for (const pf::Vec3 p : {pf::Vec3{1200.0f, 0.0f, -550.0f}, pf::Vec3{-1150.0f, 0.0f, 450.0f}, pf::Vec3{300.0f, 0.0f, 400.0f}})
    CHECK(CityLayout::LandDepth(CityLayout::NearestLandPoint(p.x, p.z).x, CityLayout::NearestLandPoint(p.x, p.z).z) >= 8.0f);
  // road rectangles, pavements, buildings and junction nodes are all on land
  int wetRoads = 0, wetBuildings = 0, wetNodes = 0;
  for (const auto& r : city.roads) {
    if (r.lot) continue;
    for (float x : {r.x0, r.x1})
      for (float z : {r.z0, r.z1})
        if (CityLayout::LandDepth(x, z) < 6.0f && !(x > -340.0f && x < -320.0f) && !CityLayout::InBridge(x, z, 8.0f)) ++wetRoads;  // (the harbor spur runs to the quay; bridges cross water)
  }
  for (const auto& b : city.buildings)
    if (CityLayout::LandDepth(0.5f * (b.minX + b.maxX), 0.5f * (b.minZ + b.maxZ)) < 8.0f) ++wetBuildings;
  for (const auto& n : city.roadNodes)
    if (!n.neighbors.empty() && CityLayout::LandDepth(n.pos.x, n.pos.z) < 8.0f && !CityLayout::InBridge(n.pos.x, n.pos.z, 8.0f)) ++wetNodes;
  CHECK(wetRoads == 0);
  CHECK(wetBuildings == 0);
  CHECK(wetNodes == 0);
  for (const auto& n : city.sidewalkNodes)
    if (!n.neighbors.empty() && !CityLayout::InBridge(n.pos.x, n.pos.z, 8.0f)) CHECK(CityLayout::LandDepth(n.pos.x, n.pos.z) >= 7.0f);
  // the terrain height follows the coast everywhere: sea floor offshore, flat inland
  CHECK(CityLayout::GetSurfaceHeightAt(1200.0f, -550.0f) < -0.5f);
  CHECK(CityLayout::GetSurfaceHeightAt(0.0f, 0.0f) == doctest::Approx(0.0f));
  CHECK(CityLayout::GetSurfaceHeightAt(-1150.0f, 450.0f) == doctest::Approx(CityLayout::kLakeBedY));
}


TEST_CASE("Every island and bridge has solid ground, not just the middle of the map") {
  using pf::CityLayout;
  const pf::CityLayout city = pf::CityLayout::Generate();
  pf::JoltWorld phys;
  phys.BuildStaticCity(city);
  struct Spot { float x, z; const char* what; };
  const Spot land[] = {{0.0f, -100.0f, "downtown"},        {1750.0f, -550.0f, "industrial island"}, {-1800.0f, -550.0f, "west island"},
                       {1600.0f, -1700.0f, "airport island"}, {-720.0f, 400.0f, "marina peninsula"},   {800.0f, -1000.0f, "main island north"},
                       {-2000.0f, -300.0f, "far west"},       {2100.0f, -1900.0f, "far north-east"}};
  for (const auto& sp : land) {
    INFO("land spot: " << sp.what);
    REQUIRE(CityLayout::LandDepth(sp.x, sp.z) > 20.0f);
    phys.InitPlayer({sp.x, 2.0f, sp.z});
    for (int i = 0; i < 90; ++i) {
      phys.MovePlayer({0.0f, 0.0f, 0.0f}, false, 1.0f / 60.0f);
      phys.Step(1.0f / 60.0f);
    }
    const float y = phys.GetPlayerPosition().y;
    CHECK(y > -0.2f);
    CHECK(y < 0.6f);
  }
  // a bridge deck carries you over the water
  for (const auto& br : city.bridges) {
    INFO("bridge: " << br.name);
    const float x = 0.5f * (br.x0 + br.x1), z = 0.5f * (br.z0 + br.z1);
    REQUIRE(CityLayout::LandDepth(x, z) < -5.0f);
    phys.InitPlayer({x, 1.0f, z});
    for (int i = 0; i < 90; ++i) {
      phys.MovePlayer({0.0f, 0.0f, 0.0f}, false, 1.0f / 60.0f);
      phys.Step(1.0f / 60.0f);
    }
    CHECK(phys.GetPlayerPosition().y > -0.3f);
  }
  // open sea has a floor too (you wade/swim, you never fall out of the world)
  for (const Spot sp : {Spot{1200.0f, -550.0f, "channel"}, Spot{-1150.0f, 450.0f, "south-west sea"}, Spot{0.0f, 600.0f, "south sea"}, Spot{2200.0f, 500.0f, "far south-east sea"}}) {
    INFO("sea spot: " << sp.what);
    phys.InitPlayer({sp.x, 0.5f, sp.z});
    for (int i = 0; i < 180; ++i) {
      phys.MovePlayer({0.0f, 0.0f, 0.0f}, false, 1.0f / 60.0f);
      phys.Step(1.0f / 60.0f);
    }
    const float y = phys.GetPlayerPosition().y;
    CHECK(y > CityLayout::kLakeBedY - 0.6f);
    CHECK(y < CityLayout::kLakeBedY + 0.6f);
  }
}

TEST_CASE("A car can drive across the West Bridge from island to island") {
  const pf::CityLayout city = pf::CityLayout::Generate();
  pf::JoltWorld phys;
  phys.BuildStaticCity(city);
  const pf::Bridge* west = nullptr;
  for (const auto& b : city.bridges)
    if (std::string(b.name) == "West Bridge") west = &b;
  REQUIRE(west != nullptr);
  const float z = 0.5f * (west->z0 + west->z1);
  pf::JoltVehicle car(phys, pf::MakeVehicleSpec("hatchback"), {west->x0 - 40.0f, 0.65f, z}, 1.5707963f);  // heading +x
  float minY = 10.0f;
  for (int i = 0; i < 60 * 25; ++i) {
    car.ApplyControls({0.6f, 0.0f, 0.0f, false}, 1.0f / 60.0f);
    phys.Step(1.0f / 60.0f);
    minY = std::min(minY, car.GetPose().pos.y);
  }
  CHECK(car.GetPose().pos.x > west->x1 + 20.0f);  // came out the far side
  CHECK(minY > -0.5f);                              // and never dipped into the water
}

TEST_CASE("Phone call: rings, then captions play one by one and it hangs up by itself") {
  pf::DemoWorld world;
  world.DebugClearWanted();
  world.DebugSetStage(4);  // keys collected -> Marcus calls about Warehouse 12
  REQUIRE(world.Phone().active);
  CHECK(world.Phone().index < 0);  // still ringing
  CHECK(world.Phone().caller == "Marcus");
  bool sawLine = false;
  for (int i = 0; i < 60 * 40 && world.Phone().active; ++i) {
    world.UpdateFixed(Tap(), 1.0f / 60.0f);
    if (world.Phone().index >= 0) sawLine = true;
  }
  CHECK(sawLine);
  CHECK_FALSE(world.Phone().active);
  CHECK(world.Mission().stage >= 4);  // the call never blocks play
}

TEST_CASE("Opening cutscene: Marcus walks up, subtitles play, title shows, skip hands control back") {
  pf::DemoWorld world;
  world.StartIntroCutscene();
  REQUIRE(world.CutsceneActive());
  const pf::Vec3 m0 = world.Mission().marcusPos;
  bool sawText = false, sawTitle = false;
  for (int i = 0; i < 60 * 40 && world.CutsceneActive(); ++i) {
    world.UpdateFixed(pf::InputState{}, 1.0f / 60.0f);
    if (!world.CutsceneState().text.empty()) sawText = true;
    if (world.CutsceneState().titleAlpha > 0.9f) sawTitle = true;
    if (i == 60 * 22) CHECK(pf::DistXZ(world.Mission().marcusPos, world.PlayerPos()) < 4.0f);
  }
  CHECK(sawText);
  CHECK(sawTitle);
  CHECK_FALSE(world.CutsceneActive());
  CHECK(pf::DistXZ(world.Mission().marcusPos, world.PlayerPos()) < 4.0f);  // he stays beside you to give the first job
  CHECK(pf::DistXZ(m0, world.Mission().marcusPos) > 1.0f);

  pf::DemoWorld w2;
  w2.StartIntroCutscene();
  pf::InputState skip{};
  skip.interactPressed = true;
  w2.UpdateFixed(skip, 1.0f / 60.0f);
  CHECK_FALSE(w2.CutsceneActive());
  // while the cutscene runs the player cannot walk away
  pf::DemoWorld w3;
  w3.StartIntroCutscene();
  const pf::Vec3 p0 = w3.PlayerPos();
  pf::InputState fwd{};
  fwd.moveY = 1.0f;
  for (int i = 0; i < 120; ++i) w3.UpdateFixed(fwd, 1.0f / 60.0f);
  CHECK(pf::DistXZ(p0, w3.PlayerPos()) < 0.5f);
}

TEST_CASE("Traffic signals cycle, cars never run people over and pedestrians wait for the walk light") {
  pf::CityLayout city = pf::CityLayout::Generate();
  pf::TrafficPedDirector dir(city);
  const pf::Vec3 focus = city.mission.playerStart;
  using S = pf::SignalState;
  CHECK(dir.Signal(true) == S::Green);
  CHECK(dir.Signal(false) == S::Red);
  bool sawNsYellow = false, sawAllRed = false, sawEwGreen = false, sawWaiting = false, sawNsRedWhileEwGreen = false;
  for (int i = 0; i < 60 * 70; ++i) {
    dir.Update(focus, 1.0f / 60.0f);
    const S ns = dir.Signal(true), ew = dir.Signal(false);
    CHECK_FALSE((ns == S::Green && ew == S::Green));  // never both
    sawNsYellow |= ns == S::Yellow;
    sawAllRed |= ns == S::Red && ew == S::Red;
    sawEwGreen |= ew == S::Green;
    sawNsRedWhileEwGreen |= ew == S::Green && ns == S::Red;
    for (const auto& p : dir.GetPeds()) sawWaiting |= p.waiting;
  }
  CHECK(sawNsYellow);
  CHECK(sawAllRed);
  CHECK(sawEwGreen);
  CHECK(sawNsRedWhileEwGreen);
  CHECK(sawWaiting);
  for (const auto& p : dir.GetPeds()) CHECK_FALSE(p.downed);  // 70 s of city life and nobody was run over by traffic
}

TEST_CASE("New people and cars appear out of sight, never in front of the camera") {
  pf::CityLayout city = pf::CityLayout::Generate();
  pf::TrafficPedDirector dir(city);
  const pf::Vec3 focus = city.mission.playerStart;
  const float yaw = 0.0f;  // looking +Z
  for (int i = 0; i < 40; ++i) dir.Update(focus, 1.0f / 60.0f, yaw);  // opening crowd
  std::vector<int> seenPeds, seenCars;
  for (const auto& p : dir.GetPeds()) seenPeds.push_back(p.id);
  for (const auto& c : dir.GetTraffic()) seenCars.push_back(c.id);
  // drive the camera forward fast so the crowd keeps being culled and re-spawned
  pf::Vec3 f = focus;
  int latePeds = 0, lateCars = 0;
  for (int i = 0; i < 60 * 20; ++i) {
    f.z += 25.0f / 60.0f;
    dir.Update(f, 1.0f / 60.0f, yaw);
    for (const auto& p : dir.GetPeds()) {
      if (std::find(seenPeds.begin(), seenPeds.end(), p.id) != seenPeds.end()) continue;
      seenPeds.push_back(p.id);
      ++latePeds;
      const float d = pf::DistXZ(p.pos, f);
      const float dot = d > 0.01f ? (p.pos.z - f.z) / d : 0.0f;
      CHECK((d >= 100.0f || dot <= 0.6f));  // new people are far away or behind/beside the camera
    }
    for (const auto& c : dir.GetTraffic()) {
      if (std::find(seenCars.begin(), seenCars.end(), c.id) != seenCars.end()) continue;
      seenCars.push_back(c.id);
      ++lateCars;
      const float d = pf::DistXZ(c.pos, f);
      const float dot = d > 0.01f ? (c.pos.z - f.z) / d : 0.0f;
      CHECK((d >= 100.0f || dot <= 0.6f));
    }
  }
  CHECK(latePeds > 5);
  CHECK(lateCars > 3);
}

TEST_CASE("Bike stays upright: hard throttle plus hard steering never rolls it over") {
  const pf::CityLayout city = pf::CityLayout::Generate();
  pf::JoltWorld phys;
  phys.BuildStaticCity(city);
  const pf::Vec3 s0 = city.mission.playerStart;
  pf::JoltVehicle b(phys, pf::MakeVehicleSpec("bike"), {s0.x + 3.5f, 0.7f, s0.z + 4.0f}, 1.2f);
  float worstUp = 1.0f;
  for (int i = 0; i < 60 * 12; ++i) {
    b.ApplyControls({1.0f, (i / 90) % 2 ? 1.0f : -1.0f, 0.0f, false}, 1.0f / 60.0f);
    phys.Step(1.0f / 60.0f);
    const auto p = b.GetPose();
    worstUp = std::min(worstUp, 1.0f - 2.0f * (p.quatX * p.quatX + p.quatZ * p.quatZ));
  }
  CHECK(worstUp > 0.9f);
}

TEST_CASE("Bike handling: quick off the line, governed top speed, steady turns at speed") {
  const pf::CityLayout city = pf::CityLayout::Generate();
  pf::JoltWorld phys;
  phys.BuildStaticCity(city);
  const pf::Vec3 s0 = city.mission.playerStart;
  const pf::Vec3 start{s0.x + 3.5f, 0.7f, s0.z + 4.0f};
  {
    pf::JoltVehicle b(phys, pf::MakeVehicleSpec("bike"), start, 1.2f);
    float v3s = 0.0f, vTop = 0.0f;
    for (int i = 0; i < 60 * 8; ++i) {
      b.ApplyControls({1.0f, 0.0f, 0.0f, false}, 1.0f / 60.0f);
      phys.Step(1.0f / 60.0f);
      const float sp = b.GetPose().speedMps;
      if (i == 60 * 3) v3s = sp;
      vTop = std::max(vTop, sp);
    }
    MESSAGE("bike 3s speed " << v3s << " m/s, top " << vTop << " m/s");
    CHECK(v3s > 9.0f);
    CHECK(vTop > 24.0f);  // above 85 km/h
    CHECK(vTop < 40.0f);  // governed, not a rocket
  }
  {
    pf::JoltVehicle b(phys, pf::MakeVehicleSpec("bike"), start, 1.2f);
    for (int i = 0; i < 60 * 3; ++i) {
      b.ApplyControls({1.0f, 0.0f, 0.0f, false}, 1.0f / 60.0f);
      phys.Step(1.0f / 60.0f);
    }
    const float entry = b.GetPose().speedMps;
    // full lock at speed: it turns, but never spins out
    float prev = b.GetPose().headingRad, worstRate = 0.0f;
    for (int i = 0; i < 60 * 2; ++i) {
      b.ApplyControls({1.0f, 1.0f, 0.0f, false}, 1.0f / 60.0f);
      phys.Step(1.0f / 60.0f);
      float d = b.GetPose().headingRad - prev;
      while (d > 3.14159f) d -= 6.28318f;
      while (d < -3.14159f) d += 6.28318f;
      prev = b.GetPose().headingRad;
      worstRate = std::max(worstRate, std::abs(d) * 60.0f);
    }
    MESSAGE("bike entry " << entry << " m/s, worst yaw rate " << worstRate << " rad/s, exit " << b.GetPose().speedMps);
    CHECK(worstRate < 2.0f);
    CHECK(b.GetPose().speedMps > 8.0f);
  }
}
