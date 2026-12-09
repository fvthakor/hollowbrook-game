#include "physics/jolt_world.hpp"
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>
#include <Jolt/Physics/Collision/ObjectLayer.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <thread>
#include <vector>

namespace pf {

namespace {

int gJoltInitRefCount = 0;

namespace BpLayers {
static constexpr JPH::BroadPhaseLayer kNonMoving(0);
static constexpr JPH::BroadPhaseLayer kMoving(1);
static constexpr uint32_t kNum = 2;
}  // namespace BpLayers

class BPLayerInterfaceImpl final : public JPH::BroadPhaseLayerInterface {
 public:
  JPH::uint GetNumBroadPhaseLayers() const override { return BpLayers::kNum; }
  JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer inLayer) const override {
    return inLayer == Layers::kNonMoving ? BpLayers::kNonMoving : BpLayers::kMoving;
  }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
  const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer inLayer) const override {
    return inLayer == BpLayers::kNonMoving ? "NON_MOVING" : "MOVING";
  }
#endif
};

class ObjectVsBPLayerFilterImpl final : public JPH::ObjectVsBroadPhaseLayerFilter {
 public:
  bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::BroadPhaseLayer inLayer2) const override {
    if (inLayer1 == Layers::kNonMoving) return inLayer2 == BpLayers::kMoving;
    return true;
  }
};

class ObjectLayerPairFilterImpl final : public JPH::ObjectLayerPairFilter {
 public:
  bool ShouldCollide(JPH::ObjectLayer inObject1, JPH::ObjectLayer inObject2) const override {
    if (inObject1 == Layers::kNonMoving) return inObject2 == Layers::kMoving;
    return true;
  }
};

}  // namespace

struct JoltWorld::Impl {
  BPLayerInterfaceImpl bpInterface;
  ObjectVsBPLayerFilterImpl objVsBpFilter;
  ObjectLayerPairFilterImpl objPairFilter;
};

JoltWorld::JoltWorld() : impl_(std::make_unique<Impl>()) {
  if (gJoltInitRefCount++ == 0) {
    JPH::RegisterDefaultAllocator();
    JPH::Factory::sInstance = new JPH::Factory();
    JPH::RegisterTypes();
  }

  tempAlloc_ = std::make_unique<JPH::TempAllocatorImpl>(8 * 1024 * 1024);
  const unsigned hw = std::thread::hardware_concurrency();
  const int workerCount = static_cast<int>(std::clamp(hw > 1 ? hw - 1 : 1U, 1U, 8U));
  jobSystem_ = std::make_unique<JPH::JobSystemThreadPool>(
      JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, workerCount);

  physics_ = std::make_unique<JPH::PhysicsSystem>();
  physics_->Init(32768, 0, 32768, 8192, impl_->bpInterface, impl_->objVsBpFilter, impl_->objPairFilter);
  physics_->SetGravity(JPH::Vec3(0.0f, -20.0f, 0.0f));
}

JoltWorld::~JoltWorld() {
  playerChar_ = nullptr;
  physics_.reset();
  jobSystem_.reset();
  tempAlloc_.reset();
  if (--gJoltInitRefCount == 0) {
    JPH::UnregisterTypes();
    delete JPH::Factory::sInstance;
    JPH::Factory::sInstance = nullptr;
  }
}

