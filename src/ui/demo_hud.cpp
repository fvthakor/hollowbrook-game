#include "ui/demo_hud.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace pf {

namespace {

Color ColorFromRgba(uint32_t rgba) {
  return {static_cast<unsigned char>((rgba >> 24) & 0xFF), static_cast<unsigned char>((rgba >> 16) & 0xFF),
          static_cast<unsigned char>((rgba >> 8) & 0xFF), static_cast<unsigned char>(rgba & 0xFF)};
}

void DrawTextShadowed(const char* text, int x, int y, int fontSize, Color col) {
  DrawText(text, x + 2, y + 2, fontSize, {8, 14, 20, 200});
  DrawText(text, x, y, fontSize, col);
}

constexpr Color kLand{74, 104, 66, 255};
constexpr Color kLake{52, 112, 142, 255};
constexpr Color kRoad{206, 202, 190, 255};

}  // namespace

void DemoHud::DrawRadar(const DemoWorld& world, int cx, int cy, int r) const {
  DrawCircle(cx, cy, static_cast<float>(r + 3), {14, 22, 30, 235});
  DrawCircle(cx, cy, static_cast<float>(r), {26, 40, 48, 245});

  const Vec3 p = world.PlayerPos();
  const float yaw = world.CamYawRad();
  const float cyaw = std::cos(yaw);
  const float syaw = std::sin(yaw);
  const float scale = static_cast<float>(r) / 95.0f;

  // Screen Right = (-cos(yaw), +sin(yaw)), Screen Up = (+sin(yaw), +cos(yaw))
  auto toRadar = [&](float wx, float wz) -> Vector2 {
    const float dx = wx - p.x;
    const float dz = wz - p.z;
    const float rx = (-dx * cyaw + dz * syaw) * scale;
    const float ry = -(dx * syaw + dz * cyaw) * scale;
    return {static_cast<float>(cx) + rx, static_cast<float>(cy) + ry};
  };
  auto inside = [&](Vector2 v, float margin) { return std::hypot(v.x - cx, v.y - cy) < static_cast<float>(r) - margin; };

  for (int gz = -7; gz <= 7; ++gz) {
    for (int gx = -7; gx <= 7; ++gx) {
      const float wx = p.x + static_cast<float>(gx) * 14.0f;
      const float wz = p.z + static_cast<float>(gz) * 14.0f;
      const Vector2 sp = toRadar(wx, wz);
      if (!inside(sp, 8.0f)) continue;
      if (CityLayout::IsLandXZ(wx, wz)) DrawCircle(static_cast<int>(sp.x), static_cast<int>(sp.y), 9.0f, kLand);
      else if (CityLayout::IsPierXZ(wx, wz)) DrawCircle(static_cast<int>(sp.x), static_cast<int>(sp.y), 5.0f, {170, 130, 90, 255});
      else DrawCircle(static_cast<int>(sp.x), static_cast<int>(sp.y), 9.0f, kLake);
    }
  }

  // a road as one thick line, clipped to the radar circle (the city is far bigger than the radar)
  auto seg = [&](float x0, float z0, float x1, float z1, float thick, Color c) {
    const Vector2 a = toRadar(x0, z0), b = toRadar(x1, z1);
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float fx = a.x - cx, fy = a.y - cy;
    const float A = dx * dx + dy * dy;
    if (A < 1e-4f) return;
    const float B = 2.0f * (fx * dx + fy * dy);
    const float rr = static_cast<float>(r) - 2.0f;
    const float C = fx * fx + fy * fy - rr * rr;
    const float disc = B * B - 4.0f * A * C;
    if (disc <= 0.0f) return;
    const float sq = std::sqrt(disc);
    const float t0 = std::max(0.0f, (-B - sq) / (2.0f * A)), t1 = std::min(1.0f, (-B + sq) / (2.0f * A));
    if (t0 >= t1) return;
    DrawLineEx({a.x + dx * t0, a.y + dy * t0}, {a.x + dx * t1, a.y + dy * t1}, thick, c);
  };
  const float roadPx = std::max(3.0f, 2.0f * CityLayout::kRoadHalfWidth * scale);
  for (const auto& road : world.City().roads) {
    if (road.lot) {
      const Vector2 c = toRadar(0.5f * (road.x0 + road.x1), 0.5f * (road.z0 + road.z1));
      if (inside(c, 6.0f)) {
        DrawCircle(static_cast<int>(c.x), static_cast<int>(c.y), std::min(road.x1 - road.x0, road.z1 - road.z0) * 0.5f * scale, {120, 122, 126, 255});
      }
      continue;
    }
    if (road.eastWest) {
      const float zc = 0.5f * (road.z0 + road.z1);
      seg(road.x0, zc, road.x1, zc, roadPx, kRoad);
    } else {
      const float xc = 0.5f * (road.x0 + road.x1);
      seg(xc, road.z0, xc, road.z1, roadPx, kRoad);
    }
  }
  for (const auto& st : world.City().strips) seg(st.x0, st.z0, st.x1, st.z1, std::max(3.0f, 2.0f * st.halfWidth * scale), kRoad);
  for (const auto& b : world.City().buildings) {
    const Vector2 c = toRadar(0.5f * (b.minX + b.maxX), 0.5f * (b.minZ + b.maxZ));
    if (inside(c, 5.0f)) DrawCircle(static_cast<int>(c.x), static_cast<int>(c.y), 3.2f, b.visited ? Color{255, 214, 110, 255} : Color{150, 120, 96, 255});
  }

  const auto& m = world.Mission();
  if (m.markerRadius > 0.1f) {
    Vector2 bp = toRadar(m.markerPos.x, m.markerPos.z);
    const float dx = bp.x - cx, dy = bp.y - cy;
    const float len = std::hypot(dx, dy);
    const float maxR = static_cast<float>(r - 8);
    if (len > maxR) {
      bp.x = cx + dx / len * maxR;
      bp.y = cy + dy / len * maxR;
    }
    DrawCircle(static_cast<int>(bp.x), static_cast<int>(bp.y), 6.0f, BLACK);
    DrawCircle(static_cast<int>(bp.x), static_cast<int>(bp.y), 4.5f, ColorFromRgba(m.markerColorRgba));
  }

  if (world.WorkshopKnown()) {  // the paint shop, once you have found it
    const Vec3 w = world.City().mission.workshopMarker;
    Vector2 b = toRadar(w.x, w.z);
    const float wdx = b.x - cx, wdy = b.y - cy, wl = std::hypot(wdx, wdy), wm = static_cast<float>(r - 8);
    if (wl > wm) {
      b.x = cx + wdx / wl * wm;
      b.y = cy + wdy / wl * wm;
    }
    DrawCircle(static_cast<int>(b.x), static_cast<int>(b.y), 7.0f, BLACK);
    DrawCircle(static_cast<int>(b.x), static_cast<int>(b.y), 5.6f, {255, 140, 40, 255});
    DrawText("P", static_cast<int>(b.x) - 3, static_cast<int>(b.y) - 5, 10, BLACK);
  }
  for (const auto& pk : world.Pickups()) {  // health (red +) and armor (blue shield) around town
    if (pk.respawnSec > 0.0f) continue;
    Vector2 b = toRadar(pk.pos.x, pk.pos.z);
    if (!inside(b, 6.0f)) continue;
    const int bx = static_cast<int>(b.x), by = static_cast<int>(b.y);
    if (pk.armor) {
      DrawCircle(bx, by, 5.0f, BLACK);
      DrawCircle(bx, by, 3.6f, {90, 160, 255, 255});
    } else {
      DrawRectangle(bx - 5, by - 5, 10, 10, BLACK);
      DrawRectangle(bx - 4, by - 1, 8, 2, {255, 90, 90, 255});
      DrawRectangle(bx - 1, by - 4, 2, 8, {255, 90, 90, 255});
    }
  }

  for (const auto& v : world.Vehicles()) {
    if (!v.gang) continue;
    const Vec3 gp = v.physics->GetPose().pos;
    Vector2 b = toRadar(gp.x, gp.z);
    const float gdx = b.x - cx, gdy = b.y - cy;
    const float glen = std::hypot(gdx, gdy);
    const float gmax = static_cast<float>(r - 8);
    if (glen > gmax) {
      b.x = cx + gdx / glen * gmax;
      b.y = cy + gdy / glen * gmax;
    }
    DrawCircle(static_cast<int>(b.x), static_cast<int>(b.y), 5.0f, BLACK);
    DrawCircle(static_cast<int>(b.x), static_cast<int>(b.y), 3.8f, {232, 64, 64, 255});
  }

  DrawRing({static_cast<float>(cx), static_cast<float>(cy)}, static_cast<float>(r - 1), static_cast<float>(r + 3), 0, 360,
           48, {236, 214, 150, 240});
  const Vector2 nPos = {cx - std::sin(yaw) * (r - 2), cy + std::cos(yaw) * (r - 2)};
  DrawCircle(static_cast<int>(nPos.x), static_cast<int>(nPos.y), 8.0f, {14, 20, 28, 245});
  DrawText("N", static_cast<int>(nPos.x) - 4, static_cast<int>(nPos.y) - 5, 11, {255, 196, 96, 255});

  const float ph = world.PlayerHeadingRad() - yaw;
  const float hfx = -std::sin(ph), hfy = -std::cos(ph), hrx = std::cos(ph), hry = -std::sin(ph);
  const Vector2 tip = {cx + hfx * 8.0f, cy + hfy * 8.0f};
  const Vector2 lpt = {cx - hfx * 4.0f - hrx * 5.0f, cy - hfy * 4.0f - hry * 5.0f};
  const Vector2 rpt = {cx - hfx * 4.0f + hrx * 5.0f, cy - hfy * 4.0f + hry * 5.0f};
  DrawTriangle(tip, lpt, rpt, WHITE);
}

