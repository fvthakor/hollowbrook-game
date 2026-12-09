#include "render/actor_renderer.hpp"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace pf {

namespace {

constexpr float kRiderBack = 0.30f;  // hips behind the bike centre
constexpr float kRiderUp = 0.13f;    // hip bone is 0.85 m up the standing rig; the saddle top is ~0.92 m, so the origin sits 0.13 above the ground

std::string ResolveAssetPath(const std::string& rel) {
  if (FileExists(rel.c_str())) return rel;
  if (FileExists(("../" + rel).c_str())) return "../" + rel;
  return "../../" + rel;
}

void ApplyShaderToModel(Model& m, Shader shader) {
  if (shader.id == 0) return;
  for (int i = 0; i < m.materialCount; ++i) {
    m.materials[i].shader = shader;
  }
}

int ResolveClipIndex(const ModelAnimation* anims, int count, int wantedRole) {
  if (!anims || count <= 0) return 0;
  const char* keys[4] = {"Idle", "Walk", "Run", "Drive"};
  const char* target = keys[std::clamp(wantedRole, 0, 3)];
  for (int i = 0; i < count; ++i) {
    if (std::strstr(anims[i].name, target) != nullptr) return i;
  }
  return 0;
}


// rotate bone `b` and every bone below it about the bone's own joint (model space)
void RotateChainQuat(ModelAnimation& a, int b, Quaternion R) {
  if (b < 0) return;
  Transform* f = a.framePoses[0];
  const Vector3 J = f[b].translation;
  for (int i = 0; i < a.boneCount; ++i) {
    int p = i;
    bool below = false;
    while (p >= 0) {
      if (p == b) { below = true; break; }
      p = a.bones[p].parent;
    }
    if (!below) continue;
    f[i].translation = Vector3Add(J, Vector3RotateByQuaternion(Vector3Subtract(f[i].translation, J), R));
    f[i].rotation = QuaternionNormalize(QuaternionMultiply(R, f[i].rotation));
  }
}

void RotateBoneChain(ModelAnimation& a, int b, Vector3 axis, float angle) {
  RotateChainQuat(a, b, QuaternionFromAxisAngle(axis, angle));
}

// two-bone IK (shoulder-elbow-wrist or hip-knee-ankle): bend the chain so `tip` lands on `target`,
// the middle joint swinging toward `pole`
void TwoBoneIK(ModelAnimation& a, int root, int mid, int tip, Vector3 target, Vector3 pole) {
  if (root < 0 || mid < 0 || tip < 0) return;
  Transform* f = a.framePoses[0];
  const Vector3 S = f[root].translation, E = f[mid].translation, W = f[tip].translation;
  const float l1 = Vector3Distance(S, E), l2 = Vector3Distance(E, W);
  const Vector3 to = Vector3Subtract(target, S);
  const float d = Clamp(Vector3Length(to), 0.05f, l1 + l2 - 0.002f);
  const Vector3 u = Vector3Normalize(to);
  const float along = (l1 * l1 - l2 * l2 + d * d) / (2.0f * d);
  const float h = std::sqrt(std::max(0.0f, l1 * l1 - along * along));
  Vector3 perp = Vector3Subtract(pole, Vector3Scale(u, Vector3DotProduct(pole, u)));
  perp = Vector3Normalize(perp);
  const Vector3 newE = Vector3Add(Vector3Add(S, Vector3Scale(u, along)), Vector3Scale(perp, h));
  RotateChainQuat(a, root, QuaternionFromVector3ToVector3(Vector3Normalize(Vector3Subtract(E, S)),
                                                          Vector3Normalize(Vector3Subtract(newE, S))));
  const Vector3 E2 = f[mid].translation, W2 = f[tip].translation;
  RotateChainQuat(a, mid, QuaternionFromVector3ToVector3(Vector3Normalize(Vector3Subtract(W2, E2)),
                                                         Vector3Normalize(Vector3Subtract(target, E2))));
}

int FindBone(const ModelAnimation& a, const char* name) {
  for (int i = 0; i < a.boneCount; ++i)
    if (std::strcmp(a.bones[i].name, name) == 0) return i;
  return -1;
}

// a one-frame riding pose built from the idle clip: thighs forward onto the saddle, shins down to the floorboards,
// back leaning over the tank, arms reaching the bars
bool BuildRidingPose(const RigAsset& rig, ModelAnimation& out) {
  if (!rig.anims || rig.animCount <= 0) return false;
  int base = 0;
  for (int i = 0; i < rig.animCount; ++i)
    if (std::strstr(rig.anims[i].name, "Idle")) { base = i; break; }
  const ModelAnimation& src = rig.anims[base];
  if (src.frameCount <= 0 || src.boneCount <= 0) return false;
  out = ModelAnimation{};
  out.boneCount = src.boneCount;
  out.frameCount = 1;
  out.bones = static_cast<BoneInfo*>(RL_MALLOC(sizeof(BoneInfo) * src.boneCount));
  std::memcpy(out.bones, src.bones, sizeof(BoneInfo) * src.boneCount);
  out.framePoses = static_cast<Transform**>(RL_MALLOC(sizeof(Transform*)));
  out.framePoses[0] = static_cast<Transform*>(RL_MALLOC(sizeof(Transform) * src.boneCount));
  std::memcpy(out.framePoses[0], src.framePoses[0], sizeof(Transform) * src.boneCount);
  std::strncpy(out.name, "Riding", sizeof(out.name) - 1);

  // Rider space: origin on the ground under the hips, +Z forward. The bike model puts the grips at x +-0.40, y 1.14,
  // z 0.19 and the floorboards (top y 0.26) at x +-0.25; the rider origin sits 0.13 up and 0.30 back of the bike centre.
  constexpr float D = DEG2RAD;
  RotateBoneChain(out, FindBone(out, "Spine"), Vector3{1, 0, 0}, 20.0f * D);   // lean over the tank
  RotateBoneChain(out, FindBone(out, "Spine2"), Vector3{1, 0, 0}, 8.0f * D);
  RotateBoneChain(out, FindBone(out, "Head"), Vector3{1, 0, 0}, -24.0f * D);   // eyes back up to the road
  for (int side = 0; side < 2; ++side) {
    const float sg = side == 0 ? 1.0f : -1.0f;  // +X is the left side
    const char* pre = side == 0 ? "Left" : "Right";
    char a0[32], a1[32], a2[32], a3[32];
    std::snprintf(a0, sizeof a0, "%sUpLeg", pre);
    std::snprintf(a1, sizeof a1, "%sLeg", pre);
    std::snprintf(a2, sizeof a2, "%sFoot", pre);
    std::snprintf(a3, sizeof a3, "%sToeBase", pre);
    TwoBoneIK(out, FindBone(out, a0), FindBone(out, a1), FindBone(out, a2), Vector3{sg * 0.25f, 0.22f, 0.30f},
              Vector3{sg * 0.35f, 0.15f, 1.0f});  // knees forward and slightly out
    const int foot = FindBone(out, a2), toe = FindBone(out, a3);
    if (foot >= 0 && toe >= 0) {  // flat on the board, toes forward
      const Vector3 cur = Vector3Subtract(out.framePoses[0][toe].translation, out.framePoses[0][foot].translation);
      RotateChainQuat(out, foot, QuaternionFromVector3ToVector3(Vector3Normalize(cur), Vector3Normalize(Vector3{0, -0.25f, 1.0f})));
    }
    std::snprintf(a0, sizeof a0, "%sArm", pre);
    std::snprintf(a1, sizeof a1, "%sForeArm", pre);
    std::snprintf(a2, sizeof a2, "%sHand", pre);
    // The hand mesh's centre sits at (+-0.103, -0.029, -0.004) from the wrist bone in the bind pose (measured from
    // hero.glb), so solve the wrist until the hand's centre lands on the grip (bike space x +-0.40, y 1.15, z 0.23).
    const Vector3 grip{sg * 0.40f, 1.02f, 0.53f};
    const Vector3 elbowPole{sg * 0.55f, -0.8f, -0.25f};  // elbows out and down
    const Vector3 palmLocal{sg * 0.103f, -0.029f, -0.004f};
    const int arm = FindBone(out, a0), fore = FindBone(out, a1), hand = FindBone(out, a2);
    Vector3 wristTarget = grip;
    for (int it = 0; it < 5 && arm >= 0 && fore >= 0 && hand >= 0; ++it) {
      TwoBoneIK(out, arm, fore, hand, wristTarget, elbowPole);
      const Transform& h = out.framePoses[0][hand];
      const Vector3 palm = Vector3Add(h.translation, Vector3RotateByQuaternion(palmLocal, h.rotation));
      wristTarget = Vector3Add(wristTarget, Vector3Subtract(grip, palm));
    }
  }
  return true;
}

}  // namespace