void JoltWorld::BuildStaticCity(const CityLayout& city) {
  auto& bi = physics_->GetBodyInterface();

  auto boxSettings = [](const Vec3& h) {
    const float minH = std::max(0.01f, std::min({h.x, h.y, h.z}));
    return new JPH::BoxShapeSettings(JPH::Vec3(h.x, h.y, h.z), std::min(0.05f, minH * 0.9f));
  };
  auto addStaticBox = [&](const JPH::Vec3& center, const JPH::Vec3& halfExtents, float friction = 0.85f) {
    auto shape = new JPH::BoxShape(halfExtents);
    JPH::BodyCreationSettings bcs(shape, JPH::RVec3(center), JPH::Quat::sIdentity(), JPH::EMotionType::Static,
                                  Layers::kNonMoving);
    bcs.mFriction = friction;
    bi.CreateAndAddBody(bcs, JPH::EActivation::DontActivate);
  };

  // Terrain: a flat seabed slab under the whole world, plus height-field tiles over every island, its sloping beaches
  // and the lake. The tiles are sampled from the same coast function the renderer and the gameplay use, so they always agree.
  constexpr float kHX = CityLayout::kHalfExtentX, kZMin = CityLayout::kMinZ, kZMax = 700.0f;
  {
    // seabed: top face exactly at the sea-floor height, so open water and tile edges meet without a seam
    addStaticBox({0.0f, CityLayout::kLakeBedY - 1.0f, 0.5f * (kZMin + kZMax)}, {kHX + 120.0f, 1.0f, 0.5f * (kZMax - kZMin) + 120.0f}, 0.92f);

    constexpr int kN = 400;                          // samples per tile edge (a multiple of the block size)
    constexpr float kCell = 2.0f;                    // metres between samples
    constexpr float kPitch = (kN - 1) * kCell;       // tiles overlap by exactly one sample column, so they join with no gap
    constexpr int kSkip = 16;                        // flat shortcut works on 16 x 16 sample cells (32 m)
    constexpr float kFlatMargin = CityLayout::kBeachRamp + 18.0f /*coast wobble*/ + 32.0f /*cell diagonal*/;
    std::vector<float> hs(static_cast<size_t>(kN) * kN);
    const int tilesX = static_cast<int>(std::ceil((kHX + 120.0f) * 2.0f / kPitch));
    const int tilesZ = static_cast<int>(std::ceil((kZMax - kZMin + 240.0f) / kPitch));
    for (int tz = 0; tz < tilesZ; ++tz)
      for (int tx = 0; tx < tilesX; ++tx) {
        const float ox = -(kHX + 120.0f) + kPitch * static_cast<float>(tx), oz = kZMin - 120.0f + kPitch * static_cast<float>(tz);
        bool any = false;  // does this tile hold anything but open sea?
        for (int cz = 0; cz < kN; cz += kSkip)
          for (int cx = 0; cx < kN; cx += kSkip) {
            const float mx = ox + kCell * static_cast<float>(cx + kSkip / 2), mz = oz + kCell * static_cast<float>(cz + kSkip / 2);
            const float d = CityLayout::LandDepth(mx, mz);
            const bool flat = std::abs(d) > kFlatMargin || (d < 0.0f && -d > kFlatMargin);
            const bool deepSea = d < -kFlatMargin;
            if (!deepSea) any = true;
            for (int zi = cz; zi < std::min(kN, cz + kSkip); ++zi)
              for (int xi = cx; xi < std::min(kN, cx + kSkip); ++xi)
                hs[static_cast<size_t>(zi) * kN + static_cast<size_t>(xi)] =
                    flat ? (d < 0.0f ? CityLayout::kLakeBedY : CityLayout::kGroundY)
                         : CityLayout::SeabedHeight(CityLayout::LandDepth(ox + kCell * static_cast<float>(xi), oz + kCell * static_cast<float>(zi)));
          }
        if (!any) continue;
        JPH::HeightFieldShapeSettings hfs(hs.data(), JPH::Vec3(ox, 0.0f, oz), JPH::Vec3(kCell, 1.0f, kCell), kN);
        hfs.mBlockSize = 4;
        hfs.mBitsPerSample = 8;
        const auto res = hfs.Create();
        if (res.HasError()) continue;
        JPH::BodyCreationSettings bcs(res.Get(), JPH::RVec3::sZero(), JPH::Quat::sIdentity(), JPH::EMotionType::Static,
                                      Layers::kNonMoving);
        bcs.mFriction = 0.92f;
        bi.CreateAndAddBody(bcs, JPH::EActivation::DontActivate);
      }
  }
  // Invisible boundary walls (west, east, north, and far out at sea)
  addStaticBox({-kHX - 1.0f, 8.0f, 0.5f * (kZMin + kZMax)}, {1.0f, 24.0f, 0.5f * (kZMax - kZMin)});
  addStaticBox({kHX + 1.0f, 8.0f, 0.5f * (kZMin + kZMax)}, {1.0f, 24.0f, 0.5f * (kZMax - kZMin)});
  addStaticBox({0.0f, 8.0f, kZMin - 1.0f}, {kHX + 2.0f, 24.0f, 1.0f});
  addStaticBox({0.0f, 8.0f, kZMax}, {kHX + 2.0f, 24.0f, 1.0f});

  // Everything else is baked into ONE static compound body per building and per 48 m world
  // chunk instead of hundreds of separate bodies: far smaller broadphase, same collision.
  struct Piece {
    Vec3 c, h;
  };
  std::map<long, std::vector<Piece>> groups;
  auto chunkKey = [](float x, float z) {
    return 1000000L + static_cast<long>(std::floor(x / 48.0f)) * 1000L + static_cast<long>(std::floor(z / 48.0f));
  };
  for (const auto& s : city.solids) {
    if (!(s.flags & kSolidCollide)) continue;
    groups[s.building >= 0 ? s.building : chunkKey(s.c.x, s.c.z)].push_back({s.c, s.h});
  }
  for (const auto& s : city.glass) groups[s.building >= 0 ? s.building : chunkKey(s.c.x, s.c.z)].push_back({s.c, s.h});
  for (const auto& t : city.trees) {
    if (t.collide) groups[chunkKey(t.base.x, t.base.z)].push_back({{t.base.x, 1.6f, t.base.z}, {0.28f, 1.6f, 0.28f}});
  }
  for (const auto& [key, pieces] : groups) {
    JPH::StaticCompoundShapeSettings cs;
    for (const auto& p : pieces) {
      cs.AddShape(JPH::Vec3(p.c.x, p.c.y, p.c.z), JPH::Quat::sIdentity(), boxSettings(p.h));
    }
    const auto result = cs.Create();
    if (result.HasError()) continue;
    JPH::BodyCreationSettings bcs(result.Get(), JPH::RVec3::sZero(), JPH::Quat::sIdentity(),
                                  JPH::EMotionType::Static, Layers::kNonMoving);
    bcs.mFriction = 0.75f;
    bi.CreateAndAddBody(bcs, JPH::EActivation::DontActivate);
  }

  for (const auto& p : city.dynProps) {
    auto shape = new JPH::BoxShape(JPH::Vec3(p.half.x, p.half.y, p.half.z), std::min(0.05f, p.half.x * 0.9f));
    const JPH::Quat rot = JPH::Quat::sRotation(JPH::Vec3::sAxisY(), p.yaw);
    JPH::BodyCreationSettings bcs(shape, JPH::RVec3(p.base.x, p.base.y + p.half.y + 0.01f, p.base.z), rot,
                                  JPH::EMotionType::Dynamic, Layers::kMoving);
    bcs.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
    bcs.mMassPropertiesOverride.mMass = p.massKg;
    bcs.mFriction = 0.6f;
    JPH::BodyID id = bi.CreateAndAddBody(bcs, JPH::EActivation::DontActivate);
    dynProps_.push_back({id, p.kind, p.half});
  }

  physics_->OptimizeBroadPhase();
}

