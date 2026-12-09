#include "physics/vehicle_physics.hpp"
#include "world/city_layout.hpp"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>
#include <algorithm>
#include <cmath>

namespace pf {

VehicleSpec MakeVehicleSpec(const std::string& id) {
  if (id == "convertible") {
    return {"convertible", 1420.0f, {1.09f, 0.36f, 2.65f}, 0.33f, 0.29f, 1.70f, -1.30f, 0.90f, -0.50f, 880.0f, 34.0f};
  }
  if (id == "muscle_car") {
    return {"muscle_car", 1500.0f, {1.00f, 0.33f, 2.37f}, 0.33f, 0.30f, 1.29f, -1.41f, 0.82f, -0.38f, 980.0f, 35.0f};
  }
  if (id == "police_cruiser") {
    return {"police_cruiser", 1560.0f, {0.98f, 0.44f, 2.40f}, 0.32f, 0.25f, 1.44f, -1.44f, 0.82f, -0.63f, 940.0f, 35.0f};
  }
  if (id == "city_taxi") {
    return {"city_taxi", 1460.0f, {0.91f, 0.47f, 2.20f}, 0.29f, 0.23f, 1.34f, -1.34f, 0.71f, -0.63f, 700.0f, 33.0f};
  }
  if (id == "hatchback") {
    return {"hatchback", 1220.0f, {0.99f, 0.41f, 2.11f}, 0.33f, 0.26f, 1.23f, -1.23f, 0.78f, -0.55f, 660.0f, 35.0f};
  }
  if (id == "sedan") {  // Marcus's boxy 70s sedan (the mission car)
    return {"sedan", 1500.0f, {1.02f, 0.36f, 2.44f}, 0.33f, 0.30f, 1.48f, -1.48f, 0.85f, -0.50f, 800.0f, 34.0f};
  }
  if (id == "bike") {  // light two-seat-free runabout: narrow four-wheeler underneath, drawn as a motorbike
    return {"bike", 250.0f, {0.30f, 0.36f, 1.1f}, 0.314f, 0.152f, 0.785f, -0.745f, 0.22f, -0.46f, 300.0f, 38.0f};
  }
  if (id == "pickup_truck") {
    return {"pickup_truck", 1820.0f, {1.12f, 0.46f, 2.44f}, 0.36f, 0.31f, 1.62f, -1.43f, 0.94f, -0.68f, 900.0f, 32.0f};
  }
  return {"wedge_coupe", 1340.0f, {0.99f, 0.33f, 2.23f}, 0.33f, 0.27f, 1.30f, -1.32f, 0.78f, -0.33f, 960.0f, 35.0f};
}

JoltVehicle::JoltVehicle(JoltWorld& world, const VehicleSpec& spec, const Vec3& pos, float headingRad)
    : world_(world), spec_(spec) {
  auto& phys = world_.Physics();
  auto& bi = phys.GetBodyInterface();

  auto boxShape = new JPH::BoxShape(JPH::Vec3(spec.halfExtents.x, spec.halfExtents.y, spec.halfExtents.z));
  auto comShape = new JPH::OffsetCenterOfMassShapeSettings(JPH::Vec3(0.0f, -0.36f, 0.0f), boxShape);

  const JPH::Quat rot = JPH::Quat::sRotation(JPH::Vec3::sAxisY(), headingRad);
  JPH::BodyCreationSettings bcs(comShape, JPH::RVec3(pos.x, pos.y, pos.z), rot,
                                 JPH::EMotionType::Dynamic, Layers::kMoving);
  bcs.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
  bcs.mMassPropertiesOverride.mMass = spec.massKg;
  bcs.mLinearDamping = 0.05f;
  bcs.mAngularDamping = 0.12f;

  JPH::Body* body = bi.CreateBody(bcs);
  bodyId_ = body->GetID();
  bi.AddBody(bodyId_, JPH::EActivation::Activate);

  JPH::VehicleConstraintSettings vcs;
  vcs.mUp = JPH::Vec3::sAxisY();
  vcs.mForward = JPH::Vec3::sAxisZ();
  vcs.mMaxPitchRollAngle = JPH::DegreesToRadians(58.0f);

  auto addWheel = [&](float x, float z, bool steerable, float handBrakeTorque) {
    JPH::WheelSettingsWV* w = new JPH::WheelSettingsWV();
    // Suspension settles at ~0.22m below mount so tire center aligns with spec.axleDropY
    w->mPosition = JPH::Vec3(x, spec.axleDropY + 0.22f, z);
    w->mSuspensionDirection = JPH::Vec3(0.0f, -1.0f, 0.0f);
    w->mSuspensionMinLength = 0.14f;
    w->mSuspensionMaxLength = 0.34f;
    w->mSuspensionSpring.mFrequency = 2.2f;
    w->mSuspensionSpring.mDamping = 0.68f;
    w->mRadius = spec.wheelRadius;
    w->mWidth = spec.wheelWidth;
    w->mMaxSteerAngle = steerable ? JPH::DegreesToRadians(spec.maxSteerDeg) : 0.0f;
    w->mMaxBrakeTorque = 4200.0f;
    w->mMaxHandBrakeTorque = handBrakeTorque;
    const float latScale = spec.id == "bike" ? 0.55f : 1.0f;  // a bike slides out before it can tip over
    w->mLateralFriction.AddPoint(0.0f, 1.38f * latScale);
    w->mLateralFriction.AddPoint(12.0f, 1.48f * latScale);
    w->mLateralFriction.AddPoint(45.0f, 1.18f * latScale);
    w->mLongitudinalFriction.AddPoint(0.0f, 1.38f);
    w->mLongitudinalFriction.AddPoint(0.4f, 1.48f);
    w->mLongitudinalFriction.AddPoint(1.0f, 1.18f);
    vcs.mWheels.push_back(w);
  };

  addWheel(spec.halfTrackX, spec.frontAxleZ, true, 0.0f);
  addWheel(-spec.halfTrackX, spec.frontAxleZ, true, 0.0f);
  addWheel(spec.halfTrackX, spec.rearAxleZ, false, 5200.0f);
  addWheel(-spec.halfTrackX, spec.rearAxleZ, false, 5200.0f);

  vcs.mAntiRollBars.resize(2);
  vcs.mAntiRollBars[0] = JPH::VehicleAntiRollBar{0, 1, 1600.0f};
  vcs.mAntiRollBars[1] = JPH::VehicleAntiRollBar{2, 3, 1600.0f};

  auto* wc = new JPH::WheeledVehicleControllerSettings();
  wc->mEngine.mMaxTorque = spec.maxEngineTorque;
  wc->mEngine.mMaxRPM = 7200.0f;
  wc->mDifferentials.resize(1);
  wc->mDifferentials[0].mLeftWheel = 2;
  wc->mDifferentials[0].mRightWheel = 3;
  vcs.mController = wc;

  constraint_ = new JPH::VehicleConstraint(*body, vcs);
  tester_ = new JPH::VehicleCollisionTesterCastCylinder(Layers::kMoving, 0.05f);
  constraint_->SetVehicleCollisionTester(tester_);
  phys.AddConstraint(constraint_);
  phys.AddStepListener(constraint_);
}

JoltVehicle::~JoltVehicle() {
  auto& phys = world_.Physics();
  auto& bi = phys.GetBodyInterface();
  if (constraint_) {
    phys.RemoveStepListener(constraint_);
    phys.RemoveConstraint(constraint_);
    constraint_ = nullptr;
  }
  if (!bodyId_.IsInvalid()) {
    bi.RemoveBody(bodyId_);
    bi.DestroyBody(bodyId_);
  }
}

void JoltVehicle::ApplyControls(const VehicleControls& ctrl, float dtSec) {
  auto& phys = world_.Physics();
  auto& bi = phys.GetBodyInterface();
  const JPH::RVec3 pos = bi.GetPosition(bodyId_);
  const JPH::Vec3 vel = bi.GetLinearVelocity(bodyId_);
  const JPH::Quat rot = bi.GetRotation(bodyId_);

  const float px = static_cast<float>(pos.GetX());
  const float py = static_cast<float>(pos.GetY());
  const float pz = static_cast<float>(pos.GetZ());

  if (CityLayout::IsWaterXZ(px, pz) && py < -0.45f) {
    submerged_ = true;
    JPH::Vec3 damped = vel * std::max(0.0f, 1.0f - 5.0f * dtSec);
    if (py < -1.55f) {
      bi.SetPosition(bodyId_, JPH::RVec3(px, -1.55f, pz), JPH::EActivation::DontActivate);
      damped.SetY(std::max(0.0f, damped.GetY()));
    }
    bi.SetLinearVelocity(bodyId_, damped);
  } else {
    submerged_ = false;
  }

  if (spec_.id == "bike") {  // a bike stays upright: no roll, no wheelie flip, any lean is eased back to vertical
    const JPH::Vec3 up = rot * JPH::Vec3::sAxisY();
    const JPH::Vec3 w = bi.GetAngularVelocity(bodyId_);
    const JPH::Vec3 lean = up.Cross(JPH::Vec3::sAxisY());  // rotation that brings 'up' back to world up
    bi.SetAngularVelocity(bodyId_, JPH::Vec3(0.0f, w.GetY(), 0.0f) + lean * 10.0f);
  }

  auto* wc = static_cast<JPH::WheeledVehicleController*>(constraint_->GetController());
  const JPH::Vec3 fwd = rot * JPH::Vec3::sAxisZ();
  const float fwdSpeed = vel.Dot(fwd);
  float forwardInput = 0.0f;
  float brakeInput = ctrl.brake;

  // S while rolling forward (or W while rolling back) brakes until nearly stopped, then reverses.
  // No pedal: engine braking, and a firm hold once almost stopped so the car does not creep or drift.
  constexpr float kSwitchSpeed = 0.7f;
  if (ctrl.throttle > 0.05f) {
    if (fwdSpeed < -kSwitchSpeed) brakeInput = 1.0f;
    else forwardInput = ctrl.throttle;
  } else if (ctrl.throttle < -0.05f) {
    if (fwdSpeed > kSwitchSpeed) brakeInput = 1.0f;
    else forwardInput = ctrl.throttle;
  } else if (!ctrl.handbrake && ctrl.brake < 0.01f) {
    brakeInput = std::abs(fwdSpeed) < 0.8f ? 1.0f : 0.22f;
  }

  const float speedNorm = Clamp(std::abs(fwdSpeed) / 34.0f, 0.0f, 1.0f);
  float steerScale = 1.0f - 0.50f * speedNorm;
  if (spec_.id == "bike") {  // a real bike steers with a few degrees at speed: full lock is for walking pace only
    const float r = std::abs(fwdSpeed) / 6.0f;
    steerScale = std::max(0.05f, 1.0f / (1.0f + r * r));  // lock fades fast with speed: ~0.3g cornering, no twitch
    if (forwardInput > 0.0f && fwdSpeed > 36.0f) forwardInput = 0.0f;  // governed at ~130 km/h
  }
  wc->SetDriverInput(forwardInput, ctrl.steer * steerScale, brakeInput, ctrl.handbrake ? 1.0f : 0.0f);

  if (!bi.IsActive(bodyId_) &&
      (std::abs(forwardInput) > 0.01f || std::abs(ctrl.steer) > 0.01f || brakeInput > 0.01f || ctrl.handbrake)) {
    bi.ActivateBody(bodyId_);
  }
}

VehiclePose JoltVehicle::GetPose() const {
  const auto& bi = world_.Physics().GetBodyInterfaceNoLock();
  const JPH::RVec3 p = bi.GetPosition(bodyId_);
  const JPH::Quat q = bi.GetRotation(bodyId_);
  const JPH::Vec3 v = bi.GetLinearVelocity(bodyId_);
  const JPH::Vec3 fwd = q * JPH::Vec3::sAxisZ();
  const float heading = std::atan2(fwd.GetX(), fwd.GetZ());
  return {
      {static_cast<float>(p.GetX()), static_cast<float>(p.GetY()), static_cast<float>(p.GetZ())},
      q.GetX(), q.GetY(), q.GetZ(), q.GetW(),
      heading,
      v.Length(),
      {v.GetX(), v.GetY(), v.GetZ()},
  };
}

std::array<WheelPose, 4> JoltVehicle::GetWheelPoses() const {
  std::array<WheelPose, 4> out{};
  if (!constraint_) return out;
  for (size_t i = 0; i < 4; ++i) {
    const JPH::RMat44 m = constraint_->GetWheelWorldTransform(
        static_cast<JPH::uint>(i), JPH::Vec3::sAxisX(), JPH::Vec3::sAxisY());
    const JPH::Vec3 wp = m.GetTranslation();
    const JPH::Quat wq = m.GetRotation().GetQuaternion();
    out[i] = {{wp.GetX(), wp.GetY(), wp.GetZ()}, wq.GetX(), wq.GetY(), wq.GetZ(), wq.GetW()};
  }
  return out;
}

void JoltVehicle::SetLinearVelocity(const Vec3& vel) {
  world_.Physics().GetBodyInterface().SetLinearVelocity(bodyId_, JPH::Vec3(vel.x, vel.y, vel.z));
}

}  // namespace pf
