#include "render/world_renderer.hpp"
#include "core/rng.hpp"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>

namespace pf {

namespace {

constexpr float kChunk = 48.0f;

Color FromRgba(uint32_t rgba) {
  return {static_cast<unsigned char>((rgba >> 24) & 0xFF), static_cast<unsigned char>((rgba >> 16) & 0xFF),
          static_cast<unsigned char>((rgba >> 8) & 0xFF), static_cast<unsigned char>(rgba & 0xFF)};
}

Color Mul(Color c, float f) {
  auto m = [f](unsigned char v) { return static_cast<unsigned char>(std::clamp(static_cast<float>(v) * f, 0.0f, 255.0f)); };
  return {m(c.r), m(c.g), m(c.b), c.a};
}

Color Lerp(Color a, Color b, float t) {
  auto l = [t](unsigned char x, unsigned char y) {
    return static_cast<unsigned char>(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * t);
  };
  return {l(a.r, b.r), l(a.g, b.g), l(a.b, b.b), l(a.a, b.a)};
}

float Hash2(int x, int z) {
  uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(z) * 668265263u;
  h = (h ^ (h >> 13)) * 1274126177u;
  h ^= h >> 16;
  return static_cast<float>(h & 0xFFFFu) / 65535.0f;
}

struct MeshBuilder {
  std::vector<float> pos, uv, nrm;
  std::vector<unsigned char> col;

  void Vert(Vector3 p, float u, float v, Vector3 n, Color c) {
    pos.insert(pos.end(), {p.x, p.y, p.z});
    uv.insert(uv.end(), {u, v});
    nrm.insert(nrm.end(), {n.x, n.y, n.z});
    col.insert(col.end(), {c.r, c.g, c.b, c.a});
  }

  void Quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 n, Color ca, Color cb, Color cc, Color cd,
            float us = 1.0f, float vs = 1.0f) {
    Vert(a, 0, 0, n, ca);
    Vert(b, us, 0, n, cb);
    Vert(c, us, vs, n, cc);
    Vert(a, 0, 0, n, ca);
    Vert(c, us, vs, n, cc);
    Vert(d, 0, vs, n, cd);
  }
  void Quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 n, Color col4, float us = 1.0f, float vs = 1.0f) {
    Quad(a, b, c, d, n, col4, col4, col4, col4, us, vs);
  }