void JoltWorld::InitPlayer(const Vec3& feetPos) {
  JPH::Ref<JPH::CharacterVirtualSettings> settings = new JPH::CharacterVirtualSettings();
  settings->mUp = JPH::Vec3::sAxisY();
  settings->mMaxSlopeAngle = JPH::DegreesToRadians(48.0f);
  settings->mSupportingVolume = JPH::Plane(JPH::Vec3::sAxisY(), -0.34f);
  settings->mShape = JPH::RotatedTranslatedShapeSettings(
                         JPH::Vec3(0.0f, 0.89f, 0.0f), JPH::Quat::sIdentity(),
                         new JPH::CapsuleShapeSettings(0.55f, 0.34f))
                         .Create()
                         .Get();

  playerChar_ = new JPH::CharacterVirtual(
      settings, JPH::RVec3(feetPos.x, feetPos.y, feetPos.z), JPH::Quat::sIdentity(), 0, physics_.get());
}

void JoltWorld::TeleportPlayer(const Vec3& feetPos) {
  if (!playerChar_) return;
  playerChar_->SetPosition(JPH::RVec3(feetPos.x, feetPos.y, feetPos.z));
  playerChar_->SetLinearVelocity(JPH::Vec3::sZero());
}

void JoltWorld::SetPlayerCollisionEnabled(bool enabled) {
  playerCollisionEnabled_ = enabled;
}