void DemoHud::DrawFullMap(const DemoWorld& world, int sw, int sh) const {
  DrawRectangle(0, 0, sw, sh, {8, 14, 20, 220});
  // the map frames the whole 5 km world: x in [-2400,2400], z in [-2250,750] (all islands plus a strip of sea)
  constexpr float kWx0 = -2400.0f, kWx1 = 2400.0f, kWz0 = -2250.0f, kWz1 = 750.0f;
  const float worldW = kWx1 - kWx0, worldH = kWz1 - kWz0;
  const float pxPerM = std::min(static_cast<float>(sw - 380) / worldW, static_cast<float>(sh - 100) / worldH);
  const int mapW = static_cast<int>(worldW * pxPerM), mapH = static_cast<int>(worldH * pxPerM);
  const int mx = (sw - mapW) / 2 - 100;
  const int my = (sh - mapH) / 2;
  DrawRectangle(mx - 4, my - 4, mapW + 8, mapH + 8, {236, 214, 150, 240});
  DrawRectangle(mx, my, mapW, mapH, {30, 52, 40, 255});

  auto toMap = [&](float wx, float wz) -> Vector2 { return {mx + (wx - kWx0) * pxPerM, my + (wz - kWz0) * pxPerM}; };
  auto rect = [&](float x0, float z0, float x1, float z1, Color c) {
    const Vector2 a = toMap(x0, z0), b = toMap(x1, z1);
    const int ix0 = static_cast<int>(std::floor(a.x)), iy0 = static_cast<int>(std::floor(a.y));  // no gaps between neighbours
    DrawRectangle(ix0, iy0, std::max(1, static_cast<int>(std::ceil(b.x)) - ix0), std::max(1, static_cast<int>(std::ceil(b.y)) - iy0), c);
  };
  rect(kWx0, kWz0, kWx1, kWz1, kLake);
  {  // the islands: scan rows of coarse cells and draw runs of land and sand (the coast is wavy, with bays)
    constexpr float kStep = 10.0f;
    for (float z = kWz0; z < kWz1; z += kStep) {
      float runStart = kWx0;
      int runKind = 0;  // 0 sea, 1 land, 2 sand
      auto flush = [&](float xEnd) {
        if (runKind == 1) rect(runStart, z, xEnd, z + kStep, kLand);
        else if (runKind == 2) rect(runStart, z, xEnd, z + kStep, {222, 206, 160, 255});
      };
      const float sandW = 10.0f + 35.0f * std::clamp((z - 200.0f) / 60.0f, 0.0f, 1.0f);
      for (float x = kWx0; x <= kWx1; x += kStep) {
        const float d = CityLayout::LandDepth(x + 0.5f * kStep, z + 0.5f * kStep);
        const int kind = d < 0.0f ? 0 : (d < sandW ? 2 : 1);
        if (kind != runKind) {
          flush(x);
          runKind = kind;
          runStart = x;
        }
      }
      flush(kWx1);
    }
  }
  for (int k = 0; k < 2; ++k) rect(CityLayout::kPierXs[k] - 3.2f, CityLayout::kLakeZ, CityLayout::kPierXs[k] + 3.2f, CityLayout::kPierEndZ[k], {176, 138, 96, 255});
  for (const auto& p : world.City().patches) rect(p.x0, p.z0, p.x1, p.z1, {Color{(unsigned char)(((p.rgba >> 24) & 255) * 0.55f + 20), (unsigned char)(((p.rgba >> 16) & 255) * 0.55f + 20), (unsigned char)(((p.rgba >> 8) & 255) * 0.55f + 20), 255}});
  for (const auto& r : world.City().roads) rect(r.x0, r.z0, r.x1, r.z1, r.lot ? Color{122, 124, 128, 255} : Color{210, 206, 194, 255});
  for (const auto& br : world.City().bridges) rect(br.x0, br.z0, br.x1, br.z1, {196, 188, 170, 255});
  for (const auto& st : world.City().strips) {
    const Vector2 a = toMap(st.x0, st.z0), b2 = toMap(st.x1, st.z1);
    DrawLineEx(a, b2, std::max(2.0f, 2.0f * st.halfWidth * pxPerM), {210, 206, 194, 255});
  }
  for (const auto& b : world.City().bays) {
    const Vector2 c = toMap(b.center.x, b.center.z);
    DrawRectangle(static_cast<int>(c.x) - 1, static_cast<int>(c.y) - 1, 3, 3, {250, 250, 250, 220});
  }
  for (const auto& f : world.City().footprints) rect(f.x0, f.z0, f.x1, f.z1, f.height > 50.0f ? Color{150, 156, 170, 255} : Color{176, 150, 130, 255});
  for (const auto& b : world.City().buildings) {
    rect(b.minX, b.minZ, b.maxX, b.maxZ, b.visited ? Color{255, 206, 96, 255} : Color{170, 120, 90, 255});
  }
  {  // district names
    for (const auto& d : world.City().districts) {
      if (std::string(d.name) == "Central Bus Station") continue;
      const Vector2 c = toMap(0.5f * (d.x0 + d.x1), 0.5f * (d.z0 + d.z1));
      const int w = MeasureText(d.name, 13);
      DrawText(d.name, static_cast<int>(c.x) - w / 2 + 1, static_cast<int>(c.y) + 1, 13, {0, 0, 0, 200});
      DrawText(d.name, static_cast<int>(c.x) - w / 2, static_cast<int>(c.y), 13, {248, 244, 226, 235});
    }
    const Vector2 sea = toMap(0.0f, 520.0f);
    DrawText("PACIFIC BAY", static_cast<int>(sea.x) - 50, static_cast<int>(sea.y), 16, {190, 226, 244, 220});
  }
  const auto& m = world.Mission();
  if (m.markerRadius > 0.1f) {
    const Vector2 mp = toMap(m.markerPos.x, m.markerPos.z);
    DrawCircle(static_cast<int>(mp.x), static_cast<int>(mp.y), 7.0f, ColorFromRgba(m.markerColorRgba));
  }
  const Vector2 pp = toMap(world.PlayerPos().x, world.PlayerPos().z);
  DrawCircle(static_cast<int>(pp.x), static_cast<int>(pp.y), 7.0f, WHITE);
  DrawCircle(static_cast<int>(pp.x), static_cast<int>(pp.y), 4.0f, {236, 90, 60, 255});

  const int px = mx + mapW + 28;
  DrawTextShadowed("HOLLOWBROOK", px, my, 26, {255, 214, 120, 255});
  DrawTextShadowed("CONTROLS", px, my + 46, 18, {170, 214, 236, 255});
  const char* lines[] = {"WASD / Arrows : Walk / Drive", "Mouse : Look around", "Shift : Sprint",
                         "Space : Jump / Handbrake",     "F : Talk / Enter / Exit car", "V : 1st / 3rd person",   "C (hold) : Look behind in car", "H : Horn",
                         "F3 : Performance info",        "F11 : Fullscreen",     "M / Esc : Close map", "Click / Q : Punch", "R : Repaint car (workshop)"};
  for (int i = 0; i < 13; ++i) DrawTextShadowed(lines[i], px, my + 76 + i * 24, 15, {236, 240, 246, 255});
  DrawTextShadowed("Yellow buildings = visited", px, my + 76 + 13 * 24 + 18, 14, {200, 206, 214, 255});
}


