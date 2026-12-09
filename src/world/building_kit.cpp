#include "world/building_kit.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace pf {

namespace {

constexpr uint32_t Rgb(int r, int g, int b, int a = 255) {
  return (static_cast<uint32_t>(r) << 24) | (static_cast<uint32_t>(g) << 16) | (static_cast<uint32_t>(b) << 8) |
         static_cast<uint32_t>(a);
}

constexpr uint32_t kWood = Rgb(166, 120, 74);
constexpr uint32_t kDarkWood = Rgb(98, 66, 42);
constexpr uint32_t kPlank = Rgb(150, 118, 84);
constexpr uint32_t kStone = Rgb(138, 134, 126);
constexpr uint32_t kConcrete = Rgb(150, 150, 148);
constexpr uint32_t kWhite = Rgb(244, 240, 232);
constexpr uint32_t kBlack = Rgb(32, 32, 36);
constexpr uint32_t kIron = Rgb(58, 60, 66);
constexpr uint32_t kSteel = Rgb(176, 182, 190);
constexpr uint32_t kWarm = Rgb(255, 224, 150);
constexpr uint32_t kGlass = Rgb(176, 214, 232, 105);
constexpr uint32_t kCounter = Rgb(212, 204, 190);
constexpr uint32_t kBrick = Rgb(150, 74, 56);
constexpr uint32_t kGreen = Rgb(64, 110, 62);
constexpr uint32_t kTerracotta = Rgb(176, 98, 62);

constexpr uint32_t kGoods[8] = {Rgb(206, 72, 60),  Rgb(232, 176, 60), Rgb(86, 142, 88),  Rgb(70, 116, 172),
                                Rgb(238, 232, 214), Rgb(160, 96, 140), Rgb(220, 120, 56), Rgb(112, 168, 176)};

struct Op {
  float u0, u1, v0, v1;
  int kind;  // 0 door with leaf, 1 window (glass), 2 open gap (no leaf)
};

struct Frame {
  CityLayout& city;
  int k;
  bool mirror;
  float ox, oz;
  int b;
  float fy;
  const HouseStyle& st;

  void W(float lx, float lz, float& wx, float& wz) const {
    if (mirror) lx = -lx;
    switch (k & 3) {
      case 0: wx = lx; wz = lz; break;
      case 1: wx = lz; wz = -lx; break;
      case 2: wx = -lx; wz = -lz; break;
      default: wx = -lz; wz = lx; break;
    }
    wx += ox;
    wz += oz;
  }

  // Local AABB -> world SolidBox
  void B(float x0, float x1, float y0, float y1, float z0, float z1, uint32_t c, uint8_t fl = kSolidBoth,
         bool glass = false) {
    if (y1 - y0 < 0.004f || std::abs(x1 - x0) < 0.004f || std::abs(z1 - z0) < 0.004f) return;
    float ax, az, bx, bz;
    W(x0, z0, ax, az);
    W(x1, z1, bx, bz);
    SolidBox s;
    s.c = {(ax + bx) * 0.5f, (y0 + y1) * 0.5f, (az + bz) * 0.5f};
    s.h = {std::abs(bx - ax) * 0.5f, (y1 - y0) * 0.5f, std::abs(bz - az) * 0.5f};
    s.rgba = c;
    s.flags = fl;
    s.building = b;
    (glass ? city.glass : city.solids).push_back(s);
  }

  void UB(bool alongX, float u0, float u1, float v0, float v1, float p0, float p1, uint32_t c,
          uint8_t fl = kSolidBoth, bool glass = false) {
    if (alongX) B(u0, u1, v0, v1, p0, p1, c, fl, glass);
    else B(p0, p1, v0, v1, u0, u1, c, fl, glass);
  }

  // ---- furniture helpers (centre x/z, size w(x) d(z) h(y), standing on the floor unless y0 given)
  static constexpr float kFloor = -1000.0f;
  void Fur(float cx, float cz, float w, float d, float h, uint32_t c, float y0 = kFloor, uint8_t fl = kSolidBoth) {
    const float y = (y0 == kFloor) ? fy : y0;
    B(cx - w * 0.5f, cx + w * 0.5f, y, y + h, cz - d * 0.5f, cz + d * 0.5f, c, fl);
  }
  void Fv(float cx, float cz, float w, float d, float h, uint32_t c, float y0 = kFloor) {
    Fur(cx, cz, w, d, h, c, y0, kSolidRender);
  }
  void Fc(float cx, float cz, float w, float d, float h, float y0 = kFloor) {
    Fur(cx, cz, w, d, h, 0, y0, kSolidCollide);
  }

  void Table(float cx, float cz, float w, float d, float h, uint32_t top, uint32_t leg, float y0 = kFloor) {
    const float y = (y0 == kFloor) ? fy : y0;
    Fv(cx, cz, w, d, 0.06f, top, y + h - 0.06f);
    const float lx = w * 0.5f - 0.08f, lz = d * 0.5f - 0.08f;
    for (int sx = -1; sx <= 1; sx += 2)
      for (int sz = -1; sz <= 1; sz += 2) Fv(cx + sx * lx, cz + sz * lz, 0.07f, 0.07f, h - 0.06f, leg, y);
    Fc(cx, cz, w, d, h, y);
  }

