# Hollowbrook - Architecture

High-level architecture for engineers and AI agents. Describes the repo **as built**. For working rules see
[../AGENTS.md](../AGENTS.md); for story docs see [missions/INDEX.md](missions/INDEX.md).

## 1. System overview

Hollowbrook is a single-process, single-window game. A **headless simulation core** runs at a fixed 60 Hz; a thin
presentation layer (render, HUD, audio) reads the simulation state every frame.

```
                         +-------------------- main.cpp ---------------------+
 keyboard / mouse -----> | GatherLiveInput -> InputState                     |
                         | accumulator: while (acc >= 1/60) UpdateFixed(...) |
                         | camera build, smoke-test + debug flags            |
                         +-----------------------+---------------------------+
                                                 | const access
        +----------------------------------------v----------------------------------------+
        |                            hb_sim  (no raylib)                                   |
        |  DemoWorld  --owns-->  CityLayout (static data)   JoltWorld (physics)            |
        |   missions, player,    TrafficPedDirector         JoltVehicle x N                |
        |   police, vitals       (ambient cars/people)      (Jolt wheeled vehicles)        |
        +----------------------------------------+----------------------------------------+
                                                 | read-only
        +----------------+---------------+-------+---------+------------------+
        | WorldRenderer  | ActorRenderer | DemoHud         | AudioSystem      |
        | baked chunks,  | rigs, vehicles| radar, vitals,  | sfx, voice,      |
        | shader, FX     | rider pose    | dialogue, map   | synth engine     |
        +----------------+---------------+-----------------+------------------+
                              hollowbrook (exe) = hb_sim + raylib
```

Build targets (CMake, `CMakeLists.txt`):

| Target | Contents | Links |
|---|---|---|
| `hb_sim` (static) | `core`, `world`, `physics`, `gameplay` | Jolt, nlohmann_json |
| `hollowbrook` (exe) | `main`, `render`, `ui`, `audio` | `hb_sim`, raylib, Win32 libs |
| `hollowbrook_tests` (exe) | `tests/test_city_physics.cpp` | `hb_sim`, doctest |

**The boundary that matters:** nothing in `hb_sim` may include raylib. That is what makes the game testable headless
(the full Mission 2 playthrough is a unit test).

## 2. Frame and data flow

Per rendered frame (`main.cpp`):

1. `GatherLiveInput` -> `InputState` (move, sprint, jump/handbrake, interact F, punch LMB/Q, repaint R, horn H,
   camera toggle V, look back C/B, mouse look).
2. Accumulate real time; run up to 4 fixed steps: `world.UpdateFixed(input, 1/60)`.
3. Build the camera from `DemoWorld` state (chase / first person / indoor), ray-cast it against Jolt so it does not
   clip walls.
4. `DrawFrame`: sky gradient -> `WorldRenderer::DrawStaticWorld` -> `ActorRenderer::DrawAll` ->
   `WorldRenderer::DrawTransparent` (glass) -> `DrawGameplayFx` -> `DemoHud::Draw`.
5. `AudioSystem::Update` drains the audio event queue and sets looping sounds from state.

Inside `DemoWorld::UpdateFixed` (order matters):

1. Cutscene gating (while the intro runs, only skip works); dialogue/arrest freeze movement.
2. Camera yaw/pitch (chase camera swings behind the driven vehicle).
3. Interaction: `F` -> advance dialogue, else `TryTalk()` (mission contacts, locker, Dutch), else enter/exit vehicle.
4. Vehicle controls: driven vehicle gets player input, parked ones brake, gang/police use `ChaseControls`.
5. On-foot movement via the Jolt character controller; `TickPunch`.
6. `jolt_.Step(dt)`; `crowd_.Update(...)` (ambient traffic + pedestrians).
7. Vehicle-vs-ped collisions (`ResolveVehicleCollisions`), cash drops, wanted escalation.
8. `TickVitals` (health, armor, pickups, car damage, explosions), then `TickMission` (stage logic, workshop, side
   mission, gang, police, phone, worker).

Rendering never writes back into the simulation. Audio is the only output channel from sim to presentation besides
state: gameplay pushes `AudioEvent`s with `Emit(...)`, `AudioSystem` consumes them via `TakeAudioEvents()`.

## 3. Modules

### 3.1 `src/core`
`math` (Vec3 and helpers), `rng` (deterministic RNG), `input` (`InputState`). No dependencies.

### 3.2 `src/world` - static city data
- **`CityLayout`** is the single source of static truth: solids (boxes with render/collide flags), glass, doors,
  buildings, trees, dynamic props, parking bays, road segments + diagonal strips, bridges, road/sidewalk node graphs,
  ground patches, districts, decor, and `MissionSites` (named anchors for missions). `CityLayout::Generate()` builds it;
  `Shared()` is a cached copy used by the static queries (`LandDepth`, `IsRoadXZ`, `GetSurfaceHeightAt`, ...).