  void TriOut(Vector3 a, Vector3 b, Vector3 c, Vector3 inside, Color ca, Color cb, Color cc) {
    Vector3 n = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a));
    if (Vector3LengthSqr(n) < 1e-10f) return;
    const Vector3 cen = Vector3Subtract(Vector3Scale(Vector3Add(Vector3Add(a, b), c), 1.0f / 3.0f), inside);
    if (Vector3DotProduct(n, cen) < 0.0f) {
      std::swap(b, c);
      std::swap(cb, cc);
      n = Vector3Negate(n);
    }
    n = Vector3Normalize(n);
    Vert(a, 0, 0, n, ca);
    Vert(b, 1, 0, n, cb);
    Vert(c, 1, 1, n, cc);
  }
  void QuadOut(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 inside, Color col4) {
    TriOut(a, b, c, inside, col4, col4, col4);
    TriOut(a, c, d, inside, col4, col4, col4);
  }

  void Box(Vector3 center, Vector3 h, Color color, bool tile = false, float tileScale = 0.1f) {
    const float x0 = center.x - h.x, x1 = center.x + h.x;
    const float y0 = center.y - h.y, y1 = center.y + h.y;
    const float z0 = center.z - h.z, z1 = center.z + h.z;
    const float uX = tile ? h.x * 2.0f * tileScale : 1.0f;
    const float uZ = tile ? h.z * 2.0f * tileScale : 1.0f;
    const float vY = tile ? h.y * 2.0f * tileScale : 1.0f;
    const Color low = Mul(color, 0.84f);
    Quad({x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, {0, 1, 0}, color, tile ? uX : 1.0f, tile ? uZ : 1.0f);
    if (h.y * 2.0f < 0.03f) return;  // flat decals: top face only
    Quad({x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, {0, 0, 1}, low, low, color, color, uX, vY);
    Quad({x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, {0, 0, -1}, low, low, color, color, uX, vY);
    Quad({x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {1, 0, 0}, low, low, color, color, uZ, vY);
    Quad({x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, {-1, 0, 0}, low, low, color, color, uZ, vY);
    if (y0 > 0.25f) {
      Quad({x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, {0, -1, 0}, Mul(color, 0.7f));
    }
  }

  void Cone(Vector3 base, float r, float h, int segs, Color cBase, Color cTip, bool closeBottom) {
    const Vector3 apex{base.x, base.y + h, base.z};
    const Vector3 inside{base.x, base.y + h * 0.3f, base.z};
    for (int i = 0; i < segs; ++i) {
      const float a0 = 6.2831853f * static_cast<float>(i) / static_cast<float>(segs);
      const float a1 = 6.2831853f * static_cast<float>(i + 1) / static_cast<float>(segs);
      const Vector3 p0{base.x + std::cos(a0) * r, base.y, base.z + std::sin(a0) * r};
      const Vector3 p1{base.x + std::cos(a1) * r, base.y, base.z + std::sin(a1) * r};
      TriOut(p0, p1, apex, inside, cBase, cBase, cTip);
      if (closeBottom) TriOut(p0, p1, base, {base.x, base.y + 1.0f, base.z}, Mul(cBase, 0.6f), Mul(cBase, 0.6f), Mul(cBase, 0.6f));
    }
  }

  // squashed, faceted sphere-ish crown
  void Blob(Vector3 c, float r, float ry, int segs, Color color) {
    const float ys[4] = {ry, ry * 0.38f, -ry * 0.30f, -ry * 0.85f};
    const float rs[4] = {0.0f, r * 0.86f, r, r * 0.55f};
    const float shade[4] = {1.12f, 1.0f, 0.88f, 0.72f};
    for (int ring = 0; ring < 3; ++ring) {
      for (int i = 0; i < segs; ++i) {
        const float a0 = 6.2831853f * static_cast<float>(i) / static_cast<float>(segs);
        const float a1 = 6.2831853f * static_cast<float>(i + 1) / static_cast<float>(segs);
        const Vector3 p0{c.x + std::cos(a0) * rs[ring], c.y + ys[ring], c.z + std::sin(a0) * rs[ring]};
        const Vector3 p1{c.x + std::cos(a1) * rs[ring], c.y + ys[ring], c.z + std::sin(a1) * rs[ring]};
        const Vector3 q0{c.x + std::cos(a0) * rs[ring + 1], c.y + ys[ring + 1], c.z + std::sin(a0) * rs[ring + 1]};
        const Vector3 q1{c.x + std::cos(a1) * rs[ring + 1], c.y + ys[ring + 1], c.z + std::sin(a1) * rs[ring + 1]};
        const Color ct = Mul(color, shade[ring]), cb = Mul(color, shade[ring + 1]);
        if (ring == 0) {
          TriOut(p0, q0, q1, c, ct, cb, cb);
        } else {
          TriOut(p0, p1, q1, c, ct, ct, cb);
          TriOut(p0, q1, q0, c, ct, cb, cb);
        }
      }
    }
  }

  Mesh Build() const {
    Mesh m{};
    const int vcount = static_cast<int>(pos.size() / 3);
    m.vertexCount = vcount;
    m.triangleCount = vcount / 3;
    if (vcount == 0) return m;
    m.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned>(pos.size() * sizeof(float))));
    m.texcoords = static_cast<float*>(MemAlloc(static_cast<unsigned>(uv.size() * sizeof(float))));
    m.normals = static_cast<float*>(MemAlloc(static_cast<unsigned>(nrm.size() * sizeof(float))));
    m.colors = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned>(col.size())));
    std::copy(pos.begin(), pos.end(), m.vertices);
    std::copy(uv.begin(), uv.end(), m.texcoords);
    std::copy(nrm.begin(), nrm.end(), m.normals);
    std::copy(col.begin(), col.end(), m.colors);
    UploadMesh(&m, false);
    return m;
  }
  bool Empty() const { return pos.empty(); }
};

using Iv = std::pair<float, float>;

std::vector<Iv> Subtract(float a0, float a1, std::vector<Iv> cuts) {
  std::sort(cuts.begin(), cuts.end());
  std::vector<Iv> out;
  float cursor = a0;
  for (const auto& c : cuts) {
    if (c.second <= cursor) continue;
    if (c.first >= a1) break;
    if (c.first > cursor) out.push_back({cursor, c.first});
    cursor = std::max(cursor, c.second);
    if (cursor >= a1) break;
  }
  if (cursor < a1) out.push_back({cursor, a1});
  return out;
}

// Pieces of a long thin strip that are not covered by any other road.
std::vector<Iv> FreeSpans(const CityLayout& city, size_t self, bool alongX, float a0, float a1, float p0, float p1) {
  std::vector<Iv> cuts;
  for (size_t i = 0; i < city.roads.size(); ++i) {
    if (i == self) continue;
    const auto& r = city.roads[i];
    if (alongX) {
      if (r.z0 < p1 - 0.01f && r.z1 > p0 + 0.01f) cuts.push_back({r.x0, r.x1});
    } else {
      if (r.x0 < p1 - 0.01f && r.x1 > p0 + 0.01f) cuts.push_back({r.z0, r.z1});
    }
  }
  return Subtract(a0, a1, std::move(cuts));
}

bool InsideAnyRoad(const CityLayout& city, size_t self, float x, float z, float margin) {
  for (size_t i = 0; i < city.roads.size(); ++i) {
    if (i == self) continue;
    const auto& r = city.roads[i];
    if (x > r.x0 - margin && x < r.x1 + margin && z > r.z0 - margin && z < r.z1 + margin) return true;
  }
  return false;
}

void AddTree(MeshBuilder& mb, const TreeSpec& t) {
  const Color trunk{104, 76, 52, 255};
  const Color c = FromRgba(t.rgba);
  if (t.kind == 2) {  // palm: leaning trunk in four segments and a crown of drooping fronds
    const Color bark{150, 118, 84, 255};
    const float lean = 0.12f * t.height * ((static_cast<int>(t.base.x * 7.0f + t.base.z * 3.0f) & 1) ? 1.0f : -1.0f);
    const int segs = 4;
    float cx = t.base.x, cz = t.base.z;
    for (int i = 0; i < segs; ++i) {
      const float y0 = t.height * static_cast<float>(i) / segs, y1 = t.height * static_cast<float>(i + 1) / segs;
      const float hw = 0.3f - 0.04f * static_cast<float>(i);
      mb.Box({cx, t.base.y + 0.5f * (y0 + y1), cz}, {hw, 0.5f * (y1 - y0), hw}, Mul(bark, 0.9f + 0.05f * static_cast<float>(i % 2)));
      cx += lean / segs;
      cz += lean * 0.4f / segs;
    }
    const float crownY = t.base.y + t.height;
    const int fronds = 8;
    for (int f = 0; f < fronds; ++f) {
      const float a = 6.2831853f * static_cast<float>(f) / fronds + 0.4f * static_cast<float>(f % 2);
      const float dx = std::cos(a), dz = std::sin(a);
      const float px = -dz, pz = dx;
      const float len = t.radius * (1.0f + 0.25f * static_cast<float>(f % 2));
      const Vector3 C{cx, crownY, cz};
      const Vector3 p1{cx + dx * len * 0.5f + px * 0.75f, crownY + 0.55f, cz + dz * len * 0.5f + pz * 0.75f};
      const Vector3 p2{cx + dx * len * 0.5f - px * 0.75f, crownY + 0.55f, cz + dz * len * 0.5f - pz * 0.75f};
      const Vector3 tip{cx + dx * len, crownY - 1.5f, cz + dz * len};
      const Color leaf = Mul(c, 0.85f + 0.15f * static_cast<float>(f % 3));
      const Vector3 up{0, 1, 0}, dn{0, -1, 0};
      mb.Vert(C, 0, 0, up, leaf); mb.Vert(tip, 1, 0, up, leaf); mb.Vert(p1, 1, 1, up, leaf);
      mb.Vert(C, 0, 0, up, leaf); mb.Vert(p2, 1, 1, up, leaf); mb.Vert(tip, 1, 0, up, leaf);
      mb.Vert(C, 0, 0, dn, leaf); mb.Vert(p1, 1, 1, dn, leaf); mb.Vert(tip, 1, 0, dn, leaf);
      mb.Vert(C, 0, 0, dn, leaf); mb.Vert(tip, 1, 0, dn, leaf); mb.Vert(p2, 1, 1, dn, leaf);
    }
    mb.Blob({cx, crownY + 0.2f, cz}, 0.5f, 0.4f, 6, Mul(c, 0.7f));
  } else if (t.kind == 0) {
    mb.Box({t.base.x, t.base.y + t.height * 0.1f, t.base.z}, {0.26f, t.height * 0.1f, 0.26f}, trunk);
    for (int i = 0; i < 3; ++i) {
      const float f = static_cast<float>(i);
      mb.Cone({t.base.x, t.base.y + t.height * (0.16f + 0.25f * f), t.base.z}, t.radius * (1.0f - 0.26f * f),
              t.height * 0.44f, 7, Mul(c, 0.82f + 0.08f * f), Mul(c, 1.14f), i == 0);
    }
  } else {
    // broadleaf street tree: a clear trunk up to 3 m so pedestrians pass underneath, then a rounded crown
    const float crownR = std::min(t.radius, 2.4f);
    const float crownY = std::max(t.base.y + t.height * 0.68f, t.base.y + 3.0f + crownR * 0.8f);
    const float th = crownY - t.base.y;
    mb.Box({t.base.x, t.base.y + th * 0.5f, t.base.z}, {0.28f, th * 0.5f, 0.28f}, trunk);
    mb.Blob({t.base.x, crownY, t.base.z}, crownR, crownR * 0.85f, 8, c);
    mb.Blob({t.base.x + crownR * 0.35f, crownY + crownR * 0.6f, t.base.z - crownR * 0.2f}, crownR * 0.6f,
            crownR * 0.55f, 7, Mul(c, 1.06f));
  }
}

void AddRoof(MeshBuilder& mb, const Building& b) {
  const RoofSpec& r = b.roof;
  const bool ax = r.ridgeAlongX;
  const float hu = ax ? r.hx : r.hz;  // half length along the ridge (with overhang)
  const float hv = ax ? r.hz : r.hx;  // half span across the ridge (with overhang)
  const float huw = hu - r.overhang, hvw = hv - r.overhang;
  const float ye = r.eaveY, yr = r.eaveY + r.ridgeH;
  auto P = [&](float u, float y, float v) -> Vector3 {
    return ax ? Vector3{r.cx + u, y, r.cz + v} : Vector3{r.cx + v, y, r.cz + u};
  };
  const Vector3 inside = P(0.0f, ye - 1.0f, 0.0f);
  const Color roof = FromRgba(r.roofRgba);
  for (int side = -1; side <= 1; side += 2) {
    const int bands = 6;
    for (int i = 0; i < bands; ++i) {
      const float t0 = static_cast<float>(i) / bands, t1 = static_cast<float>(i + 1) / bands;
      const float v0 = side * hv * (1.0f - t0), v1 = side * hv * (1.0f - t1);
      const float y0 = ye + (yr - ye) * t0, y1 = ye + (yr - ye) * t1;
      mb.QuadOut(P(-hu, y0, v0), P(hu, y0, v0), P(hu, y1, v1), P(-hu, y1, v1), inside,
                 Mul(roof, 0.94f + 0.08f * static_cast<float>(i % 2)));
    }
  }
  const float yb = ye + r.ridgeH * (r.overhang / hv);
  const Color gable = FromRgba(r.gableRgba);
  for (int end = -1; end <= 1; end += 2) {
    const float u = end * huw;
    mb.QuadOut(P(u, ye, -hvw), P(u, ye, hvw), P(u, yb, hvw), P(u, yb, -hvw), inside, gable);
    mb.TriOut(P(u, yb, -hvw), P(u, yb, hvw), P(u, yr, 0.0f), inside, gable, gable, gable);
  }
  // ceiling slab (hidden together with the roof when you step inside)
  mb.Box({r.cx, b.wallTop + 0.05f, r.cz}, {r.hx - r.overhang, 0.05f, r.hz - r.overhang}, FromRgba(r.ceilingRgba));
  if (r.chimney) {
    mb.Box({r.chimneyX, (ye - 0.6f + yr + 0.9f) * 0.5f, r.chimneyZ}, {0.3f, (yr + 0.9f - (ye - 0.6f)) * 0.5f, 0.3f},
           Color{150, 78, 60, 255});
    mb.Box({r.chimneyX, yr + 0.95f, r.chimneyZ}, {0.38f, 0.06f, 0.38f}, Color{110, 106, 100, 255});
  }
}

constexpr const char* kLitVs = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;

out vec2 fragTexCoord;
out vec4 fragColor;
out vec3 fragNormal;
out vec3 fragWorldPos;

void main() {
    vec4 worldPos = matModel * vec4(vertexPosition, 1.0);
    fragWorldPos = worldPos.xyz;
    fragTexCoord = vertexTexCoord;
    fragColor = vertexColor;
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

constexpr const char* kLitFs = R"(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 fragNormal;
in vec3 fragWorldPos;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 sunDir;
uniform vec3 sunCol;
uniform vec3 ambCol;
uniform vec3 fogCol;
uniform vec3 viewPos;
uniform float fogScale;

out vec4 finalColor;

void main() {
    vec4 tex = texture(texture0, fragTexCoord);
    vec4 base = tex * fragColor * colDiffuse;
    if (base.a < 0.04) discard;
    vec3 n = normalize(fragNormal);
    vec3 l = normalize(sunDir);
    float ndl = max(dot(n, l), 0.0);
    float wrap = max(dot(n, l) * 0.45 + 0.55, 0.40);
    float sky = 0.5 + 0.5 * n.y;
    vec3 lit = base.rgb * (ambCol * (0.75 + 0.25 * sky) + sunCol * (ndl * 0.60 + wrap * 0.26));
    float dist = length(fragWorldPos - viewPos);
    float fog = clamp((dist - 220.0 * fogScale) / (460.0 * fogScale), 0.0, 0.94);
    finalColor = vec4(mix(lit, fogCol, fog), base.a);
}
)";

}  // namespace