ActorRenderer::~ActorRenderer() {
  Shutdown();
}

bool ActorRenderer::LoadRigAsset(RigAsset& dst, const std::string& path, Shader shader) {
  const std::string p = ResolveAssetPath(path);
  if (!FileExists(p.c_str())) return false;
  dst.model = LoadModel(p.c_str());
  if (dst.model.meshCount <= 0) return false;
  ApplyShaderToModel(dst.model, shader);
  dst.anims = LoadModelAnimations(p.c_str(), &dst.animCount);
  dst.loaded = true;
  return true;
}

void ActorRenderer::UnloadRigAsset(RigAsset& asset) {
  if (!asset.loaded) return;
  if (asset.anims && asset.animCount > 0) UnloadModelAnimations(asset.anims, asset.animCount);
  UnloadModel(asset.model);
  asset = {};
}

void ActorRenderer::Init(const WorldRenderer& worldRenderer) {
  if (initialized_) return;
  const Shader shader = worldRenderer.HasLitShader() ? worldRenderer.LitShader() : Shader{};

  LoadRigAsset(hero_, "assets/characters/hero.glb", shader);
  LoadRigAsset(npcShopper_, "assets/characters/npc_shopper.glb", shader);
  LoadRigAsset(npcPolice_, "assets/characters/npc_police.glb", shader);
  LoadRigAsset(marcus_, "assets/characters/marcus.glb", shader);
  LoadRigAsset(worker_, "assets/characters/worker.glb", shader);
  for (size_t i = 0; i < pedRigs_.size(); ++i)
    LoadRigAsset(pedRigs_[i], "assets/characters/ped_" + std::to_string(i) + ".glb", shader);
  LoadRigAsset(gangA_, "assets/characters/gang_a.glb", shader);
  LoadRigAsset(gangB_, "assets/characters/gang_b.glb", shader);
  for (auto [dst, path] : {std::pair<Model*, const char*>{&busModel_, "assets/vehicles/city_bus.glb"},
                           std::pair<Model*, const char*>{&caseModel_, "assets/props/case.glb"}}) {
    const std::string p = ResolveAssetPath(path);
    if (!FileExists(p.c_str())) continue;
    *dst = LoadModel(p.c_str());
    ApplyShaderToModel(*dst, shader);
  }

  for (const char* key : {"wedge_coupe", "convertible", "muscle_car",
                          "city_taxi", "hatchback", "sedan", "pickup_truck", "police_cruiser", "bike"}) {
    VehicleVisual vv;
    const std::string bp = ResolveAssetPath(std::string("assets/vehicles/") + key + "_body.glb");
    const std::string wp = ResolveAssetPath(std::string("assets/vehicles/") + key + "_wheel.glb");
    if (FileExists(bp.c_str()) && FileExists(wp.c_str())) {
      vv.body = LoadModel(bp.c_str());
      vv.wheel = LoadModel(wp.c_str());
      ApplyShaderToModel(vv.body, shader);
      ApplyShaderToModel(vv.wheel, shader);
      vv.loaded = true;
    }
    vehicles_.emplace(key, vv);
  }

  Image shImg = GenImageColor(64, 64, {0, 0, 0, 0});
  for (int y = 0; y < 64; ++y) {
    for (int x = 0; x < 64; ++x) {
      const float dx = (static_cast<float>(x) - 31.5f) / 30.0f;
      const float dy = (static_cast<float>(y) - 31.5f) / 30.0f;
      const float r = std::sqrt(dx * dx + dy * dy);
      if (r < 1.0f) {
        const float a = (1.0f - r) * (1.0f - r) * 145.0f;
        ImageDrawPixel(&shImg, x, y, {12, 16, 28, static_cast<unsigned char>(a)});
      }
    }
  }
  shadowTex_ = LoadTextureFromImage(shImg);
  UnloadImage(shImg);
  initialized_ = true;
}

