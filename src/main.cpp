#include "gameplay/demo_world.hpp"
#include "audio/audio_system.hpp"
#include "render/actor_renderer.hpp"
#include "render/world_renderer.hpp"
#include "ui/demo_hud.hpp"
#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

namespace {

constexpr Color kFogColor{190, 214, 230, 255};

pf::InputState GatherLiveInput(bool paused) {
  pf::InputState in{};
  if (paused) return in;

  if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) in.moveY += 1.0f;
  if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) in.moveY -= 1.0f;
  if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) in.moveX += 1.0f;
  if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) in.moveX -= 1.0f;

  in.sprint = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
  in.jumpPressed = IsKeyPressed(KEY_SPACE);
  in.handbrake = IsKeyDown(KEY_SPACE);
  in.interactPressed = IsKeyPressed(KEY_F);
  in.fireDown = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
  in.firePressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_Q);  // punch
  in.cameraTogglePressed = IsKeyPressed(KEY_V);
  in.lookBack = IsKeyDown(KEY_C) || IsKeyDown(KEY_B);
  in.hornPressed = IsKeyPressed(KEY_H);
  in.repaintPressed = IsKeyPressed(KEY_R);

  const Vector2 md = GetMouseDelta();
  in.lookDeltaX = md.x * 0.0028f;
  in.lookDeltaY = md.y * 0.0024f;
  return in;
}

bool gDebugMap = false;       // --map: smoke screenshot of the full map
float gDebugSteer = 0.0f;  // --steer: hold the steering with --ride/--walk
float gDebugCamYawOff = 0.0f;  // --cam-yaw: orbit the screenshot camera round the player (degrees)
float gDebugCamDist = 0.0f;  // --cam-dist: bird's-eye screenshots

Camera3D ComputeFollowCamera(const pf::DemoWorld& world) {
  Camera3D cam{};
  cam.up = {0.0f, 1.0f, 0.0f};
  if (world.CutsceneActive()) {
    const auto& cs = world.CutsceneState();
    cam.position = {cs.camPos.x, cs.camPos.y, cs.camPos.z};
    cam.target = {cs.camTarget.x, cs.camTarget.y, cs.camTarget.z};
    cam.fovy = cs.fovy;
    cam.projection = CAMERA_PERSPECTIVE;
    return cam;
  }
  cam.fovy = world.DrivingVehicleHandle() >= 0 ? 58.0f : 54.0f;
  cam.projection = CAMERA_PERSPECTIVE;

  const pf::Vec3 p = world.PlayerPos();
  if (world.FirstPerson()) {
    const float yaw = world.CamYawRad();
    const float pitch = world.CamPitchRad();
    const float cp = std::cos(pitch);
    const pf::Vec3 eye{p.x, p.y + 1.56f, p.z};
    cam.position = {eye.x, eye.y, eye.z};
    cam.target = {eye.x + std::sin(yaw) * cp * 10.0f, eye.y - std::sin(pitch) * 10.0f, eye.z + std::cos(yaw) * cp * 10.0f};
    cam.fovy = 68.0f;
    return cam;
  }

  const bool driving = world.DrivingVehicleHandle() >= 0;
  const bool indoors = world.InsideBuilding() >= 0;
  const float baseDist = gDebugCamDist > 0.0f ? gDebugCamDist : (driving ? 7.4f : (indoors ? 3.2f : 5.2f));
  const pf::Vec3 target = driving ? pf::Vec3{p.x, p.y + 1.1f, p.z} : pf::Vec3{p.x, p.y + 1.35f, p.z};
  const float yaw = world.CamYawRad() + gDebugCamYawOff * 0.0174533f;
  const float pitch = std::clamp(world.CamPitchRad() + 0.18f, -0.20f, 0.95f);
  const float cp = std::cos(pitch);
  const pf::Vec3 toCam{-std::sin(yaw) * cp, std::sin(pitch), -std::cos(yaw) * cp};

  float actualDist = baseDist;
  JPH::BodyID ignoreId;
  if (const auto* drv = world.GetDrivenVehicle()) ignoreId = drv->BodyId();
  const auto hit = world.Physics().CastRay(target, toCam, baseDist, ignoreId);
  if (hit.hit && gDebugCamDist <= 0.0f) actualDist = std::max(indoors ? 0.5f : 1.4f, hit.fraction * baseDist - 0.35f);

  cam.target = {target.x, target.y, target.z};
  cam.position = {target.x + toCam.x * actualDist,
                  std::max(pf::CityLayout::GetSurfaceHeightAt(target.x + toCam.x * actualDist,
                                                              target.z + toCam.z * actualDist) + 0.45f,
                           target.y + toCam.y * actualDist),
                  target.z + toCam.z * actualDist};
  return cam;
}

