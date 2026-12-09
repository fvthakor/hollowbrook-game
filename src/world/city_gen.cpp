#include "world/city_gen.hpp"
#include <algorithm>
#include <cmath>

namespace pf::gen {

void Solid(CityLayout& c, float x0, float x1, float y0, float y1, float z0, float z1, uint32_t rgba, uint8_t flags) {
  SolidBox s;
  s.c = {(x0 + x1) * 0.5f, (y0 + y1) * 0.5f, (z0 + z1) * 0.5f};
  s.h = {(x1 - x0) * 0.5f, (y1 - y0) * 0.5f, (z1 - z0) * 0.5f};
  s.rgba = rgba;
  s.flags = flags;
  c.solids.push_back(s);
}

void Patch(CityLayout& c, float x0, float x1, float z0, float z1, uint32_t rgba, float y) {
  c.patches.push_back({x0, x1, z0, z1, rgba, y});
}

// ------------------------------------------------------------------ merge
void Merge(CityLayout& dst, const CityLayout& src, float dx, float dz) {
  const int bOff = static_cast<int>(dst.buildings.size());
  const int bayOff = static_cast<int>(dst.bays.size());
  auto sh = [&](Vec3 v) { return Vec3{v.x + dx, v.y, v.z + dz}; };
  for (auto s : src.solids) {
    s.c = sh(s.c);
    if (s.building >= 0) s.building += bOff;
    dst.solids.push_back(s);
  }
  for (auto s : src.glass) {
    s.c = sh(s.c);
    if (s.building >= 0) s.building += bOff;
    dst.glass.push_back(s);
  }
  for (auto d : src.doors) {
    d.hinge = sh(d.hinge);
    if (d.building >= 0) d.building += bOff;
    dst.doors.push_back(d);
  }
  for (auto b : src.buildings) {
    b.minX += dx;
    b.maxX += dx;
    b.minZ += dz;
    b.maxZ += dz;
    b.center = sh(b.center);
    b.roof.cx += dx;
    b.roof.cz += dz;
    b.roof.chimneyX += dx;
    b.roof.chimneyZ += dz;
    dst.buildings.push_back(b);
  }
  for (auto t : src.trees) {
    t.base = sh(t.base);
    dst.trees.push_back(t);
  }
  for (auto p : src.dynProps) {
    p.base = sh(p.base);
    dst.dynProps.push_back(p);
  }
  for (auto b : src.bays) {
    b.center = sh(b.center);
    dst.bays.push_back(b);
  }
  for (auto r : src.roads) {
    r.x0 += dx;
    r.x1 += dx;
    r.z0 += dz;
    r.z1 += dz;
    dst.roads.push_back(r);
  }
  for (auto p : src.parkedCars) dst.parkedCars.push_back({p.specId, p.bay + bayOff});
  for (auto d : src.decor) {
    d.pos = sh(d.pos);
    dst.decor.push_back(d);
  }
  for (auto p : src.patches) {
    p.x0 += dx;
    p.x1 += dx;
    p.z0 += dz;
    p.z1 += dz;
    dst.patches.push_back(p);
  }
  for (auto f : src.footprints) {
    f.x0 += dx;
    f.x1 += dx;
    f.z0 += dz;
    f.z1 += dz;
    dst.footprints.push_back(f);
  }
  if (src.policeStation >= 0) dst.policeStation = src.policeStation + bOff;

  // mission sites: only the points the cluster actually set (non-zero) are carried over
  const MissionSites& sm = src.mission;
  MissionSites& dm = dst.mission;
  auto pt = [&](const Vec3& s, Vec3& d) {
    if (s.x != 0.0f || s.y != 0.0f || s.z != 0.0f) d = sh(s);
  };
  pt(sm.playerStart, dm.playerStart);
  pt(sm.stationMarker, dm.stationMarker);
  pt(sm.marcusPos, dm.marcusPos);
  if (sm.marcusPos.x != 0.0f || sm.marcusPos.z != 0.0f) dm.marcusYaw = sm.marcusYaw;
  pt(sm.keysPos, dm.keysPos);
  pt(sm.harborMarker, dm.harborMarker);
  pt(sm.packagePos, dm.packagePos);
  pt(sm.gangSpawn[0], dm.gangSpawn[0]);
  pt(sm.gangSpawn[1], dm.gangSpawn[1]);
  pt(sm.harborRetry, dm.harborRetry);
  if (sm.harborRetry.x != 0.0f || sm.harborRetry.z != 0.0f) {
    dm.gangHeading = sm.gangHeading;
    dm.harborRetryHeading = sm.harborRetryHeading;
  }
  pt(sm.workshopMarker, dm.workshopMarker);
  pt(sm.workshopDutch, dm.workshopDutch);
  pt(sm.policeSpawn, dm.policeSpawn);
  if (sm.policeSpawn.x != 0.0f || sm.policeSpawn.z != 0.0f) dm.policeSpawnYaw = sm.policeSpawnYaw;
}

namespace {

uint32_t Dim(uint32_t rgba, float f) {
  auto ch = [&](int sh) { return std::min(255, static_cast<int>(static_cast<float>((rgba >> sh) & 0xFF) * f)); };
  return Rgb(ch(24), ch(16), ch(8), static_cast<int>(rgba & 0xFF));
}

struct Pal {
  uint32_t wall, glass, trim, accent;
};

Pal TowerPal(int i) {
  switch (((i % 6) + 6) % 6) {
    case 0: return {Rgb(138, 156, 176), Rgb(52, 86, 114), Rgb(214, 222, 232), Rgb(230, 236, 244)};
    case 1: return {Rgb(214, 198, 168), Rgb(70, 98, 116), Rgb(246, 240, 226), Rgb(176, 120, 84)};
    case 2: return {Rgb(86, 92, 104), Rgb(124, 178, 208), Rgb(180, 188, 200), Rgb(236, 190, 70)};
    case 3: return {Rgb(96, 150, 152), Rgb(40, 72, 88), Rgb(232, 240, 238), Rgb(240, 240, 240)};
    case 4: return {Rgb(164, 96, 76), Rgb(52, 70, 84), Rgb(236, 220, 200), Rgb(210, 180, 120)};
    default: return {Rgb(232, 234, 238), Rgb(60, 100, 130), Rgb(120, 128, 140), Rgb(70, 150, 190)};
  }
}

Pal DecoPal(int i) {  // wall, glass, trim, neon
  switch (((i % 6) + 6) % 6) {
    case 0: return {Rgb(244, 170, 178), Rgb(86, 170, 190), Rgb(255, 244, 236), Rgb(0, 214, 226)};
    case 1: return {Rgb(168, 226, 200), Rgb(84, 150, 176), Rgb(255, 250, 240), Rgb(255, 92, 150)};
    case 2: return {Rgb(250, 224, 140), Rgb(80, 156, 178), Rgb(255, 252, 244), Rgb(40, 200, 220)};
    case 3: return {Rgb(120, 208, 214), Rgb(70, 120, 150), Rgb(250, 248, 240), Rgb(255, 150, 70)};
    case 4: return {Rgb(246, 140, 120), Rgb(90, 160, 180), Rgb(255, 240, 220), Rgb(60, 220, 200)};
    default: return {Rgb(190, 170, 230), Rgb(90, 150, 190), Rgb(250, 246, 255), Rgb(255, 230, 90)};
  }
}

// Horizontal ribbon windows round all four sides of a block that spans [x0,x1] x [z0,z1].
void Ribbons(CityLayout& c, float x0, float x1, float z0, float z1, float yBase, int floors, float fh, uint32_t glass,
             float inset, bool skipGround) {
  for (int f = skipGround ? 1 : 0; f < floors; ++f) {
    const float yb = yBase + static_cast<float>(f) * fh + 0.95f, yt = yBase + static_cast<float>(f + 1) * fh - 0.75f;
    Solid(c, x0 + inset, x1 - inset, yb, yt, z0 - 0.07f, z0 + 0.02f, glass, kSolidRender);
    Solid(c, x0 + inset, x1 - inset, yb, yt, z1 - 0.02f, z1 + 0.07f, glass, kSolidRender);
    Solid(c, x0 - 0.07f, x0 + 0.02f, yb, yt, z0 + inset, z1 - inset, glass, kSolidRender);
    Solid(c, x1 - 0.02f, x1 + 0.07f, yb, yt, z0 + inset, z1 - inset, glass, kSolidRender);
  }
}

void Corners(CityLayout& c, float x0, float x1, float z0, float z1, float y0, float y1, uint32_t col) {
  for (float x : {x0, x1})
    for (float z : {z0, z1}) Solid(c, x - 0.35f, x + 0.35f, y0, y1, z - 0.35f, z + 0.35f, col, kSolidRender);
}

void RoofGear(CityLayout& c, Rng& rng, float x0, float x1, float z0, float z1, float y, uint32_t col) {
  const uint32_t gear = Rgb(150, 154, 160), dark = Rgb(86, 90, 98);
  const int n = rng.IntRange(2, 4);
  for (int i = 0; i < n; ++i) {
    const float gx = rng.Range(x0 + 2.5f, std::max(x0 + 2.6f, x1 - 2.5f));
    const float gz = rng.Range(z0 + 2.5f, std::max(z0 + 2.6f, z1 - 2.5f));
    const float sx = rng.Range(0.8f, 2.0f), sz = rng.Range(0.8f, 2.0f), sy = rng.Range(0.7f, 1.6f);
    Solid(c, gx - sx, gx + sx, y, y + sy, gz - sz, gz + sz, rng.Next01() < 0.5f ? gear : dark, kSolidRender);
  }
  // parapet
  Solid(c, x0, x1, y, y + 0.9f, z0, z0 + 0.35f, col, kSolidRender);
  Solid(c, x0, x1, y, y + 0.9f, z1 - 0.35f, z1, col, kSolidRender);
  Solid(c, x0, x0 + 0.35f, y, y + 0.9f, z0, z1, col, kSolidRender);
  Solid(c, x1 - 0.35f, x1, y, y + 0.9f, z0, z1, col, kSolidRender);
}

void Awning(CityLayout& c, float x0, float x1, float z, float dirZ, float y, uint32_t col) {
  // slanted two-step awning over the shop fronts
  Solid(c, x0, x1, y, y + 0.18f, std::min(z, z + dirZ * 1.6f), std::max(z, z + dirZ * 1.6f), col, kSolidRender);
  Solid(c, x0, x1, y + 0.18f, y + 0.34f, std::min(z, z + dirZ * 0.8f), std::max(z, z + dirZ * 0.8f), col, kSolidRender);
}

}  // namespace

// ------------------------------------------------------------------ tower
void Tower(CityLayout& c, Rng& rng, float cx, float cz, float w, float d, float h, int pal) {
  const Pal p = TowerPal(pal);
  const float x0 = cx - w * 0.5f, x1 = cx + w * 0.5f, z0 = cz - d * 0.5f, z1 = cz + d * 0.5f;
  const float podium = std::min(9.0f, h * 0.18f);
  c.footprints.push_back({x0, x1, z0, z1, h});
  // podium (shop / lobby level) the full footprint, shaft inset
  Solid(c, x0, x1, 0.0f, podium, z0, z1, p.trim);
  const float ins = h > 55.0f ? 2.6f : 1.4f;
  float sx0 = x0 + ins, sx1 = x1 - ins, sz0 = z0 + ins, sz1 = z1 - ins;
  const float topShaft = h > 85.0f ? h * 0.86f : h;
  Solid(c, sx0, sx1, podium, topShaft, sz0, sz1, p.wall);
  const float fh = 4.0f;
  // lobby glazing on the podium
  Ribbons(c, x0, x1, z0, z1, 0.0f, 1, podium, p.glass, 2.0f, false);
  Solid(c, x0 - 0.12f, x1 + 0.12f, podium - 0.5f, podium + 0.2f, z0 - 0.12f, z1 + 0.12f, p.trim, kSolidRender);
  const int floors = static_cast<int>((topShaft - podium) / fh);
  Ribbons(c, sx0, sx1, sz0, sz1, podium, floors, fh, p.glass, 1.2f, false);
  Corners(c, sx0, sx1, sz0, sz1, podium, topShaft, p.trim);
  // vertical fins break up the long faces
  for (float t : {0.33f, 0.66f}) {
    const float fx = sx0 + (sx1 - sx0) * t, fz = sz0 + (sz1 - sz0) * t;
    Solid(c, fx - 0.25f, fx + 0.25f, podium, topShaft, sz0 - 0.2f, sz0 + 0.02f, p.trim, kSolidRender);
    Solid(c, fx - 0.25f, fx + 0.25f, podium, topShaft, sz1 - 0.02f, sz1 + 0.2f, p.trim, kSolidRender);
    Solid(c, sx0 - 0.2f, sx0 + 0.02f, podium, topShaft, fz - 0.25f, fz + 0.25f, p.trim, kSolidRender);
    Solid(c, sx1 - 0.02f, sx1 + 0.2f, podium, topShaft, fz - 0.25f, fz + 0.25f, p.trim, kSolidRender);
  }
  float roofY = topShaft;
  if (topShaft < h) {  // crown tier
    const float cx0 = sx0 + 4.0f, cx1 = sx1 - 4.0f, cz0 = sz0 + 4.0f, cz1 = sz1 - 4.0f;
    Solid(c, cx0, cx1, topShaft, h, cz0, cz1, p.wall);
    Ribbons(c, cx0, cx1, cz0, cz1, topShaft, static_cast<int>((h - topShaft) / fh), fh, p.glass, 1.0f, false);
    Corners(c, cx0, cx1, cz0, cz1, topShaft, h, p.trim);
    RoofGear(c, rng, sx0, sx1, sz0, sz1, topShaft, p.trim);
    roofY = h;
    sx0 = cx0; sx1 = cx1; sz0 = cz0; sz1 = cz1;
  }
  RoofGear(c, rng, sx0, sx1, sz0, sz1, roofY, p.trim);
  if (h > 60.0f) {  // antenna with a red beacon
    const float ax = (sx0 + sx1) * 0.5f, az = (sz0 + sz1) * 0.5f;
    Solid(c, ax - 0.15f, ax + 0.15f, roofY, roofY + 14.0f, az - 0.15f, az + 0.15f, Rgb(160, 166, 174), kSolidRender);
    Solid(c, ax - 0.3f, ax + 0.3f, roofY + 14.0f, roofY + 14.6f, az - 0.3f, az + 0.3f, Rgb(255, 60, 50), kSolidRender);
  }
  // entrance canopy on a random side
  const float tcx = cx, tcz = rng.Next01() < 0.5f ? z1 + 1.0f : z0 - 1.0f;
  Solid(c, tcx - 4.0f, tcx + 4.0f, 3.2f, 3.5f, tcz - 1.1f, tcz + 1.1f, p.accent, kSolidRender);
}

// ------------------------------------------------------------------ mid-rise
void Midrise(CityLayout& c, Rng& rng, float cx, float cz, float w, float d, int floors, int pal) {
  const Pal p = TowerPal(pal + 1);
  const float x0 = cx - w * 0.5f, x1 = cx + w * 0.5f, z0 = cz - d * 0.5f, z1 = cz + d * 0.5f;
  const float fh = 3.6f, h = static_cast<float>(floors) * fh + 1.2f;
  c.footprints.push_back({x0, x1, z0, z1, h});
  Solid(c, x0, x1, 0.0f, h, z0, z1, p.wall);
  Ribbons(c, x0, x1, z0, z1, 0.6f, floors, fh, p.glass, 1.1f, true);
  Corners(c, x0, x1, z0, z1, 0.0f, h, p.trim);
  // shop front (dark glass) + awnings on the long faces
  const uint32_t awn[] = {Rgb(206, 72, 60), Rgb(232, 176, 60), Rgb(70, 130, 170), Rgb(90, 150, 100), Rgb(220, 120, 150)};
  const uint32_t shop = Rgb(44, 66, 82);
  for (int side = 0; side < 2; ++side) {
    const float z = side == 0 ? z0 : z1, dz = side == 0 ? -1.0f : 1.0f;
    Solid(c, x0 + 1.0f, x1 - 1.0f, 0.3f, 3.0f, side == 0 ? z0 - 0.07f : z1 - 0.02f, side == 0 ? z0 + 0.02f : z1 + 0.07f,
          shop, kSolidRender);
    const int segs = std::max(1, static_cast<int>(w / 7.0f));
    for (int i = 0; i < segs; ++i) {
      const float sx0 = x0 + 1.0f + (w - 2.0f) * static_cast<float>(i) / static_cast<float>(segs);
      const float sx1 = x0 + 1.0f + (w - 2.0f) * static_cast<float>(i + 1) / static_cast<float>(segs) - 0.5f;
      Awning(c, sx0, sx1, z, dz, 3.1f, awn[rng.NextU32() % 5]);
    }
  }
  Solid(c, x0 - 0.25f, x1 + 0.25f, h - 0.6f, h + 0.1f, z0 - 0.25f, z1 + 0.25f, p.trim, kSolidRender);  // cornice
  RoofGear(c, rng, x0, x1, z0, z1, h + 0.1f, p.trim);
}

// ------------------------------------------------------------------ art-deco beach hotel
void DecoHotel(CityLayout& c, Rng& rng, float cx, float cz, float w, float d, int floors, int pal, int frontDir) {
  const Pal p = DecoPal(pal);
  const float x0 = cx - w * 0.5f, x1 = cx + w * 0.5f, z0 = cz - d * 0.5f, z1 = cz + d * 0.5f;
  const float fh = 3.4f, h = static_cast<float>(floors) * fh + 0.8f;
  c.footprints.push_back({x0, x1, z0, z1, h});
  Solid(c, x0, x1, 0.0f, h, z0, z1, p.wall);
  Ribbons(c, x0, x1, z0, z1, 0.4f, floors, fh, p.glass, 1.4f, false);
  // projecting "eyebrow" ledges and a neon roofline on the front face
  const bool fz = std::abs(frontDir) == 1;
  const float fs = frontDir > 0 ? 1.0f : -1.0f;
  for (int f = 1; f <= floors; ++f) {
    const float y = 0.4f + static_cast<float>(f) * fh - 0.1f;
    if (fz) {
      const float zf = fs > 0 ? z1 : z0;
      Solid(c, x0 - 0.1f, x1 + 0.1f, y, y + 0.16f, std::min(zf, zf + fs * 0.7f), std::max(zf, zf + fs * 0.7f), p.trim, kSolidRender);
    } else {
      const float xf = fs > 0 ? x1 : x0;
      Solid(c, std::min(xf, xf + fs * 0.7f), std::max(xf, xf + fs * 0.7f), y, y + 0.16f, z0 - 0.1f, z1 + 0.1f, p.trim, kSolidRender);
    }
  }
  // central fin / tower with neon edges
  const float fw = std::min(w, d) * 0.16f;
  const float fxc = fz ? cx : (fs > 0 ? x1 - fw : x0 + fw), fzc = fz ? (fs > 0 ? z1 - fw : z0 + fw) : cz;
  const float finTop = h + 2.4f * fh;
  Solid(c, fxc - fw, fxc + fw, h, finTop, fzc - fw, fzc + fw, p.wall);
  Solid(c, fxc - fw - 0.2f, fxc + fw + 0.2f, finTop - 0.5f, finTop + 0.9f, fzc - fw - 0.2f, fzc + fw + 0.2f, p.accent,
        kSolidRender);
  Ribbons(c, fxc - fw, fxc + fw, fzc - fw, fzc + fw, h, 2, fh, p.glass, 0.5f, false);
  // neon roofline and a big sign panel above the entrance
  Solid(c, x0 - 0.2f, x1 + 0.2f, h - 0.1f, h + 0.45f, z0 - 0.2f, z1 + 0.2f, p.accent, kSolidRender);
  Solid(c, x0 + 0.5f, x1 - 0.5f, h + 0.45f, h + 0.9f, z0 + 0.5f, z1 - 0.5f, p.trim, kSolidRender);
  const uint32_t dark = Rgb(34, 40, 54);
  if (fz) {
    const float zf = fs > 0 ? z1 : z0;
    Solid(c, cx - 3.0f, cx + 3.0f, 3.4f, 5.2f, std::min(zf, zf + fs * 0.5f), std::max(zf, zf + fs * 0.5f), dark, kSolidRender);
    Solid(c, cx - 2.7f, cx + 2.7f, 3.7f, 4.9f, std::min(zf, zf + fs * 0.56f), std::max(zf, zf + fs * 0.56f), p.accent, kSolidRender);
    Solid(c, cx - 3.4f, cx + 3.4f, 3.0f, 3.2f, std::min(zf, zf + fs * 2.4f), std::max(zf, zf + fs * 2.4f), p.accent, kSolidRender);
    Solid(c, cx - 3.0f, cx + 3.0f, 0.3f, 2.8f, std::min(zf, zf + fs * 0.1f), std::max(zf, zf + fs * 0.1f), dark, kSolidRender);
  } else {
    const float xf = fs > 0 ? x1 : x0;
    Solid(c, std::min(xf, xf + fs * 0.5f), std::max(xf, xf + fs * 0.5f), 3.4f, 5.2f, cz - 3.0f, cz + 3.0f, dark, kSolidRender);
    Solid(c, std::min(xf, xf + fs * 0.56f), std::max(xf, xf + fs * 0.56f), 3.7f, 4.9f, cz - 2.7f, cz + 2.7f, p.accent, kSolidRender);
    Solid(c, std::min(xf, xf + fs * 2.4f), std::max(xf, xf + fs * 2.4f), 3.0f, 3.2f, cz - 3.4f, cz + 3.4f, p.accent, kSolidRender);
    Solid(c, std::min(xf, xf + fs * 0.1f), std::max(xf, xf + fs * 0.1f), 0.3f, 2.8f, cz - 3.0f, cz + 3.0f, dark, kSolidRender);
  }
  RoofGear(c, rng, x0, x1, z0, z1, h + 0.9f, p.trim);
}

// ------------------------------------------------------------------ industrial
void Warehouse(CityLayout& c, Rng& rng, float cx, float cz, float w, float d, int pal) {
  const uint32_t walls[] = {Rgb(150, 160, 170), Rgb(176, 96, 78), Rgb(118, 140, 128), Rgb(196, 180, 140)};
  const uint32_t col = walls[((pal % 4) + 4) % 4];
  const float x0 = cx - w * 0.5f, x1 = cx + w * 0.5f, z0 = cz - d * 0.5f, z1 = cz + d * 0.5f;
  const float h = rng.Range(8.0f, 11.0f);
  c.footprints.push_back({x0, x1, z0, z1, h});
  Solid(c, x0, x1, 0.0f, h, z0, z1, col);
  Solid(c, x0 - 0.4f, x1 + 0.4f, h, h + 0.5f, z0 - 0.4f, z1 + 0.4f, Rgb(78, 82, 90), kSolidRender);
  Solid(c, x0 + 3.0f, x1 - 3.0f, h + 0.5f, h + 1.6f, cz - 1.5f, cz + 1.5f, Rgb(96, 100, 108), kSolidRender);
  // corrugation ribs
  for (float x = x0 + 2.0f; x < x1 - 1.0f; x += 3.0f) {
    Solid(c, x, x + 0.18f, 0.0f, h, z0 - 0.08f, z0 + 0.02f, Dim(col, 0.86f), kSolidRender);
    Solid(c, x, x + 0.18f, 0.0f, h, z1 - 0.02f, z1 + 0.08f, Dim(col, 0.86f), kSolidRender);
  }
  Solid(c, x0 + 1.0f, x1 - 1.0f, h - 2.2f, h - 1.2f, z0 - 0.1f, z0 + 0.02f, Rgb(70, 96, 112), kSolidRender);
  Solid(c, x0 + 1.0f, x1 - 1.0f, h - 2.2f, h - 1.2f, z1 - 0.02f, z1 + 0.1f, Rgb(70, 96, 112), kSolidRender);
  // roller doors
  for (float dx : {-0.28f, 0.28f}) {
    const float rx = cx + w * dx;
    Solid(c, rx - 2.4f, rx + 2.4f, 0.0f, 4.6f, z1 - 0.02f, z1 + 0.14f, Rgb(54, 58, 66), kSolidRender);
    Solid(c, rx - 2.4f, rx + 2.4f, 0.0f, 4.6f, z0 - 0.14f, z0 + 0.02f, Rgb(54, 58, 66), kSolidRender);
  }
}

void ContainerStack(CityLayout& c, Rng& rng, float cx, float cz, bool alongX, int cols, int rows) {
  const uint32_t cols_[] = {Rgb(176, 90, 60), Rgb(70, 98, 132), Rgb(62, 120, 96), Rgb(206, 170, 70), Rgb(150, 56, 56), Rgb(96, 100, 112)};
  const float L = 6.0f, W = 2.5f, H = 2.6f;  // half-lengths used below: L/2 etc.
  for (int i = 0; i < cols; ++i) {
    for (int r = 0; r < rows; ++r) {
      if (r > 0 && rng.Next01() < 0.25f) continue;
      const float off = (static_cast<float>(i) - static_cast<float>(cols - 1) * 0.5f) * (W + 0.25f);
      const float px = alongX ? cx : cx + off, pz = alongX ? cz + off : cz;
      const float hx = alongX ? L * 0.5f : W * 0.5f, hz = alongX ? W * 0.5f : L * 0.5f;
      Solid(c, px - hx, px + hx, static_cast<float>(r) * H, static_cast<float>(r + 1) * H, pz - hz, pz + hz,
            cols_[rng.NextU32() % 6]);
    }
  }
}

void Crane(CityLayout& c, float cx, float cz, bool alongX) {
  const uint32_t steel = Rgb(220, 150, 40), dark = Rgb(60, 64, 72);
  const float span = 7.0f, len = 34.0f, hh = 22.0f;
  for (int a = -1; a <= 1; a += 2)
    for (int b = -1; b <= 1; b += 2) {
      const float lx = alongX ? cx + b * len * 0.2f : cx + a * span;
      const float lz = alongX ? cz + a * span : cz + b * len * 0.2f;
      Solid(c, lx - 0.5f, lx + 0.5f, 0.0f, hh, lz - 0.5f, lz + 0.5f, steel);
    }
  if (alongX) {
    Solid(c, cx - len * 0.5f, cx + len * 0.5f, hh, hh + 1.4f, cz - span - 0.7f, cz - span + 0.7f, steel, kSolidRender);
    Solid(c, cx - len * 0.5f, cx + len * 0.5f, hh, hh + 1.4f, cz + span - 0.7f, cz + span + 0.7f, steel, kSolidRender);
    Solid(c, cx - 3.0f, cx + 3.0f, hh + 1.4f, hh + 4.2f, cz - span, cz + span, dark, kSolidRender);
  } else {
    Solid(c, cx - span - 0.7f, cx - span + 0.7f, hh, hh + 1.4f, cz - len * 0.5f, cz + len * 0.5f, steel, kSolidRender);
    Solid(c, cx + span - 0.7f, cx + span + 0.7f, hh, hh + 1.4f, cz - len * 0.5f, cz + len * 0.5f, steel, kSolidRender);
    Solid(c, cx - span, cx + span, hh + 1.4f, hh + 4.2f, cz - 3.0f, cz + 3.0f, dark, kSolidRender);
  }
}

// ------------------------------------------------------------------ suburban house (not enterable)
void SuburbHouse(CityLayout& c, Rng& rng, float cx, float cz, int facing, int styleIdx) {
  static const uint32_t walls[] = {Rgb(236, 224, 196), Rgb(190, 214, 220), Rgb(240, 200, 170), Rgb(206, 224, 190),
                                   Rgb(230, 190, 190), Rgb(200, 196, 230), Rgb(244, 238, 214)};
  static const uint32_t roofs[] = {Rgb(142, 60, 48), Rgb(72, 80, 96), Rgb(96, 70, 58), Rgb(62, 104, 88), Rgb(120, 90, 60)};
  const uint32_t wall = walls[((styleIdx % 7) + 7) % 7], roof = roofs[((styleIdx / 3) % 5 + 5) % 5];
  const bool fz = std::abs(facing) == 1;
  const float fs = facing > 0 ? 1.0f : -1.0f;
  const float hw = (fz ? 6.0f : 5.0f) + rng.Range(-0.5f, 1.0f), hd = (fz ? 5.0f : 6.0f) + rng.Range(-0.5f, 1.0f);
  const float x0 = cx - hw, x1 = cx + hw, z0 = cz - hd, z1 = cz + hd;
  const float wallH = 3.6f;
  c.footprints.push_back({x0, x1, z0, z1, wallH + 2.0f});
  Solid(c, x0, x1, 0.0f, wallH, z0, z1, wall);
  // stepped gable roof, ridge across the facing direction
  const int steps = 5;
  for (int i = 0; i < steps; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(steps);
    const float y0 = wallH + 0.42f * static_cast<float>(i), y1 = y0 + 0.44f;
    const float inset = (fz ? hd : hw) * t * 0.9f;
    if (fz) Solid(c, x0 - 0.5f, x1 + 0.5f, y0, y1, z0 - 0.5f + inset, z1 + 0.5f - inset, roof, i == 0 ? kSolidBoth : kSolidRender);
    else Solid(c, x0 - 0.5f + inset, x1 + 0.5f - inset, y0, y1, z0 - 0.5f, z1 + 0.5f, roof, i == 0 ? kSolidBoth : kSolidRender);
  }
  // front door, two windows, porch and a garage door
  const uint32_t doorCol = Rgb(110, 62, 48), glass = Rgb(80, 120, 150), trim = Rgb(250, 246, 238);
  auto face = [&](float along, float halfW, float y0, float y1, float depth, uint32_t col) {
    if (fz) {
      const float zf = fs > 0 ? z1 : z0;
      Solid(c, cx + along - halfW, cx + along + halfW, y0, y1, std::min(zf - 0.02f, zf + fs * depth), std::max(zf + 0.02f, zf + fs * depth), col, kSolidRender);
    } else {
      const float xf = fs > 0 ? x1 : x0;
      Solid(c, std::min(xf - 0.02f, xf + fs * depth), std::max(xf + 0.02f, xf + fs * depth), y0, y1, cz + along - halfW, cz + along + halfW, col, kSolidRender);
    }
  };
  face(-1.5f, 0.55f, 0.0f, 2.2f, 0.1f, doorCol);
  face(-1.5f, 1.1f, 2.2f, 2.5f, 1.1f, trim);
  face(2.4f, 0.9f, 1.0f, 2.4f, 0.08f, glass);
  face(-4.0f, 0.8f, 1.0f, 2.4f, 0.08f, glass);
  face(2.2f, 1.7f, 0.0f, 2.3f, 0.12f, Rgb(214, 208, 196));
  // back and side windows
  for (float t : {-0.5f, 0.5f}) {
    if (fz) {
      Solid(c, cx + hw * t - 0.9f, cx + hw * t + 0.9f, 1.0f, 2.4f, (fs > 0 ? z0 : z1) - 0.06f, (fs > 0 ? z0 : z1) + 0.06f, glass, kSolidRender);
    } else {
      Solid(c, (fs > 0 ? x0 : x1) - 0.06f, (fs > 0 ? x0 : x1) + 0.06f, 1.0f, 2.4f, cz + hd * t - 0.9f, cz + hd * t + 0.9f, glass, kSolidRender);
    }
  }
  // low hedge along the front and a small tree
  const float hx = fz ? cx : cx + fs * (hw + 3.0f), hz = fz ? cz + fs * (hd + 3.0f) : cz;
  if (fz) Solid(c, cx - hw, cx + hw, 0.0f, 0.7f, hz - 0.3f, hz + 0.3f, Rgb(70, 112, 58));
  else Solid(c, hx - 0.3f, hx + 0.3f, 0.0f, 0.7f, cz - hd, cz + hd, Rgb(70, 112, 58));
}

// ------------------------------------------------------------------ plants
void Palm(CityLayout& c, Rng& rng, float x, float z) {
  TreeSpec t;
  t.base = {x, 0.0f, z};
  t.kind = 2;
  t.height = rng.Range(8.5f, 13.0f);
  t.radius = rng.Range(2.4f, 3.2f);
  t.rgba = Rgb(54 + rng.IntRange(0, 24), 142 + rng.IntRange(0, 30), 70 + rng.IntRange(0, 20));
  c.trees.push_back(t);
}

void StreetTree(CityLayout& c, Rng& rng, float x, float z) {
  TreeSpec t;
  t.base = {x, 0.0f, z};
  t.kind = 1;
  t.height = rng.Range(5.5f, 8.0f);
  t.radius = rng.Range(2.0f, 2.8f);
  static const uint32_t greens[] = {Rgb(74, 138, 70), Rgb(92, 150, 64), Rgb(60, 120, 80), Rgb(120, 160, 60)};
  t.rgba = greens[rng.NextU32() % 4];
  c.trees.push_back(t);
}

// ------------------------------------------------------------------ beach furniture
void Umbrella(CityLayout& c, float x, float z, uint32_t rgba) {
  Solid(c, x - 0.04f, x + 0.04f, 0.0f, 2.3f, z - 0.04f, z + 0.04f, Rgb(236, 236, 232), kSolidRender);
  Solid(c, x - 1.15f, x + 1.15f, 2.2f, 2.38f, z - 1.15f, z + 1.15f, rgba, kSolidRender);
  Solid(c, x - 0.7f, x + 0.7f, 2.38f, 2.55f, z - 0.7f, z + 0.7f, Rgb(250, 250, 246), kSolidRender);
  Solid(c, x - 0.5f, x + 0.5f, 0.0f, 0.06f, z + 1.2f, z + 2.6f, Dim(rgba, 0.9f), kSolidRender);
}

void LifeguardTower(CityLayout& c, float x, float z) {
  const uint32_t white = Rgb(246, 244, 238), red = Rgb(224, 70, 60), wood = Rgb(150, 110, 76);
  for (float dx : {-1.2f, 1.2f})
    for (float dz : {-1.2f, 1.2f}) Solid(c, x + dx - 0.12f, x + dx + 0.12f, 0.0f, 2.2f, z + dz - 0.12f, z + dz + 0.12f, wood);
  Solid(c, x - 1.6f, x + 1.6f, 2.2f, 2.4f, z - 1.6f, z + 1.6f, wood);
  Solid(c, x - 1.3f, x + 1.3f, 2.4f, 4.3f, z - 1.3f, z + 1.3f, white, kSolidRender);
  Solid(c, x - 1.35f, x + 1.35f, 2.9f, 3.9f, z + 1.25f, z + 1.4f, Rgb(70, 120, 150), kSolidRender);
  Solid(c, x - 1.8f, x + 1.8f, 4.3f, 4.5f, z - 1.8f, z + 1.8f, red, kSolidRender);
  Solid(c, x - 0.1f, x + 0.1f, 4.5f, 6.0f, z - 0.1f, z + 0.1f, Rgb(200, 200, 204), kSolidRender);
  Solid(c, x + 0.1f, x + 1.2f, 5.2f, 5.9f, z - 0.05f, z + 0.05f, red, kSolidRender);
  // ladder
  Solid(c, x - 0.5f, x + 0.5f, 0.0f, 2.2f, z + 1.8f, z + 1.9f, wood, kSolidRender);
}

void VolleyballCourt(CityLayout& c, float x, float z) {
  const uint32_t post = Rgb(226, 226, 224);
  Solid(c, x - 4.6f, x - 4.5f, 0.0f, 2.4f, z - 0.05f, z + 0.05f, post);
  Solid(c, x + 4.5f, x + 4.6f, 0.0f, 2.4f, z - 0.05f, z + 0.05f, post);
  Solid(c, x - 4.5f, x + 4.5f, 1.4f, 2.4f, z - 0.02f, z + 0.02f, Rgb(244, 244, 240), kSolidRender);
  Patch(c, x - 9.0f, x + 9.0f, z - 4.5f, z + 4.5f, Rgb(232, 214, 168), 0.02f);
}

void Kiosk(CityLayout& c, float x, float z, uint32_t rgba, int facing) {
  const bool fz = std::abs(facing) == 1;
  const float fs = facing > 0 ? 1.0f : -1.0f;
  Solid(c, x - 1.6f, x + 1.6f, 0.0f, 2.5f, z - 1.6f, z + 1.6f, rgba);
  Solid(c, x - 2.0f, x + 2.0f, 2.5f, 2.8f, z - 2.0f, z + 2.0f, Rgb(250, 248, 242), kSolidRender);
  Solid(c, x - 2.0f, x + 2.0f, 2.8f, 3.0f, z - 2.0f, z + 2.0f, Dim(rgba, 0.8f), kSolidRender);
  const float f = 1.6f * fs;
  if (fz) Solid(c, x - 1.1f, x + 1.1f, 1.0f, 2.1f, z + f - 0.03f, z + f + 0.12f * fs, Rgb(60, 110, 140), kSolidRender);
  else Solid(c, x + f - 0.03f, x + f + 0.12f * fs, 1.0f, 2.1f, z - 1.1f, z + 1.1f, Rgb(60, 110, 140), kSolidRender);
}

void Gazebo(CityLayout& c, float x, float z) {
  Solid(c, x - 3.0f, x + 3.0f, 0.0f, 0.25f, z - 3.0f, z + 3.0f, Rgb(176, 168, 150));
  for (int sx = -1; sx <= 1; sx += 2)
    for (int sz = -1; sz <= 1; sz += 2)
      Solid(c, x + sx * 2.7f - 0.14f, x + sx * 2.7f + 0.14f, 0.25f, 3.1f, z + sz * 2.7f - 0.14f, z + sz * 2.7f + 0.14f, Rgb(236, 228, 210));
  Solid(c, x - 4.0f, x + 4.0f, 3.1f, 3.3f, z - 4.0f, z + 4.0f, Rgb(78, 104, 88), kSolidRender);
  Solid(c, x - 2.5f, x + 2.5f, 3.3f, 3.8f, z - 2.5f, z + 2.5f, Rgb(70, 94, 80), kSolidRender);
  Solid(c, x - 1.1f, x + 1.1f, 3.8f, 4.3f, z - 1.1f, z + 1.1f, Rgb(62, 84, 72), kSolidRender);
}

void Fountain(CityLayout& c, float x, float z) {
  const uint32_t stone = Rgb(160, 156, 148);
  Solid(c, x - 3.2f, x + 3.2f, 0.0f, 0.7f, z - 3.2f, z - 2.5f, stone);
  Solid(c, x - 3.2f, x + 3.2f, 0.0f, 0.7f, z + 2.5f, z + 3.2f, stone);
  Solid(c, x - 3.2f, x - 2.5f, 0.0f, 0.7f, z - 2.5f, z + 2.5f, stone);
  Solid(c, x + 2.5f, x + 3.2f, 0.0f, 0.7f, z - 2.5f, z + 2.5f, stone);
  Solid(c, x - 2.5f, x + 2.5f, 0.0f, 0.5f, z - 2.5f, z + 2.5f, Rgb(86, 160, 190), kSolidRender);
  Solid(c, x - 0.7f, x + 0.7f, 0.0f, 1.5f, z - 0.7f, z + 0.7f, Rgb(176, 172, 164));
  Solid(c, x - 1.4f, x + 1.4f, 1.5f, 1.75f, z - 1.4f, z + 1.4f, Rgb(176, 172, 164), kSolidRender);
}

}  // namespace pf::gen