void DemoHud::DrawMissionPanel(const DemoWorld& world, int sw) const {
  const auto& m = world.Mission();
  const int pw = 300;
  const int px = sw - pw - 12;
  const int py = 44;
  const bool done = m.stage >= kMissionObjectiveCount;
  const bool side = m.stage <= 0 && m.sideStage >= 1 && m.sideStage <= 3;  // Mission 1 runs before the story mission
  const int ph = m.marcusContact ? 52 : 40;
  DrawRectangle(px, py, pw, ph, {10, 16, 24, 150});
  DrawRectangle(px, py, 3, ph, {255, 200, 90, 255});
  char head[96];
  if (side) std::snprintf(head, sizeof(head), "Mission 1 - Easy Money  %d/3", m.sideStage);
  else std::snprintf(head, sizeof(head), "%s  %d/%d", m.title.c_str(), std::min(m.stage, kMissionObjectiveCount), kMissionObjectiveCount);
  DrawText(head, px + 10, py + 4, 11, {255, 214, 120, 255});
  char obj[160];
  if (side) std::snprintf(obj, sizeof(obj), "%s (%d m)", m.sideObjective.c_str(), static_cast<int>(DistXZ(world.PlayerPos(), m.markerPos)));
  else if (done) std::snprintf(obj, sizeof(obj), "Mission completed. Free roam.");
  else if (m.markerRadius > 0.1f)
    std::snprintf(obj, sizeof(obj), "%s (%d m)", kMissionObjectives[std::clamp(m.stage, 0, kMissionObjectiveCount - 1)],
                  static_cast<int>(DistXZ(world.PlayerPos(), m.markerPos)));
  else std::snprintf(obj, sizeof(obj), "%s", kMissionObjectives[std::clamp(m.stage, 0, kMissionObjectiveCount - 1)]);
  DrawText(obj, px + 10, py + 19, 13, done ? Color{140, 230, 170, 255} : Color{255, 240, 190, 255});
  if (m.marcusContact) DrawText("Contacts: Marcus", px + 10, py + 36, 11, {170, 214, 236, 255});
}

