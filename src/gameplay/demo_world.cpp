#include "gameplay/demo_world.hpp"
#include <algorithm>
#include <cmath>

namespace pf {

const char* const kMissionObjectives[kMissionObjectiveCount] = {
    "Arrive at the central bus station",
    "Meet Marcus near the parking entrance",
    "Accept the delivery job from Marcus",
    "Collect the vehicle keys",
    "Drive to the Old Harbor (Warehouse 12)",
    "Collect the mysterious package",
    "Escape from the gang",
    "Bring the package to Marcus inside the safe house",
    "Receive your $500 from Marcus"};

namespace {
constexpr float kGangCatchRadiusCar = 6.5f;
constexpr float kGangCatchRadiusFoot = 5.5f;
constexpr float kGangEscapeDist = 80.0f;
constexpr float kGangEscapeHoldSec = 4.0f;
}  // namespace

DemoWorld::DemoWorld() : city_(CityLayout::Shared()), crowd_(city_) {
  playerPos_ = city_.playerSpawn;
  jolt_.BuildStaticCity(city_);
  jolt_.InitPlayer(playerPos_);

  // Everything parked in the lots, car port, garage bay and the station parking area
  for (const auto& pc : city_.parkedCars) {
    const ParkingBay& bay = city_.bays[static_cast<size_t>(pc.bay)];
    const int h = SpawnVehicle(pc.specId, {bay.center.x, 0.65f, bay.center.z}, bay.headingRad);
    if (pc.specId == "sedan" && DistXZ(bay.center, city_.mission.marcusPos) < 5.0f) {
      missionCarHandle_ = h;
      missionCarPos_ = {bay.center.x, 0.65f, bay.center.z};
      missionCarHeading_ = bay.headingRad;
    }
  }

  BuildPickups();
  // a bike by the kerb where the coach drops you: no key needed, so you can always get around
  SpawnVehicle("bike", {city_.mission.playerStart.x + 3.5f, 0.7f, city_.mission.playerStart.z + 4.0f}, 1.2f);
  camYawRad_ = 0.0f;  // looking +Z (south), down the spine road towards the station
  playerHeadingRad_ = camYawRad_;
  EnterStage(0);  // Mission 1 'Easy Money' runs first; the story mission (stage 1+) starts when it is done
  ShowToast("Alex Carter steps off the bus in Neon Bay: one bag, little money, one contact.");
}

int DemoWorld::SpawnVehicle(const std::string& specId, const Vec3& pos, float headingRad) {
  auto veh = std::make_unique<JoltVehicle>(jolt_, MakeVehicleSpec(specId), pos, headingRad);
  const int handle = nextVehicleHandle_++;
  vehicles_.push_back({handle, std::move(veh)});
  return handle;
}

void DemoWorld::DebugTeleport(float x, float z, float camYawRad, float camPitchRad) {
  playerPos_ = {x, 0.25f, z};
  jolt_.TeleportPlayer(playerPos_);
  camYawRad_ = camYawRad;
  camPitchRad_ = camPitchRad;
  playerHeadingRad_ = camYawRad;
}

const JoltVehicle* DemoWorld::GetDrivenVehicle() const {
  if (drivingHandle_ < 0) return nullptr;
  for (const auto& e : vehicles_) {
    if (e.handle == drivingHandle_) return e.physics.get();
  }
  return nullptr;
}

void DemoWorld::ShowToast(const std::string& text) {
  toast_ = text;
  toastSec_ = 3.5f;
}

void DemoWorld::HandleVehicleToggle() {
  if (drivingHandle_ >= 0) {
    for (auto& e : vehicles_) {
      if (e.handle == drivingHandle_) {
        e.physics->driverPresent = false;
        const auto pose = e.physics->GetPose();
        const float ch = std::cos(pose.headingRad);
        const float sh = std::sin(pose.headingRad);
        const Vec3 dirs[3] = {{ch, 0.0f, -sh}, {-ch, 0.0f, sh}, {-sh, 0.0f, -ch}};
        const float dists[3] = {2.2f, 2.2f, 3.2f};
        Vec3 exitPos = {pose.pos.x, pose.pos.y + 1.0f, pose.pos.z};
        const Vec3 castStart = {pose.pos.x, pose.pos.y + 0.65f, pose.pos.z};
        for (int k = 0; k < 3; ++k) {
          const auto hit = jolt_.CastRay(castStart, dirs[k], dists[k] + 0.5f, e.physics->BodyId());
          if (!hit.hit) {
            exitPos = {pose.pos.x + dirs[k].x * dists[k], pose.pos.y + 0.4f, pose.pos.z + dirs[k].z * dists[k]};
            break;
          }
        }
        if (CityLayout::IsWaterXZ(exitPos.x, exitPos.z)) exitPos = RespawnPoint();
        jolt_.SetPlayerCollisionEnabled(true);
        jolt_.TeleportPlayer(exitPos);
        playerPos_ = exitPos;
        break;
      }
    }
    drivingHandle_ = -1;
    return;
  }

  // Cars are locked until you have Marcus's keys; the bike never is.
  auto isBike = [](const ActiveVehicleEntry& e) { return e.physics->Spec().id == "bike"; };
  const bool carNearby = [&] {
    for (const auto& e : vehicles_)
      if (!e.gang && !isBike(e) && DistXZ(playerPos_, e.physics->GetPose().pos) < 4.5f) return true;
    return crowd_.FindNearestCar(playerPos_, 4.8f) != nullptr;
  }();
  bool bikeNearby = false;
  for (const auto& e : vehicles_) bikeNearby |= isBike(e) && DistXZ(playerPos_, e.physics->GetPose().pos) < 4.5f;
  if (carNearby && !bikeNearby && !mission_.vehicleAccess) {
    ShowToast("Locked. No keys yet - take the bike instead.");
    return;
  }

  int bestH = -1;
  float bestD = 4.5f;
  for (const auto& e : vehicles_) {
    if (e.gang) continue;
    if (!mission_.vehicleAccess && !isBike(e)) continue;
    const float d = DistXZ(playerPos_, e.physics->GetPose().pos);
    if (d < bestD) {
      bestD = d;
      bestH = e.handle;
    }
  }
  if (bestH >= 0) {
    for (auto& e : vehicles_) {
      if (e.handle == bestH) {
        e.physics->driverPresent = true;
        drivingHandle_ = bestH;
        jolt_.SetPlayerCollisionEnabled(false);
        return;
      }
    }
  }

  if (const auto* car = crowd_.FindNearestCar(playerPos_, 4.8f)) {
    const std::string specId = car->specId;
    const Vec3 pos = {car->pos.x, car->pos.y + 0.45f, car->pos.z};
    const float head = car->headingRad;
    crowd_.RemoveTrafficCar(car->id);
    const int h = SpawnVehicle(specId, pos, head);
    vehicles_.back().physics->driverPresent = true;
    drivingHandle_ = h;
    jolt_.SetPlayerCollisionEnabled(false);
    RaiseWanted(1);  // carjacking
  }
}

// Where you land after a splash: near the harbor while that part of the mission is running.
Vec3 DemoWorld::RespawnPoint() const {
  if (mission_.stage >= 4 && mission_.stage <= 6) return {city_.mission.harborMarker.x + 3.5f, 0.25f, city_.mission.harborMarker.z - 2.0f};
  if (CityLayout::IsWaterXZ(playerPos_.x, playerPos_.z)) {  // splashed in the sea: back to the nearest bit of beach
    return CityLayout::NearestLandPoint(playerPos_.x, playerPos_.z);
  }
  return city_.playerSpawn;
}

void DemoWorld::DebugRideBike() {
  for (const auto& e : vehicles_) {
    if (e.physics->Spec().id != "bike") continue;
    const auto p = e.physics->GetPose();
    playerPos_ = {p.pos.x - 1.4f, 0.25f, p.pos.z};
    jolt_.TeleportPlayer(playerPos_);
    HandleVehicleToggle();
    return;
  }
}

void DemoWorld::RemoveVehicle(int handle) {
  for (size_t i = 0; i < vehicles_.size(); ++i) {
    if (vehicles_[i].handle == handle) {
      if (drivingHandle_ == handle) {
        drivingHandle_ = -1;
        jolt_.SetPlayerCollisionEnabled(true);
      }
      vehicles_.erase(vehicles_.begin() + static_cast<ptrdiff_t>(i));
      return;
    }
  }
}

void DemoWorld::SpawnGang() {
  RemoveGang();
  const MissionSites& m = city_.mission;
  const char* specs[2] = {"city_taxi", "pickup_truck"};
  for (int i = 0; i < 2; ++i) {
    SpawnVehicle(specs[i], m.gangSpawn[i], m.gangHeading);
    vehicles_.back().gang = true;
  }
  mission_.gangActive = true;
  gangEngaged_ = false;
  mission_.gangCatch = 0.0f;
  mission_.gangEscape = 0.0f;
  escapeHoldSec_ = 0.0f;
}

void DemoWorld::RemoveGang() {
  for (size_t i = vehicles_.size(); i-- > 0;) {
    if (vehicles_[i].gang) vehicles_.erase(vehicles_.begin() + static_cast<ptrdiff_t>(i));
  }
  mission_.gangActive = false;
  mission_.gangCatch = 0.0f;
  mission_.gangEscape = 0.0f;
  escapeHoldSec_ = 0.0f;
  goons_.clear();
  goonLoseSec_ = 0.0f;
}

void DemoWorld::RetryChase() { FailMission("The gang caught you"); }

void DemoWorld::PlacePlayer(const Vec3& p) {
  playerPos_ = {p.x, 0.25f, p.z};
  jolt_.SetPlayerCollisionEnabled(true);
  jolt_.TeleportPlayer(playerPos_);
}

void DemoWorld::RespawnMissionCar(const Vec3& pos, float heading) {
  if (drivingHandle_ >= 0) {
    for (auto& e : vehicles_)
      if (e.handle == drivingHandle_) e.physics->driverPresent = false;
    drivingHandle_ = -1;
  }
  if (missionCarHandle_ >= 0) RemoveVehicle(missionCarHandle_);
  missionCarHandle_ = SpawnVehicle("sedan", pos, heading);
}

// Busted / Wasted / caught by the gang while on the job: MISSION FAILED, then back to the last checkpoint.
void DemoWorld::FailMission(const std::string& reason) {
  const MissionSites& m = city_.mission;
  mission_.failSec = 5.0f;
  mission_.failReason = reason;
  health_ = 100.0f;
  RemoveGang();
  RemovePolice();
  wanted_ = 0;
  arrest_ = {};
  phone_ = {};
  dialogue_.clear();
  dialogueIndex_ = -1;
  const int stage = mission_.stage;
  if (stage <= 4) {  // checkpoint: Marcus's car and the keys
    RespawnMissionCar(missionCarPos_, missionCarHeading_);
    PlacePlayer({m.keysPos.x - 1.6f, 0.0f, m.keysPos.z - 0.8f});
    EnterStage(3);
    ShowToast("Back at the parking lot - get the keys again.");
  } else if (stage == 5) {  // checkpoint: the warehouse dock
    RespawnMissionCar(m.harborRetry, m.harborRetryHeading);
    PlacePlayer({m.harborRetry.x + 3.0f, 0.0f, m.harborRetry.z + 0.5f});
    EnterStage(5);
    ShowToast("Back at Warehouse 12.");
  } else {  // 6/7: back at the dock with the package, the gang is on its way again
    RespawnMissionCar(m.harborRetry, m.harborRetryHeading);
    PlacePlayer({m.harborRetry.x + 3.0f, 0.0f, m.harborRetry.z + 0.5f});
    EnterStage(6);
    ShowToast("Back at Warehouse 12 with the package - get out of there!");
  }
  playerHeadingRad_ = camYawRad_ = stage <= 4 ? 0.0f : 3.14159265f * 1.5f;
}

// Left mouse / Q: a straight punch. The fist lands 0.12 s into the swing, reach 1.7 m, in front of you only.
void DemoWorld::TickPunch(const InputState& input, float dtSec) {
  punchCdSec_ = std::max(0.0f, punchCdSec_ - dtSec);
  const float before = punchAnimSec_;
  punchAnimSec_ = std::max(0.0f, punchAnimSec_ - dtSec);
  const bool free = drivingHandle_ < 0 && !DialogueActive() && !arrest_.active && !cutscene_.active;
  if (input.firePressed && free && punchCdSec_ <= 0.0f) {
    punchCdSec_ = 0.5f;
    punchAnimSec_ = 0.32f;
    punchPending_ = true;
    Emit(SfxKind::CarDoor, playerPos_, 0.35f);  // whoosh stand-in
    return;
  }
  if (!punchPending_ || !(before > 0.2f && punchAnimSec_ <= 0.2f)) return;
  punchPending_ = false;
  const float fx = std::sin(playerHeadingRad_), fz = std::cos(playerHeadingRad_);
  bool down = false;
  const int hits = crowd_.PunchPeds(playerPos_, playerHeadingRad_, 1.7f, down);
  int goonHits = 0;
  for (auto& g : goons_) {
    const float dx = g.pos.x - playerPos_.x, dz = g.pos.z - playerPos_.z;
    const float d = std::sqrt(dx * dx + dz * dz);
    if (d > 1.9f || d < 1e-4f || (dx * fx + dz * fz) / d < 0.3f) continue;
    g.stunSec = 1.2f;
    g.pos.x += dx / d * 1.4f;
    g.pos.z += dz / d * 1.4f;
    ++goonHits;
  }
  if (hits + goonHits > 0) {
    Emit(SfxKind::PedHit, playerPos_);
    crowd_.BroadcastThreat(playerPos_, 14.0f);
    if (down) RaiseWanted(1);  // knocked someone out in public
  }
}

// ------------------------------------------------------------------ health, armor, car damage
void DemoWorld::BuildPickups() {
  pickups_.clear();
  for (const auto& n : city_.roadNodes) {
    if (pickups_.size() >= 90) break;
    if (n.neighbors.empty() || !CityLayout::IsLandXZ(n.pos.x, n.pos.z)) continue;
    bool near = false;
    for (const auto& p : pickups_) near |= DistXZ(p.pos, n.pos) < 95.0f;
    if (near) continue;
    Pickup p;
    p.pos = {n.pos.x + 4.0f, CityLayout::GetSurfaceHeightAt(n.pos.x + 4.0f, n.pos.z) + 0.8f, n.pos.z};
    p.armor = pickups_.size() % 2 == 1;
    pickups_.push_back(p);
  }
}

void DemoWorld::DamagePlayer(float dmg) {
  if (dmg <= 0.0f || arrest_.active || mission_.failSec > 3.0f) return;
  const float soak = std::min(armor_, dmg);  // armor takes the hit first
  armor_ -= soak;
  health_ -= dmg - soak;
  if (health_ <= 0.0f) {
    health_ = 0.0f;
    KillPlayer();
  }
}

void DemoWorld::KillPlayer() {
  Emit(SfxKind::Wasted, playerPos_);
  if (drivingHandle_ >= 0) HandleVehicleToggle();
  if (mission_.stage >= 3 && mission_.stage <= 7) {
    FailMission("Wasted");
    return;
  }
  RemovePolice();
  wanted_ = 0;
  const MissionSites& m = city_.mission;
  jolt_.SetPlayerCollisionEnabled(true);
  playerPos_ = m.policeSpawn;
  jolt_.TeleportPlayer(playerPos_);
  playerHeadingRad_ = camYawRad_ = m.policeSpawnYaw;
  const int fine = std::min(mission_.cash, 100);
  mission_.cash -= fine;
  health_ = 100.0f;
  armor_ = 0.0f;
  ShowToast(std::string("Wasted. You wake up in hospital") + (fine > 0 ? " (-$" + std::to_string(fine) + ")" : std::string()));
}

void DemoWorld::DamageCar(ActiveVehicleEntry& e, float dmg) {
  if (e.police || dmg <= 0.0f || e.health <= 0.0f) return;
  e.health = std::max(0.0f, e.health - dmg);
  if (e.health <= 0.0f) {  // blown up after the vehicle loop is done with it
    carExplodePending_ = true;
    explodeHandle_ = e.handle;
  }
}

void DemoWorld::DebugDamageDrivenCar(float dmg) {
  for (auto& e : vehicles_)
    if (e.handle == drivingHandle_) DamageCar(e, dmg);
}

void DemoWorld::ExplodeCar(int handle) {
  Vec3 pos{};
  bool found = false;
  for (const auto& e : vehicles_)
    if (e.handle == handle) {
      pos = e.physics->GetPose().pos;
      found = true;
    }
  if (!found) return;
  const bool wasDriving = handle == drivingHandle_;
  const bool wasMissionCar = handle == missionCarHandle_;
  explosions_.push_back({pos, 0.0f});
  Emit(SfxKind::Crash, pos, 1.0f);
  crowd_.BroadcastThreat(pos, 30.0f);
  if (wasDriving) HandleVehicleToggle();  // thrown clear
  RemoveVehicle(handle);
  if (wasMissionCar) missionCarHandle_ = -1;
  const float d = DistXZ(playerPos_, pos);
  DamagePlayer(wasDriving ? 55.0f : std::max(0.0f, 45.0f * (1.0f - d / 9.0f)));
  if (wasMissionCar && mission_.stage >= 3 && mission_.stage <= 7 && mission_.failSec <= 0.0f)
    FailMission("The car was destroyed");
}

void DemoWorld::TickVitals(float dtSec) {
  hurtCdSec_ = std::max(0.0f, hurtCdSec_ - dtSec);
  for (auto& x : explosions_) x.t += dtSec;
  explosions_.erase(std::remove_if(explosions_.begin(), explosions_.end(), [](const Explosion& x) { return x.t > 1.8f; }),
                    explosions_.end());
  if (carExplodePending_) {
    carExplodePending_ = false;
    ExplodeCar(explodeHandle_);
    explodeHandle_ = -1;
  }
  // a gang car that clips you at speed hurts (police cruisers never touch you)
  if (drivingHandle_ < 0 && hurtCdSec_ <= 0.0f) {
    for (const auto& e : vehicles_) {
      if (!e.gang) continue;
      const auto pose = e.physics->GetPose();
      if (DistXZ(pose.pos, playerPos_) < 2.8f && pose.speedMps > 6.0f) {
        DamagePlayer(22.0f);
        hurtCdSec_ = 1.2f;
        Emit(SfxKind::PedHit, playerPos_);
        break;
      }
    }
  }
  for (auto& p : pickups_) {
    if (p.respawnSec > 0.0f) {
      p.respawnSec = std::max(0.0f, p.respawnSec - dtSec);
      continue;
    }
    if (DistXZ(p.pos, playerPos_) > 2.2f) continue;
    if (p.armor && armor_ < 100.0f) {
      armor_ = 100.0f;
      p.respawnSec = 60.0f;
      Emit(SfxKind::Chime, playerPos_, 0.8f);
      ShowToast("Body armor: 100");
    } else if (!p.armor && health_ < 100.0f) {
      health_ = 100.0f;
      p.respawnSec = 60.0f;
      Emit(SfxKind::Chime, playerPos_, 0.8f);
      ShowToast("Health restored: 100");
    }
  }
}

// ------------------------------------------------------------------ paint shop + Mission 1
// Hollow Garage paint bay: drive in, stop, press R ($100). The roller door comes down, the bay sprays the car a new colour,
// the door goes back up. If the cops were after you and none is within 35 m, they have lost the car and the stars drop.
void DemoWorld::TickWorkshop(float dtSec) {
  const bool wantRepaint = repaintRequest_;
  repaintRequest_ = false;
  const Vec3 w = city_.mission.workshopMarker;
  if (!workshopKnown_ && DistXZ(playerPos_, w) < 25.0f) {
    workshopKnown_ = true;
    ShowToast("Hollow Garage: drive into the bay and press R to repaint ($100).");
  }
  const float target = (repaintPhase_ == 1 || repaintPhase_ == 2) ? 1.0f : 0.0f;
  shutter_ += std::clamp(target - shutter_, -dtSec / 1.2f, dtSec / 1.2f);

  if (repaintPhase_ > 0) {
    repaintT_ += dtSec;
    if (repaintPhase_ == 1 && shutter_ >= 0.999f) {
      repaintPhase_ = 2;
      repaintT_ = 0.0f;
      ShowToast("Door down. Spraying...");
    } else if (repaintPhase_ == 2 && repaintT_ >= 2.6f) {
      for (auto& e : vehicles_)
        if (e.handle == drivingHandle_) e.paint = e.paint % 4 + 1;
      Emit(SfxKind::Money, playerPos_);
      if (wanted_ > 0) {
        RemovePolice();
        wanted_ = 0;
        Emit(SfxKind::WantedClear, playerPos_);
        ShowToast("Fresh paint. The police lost track of your car.");
      } else {
        ShowToast("Fresh paint. Looks like a new car.");
      }
      repaintPhase_ = 3;
      repaintT_ = 0.0f;
    } else if (repaintPhase_ == 3 && shutter_ <= 0.001f) {
      repaintPhase_ = 0;
    }
    return;
  }

  const bool inBay = drivingHandle_ >= 0 && std::abs(playerPos_.x - w.x) < 2.3f && std::abs(playerPos_.z - w.z) < 2.8f &&
                     playerSpeedMps_ < 2.5f;
  if (!workshopKnown_ || !inBay || arrest_.active) return;
  prompt_ = wanted_ > 0 ? "Press R: repaint car $100 - the cops lose your car" : "Press R: repaint car $100";
  if (!wantRepaint) return;
  if (mission_.cash < 100) {
    ShowToast("A repaint costs $100.");
    return;
  }
  if (wanted_ > 0) {
    float nearest = 1e9f;
    for (const auto& e : vehicles_)
      if (e.police) nearest = std::min(nearest, DistXZ(e.physics->GetPose().pos, playerPos_));
    for (const auto& o : officers_) nearest = std::min(nearest, DistXZ(o.pos, playerPos_));
    if (nearest < 35.0f) {
      ShowToast("The cops are too close - they would see the door close. Lose them first.");
      return;
    }
  }
  mission_.cash -= 100;
  repaintPhase_ = 1;
  repaintT_ = 0.0f;
  Emit(SfxKind::CarDoor, playerPos_);
}

// Mission 1 "Easy Money" (Marcus gives it in person, a bus-station locker holds the parcel, Dutch at the Hollow Garage pays):
//   1 talk to Marcus -> 2 open locker 14 -> 3 deliver to Dutch (+$200, finds the paint shop) -> Mission 2 opens.
void DemoWorld::TickSideMission() {
  const MissionSites& m = city_.mission;
  int& s = mission_.sideStage;
  if (mission_.stage > 0) return;
  auto marker = [&](const Vec3& p, float r, uint32_t rgba, const char* obj) {
    mission_.markerPos = {p.x, 0.0f, p.z};
    mission_.markerRadius = r;
    mission_.markerColorRgba = rgba;
    mission_.sideObjective = obj;
  };
  if (s == 0) {
    if (!cutscene_.active) {
      s = 1;
      marker(mission_.marcusPos, 2.2f, 0xFFC857FF, "Talk to Marcus");
    }
    return;
  }
  mission_.packageVisible = s == 2;
  if (drivingHandle_ >= 0 || DialogueActive()) return;
  if (s == 1 && DistXZ(playerPos_, mission_.marcusPos) < 3.4f) prompt_ = "Press F to talk to Marcus";
  else if (s == 2 && DistXZ(playerPos_, m.stationMarker) < 2.6f) prompt_ = "Press F to open locker 14";
  else if (s == 3 && DistXZ(playerPos_, mission_.dutchPos) < 3.4f) prompt_ = "Press F to talk to Dutch";
}

void DemoWorld::StartDialogue(std::vector<DialogueLine> lines) {
  dialogue_ = std::move(lines);
  dialogueIndex_ = dialogue_.empty() ? -1 : 0;
  EmitLineAudio();
}

void DemoWorld::AdvanceDialogue() {
  if (dialogueIndex_ < 0) return;
  ++dialogueIndex_;
  if (dialogueIndex_ >= static_cast<int>(dialogue_.size())) FinishDialogue();
  else EmitLineAudio();
}

void DemoWorld::FinishDialogue() {
  dialogueIndex_ = -1;
  dialogue_.clear();
  if (mission_.stage == 0) {  // Mission 1 beats
    const MissionSites& site = city_.mission;
    if (mission_.sideStage == 1) {  // Marcus gave the job: the locker is next
      mission_.sideStage = 2;
      mission_.sideObjective = "Open locker 14 at the bus station";
      mission_.markerPos = {site.stationMarker.x, 0.0f, site.stationMarker.z};
      mission_.markerRadius = 2.6f;
      mission_.markerColorRgba = 0x45B6FEFF;
      mission_.packagePos = {site.stationMarker.x, 0.9f, site.stationMarker.z};
      ShowToast("Locker 14 is at the bus station. There is a bike by the kerb if you want it.");
    } else if (mission_.sideStage == 3) {  // Dutch pays: Mission 1 is done, Mission 2 opens
      mission_.cash += 200;
      workshopKnown_ = true;
      Emit(SfxKind::Money, playerPos_);
      EnterStage(1);
      ShowToast("+$200. Paint shop found: Hollow Garage. Now meet Marcus at the parking entrance.");
    }
    return;
  }
  if (mission_.stage == 7) {  // hand-over and payment are one scene, inside the safe house
    mission_.cash += 500;
    mission_.vehicleAccess = true;
    mission_.safeHouseUnlocked = true;
    mission_.marcusContact = true;
    EnterStage(9);
    mission_.complete = true;
    mission_.completeSec = 16.0f;
    ShowToast("+$500");
  } else if (mission_.stage == 5) {
    mission_.workerBriefed = true;
    ShowToast("The worker points at the black package on the loading dock.");
  } else if (mission_.stage == 2) {
    EnterStage(3);
    ShowToast("Marcus: \"Take this car. Just get the package and come back.\"");
  } else if (mission_.stage == 8) {
    mission_.cash += 500;
    mission_.vehicleAccess = true;
    mission_.safeHouseUnlocked = true;
    mission_.marcusContact = true;
    EnterStage(9);
    mission_.complete = true;
    mission_.completeSec = 16.0f;
    ShowToast("+$500");
  }
}

bool DemoWorld::TryTalk() {
  if (drivingHandle_ < 0 && mission_.stage == 0) {  // Mission 1: Easy Money
    const MissionSites& site = city_.mission;
    int& side = mission_.sideStage;
    if (side == 1 && DistXZ(playerPos_, mission_.marcusPos) <= 3.4f) {
      StartDialogue({{"Marcus", "Alex! Before the real work, a quick one. Easy two hundred.", ""},
                     {"Alex", "I just got off a bus, Marcus. What do I have to do?", ""},
                     {"Marcus", "Locker 14 at the bus station. Take what's inside to Dutch at the Hollow Garage.", ""},
                     {"Alex", "What's inside?", ""},
                     {"Marcus", "Car parts. Dutch is waiting for them and he pays on delivery.", ""},
                     {"Alex", "That's it?", ""},
                     {"Marcus", "That's it. Take the bike by the kerb, it's quicker. I'll find us a car.", ""},
                     {"Marcus", "When you're done, meet me at the parking entrance.", ""}});
      return true;
    }
    if (side == 2 && DistXZ(playerPos_, site.stationMarker) <= 2.6f) {
      side = 3;
      mission_.packageVisible = false;
      mission_.sideObjective = "Take the parcel to Dutch at the Hollow Garage";
      mission_.markerPos = {mission_.dutchPos.x, 0.0f, mission_.dutchPos.z};
      mission_.markerRadius = 2.4f;
      mission_.markerColorRgba = 0xFF8C28FF;
      mission_.dutchVisible = true;
      Emit(SfxKind::PackagePickup, playerPos_);
      ShowToast("Locker 14: a heavy box of car parts. Take it to Dutch at the Hollow Garage.");
      return true;
    }
    if (side == 3 && mission_.dutchVisible && DistXZ(playerPos_, mission_.dutchPos) <= 3.4f) {
      StartDialogue({{"Dutch", "You're Marcus's friend? Right on time. That's my carburettor.", ""},
                     {"Alex", "Marcus said you'd pay on delivery.", ""},
                     {"Dutch", "Two hundred, as agreed. Here.", ""},
                     {"Alex", "Nice garage.", ""},
                     {"Dutch", "The bay behind me is the paint shop. Drive in, I'll drop the door, a hundred dollars a respray.", ""},
                     {"Alex", "Why would I repaint a car?", ""},
                     {"Dutch", "The cops hunt a car by its colour. New paint and they lose it. No questions asked.", ""},
                     {"Dutch", "Marcus is waiting for you at the parking entrance.", ""}});
      return true;
    }
    return false;
  }
  if (drivingHandle_ < 0 && mission_.stage == 5 && mission_.workerVisible && !mission_.workerBriefed &&
      DistXZ(playerPos_, mission_.workerPos) <= 3.4f) {
    StartDialogue({{"Worker", "You're here for the delivery?", "m1_w0"},
                   {"Alex", "Yeah. Marcus sent me.", "m1_w1"},
                   {"Worker", "Take that box.", "m1_w2"},
                   {"Alex", "Is this the package?", "m1_w3"},
                   {"Worker", "Yes. Don't open it.", "m1_w4"},
                   {"Alex", "I wasn't planning to.", "m1_w5"}});
    return true;
  }
  if (drivingHandle_ >= 0 || !mission_.marcusVisible) return false;
  if (mission_.stage != 2 && mission_.stage != 7 && mission_.stage != 8) return false;
  if (DistXZ(playerPos_, mission_.marcusPos) > 3.4f) return false;
  if (mission_.stage == 2) {
    StartDialogue({{"Marcus", "Come on. Let's talk somewhere quieter.", "m1_a0"},
                   {"Alex", "Sure. What's the job?", "m1_a1"},
                   {"Marcus", "I have a small delivery job.", "m1_a2"},
                   {"Alex", "What kind of delivery?", "m1_a3"},
                   {"Marcus", "Just a package. Pick it up from the harbor and bring it to an address.", "m1_a4"},
                   {"Alex", "What's inside?", "m1_a5"},
                   {"Marcus", "Nothing you need to worry about.", "m1_a6"},
                   {"Alex", "How much?", "m1_a7"},
                   {"Marcus", "Five hundred dollars.", "m1_a8"},
                   {"Alex", "Fine. I need the money anyway.", "m1_a9"},
                   {"Marcus", "Good. Let's get you a car.", "m1_a10"}});
  } else if (mission_.stage == 7) {
    if (wanted_ > 0) {
      ShowToast("The cops are on you. Lose them first.");
      return true;
    }
    StartDialogue({{"Marcus", "You made it.", "m1_h0"},
                   {"Alex", "I want some answers.", "m1_h1"},
                   {"Marcus", "First, let's finish the job.", "m1_h2"},
                   {"Alex", "Here. Take your package.", "m1_h3"},
                   {"Marcus", "Here's your five hundred.", "m1_b0"},
                   {"Alex", "You owe me an explanation.", "m1_b1"},
                   {"Marcus", "You got paid. That's what matters.", "m1_b2"},
                   {"Alex", "Those guys weren't ordinary people.", "m1_b3"},
                   {"Marcus", "Welcome to Neon Bay, Alex. Things aren't always what they seem.", "m1_b4"},
                   {"Alex", "I don't want trouble.", "m1_b5"},
                   {"Marcus", "Then stay out of other people's business.", "m1_b6"},
                   {"Phone", "*ring ring*  Unknown number.", "@ring"},
                   {"Unknown caller", "You have something that belongs to us.", "m1_b7"},
                   {"Alex", "Who is this?", "m1_b8"},
                   {"Unknown caller", "We'll meet soon. Ask your friend what he took.", "m1_b9"}});
  } else {
    StartDialogue({{"Marcus", "Here's your five hundred.", "m1_b0"},
                   {"Alex", "You owe me an explanation.", "m1_b1"},
                   {"Marcus", "You got paid. That's what matters.", "m1_b2"},
                   {"Alex", "Those guys weren't ordinary people.", "m1_b3"},
                   {"Marcus", "Welcome to Neon Bay, Alex. Things aren't always what they seem.", "m1_b4"},
                   {"Alex", "I don't want trouble.", "m1_b5"},
                   {"Marcus", "Then stay out of other people's business.", "m1_b6"},
                   {"Phone", "*ring ring*  Unknown number.", "@ring"},
                   {"Unknown caller", "You have something that belongs to us.", "m1_b7"},
                   {"Alex", "Who is this?", "m1_b8"},
                   {"Unknown caller", "We'll meet soon. Ask your friend what he took.", "m1_b9"}});
  }
  return true;
}

// Set the objective, its marker and every actor/flag that depends on it. Also used to jump stages for tests.
void DemoWorld::EnterStage(int stage) {
  const MissionSites& m = city_.mission;
  mission_.stage = stage;
  mission_.markerRadius = 0.0f;
  mission_.keysVisible = false;
  mission_.packageVisible = false;
  mission_.marcusVisible = true;
  mission_.marcusPos = {m.marcusPos.x, 0.0f, m.marcusPos.z};
  mission_.marcusYaw = m.marcusYaw;
  if (stage == 0) {  // Mission 1: Marcus stands right beside you where the coach dropped you
    mission_.marcusPos = {playerPos_.x - 1.1f, 0.0f, playerPos_.z + 2.6f};
    mission_.marcusYaw = std::atan2(1.1f, -2.6f);
  }
  mission_.dutchPos = {m.workshopDutch.x, 0.0f, m.workshopDutch.z};
  mission_.dutchYaw = std::atan2(m.workshopMarker.x - m.workshopDutch.x, m.workshopMarker.z - 8.0f - m.workshopDutch.z);
  if (stage >= 1) mission_.sideStage = 4;  // jumped in (tests / debug): the easy job counts as done
  mission_.dutchVisible = mission_.sideStage >= 3;  // jumped in (tests / debug): the easy job counts as done
  if (stage >= 4) {
    mission_.hasKeys = true;
    mission_.vehicleAccess = true;
  }
  mission_.hasPackage = stage >= 6 && stage <= 8;
  mission_.workerVisible = stage == 5 || stage == 6;
  mission_.workerRunning = stage == 6;
  if (stage == 5 || (stage == 6 && mission_.workerPos.z == 0.0f)) {
    mission_.workerPos = {m.packagePos.x - 1.4f, 0.0f, m.packagePos.z + 2.0f};  // by the roller door, next to the box
    mission_.workerPos.y = CityLayout::GetSurfaceHeightAt(mission_.workerPos.x, mission_.workerPos.z);
    mission_.workerYaw = std::atan2(m.harborMarker.x - mission_.workerPos.x, m.harborMarker.z - mission_.workerPos.z);
  }
  if (stage == 5) mission_.workerBriefed = false;
  if (stage != 4 && stage != 6) phone_ = {};
  if (stage != 6) RemoveGang();
  if (stage >= 7) {  // waiting inside the safe house
    mission_.marcusPos = m.marcusInside;
    mission_.marcusYaw = m.marcusInsideYaw;
  }
  if (stage >= 0 && stage < kMissionObjectiveCount) mission_.objective = kMissionObjectives[stage];
  switch (stage) {
    case 4:
      Emit(SfxKind::KeyPickup, playerPos_);
      StartPhoneCall("Marcus",
                     {{"Marcus", "You on your way?", "m1_c0"},
                      {"Alex", "Yeah. I'm heading there now.", "m1_c1"},
                      {"Marcus", "Look for Warehouse 12. Someone will be waiting.", "m1_c2"},
                      {"Alex", "Got it.", "m1_c3"},
                      {"Marcus", "And Alex?", "m1_c4"},
                      {"Alex", "What?", "m1_c5"},
                      {"Marcus", "Don't waste time. Just collect the package and leave.", "m1_c6"},
                      {"Alex", "Understood.", "m1_c7"}},
                     3.0f);
      break;
    case 6:
      Emit(SfxKind::PackagePickup, playerPos_);
      StartPhoneCall("Marcus",
                     {{"Marcus", "Alex, they found out where the case is. The Crew is on its way - get to the car!", "m1_e0"},
                      {"Alex", "Marcus, what the hell is going on?", "m1_d0"},
                      {"Marcus", "Just get out of there!", "m1_d1"},
                      {"Alex", "You said this was an easy delivery!", "m1_d2"},
                      {"Marcus", "I'll explain everything later. Just drive!", "m1_d3"},
                      {"Alex", "You better have some answers!", "m1_d4"},
                      {"Marcus", "Get to the address I sent you.", "m1_d5"}},
                     1.2f);
      RemovePolice();  // no heat while the gang scene runs
      wanted_ = 0;
      break;
    case 9: Emit(SfxKind::Money, playerPos_); break;
    default: Emit(SfxKind::Chime, playerPos_, 0.7f); break;
  }

  auto marker = [&](const Vec3& p, float r, uint32_t rgba) {
    mission_.markerPos = {p.x, 0.0f, p.z};
    mission_.markerRadius = r;
    mission_.markerColorRgba = rgba;
  };
  switch (stage) {
    case 0: break;  // the side job sets its own markers
    case 1: marker(m.marcusPos, 2.2f, 0xFFC857FF); break;
    case 2: marker(m.marcusPos, 2.2f, 0xFFC857FF); break;
    case 3:
      mission_.keysVisible = true;
      mission_.keysPos = m.keysPos;
      marker(m.keysPos, 1.6f, 0x3DDC97FF);
      break;
    case 4: marker(m.harborMarker, 6.5f, 0x45B6FEFF); break;
    case 5:
      mission_.packageVisible = true;
      mission_.packagePos = m.packagePos;
      marker(m.packagePos, 2.2f, 0xFFC857FF);
      break;
    case 6: SpawnGang(); break;
    case 7: marker(m.marcusInside, 1.9f, 0xFFC857FF); break;
    case 8: marker(m.marcusInside, 1.9f, 0xFFC857FF); break;
    default:
      mission_.objective = "Mission completed. Free roam.";
      break;
  }
}

void DemoWorld::DebugSetStage(int stage) {
  const MissionSites& m = city_.mission;
  EnterStage(stage);
  auto place = [&](const Vec3& p) {
    playerPos_ = {p.x, 0.25f, p.z};
    jolt_.TeleportPlayer(playerPos_);
  };
  switch (stage) {
    case 0: place(m.playerStart); break;
    case 1: place({m.stationMarker.x, 0.0f, m.stationMarker.z + 5.0f}); break;
    case 2: place({m.marcusPos.x, 0.0f, m.marcusPos.z - 2.2f}); break;
    case 3: place({m.keysPos.x - 1.6f, 0.0f, m.keysPos.z - 0.8f}); break;
    case 4: place({m.keysPos.x - 1.0f, 0.0f, m.keysPos.z - 1.0f}); break;
    case 5: place({m.packagePos.x, 0.0f, m.packagePos.z - 3.0f}); break;
    case 6: place({m.packagePos.x, 0.0f, m.packagePos.z - 6.0f}); break;
    case 7: place({m.marcusInside.x + 1.2f, 0.0f, m.marcusInside.z}); break;
    case 8: place({m.marcusInside.x, 0.0f, m.marcusInside.z}); break;
    default: break;
  }
}

void DemoWorld::Emit(SfxKind kind, Vec3 pos, float intensity, std::string id) {
  if (audioEvents_.size() < 64) audioEvents_.push_back({kind, pos, intensity, std::move(id)});
}

void DemoWorld::EmitLineAudio() {
  const DialogueLine* d = CurrentDialogue();
  if (!d) return;
  if (d->voice == "@ring") Emit(SfxKind::PhoneRing, playerPos_);
  else if (!d->voice.empty()) Emit(SfxKind::Voice, playerPos_, 1.0f, d->voice);
}

// Steering + throttle that chases a point: feelers swerve round obstacles, a stuck timer reverses out.
// stopDist > 0 means the target is a person on foot: ease off and stop that far away instead of ramming.
VehicleControls DemoWorld::ChaseControls(ActiveVehicleEntry& e, const Vec3& target, float baseThrottle, float stopDist,
                                         float dtSec, float& distOut) {
  const auto pose = e.physics->GetPose();
  const float dx = target.x - pose.pos.x, dz = target.z - pose.pos.z;
  const float dist = std::sqrt(dx * dx + dz * dz);
  distOut = dist;
  const float ch = std::cos(pose.headingRad), sh = std::sin(pose.headingRad);
  const float fx = sh, fz = ch;   // forward
  const float rx = -ch, rz = sh;  // right
  // Far away or behind a building: follow the street grid junction by junction instead of driving straight at you.
  float adx = dx, adz = dz;
  bool viaRoad = false;
  if (dist > 36.0f) {
    viaRoad = true;
    if (dist < 120.0f) {
      const Vec3 o{pose.pos.x, pose.pos.y + 0.8f, pose.pos.z};
      const float len = dist - 2.0f;
      const auto los = jolt_.CastRay(o, {dx / dist, 0.0f, dz / dist}, len, e.physics->BodyId());
      viaRoad = los.hit && los.fraction < 0.97f;
    }
    if (viaRoad) {
      const Vec3 wp = city_.NextRoadWaypoint(pose.pos, target);
      adx = wp.x - pose.pos.x;
      adz = wp.z - pose.pos.z;
    }
  }
  const float aLen = std::sqrt(adx * adx + adz * adz);
  const float inv = aLen > 0.01f ? 1.0f / aLen : 0.0f;
  const float dRight = (adx * rx + adz * rz) * inv;
  const float dFwd = (adx * fx + adz * fz) * inv;
  float steer = std::clamp(dRight * 2.6f, -1.0f, 1.0f);
  if (dFwd < -0.15f) steer = dRight >= 0.0f ? 1.0f : -1.0f;
  float throttle = dist < 5.0f ? baseThrottle * 0.55f : baseThrottle;
  float brake = 0.0f;
  if (stopDist > 0.0f) {
    const float want = std::clamp((dist - stopDist) * 0.6f, 0.0f, 18.0f);
    if (pose.speedMps > want + 1.5f) {
      throttle = 0.0f;
      brake = 1.0f;
    } else if (pose.speedMps >= want) {
      throttle = 0.0f;
    }
  }

  const float closeRange = stopDist > 0.0f ? stopDist + 4.0f : 7.0f;
  const Vec3 origin{pose.pos.x, pose.pos.y + 0.7f, pose.pos.z};
  const float lf = 9.0f;
  const auto hc = jolt_.CastRay(origin, {fx, 0.0f, fz}, lf, e.physics->BodyId());
  if (hc.hit && hc.fraction < 0.75f && dist > closeRange) {
    const Vec3 dirL{fx * 0.82f - rx * 0.57f, 0.0f, fz * 0.82f - rz * 0.57f};
    const Vec3 dirR{fx * 0.82f + rx * 0.57f, 0.0f, fz * 0.82f + rz * 0.57f};
    const auto hl = jolt_.CastRay(origin, dirL, lf, e.physics->BodyId());
    const auto hr = jolt_.CastRay(origin, dirR, lf, e.physics->BodyId());
    const float fl = hl.hit ? hl.fraction : 1.0f, fr = hr.hit ? hr.fraction : 1.0f;
    steer = fl > fr ? -1.0f : 1.0f;
    throttle = std::min(throttle, 0.5f);
  }

  if (e.reverseSec > 0.0f) {
    e.reverseSec -= dtSec;
    throttle = -0.85f;
    brake = 0.0f;
    steer = -steer;
  } else if (pose.speedMps < 1.2f && throttle > 0.0f && dist > std::max(8.0f, stopDist + 6.0f)) {
    e.stuckSec += dtSec;
    if (e.stuckSec > 1.4f) {
      e.reverseSec = 1.3f;
      e.stuckSec = 0.0f;
    }
  } else {
    e.stuckSec = 0.0f;
  }
  return {throttle, steer, brake, false};
}

void DemoWorld::TickGang(float dtSec) {
  if (!mission_.gangActive) return;
  float minDist = 1e9f;
  for (auto& e : vehicles_) {
    if (!e.gang) continue;
    float dist = 0.0f;
    const VehicleControls ctrl = ChaseControls(e, playerPos_, 0.85f, 0.0f, dtSec, dist);
    minDist = std::min(minDist, dist);
    if (gangFrozen_ || (e.goonsOut && !e.goonsDone)) e.physics->ApplyControls({0.0f, 0.0f, 0.5f, true}, dtSec);  // parked, doors open
    else e.physics->ApplyControls(ctrl, dtSec);
  }
  TickGoons(dtSec);
  float goonMin = 1e9f;
  for (const auto& g : goons_) goonMin = std::min(goonMin, DistXZ(g.pos, playerPos_));

  const bool driving = drivingHandle_ >= 0;
  const float catchR = driving ? kGangCatchRadiusCar : kGangCatchRadiusFoot;
  if (!driving && goonMin < 1.7f) mission_.gangCatch = std::min(1.0f, mission_.gangCatch + 0.9f * dtSec);  // grabbed by hand
  else if (minDist < catchR) mission_.gangCatch = std::min(1.0f, mission_.gangCatch + 0.38f * dtSec);
  else mission_.gangCatch = std::max(0.0f, mission_.gangCatch - 0.5f * dtSec);

  if (minDist < 60.0f) gangEngaged_ = true;
  if (gangEngaged_ && minDist > kGangEscapeDist) escapeHoldSec_ += dtSec;
  else escapeHoldSec_ = std::max(0.0f, escapeHoldSec_ - dtSec);
  mission_.gangEscape = std::clamp(escapeHoldSec_ / kGangEscapeHoldSec, 0.0f, 1.0f);
}

// When a gang car skids up next to you on foot, its crew piles out and runs you down. Get into a car (or outrun them,
// you sprint faster) and they give up; the car goes back to chasing.
void DemoWorld::TickGoons(float dtSec) {
  const bool driving = drivingHandle_ >= 0;
  for (auto& e : vehicles_) {
    if (!e.gang || e.goonsOut || e.goonsDone || driving || gangFrozen_) continue;
    const auto pose = e.physics->GetPose();
    if (DistXZ(pose.pos, playerPos_) > 24.0f || pose.speedMps > 14.0f) continue;
    e.goonsOut = true;
    const float rx = std::cos(pose.headingRad), rz = -std::sin(pose.headingRad);  // car's right-hand side
    for (int i = 0; i < 2; ++i) {
      const float side = i == 0 ? 2.1f : -2.1f;
      Goon g;
      g.pos = {pose.pos.x + rx * side, 0.0f, pose.pos.z + rz * side};
      g.pos.y = CityLayout::GetSurfaceHeightAt(g.pos.x, g.pos.z);
      g.heading = std::atan2(playerPos_.x - g.pos.x, playerPos_.z - g.pos.z);
      g.carHandle = e.handle;
      g.variant = static_cast<int>(goons_.size()) % 2;
      goons_.push_back(g);
    }
    Emit(SfxKind::Voice, playerPos_, 1.0f, "gang_shout");
    Emit(SfxKind::CarDoor, pose.pos);
    ShowToast("The gang piles out - run for a car!");
  }
  if (goons_.empty()) return;
  if (driving) {
    goonLoseSec_ += dtSec;
    if (goonLoseSec_ > 2.5f) {  // they lost you: back in the cars
      goons_.clear();
      goonLoseSec_ = 0.0f;
      for (auto& e : vehicles_)
        if (e.gang && e.goonsOut) e.goonsDone = true;
    }
    return;
  }
  goonLoseSec_ = 0.0f;
  for (auto& g : goons_) {
    if (g.stunSec > 0.0f) {
      g.stunSec -= dtSec;
      continue;
    }
    const float dx = playerPos_.x - g.pos.x, dz = playerPos_.z - g.pos.z;
    const float d = std::sqrt(dx * dx + dz * dz);
    g.heading = std::atan2(dx, dz);
    if (d > 1.2f) {
      const float step = 6.8f * dtSec;
      const float nx = g.pos.x + dx / d * step, nz = g.pos.z + dz / d * step;
      if (!CityLayout::IsWaterXZ(nx, nz) || CityLayout::InBridge(nx, nz) || CityLayout::IsPierXZ(nx, nz)) {
        g.pos.x = nx;
        g.pos.z = nz;
      }
      g.stride += 2.1f * dtSec;
      while (g.stride >= 1.0f) g.stride -= 1.0f;
    }
    g.pos.y = CityLayout::GetSurfaceHeightAt(g.pos.x, g.pos.z);
  }
}

// ------------------------------------------------------------------ police
void DemoWorld::RaiseWanted(int level) {
  if (arrest_.active) return;
  if (mission_.stage == 6) return;  // the gang scene is the only heat: no police until you have lost the gang
  if (wanted_ == 0) Emit(SfxKind::WantedUp, playerPos_);
  wanted_ = std::clamp(std::max(wanted_, level), 0, 3);
  evadeSec_ = 0.0f;
  ShowToast("Wanted! The police are coming.");
}

void DemoWorld::DebugClearWanted() {
  wanted_ = 0;
  evadeSec_ = 0.0f;
  for (size_t i = vehicles_.size(); i-- > 0;)
    if (vehicles_[i].police) vehicles_.erase(vehicles_.begin() + static_cast<ptrdiff_t>(i));
}

void DemoWorld::SpawnPoliceCar() {
  // come in from a road junction a good way off, nose pointing at you
  const RoadWayNode* best = nullptr;
  float bestScore = -1.0f;
  for (const auto& n : city_.roadNodes) {
    if (n.neighbors.empty()) continue;  // junctions in the sea carry no road
    const float d = DistXZ(n.pos, playerPos_);
    policeRng_ = policeRng_ * 1664525u + 1013904223u;
    const float jitter = static_cast<float>(policeRng_ >> 16) / 65535.0f;
    const float score = (d >= 55.0f && d <= 150.0f ? 200.0f : 0.0f) + jitter * 60.0f + std::min(d, 150.0f) * 0.1f;
    if (score > bestScore) {
      bestScore = score;
      best = &n;
    }
  }
  if (!best) return;
  const float head = std::atan2(playerPos_.x - best->pos.x, playerPos_.z - best->pos.z);
  SpawnVehicle("police_cruiser", {best->pos.x, 0.65f, best->pos.z}, head);
  vehicles_.back().police = true;
}

void DemoWorld::SpawnOfficers(const ActiveVehicleEntry& car) {
  if (officers_.size() >= 6) return;
  const auto pose = car.physics->GetPose();
  const float ch = std::cos(pose.headingRad), sh = std::sin(pose.headingRad);
  const int n = (drivingHandle_ >= 0 && wanted_ >= 2) ? 2 : 1;
  for (int i = 0; i < n; ++i) {
    const float side = i == 0 ? 1.0f : -1.0f;
    Officer o;
    o.pos = {pose.pos.x - ch * 1.7f * side, 0.0f, pose.pos.z + sh * 1.7f * side};
    o.heading = std::atan2(playerPos_.x - o.pos.x, playerPos_.z - o.pos.z);
    officers_.push_back(o);
  }
  Emit(SfxKind::Voice, {pose.pos.x, 0.0f, pose.pos.z}, 1.0f, drivingHandle_ >= 0 ? "police_out" : "police_stop");
}

void DemoWorld::RemovePolice() {
  for (size_t i = vehicles_.size(); i-- > 0;) {
    if (vehicles_[i].police) vehicles_.erase(vehicles_.begin() + static_cast<ptrdiff_t>(i));
  }
  officers_.clear();
  arrestSec_ = 0.0f;
  evadeSec_ = 0.0f;
}

void DemoWorld::BeginArrest(bool inCar) {
  if (inCar && drivingHandle_ >= 0) HandleVehicleToggle();  // the officers drag you out of the car
  arrest_ = {true, inCar, 0.0f};
  Emit(inCar ? SfxKind::Wasted : SfxKind::Busted, playerPos_);
  Emit(SfxKind::Voice, playerPos_, 1.0f, inCar ? "police_wasted" : "police_arrest");
}

void DemoWorld::FinishArrest() {
  const bool wasInCar = arrest_.inCar;
  if (mission_.stage >= 3 && mission_.stage <= 7) {  // on the job: busted/wasted = mission failed
    FailMission(wasInCar ? "Wasted" : "Busted");
    return;
  }
  if (drivingHandle_ >= 0) RemoveVehicle(drivingHandle_);  // the car is impounded
  RemovePolice();
  wanted_ = 0;
  arrest_ = {};
  const MissionSites& m = city_.mission;
  jolt_.SetPlayerCollisionEnabled(true);
  playerPos_ = m.policeSpawn;
  jolt_.TeleportPlayer(playerPos_);
  playerHeadingRad_ = camYawRad_ = m.policeSpawnYaw;
  const int fine = std::min(mission_.cash, 100);
  mission_.cash -= fine;
  ShowToast(std::string(wasInCar ? "Wasted. " : "Busted. ") + "You wake up at the police station" +
            (fine > 0 ? " (-$" + std::to_string(fine) + ")" : std::string()));
  if (mission_.stage == 6) {  // the gang lost you while the cops had you
    EnterStage(7);
  }
}

void DemoWorld::TickPolice(float dtSec) {
  if (mission_.failSec > 0.0f) mission_.failSec = std::max(0.0f, mission_.failSec - dtSec);
  if (arrest_.active) {
    arrest_.sec += dtSec;
    if (arrest_.sec >= ArrestState::kTotalSec) FinishArrest();
    return;
  }
  if (wanted_ <= 0) return;
  const bool driving = drivingHandle_ >= 0;

  policeSpawnCd_ -= dtSec;
  int cars = 0;
  for (const auto& e : vehicles_) cars += e.police ? 1 : 0;
  if (cars < wanted_ && policeSpawnCd_ <= 0.0f) {
    SpawnPoliceCar();
    policeSpawnCd_ = 5.0f;
  }

  // Cruisers never ram you: in a car they close in and stop ~7 m short, on foot ~15 m short. They only box you in when you stop.
  float minDist = 1e9f;
  for (auto& e : vehicles_) {
    if (!e.police) continue;
    float dist = 0.0f;
    const VehicleControls ctrl = ChaseControls(e, playerPos_, 0.8f, driving ? 7.0f : 15.0f, dtSec, dist);
    e.physics->ApplyControls(ctrl, dtSec);
    minDist = std::min(minDist, dist);
    const auto pose = e.physics->GetPose();
    const bool pinned = driving ? (dist < 13.0f && playerSpeedMps_ < 3.0f && pose.speedMps < 2.5f)
                                : (dist < 19.0f && pose.speedMps < 1.5f);
    e.pinSec = pinned ? e.pinSec + dtSec : std::max(0.0f, e.pinSec - dtSec);
    if (!e.officerOut && e.pinSec > (driving ? 1.2f : 0.4f)) {
      SpawnOfficers(e);
      e.officerOut = true;
    }
  }

  // Officers get out and walk up to you. In a car: walk to the door, pull you out, WASTED. On foot: run you down, BUSTED.
  const float reachR = driving ? 2.4f : 1.5f;
  const float officerSpeed = driving ? 3.4f : 5.0f;
  bool reached = false;
  float officerMin = 1e9f;
  for (auto& o : officers_) {
    const float dx = playerPos_.x - o.pos.x, dz = playerPos_.z - o.pos.z;
    const float d = std::sqrt(dx * dx + dz * dz);
    officerMin = std::min(officerMin, d);
    minDist = std::min(minDist, d);
    if (d > 0.05f) o.heading = std::atan2(dx, dz);
    const bool fleeing = driving && playerSpeedMps_ > 5.0f;  // you drove off: they cannot keep up on foot
    o.running = d > reachR - 0.3f && !fleeing;
    if (o.running) {
      const float step = std::min(officerSpeed * dtSec, d);
      o.pos.x += dx / d * step;
      o.pos.z += dz / d * step;
      o.stride += officerSpeed * 0.2f * dtSec;
      while (o.stride >= 1.0f) o.stride -= 1.0f;
    }
    if (d < reachR && (!driving || playerSpeedMps_ < 3.0f)) reached = true;
  }
  if (!officers_.empty() && driving && playerSpeedMps_ > 5.0f && officerMin > 7.0f) {
    officerLostSec_ += dtSec;  // you got away from the officers: they get back in their cruisers and the chase resumes
    if (officerLostSec_ > 2.5f) {
      officers_.clear();
      for (auto& e : vehicles_) {
        if (e.police) {
          e.officerOut = false;
          e.pinSec = 0.0f;
        }
      }
      officerLostSec_ = 0.0f;
    }
  } else {
    officerLostSec_ = 0.0f;
  }
  if (reached) {
    arrestSec_ += dtSec;
    if (arrestSec_ >= (driving ? 1.4f : 0.9f)) {
      BeginArrest(driving);
      return;
    }
  } else {
    arrestSec_ = std::max(0.0f, arrestSec_ - dtSec * 2.0f);
  }

  if (minDist > 95.0f) evadeSec_ += dtSec;
  else evadeSec_ = std::max(0.0f, evadeSec_ - dtSec * 0.5f);
  if (evadeSec_ >= 8.0f) {
    RemovePolice();
    wanted_ = 0;
    Emit(SfxKind::WantedClear, playerPos_);
    ShowToast("You lost the cops.");
  }
}

void DemoWorld::TickWorker(float dtSec) {
  if (!mission_.workerVisible || !mission_.workerRunning) return;
  // he bolts for the warehouse door when he sees the gang coming
  const Vec3 door{city_.mission.packagePos.x + 2.0f, 0.0f, city_.mission.packagePos.z + 3.0f};
  const float dx = door.x - mission_.workerPos.x, dz = door.z - mission_.workerPos.z;
  const float d = std::sqrt(dx * dx + dz * dz);
  if (d < 0.8f) {
    mission_.workerVisible = false;
    return;
  }
  mission_.workerYaw = std::atan2(dx, dz);
  mission_.workerPos.x += dx / d * 5.0f * dtSec;
  mission_.workerPos.z += dz / d * 5.0f * dtSec;
  mission_.workerPos.y = CityLayout::GetSurfaceHeightAt(mission_.workerPos.x, mission_.workerPos.z);
  mission_.workerStride += 2.2f * dtSec;
  while (mission_.workerStride >= 1.0f) mission_.workerStride -= 1.0f;
}

void DemoWorld::StartPhoneCall(const std::string& caller, std::vector<DialogueLine> lines, float ringSec) {
  phone_ = {};
  phone_.active = true;
  phone_.caller = caller;
  phone_.lines = std::move(lines);
  phone_.ringSec = ringSec;
  Emit(SfxKind::PhoneRing, playerPos_);
}

void DemoWorld::TickPhone(float dtSec) {
  if (!phone_.active) return;
  if (phone_.index < 0) {
    phone_.ringSec -= dtSec;
    if (phone_.ringSec > 0.0f) return;
    phone_.index = 0;
  } else {
    phone_.lineSec -= dtSec;
    if (phone_.lineSec > 0.0f) return;
    ++phone_.index;
  }
  if (phone_.index >= static_cast<int>(phone_.lines.size())) {
    phone_ = {};  // hung up
    return;
  }
  const DialogueLine& l = phone_.lines[static_cast<size_t>(phone_.index)];
  phone_.lineSec = std::max(2.2f, 0.055f * static_cast<float>(l.text.size()) + 1.3f);
  if (!l.voice.empty()) Emit(SfxKind::Voice, playerPos_, 1.0f, l.voice);
}

void DemoWorld::TickMission(float dtSec) {
  prompt_.clear();
  TickSideMission();
  TickWorkshop(dtSec);
  TickPhone(dtSec);
  TickWorker(dtSec);
  TickPolice(dtSec);
  if (mission_.completeSec > 0.0f) mission_.completeSec = std::max(0.0f, mission_.completeSec - dtSec);
  const MissionSites& m = city_.mission;
  const bool driving = drivingHandle_ >= 0;

  switch (mission_.stage) {
    case 0: break;  // Mission 1 'Easy Money' is driven by TickSideMission / TryTalk / FinishDialogue
    case 1:
      if (DistXZ(playerPos_, mission_.marcusPos) < 8.0f) {
        EnterStage(2);
        ShowToast("There's Marcus. Walk up to him.");
      }
      break;
    case 2:
      if (!driving && DistXZ(playerPos_, mission_.marcusPos) < 3.4f && !DialogueActive())
        prompt_ = "Press F to talk to Marcus";
      break;
    case 3:
      if (!driving && DistXZ(playerPos_, m.keysPos) < 1.6f) {
        EnterStage(4);
        ShowToast("Got the keys. Drive to the Old Harbor, Warehouse 12.");
      }
      break;
    case 4:
      if (DistXZ(playerPos_, m.harborMarker) < 7.5f) {
        if (driving) {
          EnterStage(5);
          ShowToast("Old Harbor, Warehouse 12. The black package is on the loading dock.");
        } else if (!DialogueActive()) {
          prompt_ = "Drive the car to the harbor (F to get in)";
        }
      }
      break;
    case 5:
      if (!mission_.workerBriefed) {
        if (!driving && DistXZ(playerPos_, mission_.workerPos) < 3.4f && !DialogueActive())
          prompt_ = "Press F to talk to the worker";
        else if (!driving && DistXZ(playerPos_, m.packagePos) < 4.0f && !DialogueActive())
          prompt_ = "Talk to the worker first";
      } else if (DistXZ(playerPos_, m.packagePos) < 2.4f) {
        EnterStage(6);
        ShowToast("Gang cars coming down the avenue - get to your car and go!");
      }
      break;
    case 6:
      TickGang(dtSec);
      if (mission_.gangCatch >= 1.0f) {
        RetryChase();
      } else if (mission_.gangEscape >= 1.0f) {
        EnterStage(7);
        ShowToast("You lost them. Marcus: \"Get to the address I sent you.\"");
      }
      break;
    case 7:
      if (!driving && DistXZ(playerPos_, mission_.marcusPos) < 3.4f && !DialogueActive())
        prompt_ = wanted_ > 0 ? "Lose the cops before you hand over the package" : "Press F to hand Marcus the package";
      else if (DistXZ(playerPos_, m.safeMarker) < 12.0f && !toastShownSafe_) {
        toastShownSafe_ = true;
        ShowToast("Marcus is waiting inside the safe house.");
      }
      break;
    default: break;
  }
}

// ------------------------------------------------------------------ opening cutscene
namespace {
struct CsLine {
  float t;
  bool alex;
  const char* text;
  const char* voice;
};
constexpr CsLine kCsLines[] = {
    {11.5f, false, "Alex! Over here!", "m1_s0"},
    {14.8f, true, "Marcus! It's been a long time.", "m1_s1"},
    {18.5f, false, "Welcome to Neon Bay. How was the journey?", "m1_s2"},
    {22.0f, true, "Long. I'm just glad to finally be here.", "m1_s3"},
    {25.0f, false, "Come on. Let's get out of here.", "m1_s4"},
    {27.6f, true, "First, tell me. Do you have any work for me?", "m1_s5"},
    {31.0f, false, "Actually, I might have something.", "m1_s6"},
};
float Lerp1(float a, float b, float u) { return a + (b - a) * u; }
Vec3 LerpV(const Vec3& a, const Vec3& b, float u) { return {Lerp1(a.x, b.x, u), Lerp1(a.y, b.y, u), Lerp1(a.z, b.z, u)}; }
float Unit(float t, float a, float b) { return std::clamp((t - a) / (b - a), 0.0f, 1.0f); }
}  // namespace

void DemoWorld::StartIntroCutscene() {
  cutscene_ = {};
  cutscene_.active = true;
  firstPerson_ = false;
  playerHeadingRad_ = 0.0f;
  dialogue_.clear();
  dialogueIndex_ = -1;
  mission_.marcusVisible = true;
  TickCutscene(0.0f);
}

void DemoWorld::SkipCutscene() {
  if (!cutscene_.active) return;
  cutscene_ = {};
  const MissionSites& m = city_.mission;
  mission_.marcusWalking = false;
  mission_.marcusPos = {m.marcusPos.x, 0.0f, m.marcusPos.z};
  mission_.marcusYaw = m.marcusYaw;
  if (mission_.stage == 0) {  // Mission 1: he stays beside you to give you the job
    mission_.marcusPos = {playerPos_.x - 1.1f, 0.0f, playerPos_.z + 2.6f};
    mission_.marcusYaw = std::atan2(1.1f, -2.6f);
  }
  camYawRad_ = 0.0f;
}

void DemoWorld::TickCutscene(float dtSec) {
  if (!cutscene_.active) return;
  Cutscene& c = cutscene_;
  c.t += dtSec;
  const float t = c.t;
  if (t >= Cutscene::kTotalSec) {
    SkipCutscene();
    return;
  }
  const Vec3 B = playerPos_;  // the hero stands where the bus dropped him, facing +Z
  auto at = [&](float x, float y, float z) { return Vec3{B.x + x, B.y + y, B.z + z}; };
  const Vec3 M0 = at(-9.0f, 0.0f, 17.0f);
  const Vec3 M1 = at(-1.1f, 0.0f, 2.6f);
  const float walkU = Unit(t, 11.0f, 20.0f);
  Vec3 mp = t < 11.0f ? M0 : LerpV(M0, M1, walkU);
  mp.y = B.y - 0.2f;
  const bool walking = t >= 11.0f && walkU < 1.0f;
  const float travelYaw = std::atan2(M1.x - M0.x, M1.z - M0.z);
  const float faceHero = std::atan2(B.x - M1.x, B.z - M1.z);
  mission_.marcusVisible = true;
  mission_.marcusPos = mp;
  mission_.marcusYaw = walking ? travelYaw : (t < 11.0f ? travelYaw : faceHero);
  mission_.marcusWalking = walking;
  if (walking) {
    mission_.marcusStride += 0.8f * dtSec;
    while (mission_.marcusStride >= 1.0f) mission_.marcusStride -= 1.0f;
  }
  if (t > 8.0f) playerHeadingRad_ = std::atan2(mp.x - B.x, mp.z - B.z);

  // the coach that dropped Alex pulls away down the road
  {
    const float drive = std::max(0.0f, t - 2.5f);
    const float bz = -7.0f + 0.5f * 2.2f * drive * drive;
    c.busVisible = bz < 80.0f;
    c.busPos = {B.x - 3.6f, B.y - 0.2f, B.z + bz};
  }

  // camera
  if (t < 6.0f) {
    const float u = Unit(t, 0.0f, 6.0f);
    c.camPos = LerpV(at(24.0f, 14.0f, -26.0f), at(15.0f, 8.0f, -18.0f), u);
    c.camTarget = at(-3.0f, 3.0f, 16.0f);
    c.fovy = 52.0f;
  } else if (t < 11.0f) {
    const float u = Unit(t, 6.0f, 11.0f);
    c.camPos = LerpV(at(1.9f, 1.1f, 5.6f), at(1.2f, 1.5f, 4.0f), u);
    c.camTarget = at(0.0f, 1.5f, 0.0f);
    c.fovy = 46.0f;
  } else if (t < 20.0f) {
    const float u = Unit(t, 11.0f, 20.0f);
    c.camPos = LerpV(at(1.9f, 1.75f, -2.4f), at(1.6f, 1.7f, -1.7f), u);
    c.camTarget = {mp.x, mp.y + 1.5f, mp.z};
    c.fovy = 48.0f;
  } else if (t < 26.0f) {
    const float u = Unit(t, 20.0f, 26.0f);
    const Vec3 mid{(B.x + M1.x) * 0.5f, B.y, (B.z + M1.z) * 0.5f};
    c.camPos = {mid.x + Lerp1(4.4f, 3.7f, u), mid.y + 1.4f, mid.z};
    c.camTarget = {mid.x, mid.y + 1.4f, mid.z};
    c.fovy = 46.0f;
  } else if (t < 29.0f) {
    c.camPos = {M1.x + 0.5f, B.y + 1.7f, M1.z + 0.7f};
    c.camTarget = at(0.0f, 1.6f, 0.0f);
    c.fovy = 38.0f;
  } else if (t < 33.5f) {
    c.camPos = at(0.5f, 1.7f, -0.8f);
    c.camTarget = {M1.x, B.y + 1.6f, M1.z};
    c.fovy = 38.0f;
  } else {
    const float u = Unit(t, 33.5f, Cutscene::kTotalSec);
    c.camPos = LerpV(at(3.0f, 1.6f, -3.0f), at(14.0f, 22.0f, -26.0f), u);
    c.camTarget = {B.x, B.y + Lerp1(1.5f, 8.0f, u), B.z + Lerp1(0.0f, 14.0f, u)};
    c.fovy = 50.0f;
  }

  // subtitles + voice
  c.speaker.clear();
  c.text.clear();
  constexpr int kLineCount = static_cast<int>(sizeof(kCsLines) / sizeof(kCsLines[0]));
  for (int i = 0; i < kLineCount; ++i) {
    const float end = (i + 1 < kLineCount ? kCsLines[i + 1].t : 34.0f) - 0.15f;
    if (t >= kCsLines[i].t && t < std::min(end, kCsLines[i].t + 3.3f)) {
      c.speaker = kCsLines[i].alex ? "Alex" : "Marcus";
      c.text = kCsLines[i].text;
    }
    if (c.lineIdx < i && t >= kCsLines[i].t) {
      c.lineIdx = i;
      Emit(SfxKind::Voice, playerPos_, 1.0f, kCsLines[i].voice);
    }
  }

  c.letterbox = std::min(Unit(t, 0.0f, 1.2f), 1.0f - Unit(t, Cutscene::kTotalSec - 0.6f, Cutscene::kTotalSec));
  c.fade = std::max(1.0f - Unit(t, 0.0f, 1.2f), Unit(t, Cutscene::kTotalSec - 0.6f, Cutscene::kTotalSec));
  c.titleAlpha = std::min(Unit(t, 33.5f, 34.5f), 1.0f - Unit(t, 36.6f, 37.4f));
}

void DemoWorld::UpdateFixed(const InputState& rawInput, float dtSec) {
  InputState input = rawInput;
  if (cutscene_.active) {  // the intro owns the player: only skipping works
    if (rawInput.interactPressed || rawInput.jumpPressed) SkipCutscene();
    input = {};
  }
  TickCutscene(cutscene_.active ? dtSec : 0.0f);
  if (DialogueActive() || arrest_.active) {  // standing still while talking / being arrested
    input.moveX = input.moveY = 0.0f;
    input.sprint = input.jumpPressed = input.handbrake = false;
  }
  if (const auto* drvCam = GetDrivenVehicle()) {
    // chase camera: swings round behind the car as it turns; mouse nudges it, C looks back
    const auto cp = drvCam->GetPose();
    camOffsetYaw_ = WrapAngleRad(camOffsetYaw_ - input.lookDeltaX);
    if (std::abs(input.lookDeltaX) > 0.0005f) mouseIdleSec_ = 0.0f;
    else mouseIdleSec_ += dtSec;
    if (mouseIdleSec_ > 1.2f) camOffsetYaw_ *= 1.0f - std::min(1.0f, 3.0f * dtSec);
    const float target = input.lookBack ? cp.headingRad + 3.14159265f : cp.headingRad + camOffsetYaw_;
    const float rate = input.lookBack ? 14.0f : (cp.speedMps > 1.5f ? 5.0f : 1.5f);
    camYawRad_ = WrapAngleRad(camYawRad_ + WrapAngleRad(target - camYawRad_) * std::min(1.0f, rate * dtSec));
  } else {
    camOffsetYaw_ = 0.0f;
    camYawRad_ = WrapAngleRad(camYawRad_ - input.lookDeltaX);
  }
  camPitchRad_ = Clamp(camPitchRad_ + input.lookDeltaY, -0.45f, 0.85f);
  if (input.cameraTogglePressed) firstPerson_ = !firstPerson_;
  if (input.interactPressed && !arrest_.active && repaintPhase_ == 0) {
    const int before = drivingHandle_;
    if (DialogueActive()) AdvanceDialogue();
    else if (!TryTalk()) HandleVehicleToggle();
    if (before != drivingHandle_) Emit(SfxKind::CarDoor, playerPos_);
  }
  if (input.repaintPressed) repaintRequest_ = true;
  if (input.hornPressed && drivingHandle_ >= 0 && !arrest_.active) Emit(SfxKind::Horn, playerPos_);
  toastSec_ = std::max(0.0f, toastSec_ - dtSec);

  for (auto& e : vehicles_) {
    if (e.handle == drivingHandle_) {
      if (repaintPhase_ > 0) e.physics->ApplyControls({0.0f, 0.0f, 1.0f, true}, dtSec);  // parked in the paint bay
      else e.physics->ApplyControls({input.moveY, input.moveX, 0.0f, input.handbrake}, dtSec);
      if (e.physics->IsSubmerged()) {
        HandleVehicleToggle();
        break;
      }
    } else if (!e.gang && !e.police) {
      e.physics->ApplyControls({0.0f, 0.0f, 0.5f, true}, dtSec);
    }
  }

  if (drivingHandle_ < 0) {
    // Forward = (+sin(yaw), +cos(yaw)), Screen Right = Forward x Up = (-cos(yaw), +sin(yaw))
    const float fx = std::sin(camYawRad_);
    const float fz = std::cos(camYawRad_);
    const float rx = -std::cos(camYawRad_);
    const float rz = std::sin(camYawRad_);
    float mx = fx * input.moveY + rx * input.moveX;
    float mz = fz * input.moveY + rz * input.moveX;
    const float mLen = std::sqrt(mx * mx + mz * mz);
    const float speed = (input.sprint ? 11.5f : 6.2f) * (punchAnimSec_ > 0.0f ? 0.4f : 1.0f);
    Vec3 desiredVel{0.0f, 0.0f, 0.0f};
    if (mLen > 0.05f) {
      mx /= mLen;
      mz /= mLen;
      desiredVel = {mx * speed, 0.0f, mz * speed};
      const float targetYaw = std::atan2(mx, mz);
      playerHeadingRad_ = MoveTowardsAngle(playerHeadingRad_, targetYaw, 11.0f * dtSec);
    }
    jolt_.MovePlayer(desiredVel, input.jumpPressed, dtSec);
    playerPos_ = jolt_.GetPlayerPosition();
    playerSpeedMps_ = LengthXZ(jolt_.GetPlayerVelocity());
    if (playerSpeedMps_ > 0.35f) {
      const float cadence = std::min(playerSpeedMps_, 7.2f) * (input.sprint ? 0.19f : 0.22f);
      stridePhase_ += cadence * dtSec;
      while (stridePhase_ >= 1.0f) stridePhase_ -= 1.0f;
      playerClip_ = input.sprint ? AnimClipKind::Sprint : (playerSpeedMps_ > 4.0f ? AnimClipKind::Run : AnimClipKind::Walk);
    } else {
      playerClip_ = AnimClipKind::Idle;
    }

    if (playerPos_.y < -0.9f && CityLayout::IsWaterXZ(playerPos_.x, playerPos_.z)) {
      const Vec3 rp = RespawnPoint();
      jolt_.TeleportPlayer(rp);
      playerPos_ = rp;
      ShowToast("Splash! Back on dry land.");
    }
  } else if (const auto* drv = GetDrivenVehicle()) {
    const auto pose = drv->GetPose();
    playerPos_ = pose.pos;
    playerHeadingRad_ = pose.headingRad;
    playerSpeedMps_ = pose.speedMps;
    playerClip_ = AnimClipKind::Drive;
  }

  TickPunch(input, dtSec);
  jolt_.Step(dtSec);
  crowd_.Update(playerPos_, dtSec, camYawRad_);
  if (const auto* drv = GetDrivenVehicle()) {
    const float spd = drv->GetPose().speedMps;
    const float drop = prevDrivenSpeed_ - spd;
    if (drop > 5.0f) {
      Emit(SfxKind::Crash, playerPos_, std::clamp(drop / 14.0f, 0.25f, 1.0f));
      for (auto& e : vehicles_) {
        if (e.handle != drivingHandle_) continue;
        DamageCar(e, (drop - 4.0f) * 4.5f);  // a 50 km/h wall hit takes ~45%
        if (drop > 10.0f) DamagePlayer((drop - 10.0f) * 2.5f);
        break;
      }
    }
    prevDrivenSpeed_ = spd;
  } else {
    prevDrivenSpeed_ = 0.0f;
  }

  // Which building are we standing in? (drives roof hiding + the exploration counter)
  insideBuilding_ = -1;
  if (drivingHandle_ < 0) {
    const int bi = city_.BuildingAt(playerPos_.x, playerPos_.z, 0.2f);
    if (bi >= 0 && playerPos_.y < city_.buildings[static_cast<size_t>(bi)].wallTop) {
      insideBuilding_ = bi;
      Building& b = city_.buildings[static_cast<size_t>(bi)];
      b.visited = true;
    }
  }

  // Convert struck ambient traffic into live Jolt rigid-body vehicles
  for (const auto& tc : crowd_.GetTraffic()) {
    bool nearDynamic = (drivingHandle_ < 0 && DistXZ(playerPos_, tc.pos) < 2.6f);
    if (!nearDynamic) {
      for (const auto& v : vehicles_) {
        const auto vp = v.physics->GetPose();
        if ((v.handle == drivingHandle_ || vp.speedMps > 2.0f) && DistXZ(vp.pos, tc.pos) < 3.6f) {
          nearDynamic = true;
          break;
        }
      }
    }
    if (nearDynamic) {
      if (vehicles_.size() >= 40) {
        size_t evictIdx = vehicles_.size();
        float maxD = 60.0f;
        for (size_t vi = 0; vi < vehicles_.size(); ++vi) {
          const auto& ve = vehicles_[vi];
          if (ve.handle == drivingHandle_ || ve.gang) continue;
          const float d = DistXZ(playerPos_, ve.physics->GetPose().pos);
          if (d > maxD) {
            maxD = d;
            evictIdx = vi;
          }
        }
        if (evictIdx < vehicles_.size()) vehicles_.erase(vehicles_.begin() + static_cast<ptrdiff_t>(evictIdx));
      }
      if (vehicles_.size() < 40) {
        const int id = tc.id;
        const std::string specId = tc.specId;
        const Vec3 tcPos{tc.pos.x, tc.pos.y + 0.35f, tc.pos.z};
        const float head = tc.headingRad;
        const float spd = tc.speedMps;
        crowd_.RemoveTrafficCar(id);
        SpawnVehicle(specId, tcPos, head);
        vehicles_.back().physics->SetLinearVelocity({std::sin(head) * spd, 0.0f, std::cos(head) * spd});
      }
      break;
    }
  }

  std::vector<VehicleColliderInfo> vehColliders;
  vehColliders.reserve(vehicles_.size());
  for (const auto& e : vehicles_) {
    const auto p = e.physics->GetPose();
    vehColliders.push_back({p.pos, p.headingRad, e.physics->Spec().halfExtents.x, e.physics->Spec().halfExtents.z,
                            p.vel, e.handle == drivingHandle_});
  }
  std::vector<Vec3> cashDrops;
  bool hitByPlayer = false;
  crowd_.ResolveVehicleCollisions(vehColliders, playerPos_, drivingHandle_ < 0, cashDrops, hitByPlayer);
  if (hitByPlayer) {
    Emit(SfxKind::PedHit, playerPos_);
    RaiseWanted(2);
  }

  TickVitals(dtSec);
  TickMission(dtSec);
}

}  // namespace pf
