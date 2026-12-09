#pragma once
#include "core/math.hpp"
#include "core/rng.hpp"
#include "world/city_layout.hpp"
#include <string>
#include <vector>

namespace pf {

struct TrafficAgent {
  int id = 0;
  std::string specId = "city_taxi";
  int nodeA = 0;
  int nodeB = 0;
  float segT = 0.0f;
  Vec3 pos;
  float headingRad = 0.0f;
  float speedMps = 10.5f;
};

struct PedAgent {
  int id = 0;
  bool officer = false;
  int nodeA = 0;
  int nodeB = 0;
  float segT = 0.0f;
  Vec3 pos;
  float headingRad = 0.0f;
  float speedMps = 1.4f;
  float stridePhase = 0.0f;
  float health = 100.0f;
  bool panicked = false;
  bool downed = false;
  float fleeTimerSec = 0.0f;
  Vec3 vel{0.0f, 0.0f, 0.0f};
  float pitchRad = 0.0f;
  float rollRad = 0.0f;
  float tumbleVelPitch = 0.0f;
  float tumbleVelRoll = 0.0f;
  float stunTimerSec = 0.0f;
  bool waiting = false;         // standing at the kerb for the walk signal
  float hitCooldownSec = 0.0f;  // one hit per bump: touching a car no longer re-applies damage every frame
  float downedSec = 0.0f;       // how long it has been on the ground (removed after a while)
};

struct VehicleColliderInfo {
  Vec3 pos;
  float headingRad = 0.0f;
  float halfWidth = 1.0f;
  float halfLength = 2.25f;
  Vec3 vel{0.0f, 0.0f, 0.0f};
  bool isPlayer = false;
};

// Traffic light phase for one road axis. The grid junctions run a shared cycle (see Signal()).
enum class SignalState : uint8_t { Green, Yellow, Red };

class TrafficPedDirector {
 public:
  // northSouth = traffic running along Z. Cycle: NS green 12 s, yellow 2 s, all red 1 s, EW green 12 s, yellow 2 s, all red 1 s.
  SignalState Signal(bool northSouth) const;

  explicit TrafficPedDirector(const CityLayout& city);

  // viewYawRad: where the camera looks (+Z = 0). New people/cars spawn out of sight so nobody pops in right in front of you.
  void Update(const Vec3& focusPos, float dtSec, float viewYawRad = 1000.0f);
  void ResolveVehicleCollisions(const std::vector<VehicleColliderInfo>& vehicles, const Vec3& playerPos,
                                bool playerOnFoot, std::vector<Vec3>& outCashDrops, bool& outHitByPlayer);
  void BroadcastThreat(const Vec3& origin, float radiusM);
  bool DamagePed(int id, float dmg, Vec3& outDropPos);
  // A punch from `from` towards headingRad: every standing person in the short arc is hit. Returns how many were hit;
  // outKnockedDown is set when someone went to the ground.
  int PunchPeds(const Vec3& from, float headingRad, float reachM, bool& outKnockedDown);

  const TrafficAgent* FindNearestCar(const Vec3& pos, float maxDistM) const;
  void RemoveTrafficCar(int id);

  const std::vector<TrafficAgent>& GetTraffic() const { return traffic_; }
  const std::vector<PedAgent>& GetPeds() const { return peds_; }

 private:
  void SpawnTraffic(const Vec3& focus, float viewYaw);
  void SpawnPed(const Vec3& focus, float viewYaw);

  const CityLayout& city_;
  Rng rng_{0x51501986ULL};
  std::vector<TrafficAgent> traffic_;
  std::vector<PedAgent> peds_;
  int nextId_ = 1;
  float clockSec_ = 0.0f;
  int updates_ = 0;
};

}  // namespace pf