void DemoHud::DrawPrompt(const DemoWorld& world, int sw, int sh) const {
  const std::string& p = world.Prompt();
  if (p.empty()) return;
  const int tw = MeasureText(p.c_str(), 15) + 24;
  const int y = sh - 120;
  DrawRectangle((sw - tw) / 2, y, tw, 26, {18, 28, 36, 215});
  DrawRectangleLines((sw - tw) / 2, y, tw, 26, {255, 214, 120, 255});
  DrawText(p.c_str(), (sw - tw) / 2 + 12, y + 6, 15, {255, 240, 190, 255});
}

void DemoHud::DrawGangMeters(const DemoWorld& world, int sw) const {
  const auto& m = world.Mission();
  if (!m.gangActive) return;
  const int bw = 220;
  const int x = (sw - bw) / 2;
  const int y = 118;
  DrawRectangle(x - 6, y, bw + 12, 44, {10, 16, 24, 175});
  DrawText("HOSTILE GANG - GET AWAY!", x, y + 4, 11, {255, 120, 110, 255});
  DrawRectangle(x, y + 19, bw, 7, {40, 20, 22, 255});
  DrawRectangle(x, y + 19, static_cast<int>(bw * std::clamp(m.gangCatch, 0.0f, 1.0f)), 7, {232, 64, 64, 255});
  DrawRectangle(x, y + 30, bw, 7, {18, 30, 44, 255});
  DrawRectangle(x, y + 30, static_cast<int>(bw * std::clamp(m.gangEscape, 0.0f, 1.0f)), 7, {80, 190, 250, 255});
}