- World scale and shape: a 5 x 5 km world (see `kHalfExtentX`, `kMinZ`, `kWorldHalf`), islands joined by bridges, a
  coast defined by the signed distance `LandDepth`, 8 districts (`Zone`), a street grid plus diagonal boulevards.
  Exact numbers live in `city_layout.hpp`; do not copy them into docs.
- **`city_gen`** (`pf::gen`): procedural building kit - towers, mid-rises, art-deco hotels, warehouses, container
  stacks, houses, palms, beach furniture. Everything is boxes appended to a `CityLayout`.
- **`building_kit`**: enterable interiors (frames, doors, rooms, roofs) used for hand-built sites such as the safe
  house, police station and Hollow Garage (`BuildWorkshop`).
- `NextRoadWaypoint(from, to)` routes police/gang cars over the junction graph.

Invariants (covered by tests): buildings/trees/props sit on free ground; trees are off roads and out of buildings;
every building door is walkable; roads and buildings stay on land; every island and bridge has solid ground.

### 3.3 `src/physics`
- **`JoltWorld`** owns the Jolt `PhysicsSystem`: static city colliders (compound boxes, height-field terrain tiles, a
  seabed slab, boundary walls), the on-foot `CharacterVirtual`, dynamic props, ray casts.
- **`JoltVehicle` + `MakeVehicleSpec(id)`**: a Jolt `WheeledVehicleController` body per vehicle. `VehicleSpec` holds
  mass, extents, wheel radius/width, axle Z, track, torque, steer. All handling lives here:
  - speed-sensitive steering, brake/reverse logic, no-pedal engine braking;
  - **bike** (`id == "bike"`): a narrow four-wheeler physically, drawn as a motorcycle. Lower lateral grip, an
    upright-correction block (no roll/flip), a steering lock that fades quickly with speed, and a ~130 km/h governor.
  - submersion detection (car in water ejects the player).
- Vehicles are plain 4-wheel physics; the renderer decides how to draw them (bike = 2 visual wheels).

### 3.4 `src/gameplay`
- **`DemoWorld`** - the game. Owns `CityLayout`, `JoltWorld`, `TrafficPedDirector`, mission state, the active vehicle
  list (`ActiveVehicleEntry`: handle, physics, gang/police flags, paint, health), player state, vitals, wanted, police,
  gang, dialogue, phone, cutscene, audio queue. Public surface = const accessors for presentation + `Debug*` hooks for
  tests and screenshots.
- **`TrafficPedDirector`** - ambient life on the road/sidewalk graphs: traffic cars, pedestrians, signals (shared
  cycle), spawning out of the camera's sight, panic/flee, being hit by cars, punches.

#### Mission state machine
Two missions, played in order.

| | Mission 1 "Easy Money" | Mission 2 "The Wrong Delivery" |
|---|---|---|
| State | `mission_.stage == 0` plus `mission_.sideStage` 0..4 | `mission_.stage` 1..9 (`kMissionObjectives`; 9 = complete) |
| Driver | `TickSideMission`, `TryTalk`, `FinishDialogue` | `TickMission`, `EnterStage`, `FinishDialogue` |
| Flow | talk to Marcus -> locker 14 (F) -> Dutch pays $200, paint bay revealed | bus station -> Marcus -> job -> keys -> Old Harbor -> package -> escape gang -> safe house -> payment |
| Opens | Mission 2: Dutch's payment pays $200 and calls `EnterStage(1)` | Mission 3 (design only) |

Failure handling: `FailMission(reason)` shows the banner and restores the last checkpoint (`RespawnMissionCar`,
`PlacePlayer`, `RespawnPoint`). Police: `RaiseWanted`, `TickPolice`, `SpawnPoliceCar`, `SpawnOfficers`,
`BeginArrest/FinishArrest` (BUSTED on foot, WASTED in a car - the player is never damaged by police).
The gang is a car-chase AI (`TickGang`, `ChaseControls`) that dismounts into `Goon`s on foot (`TickGoons`).

Side systems: `TickVitals` (health/armor/pickups/car damage/explosions), `TickPunch`, `TickWorkshop` (paint bay),
`TickPhone` (non-blocking calls), `TickCutscene` (38 s skippable intro), `TickWorker` (harbor NPC).

#### Paint bay
Drive into the Hollow Garage bay (`workshopMarker`), stop, press R: phases 1 closing shutter -> 2 spraying -> 3
opening (`RepaintPhase`, `Shutter`), costs $100, cycles `ActiveVehicleEntry::paint` (1..4), and clears wanted stars if
no officer is within 35 m. The bay unlocks (`WorkshopKnown`) when Dutch explains it in Mission 1, or when the player first comes within 25 m of it.

### 3.5 `src/render`
- **`WorldRenderer`**: bakes `CityLayout` solids into chunk meshes once, frustum-culls per frame, lit shader with fog,
  ground tiles, sea, far hills, roof hiding when inside a building, doors/roller shutter, decor models, window glass,
  gameplay FX (markers, repaint mist, explosions, pickups). Far clip is ~5.2 km.
