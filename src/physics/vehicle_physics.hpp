#pragma once
#include "core/math.hpp"
#include "physics/jolt_world.hpp"
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <array>
#include <cstdint>
#include <string>

namespace pf {

struct VehicleSpec {
  std::string id;
  float massKg = 1380.0f;
  Vec3 halfExtents = {0.99f, 0.36f, 2.23f};
  float wheelRadius = 0.33f;
  float wheelWidth = 0.27f;
  float frontAxleZ = 1.30f;
  float rearAxleZ = -1.32f;
  float halfTrackX = 0.78f;
  float axleDropY = -0.33f;
  float maxEngineTorque = 920.0f;
  float maxSteerDeg = 34.0f;
};

struct WheelPose {
  Vec3 worldPos;
  float quatX = 0.0f;
  float quatY = 0.0f;
  float quatZ = 0.0f;
  float quatW = 1.0f;
};

struct VehicleControls {
  float throttle = 0.0f;
  float steer = 0.0f;  // -1 left .. +1 right (matches Jolt inRight = 1)
  float brake = 0.0f;
  bool handbrake = false;
};

struct VehiclePose {
  Vec3 pos;
  float quatX = 0.0f;
  float quatY = 0.0f;
  float quatZ = 0.0f;
  float quatW = 1.0f;
  float headingRad = 0.0f;
  float speedMps = 0.0f;
  Vec3 vel{0.0f, 0.0f, 0.0f};
};

class JoltVehicle {
 public:
  JoltVehicle(JoltWorld& world, const VehicleSpec& spec, const Vec3& pos, float headingRad);
  ~JoltVehicle();

  JoltVehicle(const JoltVehicle&) = delete;
  JoltVehicle& operator=(const JoltVehicle&) = delete;

  void ApplyControls(const VehicleControls& ctrl, float dtSec);
  VehiclePose GetPose() const;
  std::array<WheelPose, 4> GetWheelPoses() const;
  void SetLinearVelocity(const Vec3& vel);
  JPH::BodyID BodyId() const { return bodyId_; }
  const VehicleSpec& Spec() const { return spec_; }
  bool IsSubmerged() const { return submerged_; }

  bool driverPresent = false;

 private:
  JoltWorld& world_;
  VehicleSpec spec_;
  JPH::BodyID bodyId_;
  JPH::Ref<JPH::VehicleConstraint> constraint_;
  JPH::Ref<JPH::VehicleCollisionTester> tester_;
  bool submerged_ = false;
};

VehicleSpec MakeVehicleSpec(const std::string& id);

}  // namespace pf