void DemoHud::DrawDialogue(const DemoWorld& world, int sw, int sh) const {
  const DialogueLine* d = world.CurrentDialogue();
  if (!d) return;
  const int bw = std::min(sw - 80, 720);
  const int bh = 78;
  const int x = (sw - bw) / 2, y = sh - bh - 24;
  DrawRectangle(x, y, bw, bh, {10, 16, 24, 235});
  DrawRectangleLines(x, y, bw, bh, {236, 214, 150, 255});
  const bool you = d->speaker == "Alex";
  DrawText(d->speaker.c_str(), x + 14, y + 8, 15, you ? Color{150, 236, 206, 255} : Color{255, 200, 90, 255});
  DrawText(d->text.c_str(), x + 14, y + 32, 17, WHITE);
  DrawText("F: continue", x + bw - 84, y + bh - 18, 11, {176, 196, 214, 255});
}

void DemoHud::DrawCompleteCard(const DemoWorld& world, int sw, int sh) const {
  (void)sh;
  const auto& m = world.Mission();
  if (!m.complete || m.completeSec <= 0.0f) return;
  const float a = std::clamp(m.completeSec / 1.0f, 0.0f, 1.0f);
  const unsigned char al = static_cast<unsigned char>(255 * a);
  const int bw = 400, bh = 64;
  const int x = (sw - bw) / 2, y = 44;
  DrawRectangle(x, y, bw, bh, {10, 16, 24, static_cast<unsigned char>(200 * a)});
  DrawRectangleLines(x, y, bw, bh, {236, 214, 150, al});
  DrawText("MISSION COMPLETE", x + 14, y + 6, 20, {255, 214, 120, al});
  DrawText("Mission 2 - The Wrong Delivery", x + 14, y + 29, 12, {236, 240, 246, al});
  DrawText("+$500   First vehicle access   Safe house   Marcus contact", x + 14, y + 46, 11, {150, 236, 190, al});
}

