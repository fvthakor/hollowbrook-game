#pragma once
#include "core/input.hpp"
#include "gameplay/traffic_ped_ai.hpp"
#include "physics/jolt_world.hpp"
#include "physics/vehicle_physics.hpp"
#include "world/city_layout.hpp"
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace pf {

enum class AnimClipKind { Idle, Walk, Run, Sprint, Drive };

struct ActiveVehicleEntry {
  int handle = -1;
  std::unique_ptr<JoltVehicle> physics;
  bool gang = false;    // driven by the hostile gang AI instead of parked
  bool police = false;  // police cruiser: chases you while you are wanted, siren on
  bool officerOut = false;
  float pinSec = 0.0f;
  float stuckSec = 0.0f;
  float reverseSec = 0.0f;
  bool goonsOut = false;   // the gang piled out of this car and chases on foot
  bool goonsDone = false;  // they got back in / gave up: the car chases again
  int paint = 0;           // 0 factory colour, 1..4 repainted at the workshop
  float health = 100.0f;   // crashes wear it down; at 0 the car blows up
};

// Walk over it to refill: red cross = health to 100, blue shield = armor to 100. Respawns after a while.
struct Pickup {
  Vec3 pos;
  bool armor = false;
  float respawnSec = 0.0f;  // > 0 while taken
};

struct Explosion {
  Vec3 pos;
  float t = 0.0f;
};

// A gang member on foot (renderer draws the gang rigs).
struct Goon {
  Vec3 pos;
  float heading = 0.0f;
  float stride = 0.0f;
  int carHandle = -1;
  int variant = 0;  // which gang model
  float stunSec = 0.0f;  // punched: staggers for a moment
};

// A police officer on foot (renderer draws them with the police rig).
struct Officer {
  Vec3 pos;
  float heading = 0.0f;
  float stride = 0.0f;
  bool running = false;
};

// BUSTED (on foot) / WASTED (pulled out of your car): frozen for a moment, then you wake up at the police station.
struct ArrestState {
  bool active = false;
  bool inCar = false;
  float sec = 0.0f;
  static constexpr float kTotalSec = 3.4f;
};

enum class SfxKind : uint8_t {
  Horn, Crash, PedHit, Chime, KeyPickup, PackagePickup, PhoneRing, Money, Wasted, Busted, WantedUp, WantedClear,
  CarDoor, Voice
};

struct AudioEvent {
  SfxKind kind = SfxKind::Chime;
  Vec3 pos;
  float intensity = 1.0f;
  std::string id;  // voice clip name for SfxKind::Voice
};

struct DialogueLine {
  std::string speaker;
  std::string text;
  std::string voice;  // clip in assets/voice (without .wav); "@ring" plays the phone instead
};

// Mission 2 - "The Wrong Delivery" (Mission 1 is the short "Easy Money" job, see sideStage). The stage is the index of the current objective (9 = completed).
inline constexpr int kMissionObjectiveCount = 9;
extern const char* const kMissionObjectives[kMissionObjectiveCount];

struct DemoMissionState {
  int stage = 0;
  Vec3 markerPos;
  float markerRadius = 0.0f;
  uint32_t markerColorRgba = 0xFFC857FF;
  std::string title = "Mission 2 - The Wrong Delivery";
  std::string objective;
  int cash = 0;

  // rewards / progress flags
  bool hasKeys = false;
  bool vehicleAccess = false;
  bool hasPackage = false;
  bool safeHouseUnlocked = false;
  bool marcusContact = false;
  bool complete = false;
  float completeSec = 0.0f;  // counts down while the completion card is on screen
  int sideStage = 0;          // Mission 1 'Easy Money': 0 not started, 1 talk to Marcus, 2 open the bus station locker, 3 deliver to Dutch, 4 done
  std::string sideObjective;
  bool dutchVisible = false;  // the garage mechanic
  Vec3 dutchPos;
  float dutchYaw = 0.0f;
  float failSec = 0.0f;      // counts down while the MISSION FAILED banner is on screen
  std::string failReason;

  // things the renderer draws
  bool marcusVisible = true;
  Vec3 marcusPos;
  float marcusYaw = 0.0f;
  bool keysVisible = false;
  Vec3 keysPos;
  bool packageVisible = false;
  Vec3 packagePos;

  // harbor worker (Marcus's inside man): hands over the package, flees when the gang arrives
  bool workerVisible = false;
  Vec3 workerPos;
  float workerYaw = 3.14159265f;
  bool workerBriefed = false;  // you talked to him; the package can be picked up
  bool workerRunning = false;
  float workerStride = 0.0f;
  bool marcusWalking = false;  // Marcus walks (cutscene) instead of standing idle
  float marcusStride = 0.0f;

  // gang chase
  bool gangActive = false;
  float gangCatch = 0.0f;   // 0..1, you are caught at 1
  float gangEscape = 0.0f;  // 0..1, you lose them at 1
};

// Non-blocking phone call: caller name + one caption at a time, auto hangs up.
struct PhoneCall {
  bool active = false;
  std::string caller;
  std::vector<DialogueLine> lines;
  int index = -1;       // -1 = still ringing
  float ringSec = 0.0f;
  float lineSec = 0.0f;
};

// Opening cutscene: scripted camera, letterbox, subtitles, title card. Space/F/Enter skips.
struct Cutscene {
  bool active = false;
  float t = 0.0f;
  Vec3 camPos;
  Vec3 camTarget;
  float fovy = 50.0f;
  std::string speaker;
  std::string text;
  float titleAlpha = 0.0f;  // "EASY MONEY" card
  float letterbox = 0.0f;   // 0..1 black bars
  float fade = 0.0f;        // 0..1 black overlay
  bool busVisible = false;  // the coach in the opening shot
  Vec3 busPos;
  int lineIdx = -1;         // last subtitle whose voice has been played
  static constexpr float kTotalSec = 38.0f;
};

class DemoWorld {
 public:
  DemoWorld();

  void UpdateFixed(const InputState& input, float dtSec);

  const CityLayout& City() const { return city_; }
  const JoltWorld& Physics() const { return jolt_; }
  const std::vector<ActiveVehicleEntry>& Vehicles() const { return vehicles_; }
  const TrafficPedDirector& Crowd() const { return crowd_; }
  const DemoMissionState& Mission() const { return mission_; }

  Vec3 PlayerPos() const { return playerPos_; }
  float PlayerHeadingRad() const { return playerHeadingRad_; }
  float PlayerSpeedMps() const { return playerSpeedMps_; }
  float PlayerStridePhase() const { return stridePhase_; }
  AnimClipKind PlayerClip() const { return playerClip_; }
  float Shutter() const { return shutter_; }       // 0 open .. 1 closed (paint bay roller door)
  int RepaintPhase() const { return repaintPhase_; }  // 0 idle, 1 door closing, 2 spraying, 3 door opening
  float RepaintT() const { return repaintT_; }
  bool WorkshopKnown() const { return workshopKnown_; }
  float Health() const { return health_; }
  float Armor() const { return armor_; }
  const std::vector<Pickup>& Pickups() const { return pickups_; }
  const std::vector<Explosion>& Explosions() const { return explosions_; }
  void DebugDamagePlayer(float dmg) { DamagePlayer(dmg); }
  void DebugDamageDrivenCar(float dmg);
  float PunchAnim() const { return punchAnimSec_; }  // >0 while the punch swings (0.32 s)
  float CamYawRad() const { return camYawRad_; }
  float CamPitchRad() const { return camPitchRad_; }
  bool FirstPerson() const { return firstPerson_; }
  int DrivingVehicleHandle() const { return drivingHandle_; }
  const JoltVehicle* GetDrivenVehicle() const;

  // index of the building the player is standing in (roof hides), or -1
  int InsideBuilding() const { return insideBuilding_; }
  const std::string& Toast() const { return toast_; }
  float ToastSec() const { return toastSec_; }

  // conversation + interaction prompt
  bool DialogueActive() const { return dialogueIndex_ >= 0; }
  const DialogueLine* CurrentDialogue() const {
    return dialogueIndex_ >= 0 ? &dialogue_[static_cast<size_t>(dialogueIndex_)] : nullptr;
  }
  const std::string& Prompt() const { return prompt_; }
  const PhoneCall& Phone() const { return phone_; }
  const Cutscene& CutsceneState() const { return cutscene_; }
  bool CutsceneActive() const { return cutscene_.active; }
  void StartIntroCutscene();  // called by the app on a new game (not the tests)
  void SkipCutscene();
  void DebugCutsceneAt(float sec) {  // screenshots: jump the intro to a time
    if (!cutscene_.active) StartIntroCutscene();
    cutscene_.t = 0.0f;
    cutscene_.lineIdx = 99;
    TickCutscene(sec);
  }

  // police / wanted level
  int Wanted() const { return wanted_; }
  float EvadeProgress() const { return std::clamp(evadeSec_ / 8.0f, 0.0f, 1.0f); }
  const std::vector<Officer>& Officers() const { return officers_; }
  const std::vector<Goon>& Goons() const { return goons_; }
  const ArrestState& Arrest() const { return arrest_; }
  std::vector<AudioEvent> TakeAudioEvents() {
    std::vector<AudioEvent> out;
    out.swap(audioEvents_);
    return out;
  }
  void DebugRaiseWanted(int level) { RaiseWanted(level); }
  void DebugClearWanted();  // tests: no wanted level, no police cars

  int SpawnVehicle(const std::string& specId, const Vec3& pos, float headingRad);
  void DebugTeleport(float x, float z, float camYawRad, float camPitchRad);
  // jump straight to an objective (screenshots + tests); puts the player and car where that stage expects them
  void DebugSetStage(int stage);
  void DebugRideBike();  // screenshots: hop on the nearest bike
  void DebugFreezeGang(bool freeze) { gangFrozen_ = freeze; }  // tests: gang cars sit still

 private:
  void HandleVehicleToggle();
  bool TryTalk();
  void AdvanceDialogue();
  void FinishDialogue();
  void StartDialogue(std::vector<DialogueLine> lines);
  void EnterStage(int stage);
  void TickMission(float dtSec);
  void TickPhone(float dtSec);
  void TickCutscene(float dtSec);
  void StartPhoneCall(const std::string& caller, std::vector<DialogueLine> lines, float ringSec);
  void TickWorker(float dtSec);
  void TickGang(float dtSec);
  void TickGoons(float dtSec);
  void SpawnGang();
  void RemoveGang();
  void RetryChase();
  void FailMission(const std::string& reason);
  void RespawnMissionCar(const Vec3& pos, float heading);
  void PlacePlayer(const Vec3& p);
  void TickPunch(const InputState& input, float dtSec);
  void TickVitals(float dtSec);
  void TickWorkshop(float dtSec);
  void TickSideMission();
  void BuildPickups();
  void DamagePlayer(float dmg);
  void DamageCar(ActiveVehicleEntry& e, float dmg);
  void ExplodeCar(int handle);
  void KillPlayer();
  void RemoveVehicle(int handle);
  Vec3 RespawnPoint() const;
  void Emit(SfxKind kind, Vec3 pos, float intensity = 1.0f, std::string id = {});
  void EmitLineAudio();
  VehicleControls ChaseControls(ActiveVehicleEntry& e, const Vec3& target, float baseThrottle, float stopDist, float dtSec,
                                float& distOut);
  void RaiseWanted(int level);
  void TickPolice(float dtSec);
  void SpawnPoliceCar();
  void SpawnOfficers(const ActiveVehicleEntry& car);
  void RemovePolice();
  void BeginArrest(bool inCar);
  void FinishArrest();
  void ShowToast(const std::string& text);

  CityLayout city_;
  JoltWorld jolt_;
  TrafficPedDirector crowd_;
  DemoMissionState mission_;

  std::vector<ActiveVehicleEntry> vehicles_;
  int nextVehicleHandle_ = 1;
  int drivingHandle_ = -1;

  Vec3 playerPos_;
  float playerHeadingRad_ = 1.5708f;
  float playerSpeedMps_ = 0.0f;
  float stridePhase_ = 0.0f;
  bool workshopKnown_ = false;
  bool repaintRequest_ = false;
  float shutter_ = 0.0f;
  int repaintPhase_ = 0;
  float repaintT_ = 0.0f;
  float health_ = 100.0f;
  float armor_ = 0.0f;
  float hurtCdSec_ = 0.0f;
  bool carExplodePending_ = false;
  int explodeHandle_ = -1;
  std::vector<Pickup> pickups_;
  std::vector<Explosion> explosions_;
  float punchCdSec_ = 0.0f;
  float punchAnimSec_ = 0.0f;
  bool punchPending_ = false;
  AnimClipKind playerClip_ = AnimClipKind::Idle;

  float camYawRad_ = 1.5708f;
  float camPitchRad_ = 0.14f;
  bool firstPerson_ = false;

  int insideBuilding_ = -1;
  std::string toast_;
  float toastSec_ = 0.0f;

  std::vector<DialogueLine> dialogue_;
  int dialogueIndex_ = -1;
  std::string prompt_;
  int wanted_ = 0;
  float evadeSec_ = 0.0f;
  float arrestSec_ = 0.0f;
  float policeSpawnCd_ = 0.0f;
  uint32_t policeRng_ = 0x2545F491u;
  float prevDrivenSpeed_ = 0.0f;
  std::vector<Officer> officers_;
  std::vector<Goon> goons_;
  float goonLoseSec_ = 0.0f;
  bool toastShownSafe_ = false;
  int missionCarHandle_ = -1;  // Marcus's sedan
  Vec3 missionCarPos_;
  float missionCarHeading_ = 0.0f;
  float officerLostSec_ = 0.0f;
  ArrestState arrest_;
  std::vector<AudioEvent> audioEvents_;
  float camOffsetYaw_ = 0.0f;  // mouse nudge while driving; eases back to 0
  float mouseIdleSec_ = 0.0f;
  float escapeHoldSec_ = 0.0f;
  bool gangEngaged_ = false;  // the gang has come close at least once; only then can you 'escape' them
  bool gangFrozen_ = false;
  PhoneCall phone_;
  Cutscene cutscene_;
};

}  // namespace pf