  // chair facing (dx,dz) (unit axis vector pointing at the table)
  void Chair(float cx, float cz, float dx, float dz, uint32_t c, float y0 = kFloor) {
    const float y = (y0 == kFloor) ? fy : y0;
    Fur(cx, cz, 0.42f, 0.42f, 0.45f, c, y);
    const float bx = cx - dx * 0.18f, bz = cz - dz * 0.18f;
    if (dx != 0.0f) Fv(bx, bz, 0.06f, 0.42f, 0.5f, c, y + 0.45f);
    else Fv(bx, bz, 0.42f, 0.06f, 0.5f, c, y + 0.45f);
  }

  // bed with head toward -z
  void Bed(float cx, float cz, float w, float d, uint32_t blanket, uint32_t frame = kDarkWood) {
    Fur(cx, cz, w, d, 0.42f, frame);
    Fv(cx, cz - d * 0.5f - 0.03f, w, 0.06f, 0.95f, frame);
    Fv(cx, cz + 0.02f, w - 0.1f, d - 0.14f, 0.2f, kWhite, fy + 0.42f);
    Fv(cx, cz - d * 0.5f + 0.32f, w * 0.7f, 0.4f, 0.12f, Rgb(250, 246, 238), fy + 0.62f);
    Fv(cx, cz + d * 0.18f, w - 0.06f, d * 0.58f, 0.07f, blanket, fy + 0.62f);
  }

  void Rug(float cx, float cz, float w, float d, uint32_t c) { Fv(cx, cz, w, d, 0.012f, c, fy + 0.006f); }

  void Lamp(float cx, float cz) {
    Fur(cx, cz, 0.12f, 0.12f, 1.35f, kIron);
    Fv(cx, cz, 0.38f, 0.38f, 0.3f, kWarm, fy + 1.35f);
  }

  void Plant(float cx, float cz, float y0 = kFloor) {
    const float y = (y0 == kFloor) ? fy : y0;
    Fur(cx, cz, 0.45f, 0.45f, 0.4f, kTerracotta, y);
    Fv(cx, cz, 0.7f, 0.7f, 0.85f, kGreen, y + 0.4f);
  }

  // Coloured product bands on the long faces of a shelf unit (gives shops life for cheap)
  void Goods(float cx, float cz, float w, float d, float h) {
    const bool longX = w >= d;
    const float len = longX ? w : d;
    const int n = std::max(1, static_cast<int>(len / 0.55f));
    for (int level = 0; level < 2; ++level) {
      const float y = fy + 0.35f + level * 0.55f;
      for (int i = 0; i < n; ++i) {
        const float u = -len * 0.5f + (i + 0.5f) * (len / n);
        const uint32_t c = kGoods[(i * 3 + level * 5 + static_cast<int>(std::abs(cx) + std::abs(cz))) & 7];
        for (int side = -1; side <= 1; side += 2) {
          if (longX) Fv(cx + u, cz + side * (d * 0.5f + 0.02f), len / n - 0.08f, 0.05f, 0.34f, c, y);
          else Fv(cx + side * (w * 0.5f + 0.02f), cz + u, 0.05f, len / n - 0.08f, 0.34f, c, y);
        }
      }
    }
    (void)h;
  }

  Op Win(float u0, float u1, float sill = 0.95f, float head = 2.1f) const { return {u0, u1, fy + sill, fy + head, 1}; }
  Op Dr(float u0, float u1, float h = 2.1f) const { return {u0, u1, fy, fy + h, 0}; }
  Op Opn(float u0, float u1, float h = 2.2f) const { return {u0, u1, fy, fy + h, 2}; }