WorldRenderer::~WorldRenderer() { Shutdown(); }

void WorldRenderer::Tint(Model& m) const {
  for (int i = 0; i < m.materialCount; ++i) {
    m.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture = whiteTex_;
    if (litShaderLoaded_) m.materials[i].shader = litShader_;
  }
}

void WorldRenderer::LoadDecorModels() {
  static const char* const kFiles[9] = {"street_lamp", "park_bench", "phone_booth", "trash_can", "traffic_cone", "traffic_light", "tire", "diner_sign", "motel_sign"};
  for (int i = 0; i < 9; ++i) {
    std::string rel = std::string("assets/props/") + kFiles[i] + ".glb";
    if (!FileExists(rel.c_str())) rel = "../" + rel;
    if (!FileExists(rel.c_str())) rel = "../" + rel;
    if (!FileExists(rel.c_str())) continue;
    decorModels_[i] = LoadModel(rel.c_str());
    if (decorModels_[i].meshCount <= 0) continue;
    if (litShaderLoaded_)
      for (int mi = 0; mi < decorModels_[i].materialCount; ++mi) decorModels_[i].materials[mi].shader = litShader_;
    decorLoaded_[i] = true;
  }
}

void WorldRenderer::DrawDecor(const DemoWorld& world, const Vec3& camPos) const {
  (void)world;
  Model* models = const_cast<Model*>(decorModels_);
  for (const auto& d : city_->decor) {
    const int k = static_cast<int>(d.kind);
    if (!decorLoaded_[k] || DistXZ(d.pos, camPos) > 170.0f) continue;
    DrawModelEx(models[k], {d.pos.x, d.pos.y, d.pos.z}, {0, 1, 0}, d.yaw * RAD2DEG, {d.scale, d.scale, d.scale}, WHITE);
  }
}

void WorldRenderer::Init(const CityLayout& city) {
  if (initialized_) return;
  city_ = &city;

  Image wImg = GenImageColor(2, 2, WHITE);
  whiteTex_ = LoadTextureFromImage(wImg);
  UnloadImage(wImg);

  Image rImg = GenImageColor(64, 64, {236, 238, 242, 255});
  for (int i = 0; i < 64 * 64; ++i) {
    const int x = i % 64, y = i / 64;
    const unsigned char g = static_cast<unsigned char>(232 + ((x * 13 + y * 29) % 9));
    ImageDrawPixel(&rImg, x, y, {g, g, static_cast<unsigned char>(g + 2), 255});
  }
  roadTex_ = LoadTextureFromImage(rImg);
  SetTextureWrap(roadTex_, TEXTURE_WRAP_REPEAT);
  SetTextureFilter(roadTex_, TEXTURE_FILTER_BILINEAR);
  UnloadImage(rImg);

  litShader_ = LoadShaderFromMemory(kLitVs, kLitFs);
  if (litShader_.id > 0) {
    litShaderLoaded_ = true;
    sunDirLoc_ = GetShaderLocation(litShader_, "sunDir");
    sunColLoc_ = GetShaderLocation(litShader_, "sunCol");
    ambColLoc_ = GetShaderLocation(litShader_, "ambCol");
    fogColLoc_ = GetShaderLocation(litShader_, "fogCol");
    viewPosLoc_ = GetShaderLocation(litShader_, "viewPos");
    fogScaleLoc_ = GetShaderLocation(litShader_, "fogScale");
  }

  cubeModel_ = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
  sphereModel_ = LoadModelFromMesh(GenMeshSphere(0.5f, 10, 8));
  waterModel_ = LoadModelFromMesh(GenMeshPlane(1.0f, 1.0f, 1, 1));
  Tint(cubeModel_);
  Tint(sphereModel_);
  Tint(waterModel_);

  doorOpen_.assign(city.doors.size(), 0.0f);
  LoadDecorModels();
  Bake(city);
  initialized_ = true;
}

