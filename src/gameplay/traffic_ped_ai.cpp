#include "gameplay/traffic_ped_ai.hpp"
#include <array>
#include <cmath>

namespace pf {

namespace {
constexpr std::array<const char*, 5> kTrafficSpecs = {
    "city_taxi", "hatchback", "muscle_car", "pickup_truck", "convertible",
};

void PushOrHitPedByObb(PedAgent& ped, const VehicleColliderInfo& veh, std::vector<Vec3>& outCashDrops,
                       bool& outHitByPlayer) {
  if (std::abs(ped.pos.y - veh.pos.y) > 2.1f) return;

  const float dx = ped.pos.x - veh.pos.x;
  const float dz = ped.pos.z - veh.pos.z;
  const float sh = std::sin(veh.headingRad);
  const float ch = std::cos(veh.headingRad);
  const float localZ = dx * sh + dz * ch;
  const float localX = -dx * ch + dz * sh;

  constexpr float kPedRadius = 0.48f;
  const float ex = veh.halfWidth + kPedRadius;
  const float ez = veh.halfLength + kPedRadius;
  if (std::abs(localX) >= ex || std::abs(localZ) >= ez) return;

  const float penX = ex - std::abs(localX);
  const float penZ = ez - std::abs(localZ);
  float pushLocalX = 0.0f;
  float pushLocalZ = 0.0f;
  if (penX < penZ) {
    pushLocalX = (localX >= 0.0f ? 1.0f : -1.0f) * (penX + 0.12f);
  } else {
    pushLocalZ = (localZ >= 0.0f ? 1.0f : -1.0f) * (penZ + 0.12f);
  }

  const float pushWorldX = -pushLocalX * ch + pushLocalZ * sh;
  const float pushWorldZ = pushLocalX * sh + pushLocalZ * ch;
  ped.pos.x += pushWorldX;
  ped.pos.z += pushWorldZ;

  const float pLen = std::hypot(pushWorldX, pushWorldZ);
  const float nx = (pLen > 1e-4f) ? (pushWorldX / pLen) : 0.0f;
  const float nz = (pLen > 1e-4f) ? (pushWorldZ / pLen) : 1.0f;
  const float speed = std::hypot(veh.vel.x, veh.vel.z);
  // already bumped: just shoved clear, no extra damage this frame (a fast crash always counts)
  if (ped.hitCooldownSec > 0.0f && speed < 8.0f) return;

  if (speed >= 8.0f) {
    if (!ped.downed) {
      ped.health = 0.0f;
      ped.downed = true;
      ped.tumbleVelPitch = 8.0f;
      ped.tumbleVelRoll = 4.5f;
      outCashDrops.push_back(ped.pos);
      if (veh.isPlayer) outHitByPlayer = true;
    }
    ped.vel = {veh.vel.x * 0.85f + nx * 3.8f, Clamp(speed * 0.42f, 3.2f, 7.2f), veh.vel.z * 0.85f + nz * 3.8f};
  } else if (speed >= 2.6f) {
    if (!ped.downed) {  // a bump: knocked about and shaken, never killed by one touch
      ped.health = std::max(25.0f, ped.health - speed * 5.0f);
      ped.panicked = true;
      ped.fleeTimerSec = 10.0f;
      ped.stunTimerSec = 1.25f;
      ped.tumbleVelPitch = 4.0f;
      ped.hitCooldownSec = 1.2f;
      if (veh.isPlayer) outHitByPlayer = true;
    }
    ped.vel = {veh.vel.x * 0.90f + nx * 3.2f, Clamp(speed * 0.28f, 1.8f, 3.6f), veh.vel.z * 0.90f + nz * 3.2f};
  } else if (!ped.downed && speed > 0.25f) {
    ped.panicked = true;
    ped.fleeTimerSec = 6.0f;
    ped.vel.x = std::max(std::abs(ped.vel.x), 1.6f) * nx;
    ped.vel.z = std::max(std::abs(ped.vel.z), 1.6f) * nz;
    ped.stunTimerSec = std::max(ped.stunTimerSec, 0.22f);
    ped.hitCooldownSec = 0.5f;
  }
}
}  // namespace

TrafficPedDirector::TrafficPedDirector(const CityLayout& city) : city_(city) {}

SignalState TrafficPedDirector::Signal(bool northSouth) const {
  const float t = std::fmod(clockSec_ + (northSouth ? 0.0f : 0.0f), 30.0f);
  // NS green [0,12) yellow [12,14) | all red [14,15) | EW green [15,27) yellow [27,29) | all red [29,30)
  if (northSouth) {
    if (t < 12.0f) return SignalState::Green;
    if (t < 14.0f) return SignalState::Yellow;
    return SignalState::Red;
  }
  if (t >= 15.0f && t < 27.0f) return SignalState::Green;
  if (t >= 27.0f && t < 29.0f) return SignalState::Yellow;
  return SignalState::Red;
}

namespace {
// Pick a graph node a sensible distance from the player: near enough to be seen, far enough not to pop in view.
// With a view direction, nodes inside the camera's field of view are only used when they are far away (fogged out):
// that way people and cars appear behind you or off to the sides, never in front of you.
int PickNodeNear(const std::vector<RoadWayNode>& nodes, Rng& rng, const Vec3& focus, float minD, float maxD,
                 float viewYaw = 1000.0f, float visibleBeyond = 1e9f) {
  const bool haveView = viewYaw < 500.0f;
  const float fx = std::sin(viewYaw), fz = std::cos(viewYaw);
  for (int attempt = 0; attempt < 96; ++attempt) {
    const int idx = rng.IntRange(0, static_cast<int>(nodes.size()) - 1);
    const auto& n = nodes[static_cast<size_t>(idx)];
    if (n.neighbors.empty()) continue;
    const float d = DistXZ(focus, n.pos);
    if (d < minD || d > maxD) continue;
    if (haveView && d < visibleBeyond) {
      const float dot = ((n.pos.x - focus.x) * fx + (n.pos.z - focus.z) * fz) / std::max(d, 0.001f);
      if (dot > 0.45f) continue;  // within ~63 degrees of where the camera looks
    }
    return idx;
  }
  return -1;
}
}  // namespace

void TrafficPedDirector::SpawnTraffic(const Vec3& focus, float viewYaw) {
  if (city_.roadNodes.empty()) return;
  const bool fill = updates_ < 30;  // the opening crowd may appear anywhere; after that only out of sight
  const int idx = fill ? PickNodeNear(city_.roadNodes, rng_, focus, 45.0f, 300.0f)
                       : PickNodeNear(city_.roadNodes, rng_, focus, 110.0f, 320.0f, viewYaw, 230.0f);
  if (idx < 0) return;
  const auto& n = city_.roadNodes[static_cast<size_t>(idx)];
  TrafficAgent a;
  a.id = nextId_++;
  a.specId = kTrafficSpecs[static_cast<size_t>(a.id % kTrafficSpecs.size())];
  a.nodeA = n.id;
  a.nodeB = n.neighbors[static_cast<size_t>(rng_.NextU32() % n.neighbors.size())];
  a.segT = rng_.Next01();
  a.pos = n.pos;
  a.speedMps = rng_.Range(8.5f, 12.5f);
  traffic_.push_back(std::move(a));
}

void TrafficPedDirector::SpawnPed(const Vec3& focus, float viewYaw) {
  if (city_.sidewalkNodes.empty()) return;
  const bool fill = updates_ < 30;
  const int idx = fill ? PickNodeNear(city_.sidewalkNodes, rng_, focus, 12.0f, 170.0f)
                       : PickNodeNear(city_.sidewalkNodes, rng_, focus, 70.0f, 200.0f, viewYaw, 150.0f);
  if (idx < 0) return;
  const auto& n = city_.sidewalkNodes[static_cast<size_t>(idx)];
  PedAgent p;
  p.id = nextId_++;
  p.officer = false;
  p.nodeA = n.id;
  p.nodeB = n.neighbors[static_cast<size_t>(rng_.NextU32() % n.neighbors.size())];
  p.segT = rng_.Next01();
  p.pos = n.pos;
  p.speedMps = rng_.Range(1.25f, 1.8f);
  p.stridePhase = rng_.Next01();
  peds_.push_back(std::move(p));
}

void TrafficPedDirector::Update(const Vec3& focusPos, float dtSec, float viewYawRad) {
  clockSec_ += dtSec;
  ++updates_;
  for (size_t i = peds_.size(); i-- > 0;) {  // the fallen get up-and-away: remove them after a while
    PedAgent& p = peds_[i];
    p.hitCooldownSec = std::max(0.0f, p.hitCooldownSec - dtSec);
    if (p.downed) {
      p.downedSec += dtSec;
      if (p.downedSec > 25.0f) peds_.erase(peds_.begin() + static_cast<ptrdiff_t>(i));
    }
  }
  // the city is big: keep the crowd around the player instead of spread over the whole map
  for (size_t i = traffic_.size(); i-- > 0;)
    if (DistXZ(traffic_[i].pos, focusPos) > 340.0f) traffic_.erase(traffic_.begin() + static_cast<ptrdiff_t>(i));
  for (size_t i = peds_.size(); i-- > 0;)
    if (DistXZ(peds_[i].pos, focusPos) > 230.0f) peds_.erase(peds_.begin() + static_cast<ptrdiff_t>(i));
  for (int guard = 0; guard < 3 && traffic_.size() < 34; ++guard) SpawnTraffic(focusPos, viewYawRad);
  for (int guard = 0; guard < 4 && peds_.size() < 56; ++guard) SpawnPed(focusPos, viewYawRad);

  for (size_t i = 0; i < traffic_.size(); ++i) {
    auto& a = traffic_[i];
    const auto& na = city_.roadNodes[static_cast<size_t>(a.nodeA)];
    const auto& nb = city_.roadNodes[static_cast<size_t>(a.nodeB)];
    const float segLen = std::max(1.0f, DistXZ(na.pos, nb.pos));
    const float dx = nb.pos.x - na.pos.x;
    const float dz = nb.pos.z - na.pos.z;
    const float invL = 1.0f / segLen;
    const float fx = dx * invL;
    const float fz = dz * invL;
    const float rx = -fz;
    const float rz = fx;

    bool blocked = DistXZ(a.pos, focusPos) < 9.0f;
    if (!blocked) {
      for (size_t j = 0; j < traffic_.size(); ++j) {
        if (i == j) continue;
        if (DistXZ(a.pos, traffic_[j].pos) < 8.5f &&
            ((traffic_[j].pos.x - a.pos.x) * fx + (traffic_[j].pos.z - a.pos.z) * fz) > 0.0f) {
          blocked = true;
          break;
        }
      }
    }

    // people on the road ahead
    if (!blocked) {
      for (const auto& p : peds_) {
        const float ahead = (p.pos.x - a.pos.x) * fx + (p.pos.z - a.pos.z) * fz;
        const float side = (p.pos.x - a.pos.x) * rx + (p.pos.z - a.pos.z) * rz;
        if (ahead > 0.0f && ahead < 8.0f && std::abs(side) < 2.4f) {
          blocked = true;
          break;
        }
      }
    }
    // traffic signals: stop at the line on red (or on yellow if there is room), go on green
    float limit = a.speedMps;
    if (nb.neighbors.size() >= 3 && std::min(std::abs(fx), std::abs(fz)) < 0.3f) {
      const bool ns = std::abs(fz) > std::abs(fx);
      const SignalState st = Signal(ns);
      const float remaining = (1.0f - a.segT) * segLen;
      const float dStop = remaining - 9.5f;  // stop line sits before the crossing
      if (st != SignalState::Green && dStop > -0.5f && remaining < 45.0f) {
        const bool canStopYellow = a.speedMps * a.speedMps / 8.0f <= dStop;
        if (st == SignalState::Red || canStopYellow)
          limit = std::min(limit, std::sqrt(8.0f * std::max(0.0f, dStop)));
      }
    }
    const float curSpeed = blocked ? 0.0f : limit;
    a.segT += (curSpeed * dtSec) * invL;
    while (a.segT >= 1.0f) {
      a.segT -= 1.0f;
      const int prev = a.nodeA;
      a.nodeA = a.nodeB;
      const auto& curN = city_.roadNodes[static_cast<size_t>(a.nodeA)];
      int next = prev;
      if (curN.neighbors.size() > 1) {
        for (int tries = 0; tries < 4; ++tries) {
          int cand = curN.neighbors[static_cast<size_t>(rng_.NextU32() % curN.neighbors.size())];
          if (cand != prev) {
            next = cand;
            break;
          }
        }
      } else if (!curN.neighbors.empty()) {
        next = curN.neighbors[0];
      }
      a.nodeB = next;
    }

    const auto& curA = city_.roadNodes[static_cast<size_t>(a.nodeA)];
    const auto& curB = city_.roadNodes[static_cast<size_t>(a.nodeB)];
    const float sx = curA.pos.x + (curB.pos.x - curA.pos.x) * a.segT + rx * 3.4f;
    const float sz = curA.pos.z + (curB.pos.z - curA.pos.z) * a.segT + rz * 3.4f;
    a.pos = {sx, CityLayout::GetSurfaceHeightAt(sx, sz) + 0.34f, sz};
    a.headingRad = std::atan2(curB.pos.x - curA.pos.x, curB.pos.z - curA.pos.z);
  }

  for (auto& p : peds_) {
    if (p.downed || p.stunTimerSec > 0.0f || std::abs(p.vel.x) > 0.05f || std::abs(p.vel.z) > 0.05f ||
        std::abs(p.vel.y) > 0.05f) {
      p.vel.y -= 20.0f * dtSec;
      p.pos.x += p.vel.x * dtSec;
      p.pos.y += p.vel.y * dtSec;
      p.pos.z += p.vel.z * dtSec;

      const float gy = CityLayout::IsWaterXZ(p.pos.x, p.pos.z) ? p.pos.y
                                                                : CityLayout::GetSurfaceHeightAt(p.pos.x, p.pos.z);
      if (p.pos.y <= gy) {
        p.pos.y = gy;
        p.vel.y = (p.vel.y < -3.5f) ? (-p.vel.y * 0.25f) : 0.0f;
        const float damp = std::max(0.0f, 1.0f - 8.5f * dtSec);
        p.vel.x *= damp;
        p.vel.z *= damp;
      }

      if (p.downed) {
        p.pitchRad = MoveTowardsAngle(p.pitchRad, 1.5708f, (4.5f + std::abs(p.tumbleVelPitch)) * dtSec);
        p.rollRad = MoveTowardsAngle(p.rollRad, 0.25f, std::abs(p.tumbleVelRoll) * dtSec);
        continue;
      }
      if (p.stunTimerSec > 0.0f) {
        p.stunTimerSec = std::max(0.0f, p.stunTimerSec - dtSec);
        const float targetPitch = (p.stunTimerSec > 0.45f) ? 0.65f : 0.0f;
        p.pitchRad = MoveTowardsAngle(p.pitchRad, targetPitch, 5.5f * dtSec);
        p.rollRad = MoveTowardsAngle(p.rollRad, 0.0f, 5.5f * dtSec);
        continue;
      }
    }
    p.pitchRad = MoveTowardsAngle(p.pitchRad, 0.0f, 6.0f * dtSec);
    p.rollRad = MoveTowardsAngle(p.rollRad, 0.0f, 6.0f * dtSec);

    if (p.fleeTimerSec > 0.0f) {
      p.fleeTimerSec = std::max(0.0f, p.fleeTimerSec - dtSec);
      if (p.fleeTimerSec <= 0.0f) p.panicked = false;
    }

    const auto& na = city_.sidewalkNodes[static_cast<size_t>(p.nodeA)];
    const auto& nb = city_.sidewalkNodes[static_cast<size_t>(p.nodeB)];
    const float segLen = std::max(1.0f, DistXZ(na.pos, nb.pos));
    // a crosswalk is the link between two corners of the same junction: wait at the kerb until the cars have a red
    p.waiting = false;
    {
      const size_t gridNodes = city_.gridXs.size() * city_.gridZs.size() * 4;
      const bool crossing = static_cast<size_t>(na.id) < gridNodes && static_cast<size_t>(nb.id) < gridNodes &&
                            na.id / 4 == nb.id / 4 && segLen < 40.0f;
      if (crossing && !p.panicked && p.segT < 0.03f) {
        const bool alongX = std::abs(nb.pos.x - na.pos.x) > std::abs(nb.pos.z - na.pos.z);
        // walking along X crosses the north-south road, so its cars (NS) must be on red
        if (Signal(alongX) != SignalState::Red) p.waiting = true;
      }
    }
    if (p.waiting) {
      p.headingRad = std::atan2(nb.pos.x - na.pos.x, nb.pos.z - na.pos.z);
      continue;
    }
    const float activeSpeed = p.panicked ? 4.4f : p.speedMps;
    p.segT += (activeSpeed * dtSec) / segLen;
    p.stridePhase += (activeSpeed * 0.48f * dtSec);
    while (p.stridePhase >= 1.0f) p.stridePhase -= 1.0f;

    while (p.segT >= 1.0f) {
      p.segT -= 1.0f;
      const int prev = p.nodeA;
      p.nodeA = p.nodeB;
      const auto& curN = city_.sidewalkNodes[static_cast<size_t>(p.nodeA)];
      int next = prev;
      if (curN.neighbors.size() > 1) {
        for (int tries = 0; tries < 4; ++tries) {
          int cand = curN.neighbors[static_cast<size_t>(rng_.NextU32() % curN.neighbors.size())];
          if (cand != prev) {
            next = cand;
            break;
          }
        }
      } else if (!curN.neighbors.empty()) {
        next = curN.neighbors[0];
      }
      p.nodeB = next;
    }

    const auto& curA = city_.sidewalkNodes[static_cast<size_t>(p.nodeA)];
    const auto& curB = city_.sidewalkNodes[static_cast<size_t>(p.nodeB)];
    const float nx = curA.pos.x + (curB.pos.x - curA.pos.x) * p.segT;
    const float nz = curA.pos.z + (curB.pos.z - curA.pos.z) * p.segT;
    if (!CityLayout::IsWaterXZ(nx, nz)) {
      p.pos = {nx, CityLayout::GetSurfaceHeightAt(nx, nz), nz};
    }
    p.headingRad = std::atan2(curB.pos.x - curA.pos.x, curB.pos.z - curA.pos.z);
  }
}

void TrafficPedDirector::ResolveVehicleCollisions(const std::vector<VehicleColliderInfo>& vehicles,
                                                  const Vec3& playerPos, bool playerOnFoot,
                                                  std::vector<Vec3>& outCashDrops, bool& outHitByPlayer) {
  outCashDrops.clear();
  outHitByPlayer = false;

  for (auto& ped : peds_) {
    for (const auto& v : vehicles) {
      PushOrHitPedByObb(ped, v, outCashDrops, outHitByPlayer);
    }
    for (const auto& tc : traffic_) {
      VehicleColliderInfo tcCol{tc.pos, tc.headingRad, 0.98f, 2.25f, {0.0f, 0.0f, 0.0f}, false};  // AI cars never run people over
      PushOrHitPedByObb(ped, tcCol, outCashDrops, outHitByPlayer);
    }
    if (playerOnFoot && !ped.downed) {
      const float dx = ped.pos.x - playerPos.x;
      const float dz = ped.pos.z - playerPos.z;
      const float dist = std::hypot(dx, dz);
      constexpr float kMinDist = 0.78f;
      if (dist < kMinDist && std::abs(ped.pos.y - playerPos.y) < 1.8f) {
        const float nx = (dist > 1e-4f) ? (dx / dist) : 1.0f;
        const float nz = (dist > 1e-4f) ? (dz / dist) : 0.0f;
        const float push = kMinDist - dist;
        ped.pos.x += nx * push;
        ped.pos.z += nz * push;
      }
    }
  }
}

void TrafficPedDirector::BroadcastThreat(const Vec3& origin, float radiusM) {
  for (auto& p : peds_) {
    if (!p.downed && DistXZ(p.pos, origin) <= radiusM) {
      p.panicked = true;
      p.fleeTimerSec = 10.0f;
    }
  }
}

bool TrafficPedDirector::DamagePed(int id, float dmg, Vec3& outDropPos) {
  for (auto& p : peds_) {
    if (p.id == id && !p.downed) {
      p.health -= dmg;
      p.panicked = true;
      p.fleeTimerSec = 12.0f;
      if (p.health <= 0.0f) {
        p.health = 0.0f;
        p.downed = true;
        p.tumbleVelPitch = 6.5f;
        outDropPos = p.pos;
        return true;
      }
      return false;
    }
  }
  return false;
}

int TrafficPedDirector::PunchPeds(const Vec3& from, float headingRad, float reachM, bool& outKnockedDown) {
  const float fx = std::sin(headingRad), fz = std::cos(headingRad);
  int hits = 0;
  for (auto& p : peds_) {
    if (p.downed || p.officer) continue;
    const float dx = p.pos.x - from.x, dz = p.pos.z - from.z;
    const float d = std::hypot(dx, dz);
    if (d > reachM || d < 1e-4f) continue;
    if ((dx * fx + dz * fz) / d < 0.35f) continue;  // must be in front of the fist
    ++hits;
    p.health -= 34.0f;
    p.panicked = true;
    p.fleeTimerSec = 12.0f;
    p.stunTimerSec = 1.1f;
    p.hitCooldownSec = 0.5f;
    p.vel = {dx / d * 4.2f, 1.4f, dz / d * 4.2f};
    if (p.health <= 0.0f) {  // third punch: out cold
      p.health = 0.0f;
      p.downed = true;
      p.tumbleVelPitch = 5.0f;
      outKnockedDown = true;
    } else {
      p.tumbleVelPitch = 2.5f;
    }
  }
  return hits;
}

const TrafficAgent* TrafficPedDirector::FindNearestCar(const Vec3& pos, float maxDistM) const {
  const TrafficAgent* best = nullptr;
  float bestD = maxDistM;
  for (const auto& a : traffic_) {
    const float d = DistXZ(pos, a.pos);
    if (d < bestD) {
      bestD = d;
      best = &a;
    }
  }
  return best;
}

void TrafficPedDirector::RemoveTrafficCar(int id) {
  for (size_t i = 0; i < traffic_.size(); ++i) {
    if (traffic_[i].id == id) {
      traffic_[i] = std::move(traffic_.back());
      traffic_.pop_back();
      return;
    }
  }
}

}  // namespace pf