void DemoHud::DrawWanted(const DemoWorld& world, int sw) const {
  const int w = world.Wanted();
  if (w <= 0) return;
  const int x = sw - 300 - 12;
  const int y = 44 + 52 + 8;  // under the mission panel
  DrawRectangle(x, y, 300, 52, {10, 16, 24, 190});
  DrawText("WANTED", x + 12, y + 8, 14, {255, 120, 110, 255});
  const bool flash = std::fmod(GetTime() * 3.0, 1.0) < 0.5;
  for (int i = 0; i < 3; ++i) {
    const Vector2 c = {static_cast<float>(x + 110 + i * 30), static_cast<float>(y + 17)};
    const bool on = i < w;
    DrawPoly(c, 5, 11.0f, -90.0f, on ? (flash ? Color{255, 80, 80, 255} : Color{80, 120, 255, 255}) : Color{60, 66, 76, 255});
  }
  const float p = world.EvadeProgress();
  DrawRectangle(x + 12, y + 36, 306, 8, {18, 30, 44, 255});
  DrawRectangle(x + 12, y + 36, static_cast<int>(306 * p), 8, {80, 190, 250, 255});
  DrawText("break line of sight - get 95 m away to lose them", x + 12, y + 24, 10, {170, 214, 236, 255});
}

namespace {
void DrawStar(float cx, float cy, float R, Color c) {
  Vector2 pts[10];
  for (int i = 0; i < 10; ++i) {
    const float a = -1.5708f + static_cast<float>(i) * 0.62832f;
    const float rr = (i % 2 == 0) ? R : R * 0.42f;
    pts[i] = {cx + std::cos(a) * rr, cy + std::sin(a) * rr};
  }
  for (int i = 0; i < 10; ++i) DrawTriangle({cx, cy}, pts[(i + 1) % 10], pts[i], c);
}
}  // namespace

// Criminal record stars above the radar, plus health / armor / car bars beside it.
void DemoHud::DrawVitals(const DemoWorld& world, int sw, int sh) const {
  (void)sw;
  const int w = world.Wanted();
  const bool flash = std::fmod(GetTime() * 3.0, 1.0) < 0.5;
  for (int i = 0; i < 3; ++i) {
    const bool on = i < w;
    const Color c = on ? (flash ? Color{255, 214, 70, 255} : Color{255, 120, 60, 255}) : Color{62, 70, 82, 200};
    DrawStar(88.0f - 30.0f + static_cast<float>(i) * 30.0f, static_cast<float>(sh - 88 - 68 - 22), 11.0f, c);
  }
  const int x = 170, wBar = 190;
  int y = sh - 76;
  auto bar = [&](float v, Color fill, const char* label, bool low) {
    DrawRectangle(x - 22, y, 20, 16, {10, 16, 24, 210});
    DrawText(label, x - 17, y + 2, 12, fill);
    DrawRectangle(x, y, wBar, 16, {10, 16, 24, 210});
    const float k = std::clamp(v / 100.0f, 0.0f, 1.0f);
    Color f = fill;
    if (low && flash) f = {255, 255, 255, 255};
    DrawRectangle(x + 2, y + 2, static_cast<int>((wBar - 4) * k), 12, f);
    char b[16];
    std::snprintf(b, sizeof(b), "%d", static_cast<int>(std::ceil(v)));
    DrawText(b, x + wBar - 28, y + 2, 12, WHITE);
    y += 20;
  };
  bar(world.Health(), {220, 60, 60, 255}, "+", world.Health() < 30.0f);
  bar(world.Armor(), {80, 140, 240, 255}, "S", false);
  if (const auto* drv = world.GetDrivenVehicle()) {
    float hp = 100.0f;
    for (const auto& e : world.Vehicles())
      if (e.handle == world.DrivingVehicleHandle()) hp = e.health;
    (void)drv;
    bar(hp, hp < 30.0f ? Color{255, 120, 40, 255} : Color{230, 190, 70, 255}, "C", hp < 30.0f);
  }
}