void WorldRenderer::Bake(const CityLayout& city) {
  std::map<std::pair<int, int>, MeshBuilder> chunks;
  auto chunkOf = [&](float x, float z) -> MeshBuilder& {
    return chunks[{static_cast<int>(std::floor(x / kChunk)), static_cast<int>(std::floor(z / kChunk))}];
  };

  // ---- ground: 12 m grass tiles inland; near the coast 4 m cells follow the real shoreline (sand, wet sand, foam, seabed slope)
  const Color grass{108, 138, 70, 255}, dry{150, 146, 78, 255}, sand{238, 220, 172, 255};
  constexpr float kTile = 12.0f;
  auto depth = [](float x, float z) { return CityLayout::LandDepth(x, z); };
  auto sandWidth = [](float z) { return 10.0f + 35.0f * std::clamp((z - 200.0f) / 60.0f, 0.0f, 1.0f); };
  auto groundColour = [&](float x, float z, float d) {
    const int ix = static_cast<int>(std::floor(x / kTile)), iz = static_cast<int>(std::floor(z / kTile));
    if (d >= 0.0f) {
      if (d < sandWidth(z)) return Mul(sand, 0.96f + 0.06f * Hash2(ix + 5, iz + 9));
      Color c = Lerp(grass, dry, Hash2(ix + 91, iz - 37) * 0.4f);
      return Mul(c, 0.93f + 0.14f * Hash2(ix, iz));
    }
    const float t = std::min(1.0f, -d / CityLayout::kBeachRamp);
    if (t > 0.15f && t < 0.25f) return Color{244, 250, 250, 255};  // foam where the slope meets the water
    return Lerp(Color{226, 208, 160, 255}, Color{104, 138, 142, 255}, std::min(1.0f, t * 3.0f));
  };
  // tiles cover the whole 5 km world: x in [-2412,2412], z in [-2280,768]
  for (int tx = -201; tx < 201; ++tx) {
    for (int tz = -190; tz < 64; ++tz) {
      const float x = static_cast<float>(tx) * kTile, z = static_cast<float>(tz) * kTile, x1 = x + kTile, z1 = z + kTile;
      const float dd[5] = {depth(x, z), depth(x1, z), depth(x, z1), depth(x1, z1), depth(x + 0.5f * kTile, z + 0.5f * kTile)};
      const float dmin = *std::min_element(dd, dd + 5), dmax = *std::max_element(dd, dd + 5);
      if (dmax < -CityLayout::kBeachRamp - 1.0f) continue;  // open sea: the seabed quad covers it
      if (dmin >= sandWidth(z1) + 2.0f) {
        chunkOf(x + 0.5f * kTile, z + 0.5f * kTile).Quad({x, 0.0f, z1}, {x1, 0.0f, z1}, {x1, 0.0f, z}, {x, 0.0f, z}, {0, 1, 0}, groundColour(x, z, dd[4]));
        continue;
      }
      constexpr int kSub = 3;
      const float cs = kTile / kSub;
      for (int u = 0; u < kSub; ++u)
        for (int v = 0; v < kSub; ++v) {
          const float cx0 = x + cs * static_cast<float>(u), cx1 = cx0 + cs, cz0 = z + cs * static_cast<float>(v), cz1 = cz0 + cs;
          const float d00 = depth(cx0, cz0), d10 = depth(cx1, cz0), d01 = depth(cx0, cz1), d11 = depth(cx1, cz1);
          const float dc = 0.25f * (d00 + d10 + d01 + d11);
          if (std::max(std::max(d00, d10), std::max(d01, d11)) < -CityLayout::kBeachRamp - 1.0f) continue;
          const Color col = groundColour(0.5f * (cx0 + cx1), 0.5f * (cz0 + cz1), dc);
          chunkOf(0.5f * (cx0 + cx1), 0.5f * (cz0 + cz1))
              .Quad({cx0, CityLayout::SeabedHeight(d01), cz1}, {cx1, CityLayout::SeabedHeight(d11), cz1},
                    {cx1, CityLayout::SeabedHeight(d10), cz0}, {cx0, CityLayout::SeabedHeight(d00), cz0}, {0, 1, 0}, col);
        }
    }
  }

  // flat colour decals, split on chunk borders so culling stays correct
  auto flatQuad = [&](float x0, float x1, float z0, float z1, float y, Color col) {
    for (float cx = std::floor(x0 / kChunk) * kChunk; cx < x1; cx += kChunk) {
      const float ax = std::max(x0, cx), bx = std::min(x1, cx + kChunk);
      for (float cz = std::floor(z0 / kChunk) * kChunk; cz < z1; cz += kChunk) {
        const float az = std::max(z0, cz), bz = std::min(z1, cz + kChunk);
        if (bx - ax < 0.01f || bz - az < 0.01f) continue;
        chunkOf(0.5f * (ax + bx), 0.5f * (az + bz)).Quad({ax, y, bz}, {bx, y, bz}, {bx, y, az}, {ax, y, az}, {0, 1, 0}, col);
      }
    }
  };
  for (const auto& p : city.patches) flatQuad(p.x0, p.x1, p.z0, p.z1, p.y, FromRgba(p.rgba));

  // ---- baked solids (render flag)
  for (const auto& s : city.solids) {
    if (!(s.flags & kSolidRender)) continue;
    chunkOf(s.c.x, s.c.z).Box({s.c.x, s.c.y, s.c.z}, {s.h.x, s.h.y, s.h.z}, FromRgba(s.rgba));
  }
  for (const auto& t : city.trees) AddTree(chunkOf(t.base.x, t.base.z), t);

  for (auto& [key, mb] : chunks) {
    if (mb.Empty()) continue;
    Chunk ch;
    ch.model = LoadModelFromMesh(mb.Build());
    Tint(ch.model);
    // bounding sphere from the real vertices, so tall towers are not culled while their tops are on screen
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    for (size_t vi = 0; vi + 2 < mb.pos.size(); vi += 3)
      for (int a3 = 0; a3 < 3; ++a3) {
        lo[a3] = std::min(lo[a3], mb.pos[vi + static_cast<size_t>(a3)]);
        hi[a3] = std::max(hi[a3], mb.pos[vi + static_cast<size_t>(a3)]);
      }
    ch.center = {0.5f * (lo[0] + hi[0]), 0.5f * (lo[1] + hi[1]), 0.5f * (lo[2] + hi[2])};
    ch.radius = 0.5f * std::sqrt((hi[0] - lo[0]) * (hi[0] - lo[0]) + (hi[1] - lo[1]) * (hi[1] - lo[1]) + (hi[2] - lo[2]) * (hi[2] - lo[2]));
    chunks_.push_back(ch);
  }

  // ---- background: countryside beyond the city, the seabed under the translucent sea, and far hills
  {
    MeshBuilder fb;
    const Color bed{60, 118, 140, 255};
    auto quad = [&](float x0, float x1, float z0, float z1, float yy, Color c) {
      fb.Quad({x0, yy, z1}, {x1, yy, z1}, {x1, yy, z0}, {x0, yy, z0}, {0, 1, 0}, c);
    };
    quad(-5200.0f, 5200.0f, -5200.0f, 5200.0f, CityLayout::kLakeBedY, bed);  // the sea floor all around the islands
    Rng mr(0x40A7ULL);
    for (int i = 0; i < 26; ++i) {
      const float ang = 3.14159265f * (0.88f + 1.24f * (static_cast<float>(i) + mr.Range(-0.3f, 0.3f)) / 25.0f);
      const float dist = mr.Range(3100.0f, 3700.0f);  // a ring of far hills well beyond the outermost island
      const float r = mr.Range(380.0f, 620.0f), h = mr.Range(300.0f, 560.0f);
      const Vector3 base{std::cos(ang) * dist, -3.0f, -750.0f + std::sin(ang) * dist};
      fb.Cone(base, r, h, 7, Color{84, 104, 120, 255}, Color{112, 134, 152, 255}, false);
      fb.Cone({base.x, base.y + h * 0.72f, base.z}, r * 0.282f, h * 0.282f, 7, Color{232, 238, 244, 255},
               Color{250, 252, 255, 255}, false);
    }
    mountainModel_ = LoadModelFromMesh(fb.Build());
    Tint(mountainModel_);
  }

  // ---- roads, sidewalks, markings, parking lines
  {
    MeshBuilder rb;
    const Color asphalt{70, 72, 80, 255}, lotCol{92, 94, 98, 255}, walk{196, 192, 184, 255};
    const Color yellow{236, 186, 70, 255}, white{238, 238, 232, 255};
    constexpr float kRoadY = 0.03f, kLotY = 0.025f, kWalkTop = 0.05f, kSW = CityLayout::kSidewalkWidth;
    for (size_t i = 0; i < city.roads.size(); ++i) {
      const auto& r = city.roads[i];
      const float y = r.lot ? kLotY : kRoadY;
      const float cx = 0.5f * (r.x0 + r.x1), cz = 0.5f * (r.z0 + r.z1);
      rb.Quad({r.x0, y, r.z1}, {r.x1, y, r.z1}, {r.x1, y, r.z0}, {r.x0, y, r.z0}, {0, 1, 0}, r.lot ? lotCol : asphalt,
              (r.x1 - r.x0) * 0.12f, (r.z1 - r.z0) * 0.12f);
      if (r.sidewalks) {
        const float ext = 0.0f;
        auto strip = [&](bool alongX, float a0, float a1, float p0, float p1) {
          for (const auto& sp : FreeSpans(city, i, alongX, a0 - ext, a1 + ext, p0, p1)) {
            if (sp.second - sp.first < 0.2f) continue;
            if (alongX) rb.Box({0.5f * (sp.first + sp.second), (kWalkTop - 0.1f) * 0.5f, 0.5f * (p0 + p1)},
                               {0.5f * (sp.second - sp.first), (kWalkTop + 0.1f) * 0.5f, 0.5f * (p1 - p0)}, walk);
            else rb.Box({0.5f * (p0 + p1), (kWalkTop - 0.1f) * 0.5f, 0.5f * (sp.first + sp.second)},
                        {0.5f * (p1 - p0), (kWalkTop + 0.1f) * 0.5f, 0.5f * (sp.second - sp.first)}, walk);
          }
        };
        if (r.eastWest) {
          strip(true, r.x0, r.x1, r.z0 - kSW, r.z0);
          strip(true, r.x0, r.x1, r.z1, r.z1 + kSW);
        } else {
          strip(false, r.z0, r.z1, r.x0 - kSW, r.x0);
          strip(false, r.z0, r.z1, r.x1, r.x1 + kSW);
        }
      }
      if (r.markings) {
        const float my = kRoadY + 0.006f;
        if (r.eastWest) {
          for (float x = r.x0 + 6.0f; x < r.x1 - 6.0f; x += 12.0f) {
            if (InsideAnyRoad(city, i, x, cz, 3.0f) || InsideAnyRoad(city, i, x + 5.0f, cz, 3.0f)) continue;
            rb.Quad({x, my, cz + 0.09f}, {x + 5.0f, my, cz + 0.09f}, {x + 5.0f, my, cz - 0.09f}, {x, my, cz - 0.09f},
                    {0, 1, 0}, yellow);
          }
          for (float ez : {r.z0 + 0.45f, r.z1 - 0.45f}) {
            for (const auto& sp : FreeSpans(city, i, true, r.x0, r.x1, ez - 0.06f, ez + 0.06f)) {
              rb.Quad({sp.first, my, ez + 0.06f}, {sp.second, my, ez + 0.06f}, {sp.second, my, ez - 0.06f},
                      {sp.first, my, ez - 0.06f}, {0, 1, 0}, white);
            }
          }
        } else {
          for (float z = r.z0 + 6.0f; z < r.z1 - 6.0f; z += 12.0f) {
            if (InsideAnyRoad(city, i, cx, z, 3.0f) || InsideAnyRoad(city, i, cx, z + 5.0f, 3.0f)) continue;
            rb.Quad({cx - 0.09f, my, z + 5.0f}, {cx + 0.09f, my, z + 5.0f}, {cx + 0.09f, my, z}, {cx - 0.09f, my, z},
                    {0, 1, 0}, yellow);
          }
          for (float ex : {r.x0 + 0.45f, r.x1 - 0.45f}) {
            for (const auto& sp : FreeSpans(city, i, false, r.z0, r.z1, ex - 0.06f, ex + 0.06f)) {
              rb.Quad({ex - 0.06f, my, sp.second}, {ex + 0.06f, my, sp.second}, {ex + 0.06f, my, sp.first},
                      {ex - 0.06f, my, sp.first}, {0, 1, 0}, white);
            }
          }
        }
      }
    }
    // diagonal boulevards: asphalt at any angle, pavements either side, centre dashes and edge lines.
    // Drawn a little above the grid roads so they cover the crossings cleanly; pavements stop at grid roads.
    for (const auto& st : city.strips) {
      const float len = std::hypot(st.x1 - st.x0, st.z1 - st.z0);
      const float ux = (st.x1 - st.x0) / len, uz = (st.z1 - st.z0) / len, nx = -uz, nz = ux, hw = st.halfWidth;
      constexpr float kAsphaltY = 0.075f, kWalkY = 0.085f, kMarkY = 0.08f;
      auto at = [&](float d, float lat, float y) { return Vector3{st.x0 + ux * d + nx * lat, y, st.z0 + uz * d + nz * lat}; };
      // quad between two lateral offsets over [d0,d1]; vertices in the same winding as the grid quads
      auto strip = [&](float d0, float d1, float l0, float l1, float y, Color col, float uS, float vS) {
        rb.Quad(at(d0, l1, y), at(d1, l1, y), at(d1, l0, y), at(d0, l0, y), {0, 1, 0}, col, uS, vS);
      };
      strip(0.0f, len, -hw, hw, kAsphaltY, asphalt, len * 0.12f, 2.0f * hw * 0.12f);
      const float step = 2.0f;
      auto onGridRoad = [&](float d, float lat) {
        const Vector3 q = at(d, lat, 0.0f);
        return InsideAnyRoad(city, city.roads.size(), q.x, q.z, 0.0f);
      };
      for (int side = -1; side <= 1; side += 2) {  // pavements
        const float l0 = side * hw, l1 = side * (hw + CityLayout::kSidewalkWidth);
        float runStart = -1.0f;
        for (float d = 0.0f; d < len; d += step) {
          const float d1 = std::min(len, d + step);
          const bool free = !onGridRoad(0.5f * (d + d1), 0.5f * (l0 + l1));
          if (free && runStart < 0.0f) runStart = d;
          if ((!free || d1 >= len) && runStart >= 0.0f) {
            const float e = free ? d1 : d;
            if (e - runStart > 0.5f) strip(runStart, e, std::min(l0, l1), std::max(l0, l1), kWalkY, walk, (e - runStart) * 0.1f, 0.4f);
            runStart = -1.0f;
          }
        }
        for (float d = 0.0f; d < len; d += step) {  // white edge line
          const float d1 = std::min(len, d + step);
          if (onGridRoad(0.5f * (d + d1), side * (hw - 0.45f))) continue;
          strip(d, d1, side * (hw - 0.45f) - 0.06f, side * (hw - 0.45f) + 0.06f, kMarkY, white, 1.0f, 1.0f);
        }
      }
      for (float d = 4.0f; d + 5.0f < len; d += 12.0f) {  // centre dashes
        if (onGridRoad(d, 0.0f) || onGridRoad(d + 5.0f, 0.0f)) continue;
        strip(d, d + 5.0f, -0.27f, -0.09f, kMarkY, yellow, 1.0f, 1.0f);
        strip(d, d + 5.0f, 0.09f, 0.27f, kMarkY, yellow, 1.0f, 1.0f);
      }
    }
    // zebra crossings on all four arms of every junction
    for (float jx : city.gridXs)
      for (float jz : city.gridZs) {
        for (int arm = 0; arm < 4; ++arm) {
          const bool alongX = arm < 2;  // arm crosses an E-W road when stripes march along x
          const float sgn = (arm % 2) ? 1.0f : -1.0f;
          for (int st = -3; st <= 3; ++st) {
            const float o = static_cast<float>(st) * 1.7f;
            const float cx = alongX ? jx + sgn * (CityLayout::kRoadHalfWidth + 2.0f) : jx + o;
            const float cz = alongX ? jz + o : jz + sgn * (CityLayout::kRoadHalfWidth + 2.0f);
            const float hxs = alongX ? 0.8f : 0.4f, hzs = alongX ? 0.4f : 0.8f;
            if (std::abs(o) > CityLayout::kRoadHalfWidth - 0.6f) continue;
            rb.Quad({cx - hxs, 0.046f, cz + hzs}, {cx + hxs, 0.046f, cz + hzs}, {cx + hxs, 0.046f, cz - hzs},
                    {cx - hxs, 0.046f, cz - hzs}, {0, 1, 0}, white);
          }
        }
      }
    // parking bay lines
    for (const auto& b : city.bays) {
      if (b.lot > 1) continue;
      const float fx = std::sin(b.headingRad), fz = std::cos(b.headingRad);
      const float lx = fz, lz = -fx;
      const float hl = b.halfL, off = b.halfW + 0.1f;
      auto line = [&](float cx, float cz, float dx, float dz, float len, float wid) {
        // thin quad centred at (cx,cz) running along (dx,dz)
        const float px = -dz, pz = dx;
        const float ax = dx * len * 0.5f, az = dz * len * 0.5f, bx = px * wid * 0.5f, bz = pz * wid * 0.5f;
        // winding must match the road markings (clockwise in x/z) or backface culling hides the line from above
        rb.Quad({cx - ax - bx, 0.052f, cz - az - bz}, {cx - ax + bx, 0.052f, cz - az + bz},
                {cx + ax + bx, 0.052f, cz + az + bz}, {cx + ax - bx, 0.052f, cz + az - bz}, {0, 1, 0}, white);
      };
      for (int side = -1; side <= 1; side += 2) {
        line(b.center.x + lx * off * side, b.center.z + lz * off * side, fx, fz, hl * 2.0f, 0.11f);
      }
      line(b.center.x + fx * hl, b.center.z + fz * hl, lx, lz, off * 2.0f, 0.11f);
    }
    roadsModel_ = LoadModelFromMesh(rb.Build());
    roadsModel_.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = roadTex_;
    if (litShaderLoaded_) roadsModel_.materials[0].shader = litShader_;
  }

  // ---- window glass
  {
    MeshBuilder gb;
    for (const auto& g : city.glass) gb.Box({g.c.x, g.c.y, g.c.z}, {g.h.x, g.h.y, g.h.z}, FromRgba(g.rgba));
    if (!gb.Empty()) {
      glassModel_ = LoadModelFromMesh(gb.Build());
      Tint(glassModel_);
    }
  }

  // ---- roofs (one model per building so they can be hidden when you walk in)
  roofs_.resize(city.buildings.size());
  for (size_t i = 0; i < city.buildings.size(); ++i) {
    MeshBuilder rb;
    AddRoof(rb, city.buildings[i]);
    roofs_[i].model = LoadModelFromMesh(rb.Build());
    Tint(roofs_[i].model);
    roofs_[i].center = {city.buildings[i].roof.cx, 0.0f, city.buildings[i].roof.cz};
    roofs_[i].valid = true;
  }
}

