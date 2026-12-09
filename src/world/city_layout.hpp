#pragma once
#include "core/math.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace pf {

// A static axis-aligned box. Everything in the village is built from these (no mesh assets):
// the renderer bakes the render-flagged ones into chunked meshes, and Jolt bakes the
// collide-flagged ones into one compound shape per building / world chunk.
enum SolidFlags : uint8_t { kSolidRender = 1, kSolidCollide = 2, kSolidBoth = 3 };

struct SolidBox {
  Vec3 c;
  Vec3 h;
  uint32_t rgba = 0xFFFFFFFF;
  uint8_t flags = kSolidBoth;
  int building = -1;  // >= 0: belongs to that building (own compound collider)
};

enum class PropKind : uint8_t { Lamp, TrashCan, Cone, Crate, Pumpkin, Barrel };

struct DynamicProp {
  PropKind kind = PropKind::Crate;
  Vec3 base;  // ground contact point
  float yaw = 0.0f;
  Vec3 half{0.3f, 0.3f, 0.3f};
  float massKg = 20.0f;
};

struct TreeSpec {
  Vec3 base;
  float height = 8.0f;
  float radius = 2.0f;
  uint8_t kind = 0;  // 0 pine, 1 maple/birch blob
  uint32_t rgba = 0x2E5A3AFF;
  bool collide = true;
};

struct RoadSegment {
  float x0 = 0.0f, z0 = 0.0f, x1 = 0.0f, z1 = 0.0f;
  bool eastWest = true;
  bool markings = true;
  bool sidewalks = true;
  bool lot = false;  // parking lot / apron: lighter asphalt, no centre line
};

// A diagonal boulevard: a straight road at any angle (the grid roads are axis-aligned rectangles).
struct RoadStrip {
  float x0 = 0.0f, z0 = 0.0f, x1 = 0.0f, z1 = 0.0f;  // centre line, end to end
  float halfWidth = 8.5f;
  const char* name = "";
};

struct RoadWayNode {
  int id = 0;
  Vec3 pos;
  std::vector<int> neighbors;
};

struct ParkingBay {
  Vec3 center;
  float headingRad = 0.0f;  // direction the nose of a parked car points
  float halfW = 1.3f;
  float halfL = 2.6f;
  int lot = 0;  // 0 market, 1 carport, 2 workshop, 3 driveway
  bool covered = false;
};

// Decorative 3D models (polyfork GLB props) placed in the world. Collision is added as separate solids.
enum class DecorKind : uint8_t { Lamp, Bench, PhoneBooth, TrashCan, Cone, TrafficLight, Tire, DinerSign, MotelSign };

struct DecorSpec {
  DecorKind kind = DecorKind::Lamp;
  Vec3 pos;
  float yaw = 0.0f;
  float scale = 1.0f;
};

// Every place Mission 1 "The Wrong Delivery" needs, laid out by the city generator.
struct MissionSites {
  Vec3 playerStart;       // where the coach drops you (north lane)
  Vec3 stationMarker;     // central bus station plaza
  Vec3 marcusPos;
  float marcusYaw = 0.0f;
  Vec3 keysPos;           // floating key ring beside Marcus's sedan
  Vec3 harborMarker;      // old harbor yard, at the foot of the pier
  Vec3 packagePos;        // loading dock of Warehouse 12
  Vec3 gangSpawn[2];
  float gangHeading = 0.0f;
  Vec3 harborRetry;       // where you restart the chase after being caught
  float harborRetryHeading = 0.0f;
  int safeHouse = -1;     // building index
  Vec3 safeMarker;        // outside the safe house door
  Vec3 marcusOutside;     // Marcus waiting on the porch when you arrive with the package
  Vec3 marcusInside;      // Marcus waiting inside the safe house
  float marcusInsideYaw = 0.0f;
  Vec3 workshopMarker;    // paint bay INSIDE the Hollow Garage (shutter closes while it sprays)
  Vec3 workshopDutch;     // Dutch the mechanic, on the apron in front of the bay
  Vec3 policeSpawn;       // where you wake up after being busted / wasted
  float policeSpawnYaw = 0.0f;
};

struct DoorSpec {
  Vec3 hinge;
  float yawClosed = 0.0f;
  float yawOpen = 0.0f;
  float width = 1.1f;
  float height = 2.05f;
  int building = -1;
  uint32_t rgba = 0x6B4226FF;
};

struct RoofSpec {
  float cx = 0.0f, cz = 0.0f;
  float hx = 0.0f, hz = 0.0f;  // half extents including overhang
  float eaveY = 3.0f;
  float ridgeH = 1.8f;
  bool ridgeAlongX = true;
  float overhang = 0.45f;
  uint32_t roofRgba = 0x8A3B2EFF;
  uint32_t gableRgba = 0xE8DCC4FF;
  uint32_t ceilingRgba = 0xE6DDCCFF;
  // optional chimney (world xz + size)
  bool chimney = false;
  float chimneyX = 0.0f, chimneyZ = 0.0f;
};

struct Building {
  std::string name;
  float minX = 0.0f, maxX = 0.0f, minZ = 0.0f, maxZ = 0.0f;  // outer wall footprint
  float wallTop = 3.0f;
  Vec3 center;  // interior centre (floor level)
  RoofSpec roof;
  bool visited = false;
};