void JoltWorld::MovePlayer(const Vec3& desiredHorizVel, bool jumpPressed, float dtSec) {
  if (!playerChar_ || !playerCollisionEnabled_) return;

  const JPH::Vec3 curVel = playerChar_->GetLinearVelocity();
  float vy = curVel.GetY();
  const bool grounded = playerChar_->IsSupported();

  if (grounded) {
    vy = jumpPressed ? 7.6f : -0.5f;
  } else {
    vy = std::max(-38.0f, vy - 20.0f * dtSec);
  }

  playerChar_->SetLinearVelocity(JPH::Vec3(desiredHorizVel.x, vy, desiredHorizVel.z));

  JPH::CharacterVirtual::ExtendedUpdateSettings ext;
  ext.mWalkStairsStepUp = JPH::Vec3(0.0f, 0.42f, 0.0f);
  ext.mStickToFloorStepDown = jumpPressed ? JPH::Vec3::sZero() : JPH::Vec3(0.0f, -0.35f, 0.0f);

  const auto bpFilter = physics_->GetDefaultBroadPhaseLayerFilter(Layers::kMoving);
  const auto objFilter = physics_->GetDefaultLayerFilter(Layers::kMoving);
  JPH::BodyFilter bodyFilter;
  JPH::ShapeFilter shapeFilter;
  playerChar_->ExtendedUpdate(dtSec, physics_->GetGravity(), ext, bpFilter, objFilter, bodyFilter, shapeFilter, *tempAlloc_);
}

Vec3 JoltWorld::GetPlayerPosition() const {
  if (!playerChar_) return {};
  const JPH::RVec3 p = playerChar_->GetPosition();
  return {static_cast<float>(p.GetX()), static_cast<float>(p.GetY()), static_cast<float>(p.GetZ())};
}

Vec3 JoltWorld::GetPlayerVelocity() const {
  if (!playerChar_) return {};
  const JPH::Vec3 v = playerChar_->GetLinearVelocity();
  return {v.GetX(), v.GetY(), v.GetZ()};
}

bool JoltWorld::IsPlayerGrounded() const {
  return playerChar_ ? playerChar_->IsSupported() : false;
}

void JoltWorld::Step(float dtSec) {
  physics_->Update(dtSec, 1, tempAlloc_.get(), jobSystem_.get());
}

RayHitResult JoltWorld::CastRay(const Vec3& origin, const Vec3& dir, float maxDistM, JPH::BodyID ignoreBody) const {
  RayHitResult res;
  const JPH::RRayCast ray(
      JPH::RVec3(origin.x, origin.y, origin.z),
      JPH::Vec3(dir.x * maxDistM, dir.y * maxDistM, dir.z * maxDistM));
  JPH::RayCastResult hit;
  JPH::IgnoreSingleBodyFilter bodyFilter(ignoreBody);
  if (physics_->GetNarrowPhaseQuery().CastRay(ray, hit, {}, {}, bodyFilter)) {
    res.hit = true;
    res.fraction = hit.mFraction;
    res.bodyId = hit.mBodyID;
    const JPH::RVec3 pt = ray.GetPointOnRay(hit.mFraction);
    res.point = {static_cast<float>(pt.GetX()), static_cast<float>(pt.GetY()), static_cast<float>(pt.GetZ())};
  }
  return res;
}

std::vector<DynamicPropPose> JoltWorld::ReadDynamicPropPoses() const {
  std::vector<DynamicPropPose> out;
  out.reserve(dynProps_.size());
  const auto& bi = physics_->GetBodyInterfaceNoLock();
  for (const auto& rec : dynProps_) {
    const JPH::RVec3 p = bi.GetPosition(rec.id);
    const JPH::Quat q = bi.GetRotation(rec.id);
    out.push_back({rec.id, rec.kind, rec.half,
                   {static_cast<float>(p.GetX()), static_cast<float>(p.GetY()), static_cast<float>(p.GetZ())},
                   q.GetX(), q.GetY(), q.GetZ(), q.GetW()});
  }
  return out;
}

}  // namespace pf