void WorldRenderer::Shutdown() {
  if (!initialized_) return;
  for (auto& c : chunks_) UnloadModel(c.model);
  chunks_.clear();
  for (auto& r : roofs_) {
    if (r.valid) UnloadModel(r.model);
  }
  roofs_.clear();
  UnloadModel(roadsModel_);
  if (glassModel_.meshCount > 0) UnloadModel(glassModel_);
  UnloadModel(mountainModel_);
  UnloadModel(cubeModel_);
  UnloadModel(sphereModel_);
  UnloadModel(waterModel_);
  for (int i = 0; i < 9; ++i) {
    if (decorLoaded_[i]) UnloadModel(decorModels_[i]);
    decorLoaded_[i] = false;
  }
  if (whiteTex_.id > 0) UnloadTexture(whiteTex_);
  if (roadTex_.id > 0) UnloadTexture(roadTex_);
  if (litShaderLoaded_) UnloadShader(litShader_);
  initialized_ = false;
  litShaderLoaded_ = false;
}

void WorldRenderer::UpdateAtmosphere(const Vec3& camPos) {
  if (!litShaderLoaded_) return;
  float sunDir[3] = {-0.52f, 0.74f, 0.42f};
  float sunCol[3] = {1.0f, 0.93f, 0.80f};
  float ambCol[3] = {0.50f, 0.55f, 0.64f};
  float fogCol[3] = {190.0f / 255.0f, 214.0f / 255.0f, 230.0f / 255.0f};
  float vp[3] = {camPos.x, camPos.y, camPos.z};
  SetShaderValue(litShader_, sunDirLoc_, sunDir, SHADER_UNIFORM_VEC3);
  SetShaderValue(litShader_, sunColLoc_, sunCol, SHADER_UNIFORM_VEC3);
  SetShaderValue(litShader_, ambColLoc_, ambCol, SHADER_UNIFORM_VEC3);
  SetShaderValue(litShader_, fogColLoc_, fogCol, SHADER_UNIFORM_VEC3);
  SetShaderValue(litShader_, viewPosLoc_, vp, SHADER_UNIFORM_VEC3);
  SetShaderValue(litShader_, fogScaleLoc_, &fogScale_, SHADER_UNIFORM_FLOAT);
}