void DemoHud::DrawArrestOverlay(const DemoWorld& world, int sw, int sh) const {
  const ArrestState& a = world.Arrest();
  if (!a.active) return;
  const float t = a.sec / ArrestState::kTotalSec;
  const float fadeIn = std::clamp(a.sec / 0.5f, 0.0f, 1.0f);
  const float fadeOut = std::clamp((ArrestState::kTotalSec - a.sec) / 0.6f, 0.0f, 1.0f);
  const float k = std::min(fadeIn, fadeOut);
  DrawRectangle(0, 0, sw, sh, {static_cast<unsigned char>(a.inCar ? 40 : 10), 0, static_cast<unsigned char>(a.inCar ? 0 : 30),
                               static_cast<unsigned char>(170 * k)});
  const char* txt = a.inCar ? "WASTED" : "BUSTED";
  const int fs = 120;
  const int tw = MeasureText(txt, fs);
  const float grow = 1.0f + 0.06f * t;
  (void)grow;
  DrawText(txt, (sw - tw) / 2 + 4, sh / 2 - fs / 2 + 4, fs, {0, 0, 0, static_cast<unsigned char>(200 * k)});
  DrawText(txt, (sw - tw) / 2, sh / 2 - fs / 2, fs, a.inCar ? Color{210, 30, 30, static_cast<unsigned char>(255 * k)}
                                                            : Color{70, 120, 255, static_cast<unsigned char>(255 * k)});
  const char* sub = "Police station - you will be released shortly";
  DrawText(sub, (sw - MeasureText(sub, 20)) / 2, sh / 2 + fs / 2 + 10, 20, {236, 240, 246, static_cast<unsigned char>(230 * k)});
}

void DemoHud::DrawPhoneCall(const DemoWorld& world, int sw) const {
  const PhoneCall& ph = world.Phone();
  if (!ph.active) return;
  const bool ringing = ph.index < 0;
  const int bw = std::min(sw - 40, 400), bh = ringing ? 40 : 58;
  const int x = (sw - bw) / 2, y = 44;
  const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(GetTime()) * (ringing ? 14.0f : 3.0f));
  DrawRectangle(x, y, bw, bh, {10, 18, 20, 215});
  DrawRectangleLines(x, y, bw, bh, ringing ? Color{255, 214, 120, 255} : Color{61, 220, 151, 255});
  const Color ic = ringing ? Color{255, 214, 120, static_cast<unsigned char>(150 + 105 * pulse)} : Color{61, 220, 151, 255};
  DrawCircleLines(x + 22, y + 20, 11, ic);
  DrawRectangle(x + 16, y + 17, 12, 3, ic);
  DrawRectangle(x + 16, y + 20, 3, 6, ic);
  DrawRectangle(x + 25, y + 20, 3, 6, ic);
  DrawText(ringing ? "INCOMING CALL" : "ON CALL", x + 42, y + 5, 10, ic);
  DrawText(ph.caller.c_str(), x + 42, y + 17, 16, WHITE);
  if (ringing) return;
  if (ph.index >= 0 && ph.index < static_cast<int>(ph.lines.size())) {
    const DialogueLine& l = ph.lines[static_cast<size_t>(ph.index)];
    const bool alex = l.speaker == "Alex";
    DrawText(l.speaker.c_str(), x + 10, y + 38, 13, alex ? Color{150, 236, 206, 255} : Color{255, 200, 90, 255});
    DrawText(l.text.c_str(), x + 10 + MeasureText(l.speaker.c_str(), 13) + 8, y + 38, 13, WHITE);
  }
}

void DemoHud::DrawCutsceneOverlay(const DemoWorld& world, int sw, int sh) const {
  const Cutscene& cs = world.CutsceneState();
  const int bar = static_cast<int>(sh * 0.12f * cs.letterbox);
  DrawRectangle(0, 0, sw, bar, BLACK);
  DrawRectangle(0, sh - bar, sw, bar, BLACK);
  if (!cs.text.empty()) {
    const int fs = 26;
    const int tw = MeasureText(cs.text.c_str(), fs);
    const bool alex = cs.speaker == "Alex";
    const int y = sh - bar - 70;
    DrawText(cs.speaker.c_str(), (sw - tw) / 2, y - 30, 20, alex ? Color{150, 236, 206, 255} : Color{255, 200, 90, 255});
    DrawText(cs.text.c_str(), (sw - tw) / 2 + 2, y + 2, fs, {0, 0, 0, 200});
    DrawText(cs.text.c_str(), (sw - tw) / 2, y, fs, WHITE);
  }
  if (cs.titleAlpha > 0.01f) {
    const unsigned char a = static_cast<unsigned char>(255 * cs.titleAlpha);
    const char* mission = "MISSION 01";
    const char* title = "EASY MONEY";
    DrawRectangle(0, sh / 2 - 84, sw, 150, {0, 0, 0, static_cast<unsigned char>(150 * cs.titleAlpha)});
    DrawText(mission, (sw - MeasureText(mission, 20)) / 2, sh / 2 - 60, 20, {255, 200, 90, a});
    DrawText(title, (sw - MeasureText(title, 56)) / 2 + 3, sh / 2 - 29, 56, {0, 0, 0, static_cast<unsigned char>(a / 2)});
    DrawText(title, (sw - MeasureText(title, 56)) / 2, sh / 2 - 32, 56, {246, 238, 220, a});
  }
  if (cs.fade > 0.005f) DrawRectangle(0, 0, sw, sh, {0, 0, 0, static_cast<unsigned char>(255 * cs.fade)});
  if (cs.t > 1.5f) DrawText("F / Space: skip", sw - 150, sh - bar - 28, 14, {200, 206, 214, 200});
}