  void Wall(bool alongX, float fixed, float a, float bnd, float t, float top, std::vector<Op> ops, uint32_t c,
            int skin, int inward) {
    std::sort(ops.begin(), ops.end(), [](const Op& p, const Op& q) { return p.u0 < q.u0; });
    const float p0 = fixed - t * 0.5f, p1 = fixed + t * 0.5f;
    auto seg = [&](float u0, float u1, float v0, float v1) {
      if (u1 - u0 < 0.005f || v1 - v0 < 0.005f) return;
      UB(alongX, u0, u1, v0, v1, p0, p1, c);
      if (skin & 1) UB(alongX, u0, u1, v0, v1, p1, p1 + 0.02f, st.paint, kSolidRender);
      if (skin & 2) UB(alongX, u0, u1, v0, v1, p0 - 0.02f, p0, st.paint, kSolidRender);
    };
    float cursor = a;
    for (const Op& op : ops) {
      seg(cursor, op.u0, fy, top);
      if (op.v0 > fy + 0.001f) seg(op.u0, op.u1, fy, op.v0);
      if (op.v1 < top - 0.001f) seg(op.u0, op.u1, op.v1, top);
      cursor = op.u1;

      const float ft0 = p0 - 0.03f, ft1 = p1 + 0.03f;
      if (op.kind == 1) {
        UB(alongX, op.u0, op.u1, op.v0, op.v1, fixed - 0.02f, fixed + 0.02f, kGlass, kSolidBoth, true);
        UB(alongX, op.u0 - 0.06f, op.u1 + 0.06f, op.v0 - 0.07f, op.v0, ft0, ft1, st.trim, kSolidRender);
        UB(alongX, op.u0 - 0.06f, op.u1 + 0.06f, op.v1, op.v1 + 0.07f, ft0, ft1, st.trim, kSolidRender);
        UB(alongX, op.u0 - 0.06f, op.u0, op.v0, op.v1, ft0, ft1, st.trim, kSolidRender);
        UB(alongX, op.u1, op.u1 + 0.06f, op.v0, op.v1, ft0, ft1, st.trim, kSolidRender);
        if (op.u1 - op.u0 > 0.9f) {
          const float m = (op.u0 + op.u1) * 0.5f;
          UB(alongX, m - 0.025f, m + 0.025f, op.v0, op.v1, fixed - 0.035f, fixed + 0.035f, st.trim, kSolidRender);
        }
      } else {
        UB(alongX, op.u0 - 0.07f, op.u0, fy, op.v1 + 0.07f, ft0, ft1, st.trim, kSolidRender);
        UB(alongX, op.u1, op.u1 + 0.07f, fy, op.v1 + 0.07f, ft0, ft1, st.trim, kSolidRender);
        UB(alongX, op.u0 - 0.07f, op.u1 + 0.07f, op.v1, op.v1 + 0.07f, ft0, ft1, st.trim, kSolidRender);
      }
      if (op.kind == 0) {
        float hx, hz, tx, tz, nx, nz;
        const float hu = op.u0 + 0.015f;
        float lhx = alongX ? hu : fixed, lhz = alongX ? fixed : hu;
        W(lhx, lhz, hx, hz);
        W(lhx + (alongX ? 1.0f : 0.0f), lhz + (alongX ? 0.0f : 1.0f), tx, tz);
        W(lhx + (alongX ? 0.0f : static_cast<float>(inward)), lhz + (alongX ? static_cast<float>(inward) : 0.0f), nx,
          nz);
        DoorSpec d;
        d.hinge = {hx, fy, hz};
        d.yawClosed = std::atan2(-(tz - hz), tx - hx);
        d.yawOpen = std::atan2(-(nz - hz), nx - hx);
        d.width = op.u1 - op.u0 - 0.03f;
        d.height = op.v1 - fy - 0.02f;
        d.building = b;
        d.rgba = st.door;
        city.doors.push_back(d);
      }
    }
    seg(cursor, bnd, fy, top);
  }

  void Shell(float Wd, float D, float wallH, std::vector<Op> front, std::vector<Op> back, std::vector<Op> west,
             std::vector<Op> east, uint32_t floorC, uint32_t slabC = kStone) {
    const float t = 0.3f, hw = Wd * 0.5f, hd = D * 0.5f, top = fy + wallH;
    B(-hw, hw, -0.6f, fy, -hd, hd, slabC);
    B(-hw + t, hw - t, fy, fy + 0.012f, -hd + t, hd - t, floorC, kSolidRender);
    Wall(true, hd - t * 0.5f, -hw, hw, t, top, std::move(front), st.wall, 2, -1);
    Wall(true, -hd + t * 0.5f, -hw, hw, t, top, std::move(back), st.wall, 1, +1);
    Wall(false, -hw + t * 0.5f, -hd + t, hd - t, t, top, std::move(west), st.wall, 1, +1);
    Wall(false, hw - t * 0.5f, -hd + t, hd - t, t, top, std::move(east), st.wall, 2, -1);
    for (int sx = -1; sx <= 1; sx += 2)
      for (int sz = -1; sz <= 1; sz += 2)
        B(sx > 0 ? hw - 0.12f : -hw - 0.03f, sx > 0 ? hw + 0.03f : -hw + 0.12f, fy, top,
          sz > 0 ? hd - 0.12f : -hd - 0.03f, sz > 0 ? hd + 0.03f : -hd + 0.12f, st.trim, kSolidRender);
  }

  void Porch(float u0, float u1, float hd, float depth, bool posts) {
    B(u0, u1, -0.6f, fy, hd, hd + depth, kPlank);
    if (posts) {
      Fur(u0 + 0.12f, hd + depth - 0.12f, 0.16f, 0.16f, 2.7f, st.trim, fy);
      Fur(u1 - 0.12f, hd + depth - 0.12f, 0.16f, 0.16f, 2.7f, st.trim, fy);
      B(u0, u1, fy + 2.7f, fy + 2.85f, hd, hd + depth, st.trim, kSolidRender);
    }
  }