void WorldRenderer::DrawDoors(const DemoWorld& world, const Vec3& camPos) const {
  const Vec3 pp = world.PlayerPos();
  const float dt = std::min(GetFrameTime(), 0.05f);
  const auto& doors = world.City().doors;
  for (size_t i = 0; i < doors.size() && i < doorOpen_.size(); ++i) {
    const DoorSpec& d = doors[i];
    const float dx = pp.x - d.hinge.x, dz = pp.z - d.hinge.z;
    const float dist2 = dx * dx + dz * dz;
    if (dist2 > 120.0f * 120.0f) continue;
    const float target = dist2 < 3.3f * 3.3f ? 1.0f : 0.0f;
    float& t = doorOpen_[i];
    t += std::clamp(target - t, -4.0f * dt, 4.0f * dt);
    const float ease = t * t * (3.0f - 2.0f * t);
    const float yaw = d.yawClosed + WrapAngleRad(d.yawOpen - d.yawClosed) * ease;
    Matrix m = MatrixScale(d.width, d.height, 0.06f);
    m = MatrixMultiply(m, MatrixTranslate(d.width * 0.5f, d.height * 0.5f, 0.0f));
    m = MatrixMultiply(m, MatrixRotateY(yaw));
    m = MatrixMultiply(m, MatrixTranslate(d.hinge.x, d.hinge.y, d.hinge.z));
    Model& cube = const_cast<Model&>(cubeModel_);
    // don't let an open door leaf swallow the camera when you stand in a doorway
    const float lx = d.hinge.x + std::cos(yaw) * d.width * 0.5f, lz = d.hinge.z - std::sin(yaw) * d.width * 0.5f;
    const float cdx = camPos.x - lx, cdz = camPos.z - lz;
    if (cdx * cdx + cdz * cdz < 1.7f * 1.7f && camPos.y < d.hinge.y + d.height + 0.5f) continue;
    cube.transform = m;
    const Color dc = FromRgba(d.rgba);
    DrawModel(cube, {0, 0, 0}, 1.0f, dc);
    // brass knob
    Matrix k = MatrixScale(0.08f, 0.08f, 0.14f);
    k = MatrixMultiply(k, MatrixTranslate(d.width - 0.12f, 1.0f, 0.0f));
    k = MatrixMultiply(k, MatrixRotateY(yaw));
    k = MatrixMultiply(k, MatrixTranslate(d.hinge.x, d.hinge.y, d.hinge.z));
    cube.transform = k;
    DrawModel(cube, {0, 0, 0}, 1.0f, Color{230, 190, 90, 255});
    cube.transform = MatrixIdentity();
  }
}