void DrawFrame(const pf::DemoWorld& world, pf::WorldRenderer& worldRenderer, pf::ActorRenderer& actorRenderer,
               const pf::DemoHud& hud, const pf::HudMetrics& metrics, float timeSec, bool showMap, bool showDebug) {
  const Camera3D cam = ComputeFollowCamera(world);
  const pf::Vec3 camVec{cam.position.x, cam.position.y, cam.position.z};
  worldRenderer.SetFogScale(gDebugCamDist > 0.0f ? 12.0f : 1.0f);
  worldRenderer.UpdateAtmosphere(camVec);

  BeginDrawing();
  ClearBackground(kFogColor);
  DrawRectangleGradientV(0, 0, GetScreenWidth(), GetScreenHeight(), Color{92, 148, 208, 255}, kFogColor);
  BeginMode3D(cam);
  worldRenderer.DrawStaticWorld(world, cam, timeSec);
  actorRenderer.DrawAll(world, camVec);
  worldRenderer.DrawTransparent(camVec);
  worldRenderer.DrawGameplayFx(world, timeSec);
  EndMode3D();
  hud.Draw(world, metrics, showMap, showDebug);
  EndDrawing();
}

}  // namespace

int main(int argc, char** argv) {
  std::string smokePath;
  bool haveAt = false, forceFirstPerson = false, debugRide = false;
  float atX = 0.0f, atZ = 0.0f, atYawDeg = 0.0f, atPitchDeg = 8.0f;
  int walkSteps = 85;
  int debugStage = -1;
  float debugCutsceneSec = -1.0f;
  int simSteps = 120;
  bool noAudio = false;
  int debugWanted = 0;
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], "--smoke-test") == 0 && i + 1 < argc) {
      smokePath = argv[++i];
    } else if (std::strcmp(argv[i], "--at") == 0 && i + 3 < argc) {
      haveAt = true;
      atX = static_cast<float>(std::atof(argv[++i]));
      atZ = static_cast<float>(std::atof(argv[++i]));
      atYawDeg = static_cast<float>(std::atof(argv[++i]));
    } else if (std::strcmp(argv[i], "--ride") == 0) {
      debugRide = true;
    } else if (std::strcmp(argv[i], "--pitch") == 0 && i + 1 < argc) {
      atPitchDeg = static_cast<float>(std::atof(argv[++i]));
    } else if (std::strcmp(argv[i], "--walk") == 0 && i + 1 < argc) {
      walkSteps = std::atoi(argv[++i]);
    } else if (std::strcmp(argv[i], "--stage") == 0 && i + 1 < argc) {
      debugStage = std::atoi(argv[++i]);
    } else if (std::strcmp(argv[i], "--sim-steps") == 0 && i + 1 < argc) {
      simSteps = std::max(1, std::atoi(argv[++i]));
    } else if (std::strcmp(argv[i], "--cutscene") == 0 && i + 1 < argc) {
      debugCutsceneSec = static_cast<float>(std::atof(argv[++i]));
    } else if (std::strcmp(argv[i], "--no-audio") == 0) {
      noAudio = true;
    } else if (std::strcmp(argv[i], "--wanted") == 0 && i + 1 < argc) {
      debugWanted = std::atoi(argv[++i]);
    } else if (std::strcmp(argv[i], "--map") == 0) {
      gDebugMap = true;
    } else if (std::strcmp(argv[i], "--cam-dist") == 0 && i + 1 < argc) {
      gDebugCamDist = static_cast<float>(std::atof(argv[++i]));
    } else if (std::strcmp(argv[i], "--steer") == 0 && i + 1 < argc) {
      gDebugSteer = static_cast<float>(std::atof(argv[++i]));
    } else if (std::strcmp(argv[i], "--cam-yaw") == 0 && i + 1 < argc) {
      gDebugCamYawOff = static_cast<float>(std::atof(argv[++i]));
    } else if (std::strcmp(argv[i], "--fp") == 0) {
      forceFirstPerson = true;
    }
  }
  const bool smokeMode = !smokePath.empty();

  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_HIGHDPI | (smokeMode ? 0 : (FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT)));
  const int initW = smokeMode ? 1280 : 1180;
  const int initH = smokeMode ? 720 : 664;
  InitWindow(initW, initH, "Hollowbrook - C++20, raylib & JoltPhysics");
  if (!smokeMode) {
    const int mon = GetCurrentMonitor();
    const int mw = GetMonitorWidth(mon), mh = GetMonitorHeight(mon);
    if (mw > initW && mh > initH) SetWindowPosition((mw - initW) / 2, std::max(28, (mh - initH) / 2 - 20));
    DisableCursor();
  }
  SetExitKey(KEY_NULL);
  SetTargetFPS(smokeMode ? 0 : 60);
  rlSetClipPlanes(0.18, 5200.0);

  pf::DemoWorld world;
  pf::WorldRenderer worldRenderer;
  pf::ActorRenderer actorRenderer;
  pf::DemoHud hud;
  pf::AudioSystem audio;
  if (!smokeMode && !noAudio) audio.Init();

  worldRenderer.Init(world.City());
  actorRenderer.Init(worldRenderer);

  bool paused = false;
  bool showDebug = true;
  float accumulator = 0.0f;
  float totalTimeSec = 0.0f;
  pf::HudMetrics metrics{};

  if (smokeMode) {
    if (debugStage >= 0) world.DebugSetStage(debugStage);
    if (debugCutsceneSec >= 0.0f) world.DebugCutsceneAt(debugCutsceneSec);
    if (debugWanted > 0) world.DebugRaiseWanted(debugWanted);
    if (haveAt) world.DebugTeleport(atX, atZ, atYawDeg * 0.0174533f, atPitchDeg * 0.0174533f);
    if (debugRide) world.DebugRideBike();
    if (forceFirstPerson) {
      pf::InputState tog{};
      tog.cameraTogglePressed = true;
      world.UpdateFixed(tog, 1.0f / 60.0f);
    }
    double simMsSum = 0.0;
    for (int step = 0; step < simSteps; ++step) {
      pf::InputState in{};
      if (debugRide && step < walkSteps) {
        in.moveY = 1.0f;
        in.moveX = gDebugSteer;
      }
      else if (!haveAt && debugStage < 0 && debugCutsceneSec < 0.0f && step < walkSteps) {
        in.moveY = 1.0f;
        in.sprint = true;
      }
      const auto t0 = std::chrono::steady_clock::now();
      world.UpdateFixed(in, 1.0f / 60.0f);
      const auto t1 = std::chrono::steady_clock::now();
      simMsSum += std::chrono::duration<double, std::milli>(t1 - t0).count();
      totalTimeSec += 1.0f / 60.0f;
    }
    metrics.cpuSimMs = static_cast<float>(simMsSum / simSteps);

    // Uncapped frame timing: 10 warm-up frames, then the average of 60.
    double avgFrameMs = 16.0, sumMs = 0.0, worstMs = 0.0;
    constexpr int kWarm = 10, kMeasure = 60;
    for (int f = 0; f < kWarm + kMeasure; ++f) {
      const auto f0 = std::chrono::steady_clock::now();
      metrics.fps = avgFrameMs > 0.01 ? static_cast<float>(1000.0 / avgFrameMs) : 60.0f;
      metrics.frameMs = static_cast<float>(avgFrameMs);
      DrawFrame(world, worldRenderer, actorRenderer, hud, metrics, totalTimeSec, gDebugMap, true);
      const auto f1 = std::chrono::steady_clock::now();
      avgFrameMs = std::chrono::duration<double, std::milli>(f1 - f0).count();
      if (f >= kWarm) {
        sumMs += avgFrameMs;
        worstMs = std::max(worstMs, avgFrameMs);
      }
      totalTimeSec += 1.0f / 60.0f;
    }
    avgFrameMs = sumMs / kMeasure;
    metrics.fps = static_cast<float>(1000.0 / avgFrameMs);
    metrics.frameMs = static_cast<float>(avgFrameMs);
    std::printf("FRAME avg=%.2f ms (%.0f fps uncapped) worst=%.2f ms\n", avgFrameMs, 1000.0 / avgFrameMs, worstMs);

    std::filesystem::path p(smokePath);
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path());
    Image shot = LoadImageFromScreen();
    ExportImage(shot, smokePath.c_str());
    UnloadImage(shot);

    std::printf("SMOKE_OK fps=%.1f frame=%.2f ms cpuSim=%.2f ms vehicles=%zu peds=%zu buildings=%zu chunks=%zu inside=%d\n",
                metrics.fps, metrics.frameMs, metrics.cpuSimMs, world.Vehicles().size(),
                world.Crowd().GetPeds().size(), world.City().buildings.size(), worldRenderer.ChunkCount(),
                world.InsideBuilding());

    actorRenderer.Shutdown();
    worldRenderer.Shutdown();
    CloseWindow();
    return 0;
  }

  world.StartIntroCutscene();
  while (!WindowShouldClose()) {
    const float frameDt = std::min(GetFrameTime(), 0.05f);
    totalTimeSec += frameDt;
    if (IsKeyPressed(KEY_M) || IsKeyPressed(KEY_ESCAPE)) {
      paused = !paused;
      if (paused) EnableCursor();
      else DisableCursor();
    }
    if (IsKeyPressed(KEY_F3)) showDebug = !showDebug;
    if (IsKeyPressed(KEY_F11)) ToggleBorderlessWindowed();

    const pf::InputState rawIn = GatherLiveInput(paused);
    if (!paused) {
      accumulator += frameDt;
      int steps = 0;
      const auto t0 = std::chrono::steady_clock::now();
      pf::InputState stepIn = rawIn;
      while (accumulator >= 1.0f / 60.0f && steps < 4) {
        if (steps > 0) {
          stepIn.jumpPressed = false;
          stepIn.interactPressed = false;
          stepIn.firePressed = false;
          stepIn.cameraTogglePressed = false;
          stepIn.hornPressed = false;
          stepIn.repaintPressed = false;
          stepIn.lookDeltaX = 0.0f;
          stepIn.lookDeltaY = 0.0f;
        }
        world.UpdateFixed(stepIn, 1.0f / 60.0f);
        accumulator -= 1.0f / 60.0f;
        ++steps;
      }
      if (steps > 0) {
        const auto t1 = std::chrono::steady_clock::now();
        metrics.cpuSimMs = std::chrono::duration<float, std::milli>(t1 - t0).count();
      }
    }

    audio.Update(world, ComputeFollowCamera(world), frameDt);
    metrics.fps = static_cast<float>(GetFPS());
    metrics.frameMs = frameDt * 1000.0f;
    DrawFrame(world, worldRenderer, actorRenderer, hud, metrics, totalTimeSec, paused, showDebug);
  }

  audio.Shutdown();
  actorRenderer.Shutdown();
  worldRenderer.Shutdown();
  CloseWindow();
  return 0;
}