// Flat coloured ground decal (sand, pavement, lawn, pond ...) drawn just above the grass.
struct GroundPatch {
  float x0 = 0.0f, x1 = 0.0f, z0 = 0.0f, z1 = 0.0f;
  uint32_t rgba = 0xFFFFFFFF;
  float y = 0.012f;
};

// Footprint of a (non-enterable) building, only used for the maps.
struct Footprint {
  float x0 = 0.0f, x1 = 0.0f, z0 = 0.0f, z1 = 0.0f;
  float height = 0.0f;
};

// A bridge over a channel: roads and pavements may run across it as if it were land.
struct Bridge {
  float x0 = 0.0f, z0 = 0.0f, x1 = 0.0f, z1 = 0.0f;  // the deck rectangle
  bool eastWest = true;
  const char* name = "";
};

enum class Zone : uint8_t { Sea, OceanBeach, Downtown, Residential, CentralPark, Marina, Industrial, Commercial, Airport };

struct District {
  const char* name = "";
  float x0 = 0.0f, x1 = 0.0f, z0 = 0.0f, z1 = 0.0f;
};

struct CityLayout {
  static constexpr float kGroundY = 0.0f;
  static constexpr float kWaterY = -0.55f;
  static constexpr float kLakeBedY = -3.0f;
  static constexpr float kPierDeckY = 0.05f;
  static constexpr float kHalfExtentX = 2300.0f;  // all land fits inside |x| <= this ...
  static constexpr float kMinZ = -2150.0f;       // ... and z >= this
  static constexpr float kWorldHalf = 2500.0f;   // the playable world is a 5 x 5 km square
  static constexpr float kLakeZ = 330.0f;        // shoreline: flat land ends here, the sea (with a sandy ramp) begins
  static constexpr float kBeachRamp = 30.0f;     // the seabed slopes from y=0 to kLakeBedY over this distance
  static constexpr float kPierXs[2] = {-330.0f, 250.0f};  // centre x of the harbor pier and the leisure pier
  static constexpr float kPierEndZ[2] = {370.0f, 392.0f};
  static constexpr float kRoadHalfWidth = 6.5f;
  static constexpr float kSidewalkWidth = 3.5f;

  std::vector<SolidBox> solids;
  std::vector<SolidBox> glass;  // translucent window panes (also collide)
  std::vector<DoorSpec> doors;
  std::vector<Building> buildings;
  std::vector<TreeSpec> trees;
  std::vector<DynamicProp> dynProps;
  std::vector<ParkingBay> bays;
  std::vector<RoadSegment> roads;
  std::vector<RoadStrip> strips;
  std::vector<Bridge> bridges;
  std::vector<RoadWayNode> roadNodes;
  std::vector<RoadWayNode> sidewalkNodes;
  std::vector<GroundPatch> patches;
  std::vector<Footprint> footprints;
  std::vector<District> districts;
  std::vector<float> gridXs, gridZs;  // avenue / street centre lines

  struct ParkedCar {
    const char* specId;
    int bay;
  };
  std::vector<ParkedCar> parkedCars;
  std::vector<DecorSpec> decor;
  int policeStation = -1;  // building index of the police station
  MissionSites mission;
  Vec3 playerSpawn;

  static CityLayout Generate();
  static const CityLayout& Shared();  // cached Generate() for the static queries below

  // Signed distance to the coast in metres: > 0 on land (how far inland), < 0 in the sea. The island is a rounded
  // block with different corner radii, a wobbly coast and a bay on the east side; the south beach stays straight.
  static float LandDepth(float x, float z);
  static float SeabedHeight(float landDepth);  // 0 on land, sloping down to kLakeBedY over kBeachRamp offshore
  static Vec3 NearestLandPoint(float x, float z);  // a dry spot (>= 8 m inland) in the direction of the city centre
  static bool IsLandXZ(float x, float z);
  static bool InBridge(float x, float z, float margin = 0.0f);   // over a bridge deck (plus margin)
  static bool IsDry(float x, float z, float inland);            // land at least `inland` m from the coast, or a bridge
  static Zone ZoneAt(float x, float z);                          // which of the 8 districts this point belongs to
  static const char* ZoneName(Zone z);
  static bool IsPierXZ(float x, float z);
  static bool IsWaterXZ(float x, float z);
  static bool IsRoadXZ(float x, float z);
  static bool IsStripXZ(float x, float z, float margin = 0.0f);  // on a diagonal boulevard (plus margin)
  static float VisualGroundLift(float x, float z);  // how high the road/pavement is drawn here (for feet and shadows)
  // Distance from (x,z) to the strip's centre line (segment), and the signed side is not needed.
  static float DistToStrip(const RoadStrip& s, float x, float z);
  static float GetSurfaceHeightAt(float x, float z);
  static std::string GetDistrictName(float x, float z);

  // Next junction to head for when driving along the street grid from `from` towards `to`.
  Vec3 NextRoadWaypoint(const Vec3& from, const Vec3& to) const;

  // Index of the building whose interior contains (x,z), or -1.
  int BuildingAt(float x, float z, float margin = 0.0f) const;
};

}  // namespace pf