void WorldRenderer::DrawProps(const DemoWorld& world, const Vec3& camPos) const {
  Model& cube = const_cast<Model&>(cubeModel_);
  Model& sph = const_cast<Model&>(sphereModel_);
  for (const auto& dp : world.Physics().ReadDynamicPropPoses()) {
    if (DistXZ(dp.pos, camPos) > 140.0f) continue;
    const Quaternion q{dp.quatX, dp.quatY, dp.quatZ, dp.quatW};
    const Matrix rot = QuaternionToMatrix(q);
    const Matrix tr = MatrixTranslate(dp.pos.x, dp.pos.y, dp.pos.z);
    auto piece = [&](Model& model, Vector3 off, Vector3 size, Color c) {
      Matrix m = MatrixScale(size.x, size.y, size.z);
      m = MatrixMultiply(m, MatrixTranslate(off.x, off.y, off.z));
      m = MatrixMultiply(m, rot);
      m = MatrixMultiply(m, tr);
      model.transform = m;
      DrawModel(model, {0, 0, 0}, 1.0f, c);
    };
    const float hx = dp.half.x, hy = dp.half.y, hz = dp.half.z;
    // polyfork GLB props have their pivot on the ground; the body origin is its centre
    auto glbPiece = [&](int k, float scale) {
      Model& gm = const_cast<Model&>(decorModels_[k]);
      Matrix m = MatrixScale(scale, scale, scale);
      m = MatrixMultiply(m, MatrixTranslate(0.0f, -hy, 0.0f));
      m = MatrixMultiply(m, rot);
      m = MatrixMultiply(m, tr);
      gm.transform = m;
      DrawModel(gm, {0, 0, 0}, 1.0f, WHITE);
      gm.transform = MatrixIdentity();
    };
    switch (dp.kind) {
      case PropKind::Lamp:
        if (decorLoaded_[0]) {
          glbPiece(0, 2.0f * hy / 6.0f);
          break;
        }
        piece(cube, {0, 0, 0}, {0.12f, hy * 2.0f, 0.12f}, Color{46, 52, 58, 255});
        piece(cube, {0, -hy + 0.06f, 0}, {0.34f, 0.12f, 0.34f}, Color{46, 52, 58, 255});
        piece(cube, {0, hy - 0.08f, 0}, {0.52f, 0.12f, 0.30f}, Color{255, 222, 150, 255});
        piece(cube, {0, hy + 0.0f, 0}, {0.6f, 0.05f, 0.36f}, Color{46, 52, 58, 255});
        break;
      case PropKind::TrashCan:
        if (decorLoaded_[3]) {
          glbPiece(3, 2.0f * hy / 0.76f);
          break;
        }
        piece(cube, {0, 0, 0}, {hx * 1.8f, hy * 2.0f, hz * 1.8f}, Color{84, 110, 96, 255});
        piece(cube, {0, hy, 0}, {hx * 2.1f, 0.06f, hz * 2.1f}, Color{54, 66, 60, 255});
        break;
      case PropKind::Cone:
        if (decorLoaded_[4]) {
          glbPiece(4, 2.0f * hy / 0.5f);
          break;
        }
        piece(cube, {0, -hy + 0.03f, 0}, {hx * 2.2f, 0.06f, hz * 2.2f}, Color{60, 60, 64, 255});
        piece(cube, {0, -hy * 0.35f, 0}, {hx * 1.5f, hy * 1.0f, hz * 1.5f}, Color{236, 108, 40, 255});
        piece(cube, {0, hy * 0.35f, 0}, {hx * 0.9f, hy * 0.8f, hz * 0.9f}, Color{236, 108, 40, 255});
        piece(cube, {0, -hy * 0.05f, 0}, {hx * 1.6f, 0.06f, hz * 1.6f}, Color{240, 240, 236, 255});
        break;
      case PropKind::Crate:
        piece(cube, {0, 0, 0}, {hx * 2.0f, hy * 2.0f, hz * 2.0f}, Color{176, 132, 84, 255});
        piece(cube, {0, 0, 0}, {hx * 2.05f, 0.07f, hz * 2.05f}, Color{120, 86, 54, 255});
        piece(cube, {0, hy - 0.04f, 0}, {hx * 2.05f, 0.07f, hz * 2.05f}, Color{120, 86, 54, 255});
        piece(cube, {0, -hy + 0.04f, 0}, {hx * 2.05f, 0.07f, hz * 2.05f}, Color{120, 86, 54, 255});
        break;
      case PropKind::Pumpkin:
        piece(sph, {0, 0, 0}, {hx * 2.0f, hy * 2.0f, hz * 2.0f}, Color{232, 120, 32, 255});
        piece(cube, {0, hy, 0}, {0.07f, 0.12f, 0.07f}, Color{84, 110, 48, 255});
        break;
      case PropKind::Barrel:
        piece(cube, {0, 0, 0}, {hx * 1.9f, hy * 2.0f, hz * 1.9f}, Color{70, 98, 132, 255});
        piece(cube, {0, hy * 0.5f, 0}, {hx * 2.0f, 0.06f, hz * 2.0f}, Color{40, 50, 64, 255});
        piece(cube, {0, -hy * 0.5f, 0}, {hx * 2.0f, 0.06f, hz * 2.0f}, Color{40, 50, 64, 255});
        break;
    }
  }
  cube.transform = MatrixIdentity();
  sph.transform = MatrixIdentity();
}

void WorldRenderer::DrawStaticWorld(const DemoWorld& world, const Camera3D& cam, float timeSec) const {
  if (!initialized_) return;
  const Vec3 camPos{cam.position.x, cam.position.y, cam.position.z};

  // camera frustum as a cheap sphere test (chunks + roofs)
  const Vector3 fwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
  const Vector3 right = Vector3Normalize(Vector3CrossProduct(fwd, cam.up));
  const Vector3 up = Vector3CrossProduct(right, fwd);
  const float aspect = static_cast<float>(GetScreenWidth()) / static_cast<float>(std::max(1, GetScreenHeight()));
  const float tanV = std::tan(cam.fovy * 0.5f * DEG2RAD) * 1.08f;
  const float tanH = tanV * aspect;
  const float kV = std::sqrt(1.0f + tanV * tanV), kH = std::sqrt(1.0f + tanH * tanH);
  auto visible = [&](Vector3 c, float r) {
    const Vector3 v = Vector3Subtract(c, cam.position);
    const float d = Vector3DotProduct(v, fwd);
    if (d < -r) return false;
    if (std::abs(Vector3DotProduct(v, right)) > d * tanH + r * kH) return false;
    if (std::abs(Vector3DotProduct(v, up)) > d * tanV + r * kV) return false;
    return true;
  };

  (void)timeSec;
  DrawModel(mountainModel_, {0, 0, 0}, 1.0f, WHITE);

  const float kCullDist = 650.0f * fogScale_;
  for (const auto& c : chunks_) {
    const float dx = c.center.x - camPos.x, dz = c.center.z - camPos.z;
    if (std::sqrt(dx * dx + dz * dz) - c.radius > kCullDist) continue;
    if (!visible({c.center.x, c.center.y, c.center.z}, c.radius)) continue;
    DrawModel(c.model, {0, 0, 0}, 1.0f, WHITE);
  }
  DrawModel(roadsModel_, {0, 0, 0}, 1.0f, WHITE);

  // Roofs: hidden while you are inside that building so the camera can see the interior.
  const int inside = world.InsideBuilding();
  rlDisableBackfaceCulling();
  for (size_t i = 0; i < roofs_.size(); ++i) {
    if (static_cast<int>(i) == inside || !roofs_[i].valid) continue;
    const float dx = roofs_[i].center.x - camPos.x, dz = roofs_[i].center.z - camPos.z;
    if (dx * dx + dz * dz > 420.0f * 420.0f) continue;
    if (!visible({roofs_[i].center.x, 4.0f, roofs_[i].center.z}, 12.0f)) continue;
    DrawModel(roofs_[i].model, {0, 0, 0}, 1.0f, WHITE);
  }
  rlEnableBackfaceCulling();

  DrawDoors(world, camPos);
  DrawDecor(world, camPos);
  DrawProps(world, camPos);
}

void WorldRenderer::DrawTransparent(const Vec3& camPos) const {
  if (!initialized_) return;
  rlDisableDepthMask();
  BeginBlendMode(BLEND_ALPHA);
  // the sea: translucent, so the sloping beach and the seabed show through the shallows
  const float waveY = CityLayout::kWaterY + std::sin(static_cast<float>(GetTime()) * 1.3f) * 0.03f;
  DrawModelEx(waterModel_, {camPos.x, waveY, camPos.z}, {0, 1, 0}, 0.0f, {4800.0f, 1.0f, 4800.0f}, Color{58, 140, 176, 168});
  if (glassModel_.meshCount > 0) DrawModel(glassModel_, {0, 0, 0}, 1.0f, WHITE);
  EndBlendMode();
  rlEnableDepthMask();
}

