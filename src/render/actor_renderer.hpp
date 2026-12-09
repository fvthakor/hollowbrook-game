#pragma once
#include "gameplay/demo_world.hpp"
#include "render/world_renderer.hpp"
#include <array>
#include <raylib.h>
#include <string>
#include <unordered_map>

namespace pf {

struct RigAsset {
  Model model{};
  ModelAnimation* anims = nullptr;
  int animCount = 0;
  bool loaded = false;
};

struct VehicleVisual {
  Model body{};
  Model wheel{};
  bool loaded = false;
};

class ActorRenderer {
 public:
  ~ActorRenderer();

  void Init(const WorldRenderer& worldRenderer);
  void Shutdown();
  void DrawAll(const DemoWorld& world, const Vec3& camPos);

 private:
  bool LoadRigAsset(RigAsset& dst, const std::string& path, Shader shader);
  void UnloadRigAsset(RigAsset& asset);
  void DrawSkinnedRig(RigAsset& rig, int clipRole, float phase01, Vec3 pos, float yawRad, Color tint = WHITE) const;
  void DrawShadowOval(Vec3 pos, float rx, float rz, float yawRad) const;

  RigAsset hero_{};
  RigAsset npcShopper_{};
  RigAsset npcPolice_{};
  RigAsset marcus_{};
  RigAsset worker_{};
  std::array<RigAsset, 12> pedRigs_{};
  RigAsset gangA_{};
  RigAsset gangB_{};
  Model busModel_{};
  Model caseModel_{};
  std::unordered_map<std::string, VehicleVisual> vehicles_;
  Texture2D shadowTex_{};
  struct BikeLean { float prevHeading = 0.0f; float lean = 0.0f; };
  std::unordered_map<const void*, BikeLean> bikeLean_;  // per-bike banking state, keyed by the physics object
  ModelAnimation ridingAnim_{};
  bool ridingBuilt_ = false;
  bool ridingOk_ = false;
  bool initialized_ = false;
};

}  // namespace pf