void ActorRenderer::Shutdown() {
  if (!initialized_) return;
  if (ridingOk_) {
    RL_FREE(ridingAnim_.framePoses[0]);
    RL_FREE(ridingAnim_.framePoses);
    RL_FREE(ridingAnim_.bones);
    ridingOk_ = false;
  }
  UnloadRigAsset(hero_);
  UnloadRigAsset(npcShopper_);
  UnloadRigAsset(npcPolice_);
  UnloadRigAsset(marcus_);
  UnloadRigAsset(worker_);
  for (auto& r : pedRigs_) UnloadRigAsset(r);
  UnloadRigAsset(gangA_);
  UnloadRigAsset(gangB_);
  if (busModel_.meshCount > 0) UnloadModel(busModel_);
  if (caseModel_.meshCount > 0) UnloadModel(caseModel_);
  for (auto& [k, vv] : vehicles_) {
    if (vv.loaded) {
      UnloadModel(vv.body);
      UnloadModel(vv.wheel);
    }
  }
  vehicles_.clear();
  if (shadowTex_.id > 0) UnloadTexture(shadowTex_);
  initialized_ = false;
}

void ActorRenderer::DrawShadowOval(Vec3 pos, float rx, float rz, float yawRad) const {
  if (shadowTex_.id == 0) return;
  const float gy = CityLayout::GetSurfaceHeightAt(pos.x, pos.z) + (CityLayout::VisualGroundLift(pos.x, pos.z) + 0.01f);
  if (pos.y < gy - 0.5f || pos.y - gy > 10.0f) return;

  rlSetTexture(shadowTex_.id);
  rlPushMatrix();
  rlTranslatef(pos.x, gy, pos.z);
  rlRotatef(yawRad * RAD2DEG, 0.0f, 1.0f, 0.0f);
  rlBegin(RL_QUADS);
  rlColor4ub(255, 255, 255, 255);
  rlNormal3f(0.0f, 1.0f, 0.0f);
  rlTexCoord2f(0.0f, 0.0f); rlVertex3f(-rx, 0.0f, rz);
  rlTexCoord2f(1.0f, 0.0f); rlVertex3f(rx, 0.0f, rz);
  rlTexCoord2f(1.0f, 1.0f); rlVertex3f(rx, 0.0f, -rz);
  rlTexCoord2f(0.0f, 1.0f); rlVertex3f(-rx, 0.0f, -rz);
  rlEnd();
  rlPopMatrix();
  rlSetTexture(0);
}