void WorldRenderer::DrawGameplayFx(const DemoWorld& world, float timeSec) const {
  const auto& m = world.Mission();
  Model& cube = const_cast<Model&>(cubeModel_);
  auto box = [&](Vector3 pos, Vector3 size, float yawDeg, Color c) {
    Matrix t = MatrixScale(size.x, size.y, size.z);
    t = MatrixMultiply(t, MatrixRotateY(yawDeg * DEG2RAD));
    t = MatrixMultiply(t, MatrixTranslate(pos.x, pos.y, pos.z));
    cube.transform = t;
    DrawModel(cube, {0, 0, 0}, 1.0f, c);
    cube.transform = MatrixIdentity();
  };
  {  // the paint bay's roller door (4.4 m wide, 3 m tall) comes down while the car is sprayed
    const Vec3 w = world.City().mission.workshopMarker;
    const float c = world.Shutter();
    if (c > 0.01f) {
      const float h = 3.0f * c, doorZ = w.z - 4.5f + 0.1f;
      box({w.x, 3.0f - h * 0.5f, doorZ}, {4.4f, h, 0.1f}, 0.0f, Color{150, 156, 164, 255});
      for (float y = 2.9f; y > 3.0f - h; y -= 0.25f) box({w.x, y, doorZ - 0.04f}, {4.4f, 0.04f, 0.04f}, 0.0f, Color{96, 102, 110, 255});
    }
    if (world.RepaintPhase() == 2) {  // paint mist around the car while it sprays
      static const Color kMist[5] = {WHITE, {230, 40, 40, 110}, {255, 205, 40, 110}, {50, 210, 100, 110}, {255, 90, 190, 110}};
      const Color mc = kMist[1 + static_cast<int>(world.RepaintT() * 2.0f) % 4];
      for (int k = 0; k < 8; ++k) {
        const float a = world.RepaintT() * 4.0f + static_cast<float>(k) * 0.785f;
        DrawSphere({w.x + std::cos(a) * 1.7f, 1.0f + 0.5f * std::sin(a * 1.7f), w.z + std::sin(a) * 2.2f}, 0.28f, mc);
      }
    }
  }
  if (world.WorkshopKnown()) {  // paint bay beacon
    const Vec3 w = world.City().mission.workshopMarker;
    const float pulse = 0.5f + 0.5f * std::sin(timeSec * 3.0f);
    box({w.x, 1.6f, w.z}, {0.25f, 3.2f, 0.25f}, 0.0f, Color{255, 140, 40, static_cast<unsigned char>(120 + 80 * pulse)});
    DrawCylinderWires({w.x, 0.1f, w.z}, 3.0f, 3.0f, 0.2f, 20, Color{255, 140, 40, 255});
  }
  // health / armor pickups, damaged-car smoke and explosions
  {
    const Vec3 pp = world.PlayerPos();
    for (const auto& pk : world.Pickups()) {
      if (pk.respawnSec > 0.0f || DistXZ(pk.pos, pp) > 160.0f) continue;
      const float y = pk.pos.y + std::sin(timeSec * 2.6f + pk.pos.x) * 0.1f, spin = timeSec * 80.0f;
      if (pk.armor) {
        box({pk.pos.x, y, pk.pos.z}, {0.62f, 0.72f, 0.2f}, spin, Color{70, 130, 235, 255});
        box({pk.pos.x, y + 0.05f, pk.pos.z}, {0.4f, 0.44f, 0.24f}, spin, Color{190, 220, 255, 255});
      } else {
        box({pk.pos.x, y, pk.pos.z}, {0.62f, 0.62f, 0.62f}, spin, Color{245, 245, 245, 255});
        box({pk.pos.x, y, pk.pos.z}, {0.46f, 0.14f, 0.66f}, spin, Color{225, 40, 40, 255});
        box({pk.pos.x, y, pk.pos.z}, {0.14f, 0.46f, 0.66f}, spin, Color{225, 40, 40, 255});
      }
    }
    for (const auto& v : world.Vehicles()) {
      if (v.health >= 40.0f || v.police) continue;
      const Vec3 vp = v.physics->GetPose().pos;
      if (DistXZ(vp, pp) > 120.0f) continue;
      for (int k = 0; k < 3; ++k) {  // rising smoke puffs, black and thicker the worse it is
        const float u = std::fmod(timeSec * 0.9f + static_cast<float>(k) / 3.0f, 1.0f);
        const unsigned char a = static_cast<unsigned char>((1.0f - u) * (v.health < 15.0f ? 190 : 120));
        DrawSphere({vp.x, vp.y + 1.1f + u * 2.4f, vp.z}, 0.35f + u * 0.7f, Color{v.health < 15.0f ? uint8_t(25) : uint8_t(90), v.health < 15.0f ? uint8_t(25) : uint8_t(90), v.health < 15.0f ? uint8_t(28) : uint8_t(94), a});
      }
    }
    for (const auto& x : world.Explosions()) {
      const float u = std::clamp(x.t / 1.2f, 0.0f, 1.0f);
      const unsigned char a = static_cast<unsigned char>((1.0f - u) * 230);
      DrawSphere({x.pos.x, x.pos.y + 1.0f, x.pos.z}, 1.2f + u * 4.5f, Color{255, static_cast<unsigned char>(190 - 120 * u), 40, a});
      DrawSphere({x.pos.x, x.pos.y + 1.4f + u * 2.0f, x.pos.z}, 0.8f + u * 3.0f, Color{255, 240, 170, static_cast<unsigned char>(a / 2)});
    }
  }
  // traffic signals: a lamp for each axis on the corner poles, coloured by the live cycle
  {
    const Vec3 pp = world.PlayerPos();
    auto lampColor = [](SignalState st) {
      return st == SignalState::Green ? Color{70, 240, 130, 255}
             : st == SignalState::Yellow ? Color{255, 214, 60, 255} : Color{245, 60, 50, 255};
    };
    const Color ns = lampColor(world.Crowd().Signal(true)), ew = lampColor(world.Crowd().Signal(false));
    for (const auto& d : world.City().decor) {
      if (d.kind != DecorKind::TrafficLight) continue;
      if (std::abs(d.pos.x - pp.x) > 170.0f || std::abs(d.pos.z - pp.z) > 170.0f) continue;
      const float sz = d.yaw > 1.0f ? 1.0f : -1.0f, sx = -sz;
      const Vector3 a{d.pos.x, 3.5f, d.pos.z + sz * 0.3f};   // faces the north-south approach
      const Vector3 b{d.pos.x + sx * 0.3f, 3.0f, d.pos.z};   // faces the east-west approach
      box({a.x, a.y, a.z - sz * 0.05f}, {0.34f, 0.34f, 0.12f}, 0.0f, Color{20, 22, 26, 255});
      box({b.x - sx * 0.05f, b.y, b.z}, {0.12f, 0.34f, 0.34f}, 0.0f, Color{20, 22, 26, 255});
      DrawSphere(a, 0.14f, ns);
      DrawSphere(b, 0.14f, ew);
    }
  }
  if (m.keysVisible) {  // key ring floating beside Marcus's hatchback
    const float y = m.keysPos.y + std::sin(timeSec * 3.0f) * 0.07f, spin = timeSec * 90.0f;
    const Color gold{245, 200, 70, 255};
    box({m.keysPos.x, y, m.keysPos.z}, {0.24f, 0.05f, 0.24f}, spin, gold);
    box({m.keysPos.x, y, m.keysPos.z}, {0.12f, 0.06f, 0.12f}, spin, Color{30, 34, 44, 255});
    box({m.keysPos.x, y - 0.17f, m.keysPos.z}, {0.05f, 0.28f, 0.05f}, spin, gold);
    box({m.keysPos.x, y - 0.27f, m.keysPos.z}, {0.14f, 0.05f, 0.05f}, spin, gold);
  }
  if (m.markerRadius > 0.1f) {
    rlDisableBackfaceCulling();
    rlDisableDepthMask();
    Color c{static_cast<unsigned char>((m.markerColorRgba >> 24) & 0xFF), static_cast<unsigned char>((m.markerColorRgba >> 16) & 0xFF),
            static_cast<unsigned char>((m.markerColorRgba >> 8) & 0xFF), 0};
    c.a = static_cast<unsigned char>(80 + static_cast<int>(std::sin(timeSec * 4.0f) * 28.0f));
    DrawCylinder({m.markerPos.x, m.markerPos.y, m.markerPos.z}, m.markerRadius, m.markerRadius, 3.0f, 20, c);
    Color ring = c;
    ring.a = 220;
    DrawCylinderWires({m.markerPos.x, m.markerPos.y + 0.08f, m.markerPos.z}, m.markerRadius, m.markerRadius, 0.24f, 20, ring);
    rlEnableDepthMask();
    rlEnableBackfaceCulling();
  }
}

}  // namespace pf
