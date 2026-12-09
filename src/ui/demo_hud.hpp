#pragma once
#include "gameplay/demo_world.hpp"
#include <raylib.h>

namespace pf {

struct HudMetrics {
  float fps = 60.0f;
  float frameMs = 16.6f;
  float cpuSimMs = 0.2f;
};

class DemoHud {
 public:
  void Draw(const DemoWorld& world, const HudMetrics& metrics, bool showMap, bool showDebug) const;

 private:
  void DrawPhoneCall(const DemoWorld& world, int sw) const;
  void DrawCutsceneOverlay(const DemoWorld& world, int sw, int sh) const;
  void DrawRadar(const DemoWorld& world, int cx, int cy, int r) const;
  void DrawFullMap(const DemoWorld& world, int sw, int sh) const;
  void DrawMissionPanel(const DemoWorld& world, int sw) const;
  void DrawPrompt(const DemoWorld& world, int sw, int sh) const;
  void DrawGangMeters(const DemoWorld& world, int sw) const;
  void DrawDialogue(const DemoWorld& world, int sw, int sh) const;
  void DrawCompleteCard(const DemoWorld& world, int sw, int sh) const;
  void DrawWanted(const DemoWorld& world, int sw) const;
  void DrawVitals(const DemoWorld& world, int sw, int sh) const;
  void DrawArrestOverlay(const DemoWorld& world, int sw, int sh) const;
};

}  // namespace pf