void ActorRenderer::DrawSkinnedRig(RigAsset& rig, int clipRole, float phase01, Vec3 pos, float yawRad, Color tint) const {
  if (!rig.loaded) return;
  if (rig.anims && rig.animCount > 0) {
    const int clipIdx = ResolveClipIndex(rig.anims, rig.animCount, clipRole);
    const int fcount = std::max(1, rig.anims[clipIdx].frameCount);
    const int frame = static_cast<int>(std::fmod(std::max(0.0f, phase01), 1.0f) * static_cast<float>(fcount)) % fcount;
    UpdateModelAnimation(rig.model, rig.anims[clipIdx], frame);
  }
  DrawModelEx(rig.model, {pos.x, pos.y, pos.z}, {0.0f, 1.0f, 0.0f}, yawRad * RAD2DEG, {1.0f, 1.0f, 1.0f}, tint);
}

void ActorRenderer::DrawAll(const DemoWorld& world, const Vec3& camPos) {
  if (!initialized_) return;

  // 1. Dynamic Jolt Vehicles + 4 independently spinning suspension wheels
  for (const auto& entry : world.Vehicles()) {
    const auto* v = entry.physics.get();
    const auto pose = v->GetPose();
    if (DistXZ(pose.pos, camPos) > 190.0f) continue;

    auto it = vehicles_.find(v->Spec().id);
    if (it == vehicles_.end() || !it->second.loaded) continue;
    VehicleVisual& vv = it->second;

    DrawShadowOval(pose.pos, v->Spec().halfExtents.x * 1.15f, v->Spec().halfExtents.z * 1.12f, pose.headingRad);
    const Quaternion q{pose.quatX, pose.quatY, pose.quatZ, pose.quatW};
    const bool isBike = v->Spec().id == "bike";
    float bikeGroundY = pose.pos.y;
    if (isBike) {  // the bike model's origin sits on the ground between its wheels: place it from the wheel contact height
      const auto wp = v->GetWheelPoses();
      bikeGroundY = (wp[0].worldPos.y + wp[1].worldPos.y + wp[2].worldPos.y + wp[3].worldPos.y) * 0.25f - v->Spec().wheelRadius;
      vv.body.transform = MatrixMultiply(QuaternionToMatrix(q), MatrixTranslate(pose.pos.x, bikeGroundY, pose.pos.z));
    } else {
      vv.body.transform = MatrixMultiply(QuaternionToMatrix(q), MatrixTranslate(pose.pos.x, pose.pos.y, pose.pos.z));
    }
    Matrix lean = MatrixIdentity();  // a bike banks into the turn: roll about the line it touches the ground on
    if (isBike) {
      auto& st = bikeLean_[v];
      const float dt = std::max(GetFrameTime(), 0.001f);
      float dh = pose.headingRad - st.prevHeading;
      while (dh > PI) dh -= 2.0f * PI;
      while (dh < -PI) dh += 2.0f * PI;
      st.prevHeading = pose.headingRad;
      const float yawRate = std::clamp(dh / dt, -2.5f, 2.5f);
      const float target = std::clamp(std::atan(pose.speedMps * yawRate / 9.81f) * 0.9f, -0.5f, 0.5f);
      st.lean += (target - st.lean) * std::min(1.0f, dt * 6.0f);
      const float fx = std::sin(pose.headingRad), fz = std::cos(pose.headingRad);
      lean = MatrixMultiply(MatrixMultiply(MatrixTranslate(-pose.pos.x, -bikeGroundY, -pose.pos.z),
                                           MatrixRotate({fx, 0.0f, fz}, -st.lean)),
                            MatrixTranslate(pose.pos.x, bikeGroundY, pose.pos.z));
      vv.body.transform = MatrixMultiply(vv.body.transform, lean);
    }
    DrawModel(vv.body, {0, 0, 0}, 1.0f, WHITE);
    if (entry.paint > 0) {  // fresh paint from the workshop: a bright colour wash over the body
      static const Color kPaint[5] = {WHITE, {230, 40, 40, 150}, {255, 205, 40, 150}, {50, 210, 100, 150}, {255, 90, 190, 150}};
      BeginBlendMode(BLEND_ADDITIVE);
      DrawModel(vv.body, {0, 0, 0}, 1.0f, kPaint[std::min(entry.paint, 4)]);
      EndBlendMode();
    }
    vv.body.transform = MatrixIdentity();

    const auto wheels = v->GetWheelPoses();
    if (isBike) {  // two wheels on the centre line: front = mean of wheels 0/1, rear = mean of 2/3
      const float wr = 1.0f, ww = 1.0f;  // the wheel model is the real bike wheel (r 0.314, w 0.152)
      for (int k = 0; k < 2; ++k) {
        const auto& a = wheels[k * 2];
        const auto& b = wheels[k * 2 + 1];
        const Quaternion wq{a.quatX, a.quatY, a.quatZ, a.quatW};
        const Vec3 wp{(a.worldPos.x + b.worldPos.x) * 0.5f, (a.worldPos.y + b.worldPos.y) * 0.5f, (a.worldPos.z + b.worldPos.z) * 0.5f};
        vv.wheel.transform = MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixScale(ww, wr, wr), QuaternionToMatrix(wq)), MatrixTranslate(wp.x, wp.y, wp.z)), lean);
        DrawModel(vv.wheel, {0, 0, 0}, 1.0f, WHITE);
      }
    } else {
      for (int i = 0; i < 4; ++i) {
        const Quaternion wq{wheels[i].quatX, wheels[i].quatY, wheels[i].quatZ, wheels[i].quatW};
        const Vec3 wp = wheels[i].worldPos;
        vv.wheel.transform = MatrixMultiply(QuaternionToMatrix(wq), MatrixTranslate(wp.x, wp.y, wp.z));
        DrawModel(vv.wheel, {0, 0, 0}, 1.0f, WHITE);
      }
    }
    vv.wheel.transform = MatrixIdentity();

    if (entry.police) {  // flashing red / blue light bar
      const bool phase = std::fmod(GetTime() * 6.0, 1.0) < 0.5;
      const Matrix base = MatrixMultiply(QuaternionToMatrix(q), MatrixTranslate(pose.pos.x, pose.pos.y, pose.pos.z));
      rlPushMatrix();
      rlMultMatrixf(MatrixToFloat(base));
      DrawCube({-0.30f, 0.80f, -0.15f}, 0.50f, 0.14f, 0.30f, phase ? Color{255, 40, 40, 255} : Color{90, 14, 14, 255});
      DrawCube({0.30f, 0.80f, -0.15f}, 0.50f, 0.14f, 0.30f, phase ? Color{20, 30, 110, 255} : Color{60, 110, 255, 255});
      rlPopMatrix();
    }
  }

  // 2. Ambient Road Traffic (shared vehicle body + wheel models)
  for (const auto& t : world.Crowd().GetTraffic()) {
    if (DistXZ(t.pos, camPos) > 175.0f) continue;
    auto it = vehicles_.find(t.specId);
    if (it == vehicles_.end() || !it->second.loaded) continue;
    VehicleVisual& vv = it->second;
    const VehicleSpec sp = MakeVehicleSpec(t.specId);
    DrawShadowOval(t.pos, sp.halfExtents.x * 1.12f, sp.halfExtents.z * 1.12f, t.headingRad);

    const Matrix rotY = MatrixRotateY(t.headingRad);
    const float bodyY = t.pos.y - sp.axleDropY - 0.14f;
    vv.body.transform = MatrixMultiply(rotY, MatrixTranslate(t.pos.x, bodyY, t.pos.z));
    DrawModel(vv.body, {0, 0, 0}, 1.0f, WHITE);
    vv.body.transform = MatrixIdentity();

    const float c = std::cos(t.headingRad), s = std::sin(t.headingRad);
    const std::array<std::pair<float, float>, 4> offs = {{
        {sp.halfTrackX, sp.frontAxleZ},
        {-sp.halfTrackX, sp.frontAxleZ},
        {sp.halfTrackX, sp.rearAxleZ},
        {-sp.halfTrackX, sp.rearAxleZ},
    }};
    for (const auto& [ox, oz] : offs) {
      const float wx = t.pos.x + ox * c + oz * s;
      const float wz = t.pos.z - ox * s + oz * c;
      vv.wheel.transform = MatrixMultiply(rotY, MatrixTranslate(wx, bodyY + sp.axleDropY, wz));
      DrawModel(vv.wheel, {0, 0, 0}, 1.0f, WHITE);
    }
    vv.wheel.transform = MatrixIdentity();
  }

  // 3. Animated pedestrians
  struct PedVis {
    const PedAgent* ped;
    float distSq;
  };
  std::vector<PedVis> visiblePeds;
  for (const auto& p : world.Crowd().GetPeds()) {
    const float dx = p.pos.x - camPos.x, dz = p.pos.z - camPos.z;
    const float d2 = dx * dx + dz * dz;
    if (d2 <= 110.0f * 110.0f) visiblePeds.push_back({&p, d2});
  }
  std::sort(visiblePeds.begin(), visiblePeds.end(),
            [](const PedVis& a, const PedVis& b) { return a.distSq < b.distSq; });

  for (size_t idx = 0; idx < visiblePeds.size(); ++idx) {
    const PedAgent& ped = *visiblePeds[idx].ped;
    const Vec3 pPos{ped.pos.x, ped.pos.y + CityLayout::VisualGroundLift(ped.pos.x, ped.pos.z), ped.pos.z};
    // the crowd is a mix of the shopper and the 12 other polyfork civilians
    const size_t variant = static_cast<size_t>(ped.id * 7 + 3) % (pedRigs_.size() + 1);
    RigAsset& rig = (variant < pedRigs_.size() && pedRigs_[variant].loaded) ? pedRigs_[variant] : npcShopper_;
    const Color tint = WHITE;
    if (ped.downed || std::abs(ped.pitchRad) > 0.08f) {
      DrawShadowOval(pPos, 0.62f, 0.35f, ped.headingRad);
      if (rig.loaded) {
        if (rig.anims && rig.animCount > 0) UpdateModelAnimation(rig.model, rig.anims[0], 0);
        const float liftY = std::abs(std::sin(ped.pitchRad)) * 0.18f;
        Matrix m = MatrixRotateXYZ({ped.pitchRad, 0.0f, ped.rollRad});
        m = MatrixMultiply(m, MatrixRotateY(ped.headingRad));
        m = MatrixMultiply(m, MatrixTranslate(pPos.x, pPos.y + liftY, pPos.z));
        rig.model.transform = m;
        DrawModel(rig.model, {0, 0, 0}, 1.0f, tint);
        rig.model.transform = MatrixIdentity();
      }
      continue;
    }
    DrawShadowOval(pPos, 0.38f, 0.38f, ped.headingRad);
    if (idx < 10) {
      DrawSkinnedRig(rig, ped.panicked ? 2 : (ped.waiting ? 0 : 1), ped.stridePhase, pPos, ped.headingRad, tint);
    } else if (rig.loaded) {
      DrawModelEx(rig.model, {pPos.x, pPos.y, pPos.z}, {0, 1, 0}, ped.headingRad * RAD2DEG, {1, 1, 1}, tint);
    }
  }

  // 3a. Police officers on foot
  for (const auto& o : world.Officers()) {
    if (DistXZ(o.pos, camPos) > 150.0f) continue;
    const Vec3 op{o.pos.x, CityLayout::VisualGroundLift(o.pos.x, o.pos.z), o.pos.z};
    DrawShadowOval(op, 0.38f, 0.38f, o.heading);
    DrawSkinnedRig(npcPolice_, o.running ? 2 : 0, o.stride, op, o.heading);
  }

  // 3a2. gang members on foot
  for (const auto& g : world.Goons()) {
    if (DistXZ(g.pos, camPos) > 150.0f) continue;
    const Vec3 gp{g.pos.x, g.pos.y + CityLayout::VisualGroundLift(g.pos.x, g.pos.z), g.pos.z};
    DrawShadowOval(gp, 0.38f, 0.38f, g.heading);
    DrawSkinnedRig(g.variant == 0 ? gangA_ : gangB_, 2, g.stride, gp, g.heading);
  }

  const auto& mm0 = world.Mission();
  // 3b. Marcus (mission contact)
  {
    const auto& mm = world.Mission();
    if (mm.marcusVisible && DistXZ(mm.marcusPos, camPos) < 120.0f) {
      const Vec3 mp{mm.marcusPos.x, mm.marcusPos.y + CityLayout::VisualGroundLift(mm.marcusPos.x, mm.marcusPos.z), mm.marcusPos.z};
      DrawShadowOval(mp, 0.38f, 0.38f, mm.marcusYaw);
      DrawSkinnedRig(marcus_, mm.marcusWalking ? 1 : 0, mm.marcusStride, mp, mm.marcusYaw);
    }
    // 3c2. Dutch the mechanic, in front of the paint bay
    if (mm.dutchVisible && DistXZ(mm.dutchPos, camPos) < 120.0f) {
      const Vec3 dp{mm.dutchPos.x, mm.dutchPos.y + CityLayout::VisualGroundLift(mm.dutchPos.x, mm.dutchPos.z), mm.dutchPos.z};
      DrawShadowOval(dp, 0.38f, 0.38f, mm.dutchYaw);
      DrawSkinnedRig(worker_, 0, 0.0f, dp, mm.dutchYaw, Color{255, 190, 150, 255});
    }
    // 3c. the harbor worker: hi-vis workwear tint, runs when the gang arrives
    if (mm.workerVisible && DistXZ(mm.workerPos, camPos) < 120.0f) {
      const Vec3 wp{mm.workerPos.x, mm.workerPos.y + CityLayout::VisualGroundLift(mm.workerPos.x, mm.workerPos.z), mm.workerPos.z};
      DrawShadowOval(wp, 0.38f, 0.38f, mm.workerYaw);
      DrawSkinnedRig(worker_, mm.workerRunning ? 2 : 0, mm.workerStride, wp, mm.workerYaw);
    }
  }

  // 3d. the package (a black hard case) bobbing at the end of the pier
  if (mm0.packageVisible && caseModel_.meshCount > 0) {
    const float tsec = static_cast<float>(GetTime());
    const Vec3 pp0 = mm0.packagePos;
    const float y = pp0.y - 0.35f + std::sin(tsec * 2.4f) * 0.08f;
    DrawModelEx(caseModel_, {pp0.x, y, pp0.z}, {0, 1, 0}, tsec * 45.0f, {1.6f, 1.6f, 1.6f}, WHITE);
  }
  // 3e. the coach in the opening cutscene
  if (world.CutsceneActive() && world.CutsceneState().busVisible && busModel_.meshCount > 0) {
    const Vec3 bp = world.CutsceneState().busPos;
    DrawModelEx(busModel_, {bp.x, bp.y, bp.z}, {0, 1, 0}, 0.0f, {1, 1, 1}, WHITE);
  }

  // 4. Main hero (visible on foot or seated inside open-top Convertible!)
  if (!world.FirstPerson()) {
    const auto* driven = world.GetDrivenVehicle();
    if (!driven) {
      const Vec3 pp = world.PlayerPos();
      Vec3 hPos{pp.x, pp.y + CityLayout::VisualGroundLift(pp.x, pp.z), pp.z};
      DrawShadowOval(hPos, 0.40f, 0.40f, world.PlayerHeadingRad());
      const float punchU = world.PunchAnim() > 0.0f ? 1.0f - world.PunchAnim() / 0.32f : -1.0f;
      if (punchU >= 0.0f) {  // lunge forward into the punch and back
        const float lunge = std::sin(punchU * 3.14159265f) * 0.45f;
        hPos.x += std::sin(world.PlayerHeadingRad()) * lunge;
        hPos.z += std::cos(world.PlayerHeadingRad()) * lunge;
      }
      int role = 0;
      switch (world.PlayerClip()) {
        case AnimClipKind::Idle:   role = world.PunchAnim() > 0.0f ? 2 : 0; break;
        case AnimClipKind::Walk:   role = 1; break;
        case AnimClipKind::Run:
        case AnimClipKind::Sprint: role = 2; break;
        case AnimClipKind::Drive:  role = 3; break;
      }
      DrawSkinnedRig(hero_, role, world.PlayerStridePhase(), hPos, world.PlayerHeadingRad());
    } else if (driven->Spec().id == "bike") {  // rider seated on the saddle, hands on the bars
      const auto vp = driven->GetPose();
      const auto wp = driven->GetWheelPoses();
      const float groundY = (wp[0].worldPos.y + wp[1].worldPos.y + wp[2].worldPos.y + wp[3].worldPos.y) * 0.25f - driven->Spec().wheelRadius;
      const float sx = std::sin(vp.headingRad), cx = std::cos(vp.headingRad);
      if (!ridingBuilt_) {
        ridingBuilt_ = true;
        ridingOk_ = BuildRidingPose(hero_, ridingAnim_);
      }
      if (ridingOk_) UpdateModelAnimation(hero_.model, ridingAnim_, 0);
      const auto it = bikeLean_.find(driven);
      const float leanRad = it != bikeLean_.end() ? it->second.lean : 0.0f;
      const Matrix place = MatrixMultiply(MatrixRotateY(vp.headingRad),
                                          MatrixTranslate(vp.pos.x - sx * kRiderBack, groundY + kRiderUp, vp.pos.z - cx * kRiderBack));
      const Matrix bank = MatrixMultiply(MatrixMultiply(MatrixTranslate(-vp.pos.x, -groundY, -vp.pos.z),
                                                        MatrixRotate({sx, 0.0f, cx}, -leanRad)),
                                         MatrixTranslate(vp.pos.x, groundY, vp.pos.z));
      hero_.model.transform = MatrixMultiply(place, bank);
      DrawModel(hero_.model, {0, 0, 0}, 1.0f, WHITE);
      hero_.model.transform = MatrixIdentity();
    } else if (driven->Spec().id == "convertible") {
      const auto vp = driven->GetPose();
      DrawSkinnedRig(hero_, 3, 0.0f, {vp.pos.x, vp.pos.y - 0.30f, vp.pos.z}, vp.headingRad);
    }
  }
}

}  // namespace pf