  void Bay(float lx, float lz, float dx, float dz, int lot, bool covered) {
    float cx, cz, ax, az, bx, bz;
    W(lx, lz, cx, cz);
    W(0.0f, 0.0f, ax, az);
    W(dx, dz, bx, bz);
    ParkingBay bay;
    bay.center = {cx, 0.0f, cz};
    bay.headingRad = std::atan2(bx - ax, bz - az);
    bay.lot = lot;
    bay.covered = covered;
    city.bays.push_back(bay);
  }

  void Roof(float Wd, float D, float wallH, float ridgeH, bool chimney, float chx, float chz) {
    float ax, az, bx, bz;
    W(-Wd * 0.5f, -D * 0.5f, ax, az);
    W(Wd * 0.5f, D * 0.5f, bx, bz);
    Building& bd = city.buildings[static_cast<size_t>(b)];
    bd.minX = std::min(ax, bx);
    bd.maxX = std::max(ax, bx);
    bd.minZ = std::min(az, bz);
    bd.maxZ = std::max(az, bz);
    bd.wallTop = fy + wallH;
    bd.center = {(ax + bx) * 0.5f, fy, (az + bz) * 0.5f};
    RoofSpec& r = bd.roof;
    r.overhang = 0.45f;
    r.cx = bd.center.x;
    r.cz = bd.center.z;
    r.hx = std::abs(bx - ax) * 0.5f + r.overhang;
    r.hz = std::abs(bz - az) * 0.5f + r.overhang;
    r.eaveY = fy + wallH + 0.1f;
    r.ridgeH = ridgeH;
    r.ridgeAlongX = ((k & 1) == 0);
    r.roofRgba = st.roof;
    r.gableRgba = st.wall;
    r.ceilingRgba = st.paint;
    r.chimney = chimney;
    if (chimney) W(chx, chz, r.chimneyX, r.chimneyZ);
  }
};

// ------------------------------------------------------------------ templates

void BuildCottage(Frame& f) {
  const float Wd = 9.0f, D = 7.0f, H = 2.9f, hd = D * 0.5f;
  const auto& s = f.st;
  const float fy = f.fy;
  f.Shell(Wd, D, H,
          {f.Win(-3.6f, -2.0f), f.Dr(0.95f, 2.05f), f.Win(2.9f, 3.9f)},
          {f.Win(-3.6f, -2.4f), f.Win(0.6f, 2.2f, 1.25f)},
          {f.Win(-1.0f, 1.0f)},
          {f.Win(-1.0f, 1.0f)}, kPlank);
  f.Porch(0.35f, 2.65f, hd, 1.5f, true);
  // partition between bedroom (west) and living room
  f.Wall(false, -1.2f, -3.2f, 3.2f, 0.18f, fy + H, {f.Dr(-0.5f, 0.5f)}, s.wall, 3, -1);

  // bedroom
  f.Bed(-3.0f, -2.1f, 1.5f, 2.2f, s.fabric);
  f.Fur(-1.8f, -2.9f, 0.5f, 0.5f, 0.55f, kWood);
  f.Fv(-1.8f, -2.9f, 0.2f, 0.2f, 0.32f, kWarm, fy + 0.55f);
  f.Fur(-3.9f, 2.2f, 0.6f, 1.3f, 2.0f, kDarkWood);
  f.Rug(-2.7f, 0.5f, 1.8f, 1.4f, Rgb(176, 96, 84));
  // living room
  f.Fur(3.55f, -0.8f, 0.9f, 2.3f, 0.45f, s.fabric);
  f.Fur(4.02f, -0.8f, 0.2f, 2.3f, 0.95f, s.fabric);
  f.Fur(2.1f, -0.8f, 0.6f, 1.1f, 0.4f, kWood);
  f.Rug(2.5f, -0.8f, 2.4f, 1.9f, Rgb(196, 160, 96));
  f.Fur(1.0f, -2.5f, 0.9f, 0.9f, 0.5f, s.fabric);
  f.Fur(1.0f, -2.95f, 0.9f, 0.2f, 0.95f, s.fabric);
  f.Lamp(-0.7f, 2.9f);
  // kitchen
  f.Fur(2.4f, -2.9f, 2.0f, 0.55f, 0.9f, kWood);
  f.Fv(2.4f, -2.9f, 2.05f, 0.6f, 0.05f, kCounter, fy + 0.9f);
  f.Fv(2.9f, -2.9f, 0.55f, 0.45f, 0.02f, kBlack, fy + 0.95f);
  f.Fur(3.85f, -2.85f, 0.7f, 0.7f, 1.85f, kWhite);
  f.Table(3.3f, 2.0f, 1.3f, 0.9f, 0.76f, kWood, kDarkWood);
  f.Chair(2.5f, 2.0f, 1.0f, 0.0f, kDarkWood);
  f.Chair(4.0f, 2.0f, -1.0f, 0.0f, kDarkWood);
  f.Roof(Wd, D, H, 1.9f, true, 3.0f, -1.2f);
}

void BuildCabin(Frame& f) {
  const float Wd = 7.0f, D = 6.0f, H = 2.9f, hd = D * 0.5f;
  const auto& s = f.st;
  const float fy = f.fy;
  f.Shell(Wd, D, H,
          {f.Win(-2.6f, -1.3f), f.Dr(0.7f, 1.8f), f.Win(2.3f, 3.0f)},
          {f.Win(-1.2f, 1.2f)}, {}, {f.Win(-0.8f, 0.8f)}, kPlank);
  f.Porch(-0.2f, 2.5f, hd, 1.5f, true);
  f.Bed(-2.4f, -1.65f, 1.3f, 2.1f, s.fabric);
  f.Fur(2.7f, -2.3f, 0.7f, 0.7f, 1.0f, kIron);
  f.Fv(2.7f, -2.3f, 0.14f, 0.14f, 1.9f, kIron, fy + 1.0f);
  f.Fur(2.9f, -1.2f, 0.5f, 0.8f, 0.6f, kWood);
  f.Table(0.3f, -1.0f, 1.1f, 0.8f, 0.75f, kPlank, kDarkWood);
  f.Fur(0.3f, -0.1f, 0.35f, 0.35f, 0.45f, kWood);
  f.Fur(0.3f, -1.9f, 0.35f, 0.35f, 0.45f, kWood);
  f.Fur(-3.0f, 0.9f, 0.4f, 2.0f, 1.8f, kWood);
  f.Goods(-3.0f, 0.9f, 0.4f, 2.0f, 1.8f);
  f.Fur(-2.1f, 1.9f, 0.7f, 0.7f, 0.5f, kWood);
  f.Fv(-2.4f, 1.9f, 0.08f, 0.7f, 0.5f, kWood, fy + 0.5f);
  f.Rug(-0.2f, 0.6f, 2.6f, 1.8f, Rgb(120, 78, 58));
  f.Fv(1.5f, -2.67f, 0.15f, 0.12f, 0.3f, kWarm, fy + 1.6f);
  f.Roof(Wd, D, H, 1.7f, true, 2.7f, -2.3f);
}

void BuildFamily(Frame& f) {
  const float Wd = 11.0f, D = 8.0f, H = 2.9f, hd = D * 0.5f;
  const auto& s = f.st;
  const float fy = f.fy;
  f.Shell(Wd, D, H,
          {f.Win(-4.6f, -2.8f), f.Win(-0.4f, 1.0f), f.Dr(2.0f, 3.1f), f.Win(3.9f, 4.9f)},
          {f.Win(-4.4f, -2.6f), f.Win(-0.6f, 0.8f), f.Win(1.0f, 3.0f, 1.25f), f.Win(3.8f, 4.8f)},
          {f.Win(-2.4f, -1.0f), f.Win(1.0f, 2.4f)},
          {f.Win(-1.5f, 1.5f)}, kPlank);
  f.Porch(1.5f, 3.6f, hd, 1.6f, true);
  f.Wall(false, -1.2f, -3.7f, 3.7f, 0.18f, fy + H, {f.Dr(-2.5f, -1.5f), f.Dr(1.5f, 2.5f)}, s.wall, 3, -1);
  f.Wall(true, 0.0f, -5.2f, -1.29f, 0.18f, fy + H, {}, s.wall, 3, -1);

  // bedroom A (back left)
  f.Bed(-3.3f, -2.6f, 1.7f, 2.2f, s.fabric);
  f.Fur(-4.55f, -3.4f, 0.4f, 0.4f, 0.5f, kWood);
  f.Fur(-2.05f, -3.4f, 0.4f, 0.4f, 0.5f, kWood);
  f.Fur(-4.9f, -0.55f, 0.6f, 0.9f, 2.0f, kDarkWood);
  f.Rug(-3.2f, -1.0f, 1.8f, 1.2f, Rgb(92, 126, 148));
  // bedroom B (front left)
  f.Fur(-4.5f, 1.9f, 0.9f, 2.0f, 0.45f, kDarkWood);
  f.Fv(-4.5f, 1.9f, 0.82f, 1.9f, 0.18f, kWhite, fy + 0.45f);
  f.Fv(-4.5f, 2.2f, 0.84f, 1.2f, 0.06f, Rgb(216, 120, 70), fy + 0.63f);
  f.Table(-3.7f, 3.3f, 1.2f, 0.6f, 0.75f, kWood, kDarkWood);
  f.Chair(-3.7f, 2.75f, 0.0f, 1.0f, kDarkWood);
  f.Fur(-1.9f, 0.7f, 0.8f, 0.5f, 0.45f, Rgb(190, 92, 70));
  // living room
  f.Fur(2.1f, 0.0f, 1.0f, 2.6f, 0.45f, s.fabric);
  f.Fur(1.55f, 0.0f, 0.2f, 2.6f, 0.95f, s.fabric);
  f.Fur(3.5f, 0.0f, 0.6f, 1.2f, 0.4f, kWood);
  f.Rug(3.2f, 0.0f, 2.8f, 2.4f, Rgb(176, 138, 92));
  f.Fur(4.95f, 0.0f, 0.4f, 1.8f, 0.5f, kDarkWood);
  f.Fv(5.02f, 0.0f, 0.08f, 1.2f, 0.65f, kBlack, fy + 0.5f);
  f.Lamp(0.0f, 0.9f);
  // kitchen + dining
  f.Fur(2.3f, -3.4f, 3.6f, 0.6f, 0.9f, kWood);
  f.Fv(2.3f, -3.4f, 3.65f, 0.65f, 0.05f, kCounter, fy + 0.9f);
  f.Fur(2.4f, -2.1f, 2.2f, 0.7f, 0.92f, kWood);
  f.Fv(2.4f, -2.1f, 2.25f, 0.75f, 0.05f, kCounter, fy + 0.92f);
  f.Fur(4.8f, -3.3f, 0.7f, 0.7f, 1.9f, kWhite);
  f.Table(0.0f, 2.4f, 1.3f, 0.9f, 0.76f, kWood, kDarkWood);
  f.Chair(-0.8f, 2.4f, 1.0f, 0.0f, kDarkWood);
  f.Chair(0.8f, 2.4f, -1.0f, 0.0f, kDarkWood);
  f.Plant(4.8f, 3.2f);
  f.Roof(Wd, D, H, 2.0f, true, -3.4f, -1.0f);
}

void BuildStore(Frame& f) {
  const float Wd = 14.0f, D = 9.0f, H = 3.2f, hd = D * 0.5f;
  const float fy = f.fy;
  f.Shell(Wd, D, H,
          {f.Win(-6.0f, -2.2f, 0.6f, 2.3f), f.Dr(-0.8f, 0.8f, 2.4f), f.Win(2.2f, 6.0f, 0.6f, 2.3f)},
          {f.Win(-3.0f, -1.0f, 1.8f, 2.8f), f.Win(1.0f, 3.0f, 1.8f, 2.8f)}, {}, {}, kPlank, kConcrete);
  f.Porch(-1.8f, 1.8f, hd, 1.8f, false);
  f.Fur(0.0f, -3.95f, 12.6f, 0.45f, 2.1f, kWood);
  f.Goods(0.0f, -3.95f, 12.6f, 0.45f, 2.1f);
  f.Fur(-3.4f, -0.5f, 0.7f, 5.0f, 1.5f, kWood);
  f.Goods(-3.4f, -0.5f, 0.7f, 5.0f, 1.5f);
  f.Fur(3.4f, -0.5f, 0.7f, 5.0f, 1.5f, kWood);
  f.Goods(3.4f, -0.5f, 0.7f, 5.0f, 1.5f);
  f.Fur(-6.45f, -0.5f, 0.5f, 7.0f, 1.9f, kWood);
  f.Goods(-6.45f, -0.5f, 0.5f, 7.0f, 1.9f);
  f.Fur(6.45f, -0.5f, 0.5f, 7.0f, 1.9f, kWood);
  f.Goods(6.45f, -0.5f, 0.5f, 7.0f, 1.9f);
  f.Fur(-3.6f, 3.2f, 2.6f, 0.9f, 1.0f, kDarkWood);
  f.Fv(-3.6f, 3.2f, 2.65f, 0.95f, 0.05f, kCounter, fy + 1.0f);
  f.Fv(-3.0f, 3.2f, 0.45f, 0.4f, 0.3f, kBlack, fy + 1.05f);
  f.Fur(5.0f, 3.3f, 1.0f, 1.0f, 0.8f, kPlank);
  f.Fur(5.0f, 3.3f, 0.8f, 0.8f, 0.7f, kWood, fy + 0.8f);
  f.Fur(2.5f, 3.4f, 0.9f, 0.9f, 0.8f, kPlank);
  f.Lamp(-6.0f, 3.5f);
  f.Roof(Wd, D, H, 1.3f, false, 0.0f, 0.0f);
}

void BuildCafe(Frame& f) {
  const float Wd = 10.0f, D = 8.0f, H = 3.0f, hd = D * 0.5f;
  const auto& s = f.st;
  const float fy = f.fy;
  f.Shell(Wd, D, H,
          {f.Win(-4.2f, -1.8f, 0.7f, 2.3f), f.Dr(0.2f, 1.3f, 2.3f), f.Win(2.3f, 4.2f, 0.7f, 2.3f)},
          {f.Win(-0.8f, 0.8f, 1.3f, 2.3f)},
          {f.Win(-1.5f, 1.5f, 0.7f, 2.3f)}, {f.Win(-1.5f, 1.5f, 0.7f, 2.3f)}, kPlank);
  f.Porch(-0.4f, 2.0f, hd, 1.4f, false);
  f.Fur(-2.0f, -2.9f, 5.0f, 0.8f, 1.05f, kDarkWood);
  f.Fv(-2.0f, -2.9f, 5.05f, 0.85f, 0.05f, kCounter, fy + 1.05f);
  f.Fv(-3.3f, -2.9f, 0.6f, 0.5f, 0.4f, kSteel, fy + 1.1f);
  f.Fv(-0.7f, -2.9f, 1.3f, 0.6f, 0.45f, kGlass, fy + 1.1f);
  f.Fv(-1.7f, -2.9f, 0.4f, 0.35f, 0.25f, kBlack, fy + 1.1f);
  for (int i = 0; i < 4; ++i) f.Fur(-3.5f + i * 1.0f, -1.9f, 0.36f, 0.36f, 0.65f, s.fabric);
  f.Fv(3.2f, -3.62f, 2.4f, 0.04f, 1.1f, kBlack, fy + 1.3f);
  for (int i = 0; i < 4; ++i) f.Fv(3.2f, -3.58f, 1.9f - 0.2f * i, 0.02f, 0.05f, kWhite, fy + 2.15f - i * 0.22f);
  f.Table(-3.2f, 1.3f, 0.9f, 0.9f, 0.76f, kWood, kDarkWood);
  f.Chair(-3.2f, 0.65f, 0.0f, 1.0f, kDarkWood);
  f.Chair(-3.2f, 1.95f, 0.0f, -1.0f, kDarkWood);
  f.Table(3.0f, 1.3f, 0.9f, 0.9f, 0.76f, kWood, kDarkWood);
  f.Chair(2.35f, 1.3f, 1.0f, 0.0f, kDarkWood);
  f.Chair(3.65f, 1.3f, -1.0f, 0.0f, kDarkWood);
  f.Table(3.4f, -1.2f, 0.9f, 0.9f, 0.76f, kWood, kDarkWood);
  f.Chair(2.75f, -1.2f, 1.0f, 0.0f, kDarkWood);
  f.Table(-1.2f, 0.0f, 0.9f, 0.9f, 0.76f, kWood, kDarkWood);
  f.Chair(-1.85f, 0.0f, 1.0f, 0.0f, kDarkWood);
  f.Plant(-4.3f, 3.2f);
  f.Plant(4.3f, 3.2f);
  f.Lamp(4.3f, -3.3f);
  // patio
  for (int i = 0; i < 3; ++i) {
    const float px = -3.6f + i * 3.6f;
    const float pz = hd + 2.6f;
    f.Table(px, pz, 0.9f, 0.9f, 0.76f, kWood, kIron, 0.0f);
    f.Chair(px - 0.7f, pz, 1.0f, 0.0f, kIron, 0.0f);
    f.Chair(px + 0.7f, pz, -1.0f, 0.0f, kIron, 0.0f);
    f.Fv(px, pz, 0.08f, 0.08f, 2.3f, kIron, 0.0f);
    f.Fv(px, pz, 2.4f, 2.4f, 0.1f, i == 1 ? Rgb(236, 226, 196) : Rgb(190, 70, 60), 2.3f);
  }
  f.Roof(Wd, D, H, 1.6f, true, -3.8f, -2.0f);
}

void BuildWorkshop(Frame& f) {
  const float Wd = 12.0f, D = 9.0f, H = 3.6f;
  const float fy = f.fy;
  f.Shell(Wd, D, H,
          {f.Win(-5.4f, -3.2f, 1.1f, 2.5f), f.Opn(-2.2f, 2.2f, 3.0f), f.Win(3.2f, 5.4f, 1.1f, 2.5f)},
          {f.Win(-4.0f, -1.5f, 1.4f, 2.6f), f.Win(1.5f, 4.0f, 1.4f, 2.6f)},
          {f.Dr(0.5f, 1.6f, 2.2f)}, {f.Win(-1.0f, 1.0f, 1.4f, 2.6f)}, kConcrete, kConcrete);
  // rolled-up shutter box above the open bay
  f.Fv(0.0f, 4.2f, 4.6f, 0.4f, 0.35f, kIron, fy + 3.0f);
  f.Fur(0.0f, -3.9f, 5.0f, 0.7f, 0.95f, kDarkWood);
  f.Fv(0.0f, -3.9f, 5.05f, 0.75f, 0.05f, kIron, fy + 0.95f);
  f.Fv(-1.5f, -3.9f, 0.25f, 0.3f, 0.2f, kSteel, fy + 1.0f);
  f.Fur(4.5f, -3.8f, 0.9f, 0.55f, 1.3f, Rgb(190, 56, 48));
  f.Fur(5.3f, -2.6f, 0.6f, 0.6f, 0.9f, Rgb(70, 106, 140));
  f.Fur(5.3f, -1.7f, 0.6f, 0.6f, 0.9f, Rgb(70, 106, 140));
  f.Fur(-5.2f, -2.0f, 0.8f, 0.8f, 0.45f, kBlack);
  f.Fur(-5.2f, -2.0f, 0.8f, 0.8f, 0.45f, kBlack, fy + 0.45f);
  f.Fur(-5.2f, -0.9f, 0.8f, 0.8f, 0.45f, kBlack);
  f.Fur(-5.5f, 3.1f, 0.5f, 2.2f, 1.8f, kWood);
  f.Goods(-5.5f, 3.1f, 0.5f, 2.2f, 1.8f);
  f.Fv(0.0f, -0.5f, 2.6f, 4.8f, 0.012f, Rgb(70, 70, 74), fy + 0.006f);  // oil stain / lift marks
  f.Bay(0.0f, -0.5f, 0.0f, -1.0f, 2, true);
  f.Roof(Wd, D, H, 1.7f, false, 0.0f, 0.0f);
}

void BuildPolice(Frame& f) {
  const float Wd = 14.0f, D = 9.0f, H = 3.2f, hd = D * 0.5f;
  const float fy = f.fy;
  const uint32_t navy = Rgb(36, 54, 104), bars = Rgb(60, 64, 72);
  f.Shell(Wd, D, H,
          {f.Win(-6.0f, -2.6f, 0.9f, 2.3f), f.Dr(-0.9f, 0.9f, 2.4f), f.Win(2.6f, 6.0f, 0.9f, 2.3f)},
          {f.Win(-3.0f, -1.0f, 1.8f, 2.8f), f.Win(1.0f, 3.0f, 1.8f, 2.8f)}, {}, {}, kPlank, kConcrete);
  f.Porch(-1.8f, 1.8f, hd, 1.8f, false);
  // reception counter with a screen
  f.Fur(0.0f, 1.0f, 5.2f, 0.8f, 1.05f, kDarkWood);
  f.Fv(0.0f, 1.0f, 5.25f, 0.85f, 0.05f, kCounter, fy + 1.05f);
  f.Fv(-1.2f, 1.0f, 0.5f, 0.12f, 0.36f, kBlack, fy + 1.1f);
  f.Fv(1.3f, 1.0f, 0.5f, 0.12f, 0.36f, kBlack, fy + 1.1f);
  // waiting benches along the front wall
  f.Fur(-5.2f, 3.5f, 2.6f, 0.55f, 0.45f, navy);
  f.Fur(5.2f, 3.5f, 2.6f, 0.55f, 0.45f, navy);
  // detectives' desks
  f.Table(-4.6f, -0.8f, 1.7f, 0.85f, 0.76f, kWood, kDarkWood);
  f.Chair(-4.6f, 0.1f, 0.0f, -1.0f, kBlack);
  f.Fv(-4.6f, -0.8f, 0.5f, 0.12f, 0.36f, kBlack, fy + 0.8f);
  f.Table(-4.6f, -3.0f, 1.7f, 0.85f, 0.76f, kWood, kDarkWood);
  f.Chair(-4.6f, -2.1f, 0.0f, -1.0f, kBlack);
  // evidence shelves on the left wall
  f.Fur(-6.55f, -2.0f, 0.5f, 4.0f, 1.9f, kWood);
  f.Goods(-6.55f, -2.0f, 0.5f, 4.0f, 1.9f);
  // holding cells at the back: bars across the front, partitions between, a cot in each
  for (int c = 0; c < 3; ++c) {
    const float x0 = 1.2f + c * 1.9f;
    f.Fur(x0 + 0.85f, -3.3f, 1.4f, 0.7f, 0.42f, kWhite);
    f.Fur(x0 + 1.9f, -3.0f, 0.1f, 2.5f, 2.6f, bars);
  }
  for (float bx = 1.2f; bx < 6.9f; bx += 0.28f) f.Fur(bx, -1.7f, 0.05f, 0.05f, 2.3f, bars);
  f.Fur(4.0f, -1.7f, 5.8f, 0.06f, 0.08f, bars, fy + 2.25f);
  f.Lamp(-6.0f, 3.5f);
  f.Plant(6.0f, 2.0f);
  f.Roof(Wd, D, H, 1.3f, false, 0.0f, 0.0f);
}

}  // namespace

int AddHouse(CityLayout& city, HouseKind kind, const char* name, float cx, float cz, int quarterTurns, bool mirror,
             const HouseStyle& style) {
  const int idx = static_cast<int>(city.buildings.size());
  city.buildings.emplace_back();
  city.buildings.back().name = name;
  Frame f{city, quarterTurns, mirror, cx, cz, idx, kind == HouseKind::Workshop ? 0.05f : 0.12f, style};
  switch (kind) {
    case HouseKind::Cottage: BuildCottage(f); break;
    case HouseKind::Cabin: BuildCabin(f); break;
    case HouseKind::Family: BuildFamily(f); break;
    case HouseKind::Store: BuildStore(f); break;
    case HouseKind::Cafe: BuildCafe(f); break;
    case HouseKind::Workshop: BuildWorkshop(f); break;
    case HouseKind::Police: BuildPolice(f); break;
  }
  return idx;
}

}  // namespace pf
