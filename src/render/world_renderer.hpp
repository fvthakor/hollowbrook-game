#pragma once
#include "gameplay/demo_world.hpp"
#include "world/city_layout.hpp"
#include <raylib.h>
#include <vector>

namespace pf {

class WorldRenderer {
 public:
  ~WorldRenderer();

  void Init(const CityLayout& city);
  void Shutdown();

  void UpdateAtmosphere(const Vec3& camPos);
  void SetFogScale(float s) { fogScale_ = s; }
  void DrawStaticWorld(const DemoWorld& world, const Camera3D& cam, float timeSec) const;
  void DrawTransparent(const Vec3& camPos) const;  // window glass: call after actors
  void DrawGameplayFx(const DemoWorld& world, float timeSec) const;

  Shader LitShader() const { return litShader_; }
  bool HasLitShader() const { return litShaderLoaded_; }
  size_t ChunkCount() const { return chunks_.size(); }

 private:
  struct Chunk {
    Model model{};
    Vector3 center{};
    float radius = 0.0f;
  };
  struct RoofModel {
    Model model{};
    Vector3 center{};
    bool valid = false;
  };

  void Bake(const CityLayout& city);
  void DrawProps(const DemoWorld& world, const Vec3& camPos) const;
  void DrawDoors(const DemoWorld& world, const Vec3& camPos) const;
  void Tint(Model& m) const;
  void LoadDecorModels();
  void DrawDecor(const DemoWorld& world, const Vec3& camPos) const;

  std::vector<Chunk> chunks_;
  std::vector<RoofModel> roofs_;
  Model roadsModel_{};
  Model glassModel_{};
  Model mountainModel_{};
  Model cubeModel_{};
  Model sphereModel_{};
  Model waterModel_{};
  // polyfork GLB props, indexed by DecorKind (Lamp, Bench, PhoneBooth, TrashCan, Cone)
  Model decorModels_[9]{};
  bool decorLoaded_[9]{};
  Texture2D whiteTex_{};
  Texture2D roadTex_{};
  Shader litShader_{};
  bool litShaderLoaded_ = false;
  int fogScaleLoc_ = -1;
  float fogScale_ = 1.0f;
  int sunDirLoc_ = -1, sunColLoc_ = -1, ambColLoc_ = -1, fogColLoc_ = -1, viewPosLoc_ = -1;

  const CityLayout* city_ = nullptr;
  mutable std::vector<float> doorOpen_;
  bool initialized_ = false;
};

}  // namespace pf