void DemoHud::Draw(const DemoWorld& world, const HudMetrics& metrics, bool showMap, bool showDebug) const {
  const int sw = GetScreenWidth();
  const int sh = GetScreenHeight();
  if (world.CutsceneActive()) {
    DrawCutsceneOverlay(world, sw, sh);
    return;
  }
  const auto& m = world.Mission();

  char cashBuf[64];
  std::snprintf(cashBuf, sizeof(cashBuf), "HOLLOWBROOK   $%d", m.cash);
  const int cw = MeasureText(cashBuf, 16);
  DrawTextShadowed(cashBuf, sw - cw - 14, 14, 16, {255, 214, 120, 255});
  DrawMissionPanel(world, sw);

  DrawRadar(world, 88, sh - 88, 68);

  const Vec3 pp = world.PlayerPos();
  const int bi = world.InsideBuilding();
  const std::string place = bi >= 0 ? world.City().buildings[static_cast<size_t>(bi)].name
                                    : CityLayout::GetDistrictName(pp.x, pp.z);
  const auto* drv = world.GetDrivenVehicle();
  char stBuf[160];
  if (drv) {
    std::snprintf(stBuf, sizeof(stBuf), "%s | %s (%d km/h) | F: Exit | M: Map", place.c_str(), drv->Spec().id.c_str(),
                  static_cast<int>(drv->GetPose().speedMps * 3.6f));
  } else {
    std::snprintf(stBuf, sizeof(stBuf), "%s | ON FOOT | F: Enter car | M: Map", place.c_str());
  }
  const int stW = MeasureText(stBuf, 15) + 20;
  DrawRectangle(sw - stW - 14, sh - 34, stW, 24, {10, 16, 24, 190});
  DrawText(stBuf, sw - stW - 4, sh - 29, 15, {226, 232, 244, 255});

  DrawWanted(world, sw);
  DrawVitals(world, sw, sh);
  DrawPrompt(world, sw, sh);
  DrawGangMeters(world, sw);
  DrawPhoneCall(world, sw);
  DrawDialogue(world, sw, sh);
  DrawCompleteCard(world, sw, sh);
  DrawArrestOverlay(world, sw, sh);

  if (world.ToastSec() > 0.0f) {
    const float a = std::clamp(world.ToastSec() / 0.6f, 0.0f, 1.0f);
    const int tw = std::min(MeasureText(world.Toast().c_str(), 15) + 24, sw - 40);
    DrawRectangle((sw - tw) / 2, 10, tw, 24, {18, 28, 36, static_cast<unsigned char>(190 * a)});
    DrawText(world.Toast().c_str(), (sw - tw) / 2 + 12, 15, 15, {255, 232, 170, static_cast<unsigned char>(255 * a)});
  }

  if (showDebug) {
    DrawRectangle(8, 8, 290, 52, {10, 16, 24, 150});
    char dbg[256];
    std::snprintf(dbg, sizeof(dbg),
                  "Hollowbrook C++20 | FPS: %.1f (%.2f ms)\n"
                  "CPU Sim+Jolt: %.2f ms | Cars: %zu | DynProps: %zu\n"
                  "Traffic: %zu | Peds: %zu | Pos: %.0f, %.1f, %.0f",
                  metrics.fps, metrics.frameMs, metrics.cpuSimMs, world.Vehicles().size(),
                  world.Physics().DynamicPropCount(), world.Crowd().GetTraffic().size(),
                  world.Crowd().GetPeds().size(), pp.x, pp.y, pp.z);
    DrawText(dbg, 14, 12, 11, {150, 236, 206, 255});
  }

  if (showMap) DrawFullMap(world, sw, sh);
}

}  // namespace pf