- **`ActorRenderer`**: loads skinned character rigs (`hero`, `marcus`, `worker`, police, gang A/B, 12 ambient peds)
  and vehicle models (`*_body.glb`, `*_wheel.glb`), draws ambient and mission vehicles with spinning wheels, paint
  wash, shadows. Presentation-only state: `bikeLean_` (banking from yaw rate and speed).
  - **Rider pose** (`BuildRidingPose`): the rig has no seated clip, so a one-frame animation is built once from the
    Idle pose: spine lean, then two-bone IK (`TwoBoneIK`) puts the feet on the floorboards and the hands' centre on
    the grips (positions measured from the bike model). The pose is applied with `UpdateModelAnimation` and drawn
    with a bank matrix.
  - Skinning facts used: raylib 5.5 stores global bone transforms per frame; a hand's mesh centre is offset
    (+-0.103, -0.029, -0.004) from its wrist bone in the bind pose.
- Clip names are matched by substring: `Idle`, `Walk`, `Run`, `Drive` (`ResolveClipIndex`).

### 3.6 `src/ui`
`DemoHud`: radar (clips roads to the circle), wanted stars, health/armor/car bars, mission objective, prompts,
dialogue box, phone-call card, cutscene letterbox + subtitles, mission-complete and mission-failed cards, full map
(M), controls list, debug overlay.

### 3.7 `src/audio`
`AudioSystem`: CC0 effects (`assets/sfx`, licence file included), Windows text-to-speech voice lines
(`assets/voice`, generated by `tools/gen_voice.ps1`), and synthesized engine, siren, horn, tyre screech, wind and
footsteps. Skipped in `--smoke-test` and with `--no-audio`. **Not verified by ear.**

## 4. Assets and pipeline

```
polyfork.dev (free GLB, CDN)  ->  Blender cleanup script (split, pivot, scale, axes)  ->  assets/*.glb
tools/gen_voice.ps1           ->  assets/voice/*.wav
```

- Characters: `assets/characters/*.glb` (skinned; clips Idle/Walk/Run/Drive).
- Vehicles: `assets/vehicles/<key>_body.glb` + `<key>_wheel.glb`. Origin on the ground between the wheels, +Z forward.
  Key list is in `actor_renderer.cpp`; vehicle specs in `MakeVehicleSpec`.
- Props: `assets/props/*.glb`, placed through `DecorSpec` / `DecorKind`.
- Assets resolve relative to the current directory (`./`, `../`, `../../`): run from the project root.
- Source downloads and conversion scripts are kept outside the repo (e.g. `E:\tmp\bike\`), not in `assets/`.

## 5. Testing strategy

One doctest executable, headless, deterministic (~30 cases, ~27k assertions, ~15-20 s). It covers:

| Area | Examples |
|---|---|
| World validity | layout free of overlaps, doors walkable, walls solid, trees off roads, island/bridge ground, beach slope |
| Missions | Mission 1 start to finish, Mission 2 start to finish, mission sites on free ground, phone call, cutscene |
| Combat/vitals | punch arcs, armor soaking damage, wrecked car explosion, police arrest/wasted without damage |
| Vehicles | drive/steer/collide, brake and reverse, gang vs sedan speed, bike upright, bike handling, parked cars stay in bays |
| Ambient life | signals, pedestrians pushed/launched, spawning out of sight |
| Workshop | shutter closes, repaint $100, stars drop |

Visual checks are manual-but-scripted: `--smoke-test` renders one frame to PNG after N sim steps from a chosen
position, stage and camera (see AGENTS.md section 4). The renderer itself has no automated assertions - always look.

## 6. Extension points

| To add | Touch |
|---|---|
| Vehicle | `assets/vehicles`, `MakeVehicleSpec`, `actor_renderer.cpp` model list, tests (recipe in AGENTS.md) |
| Building or district content | `city_gen`, `city_layout.cpp` reserved rectangles, `building_kit`, layout tests |
| Mission | MDD first, then `DemoWorld` stage/dialogue/fail logic, `MissionSites` anchors, `kMissionObjectives`, voice, headless test |
| Pickup / prop | `DemoWorld::BuildPickups`, `DecorSpec`, renderer decor list |
| Input | `InputState`, `GatherLiveInput`, HUD controls list |
| Audio event | `SfxKind`, `Emit`, handler in `AudioSystem::Update` |

## 7. Constraints and known limits

- Windows/MinGW only is exercised. Jolt is built without AVX to keep the MinGW Win64 ABI safe.
- The whole world is baked at start-up; there is no streaming.
- The renderer has no animation clip for sitting; the rider pose is synthesized for the bike only (cars use the Drive
  clip; the convertible lowers the rig).
- The sim is single-threaded gameplay with Jolt's own job system.
- Mission 3 ("Trouble at Home") is design-only; the airport island is empty grass awaiting a brief.
