#pragma once
#include "core/math.hpp"
#include "world/city_layout.hpp"
#include <Jolt/Jolt.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <memory>
#include <string>
#include <vector>

namespace pf {

namespace Layers {
static constexpr JPH::ObjectLayer kNonMoving = 0;
static constexpr JPH::ObjectLayer kMoving = 1;
static constexpr JPH::uint kNumLayers = 2;
}  // namespace Layers

struct DynamicPropPose {
  JPH::BodyID bodyId;
  PropKind kind = PropKind::Crate;
  Vec3 half;
  Vec3 pos;  // body centre
  float quatX = 0.0f;
  float quatY = 0.0f;
  float quatZ = 0.0f;
  float quatW = 1.0f;
};

struct RayHitResult {
  bool hit = false;
  float fraction = 1.0f;
  Vec3 point;
  JPH::BodyID bodyId;
};

class JoltWorld {
 public:
  JoltWorld();
  ~JoltWorld();

  JoltWorld(const JoltWorld&) = delete;
  JoltWorld& operator=(const JoltWorld&) = delete;

  void BuildStaticCity(const CityLayout& city);
  void InitPlayer(const Vec3& feetPos);
  void TeleportPlayer(const Vec3& feetPos);
  void SetPlayerCollisionEnabled(bool enabled);
  void MovePlayer(const Vec3& desiredHorizVel, bool jumpPressed, float dtSec);

  Vec3 GetPlayerPosition() const;
  Vec3 GetPlayerVelocity() const;
  bool IsPlayerGrounded() const;

  void Step(float dtSec);
  RayHitResult CastRay(const Vec3& origin, const Vec3& dir, float maxDistM, JPH::BodyID ignoreBody = JPH::BodyID()) const;
  std::vector<DynamicPropPose> ReadDynamicPropPoses() const;
  size_t DynamicPropCount() const { return dynProps_.size(); }

  JPH::PhysicsSystem& Physics() { return *physics_; }
  const JPH::PhysicsSystem& Physics() const { return *physics_; }

 private:
  struct Impl;
  struct DynPropRec {
    JPH::BodyID id;
    PropKind kind = PropKind::Crate;
    Vec3 half;
  };
  std::unique_ptr<Impl> impl_;
  std::unique_ptr<JPH::TempAllocatorImpl> tempAlloc_;
  std::unique_ptr<JPH::JobSystemThreadPool> jobSystem_;
  std::unique_ptr<JPH::PhysicsSystem> physics_;
  JPH::Ref<JPH::CharacterVirtual> playerChar_;
  std::vector<DynPropRec> dynProps_;
  bool playerCollisionEnabled_ = true;
};

}  // namespace pf
