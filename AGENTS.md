# AGENTS.md - Hollowbrook

Instructions for any AI coding agent (Claude, GPT, Gemini, local models, ...) working in this repo. Written to be
model-neutral: nothing here depends on one vendor's tool names. Read this file first, then
[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) before changing anything non-trivial.

## 1. What this project is

Hollowbrook is an **original** open-city action game: C++20, raylib 5.5 (render/audio/input), Jolt Physics 5.2
(vehicles, character, props), doctest (tests). One coastal island city, on-foot and driving play, police/wanted system,
two scripted missions. Windows + MinGW (WinLibs) + Ninja is the supported toolchain.

Hard product rules (owner decisions - do not relitigate):

- The game is **original**. Never recreate another game's name, characters, art, music, levels or look. "Inspired by"
  mechanics are fine.
- 3D models come from **polyfork.dev** (free GLBs). No placeholder boxes for characters or vehicles.
- Missions are story + gameplay, designed in the MDD format ([docs/missions/MDD_FORMAT.md](docs/missions/MDD_FORMAT.md)).
  Current order: **Mission 1 "Easy Money"** (Marcus -> locker 14 -> Dutch pays $200, learn the paint bay), then
  **Mission 2 "The Wrong Delivery"**. Every mission must be logically complete: giver motive, enemy timing, fail and
  retry at every step, an ending that changes state, and a hand-off to the next mission.
- Police never damage the player. In a car the arrest is WASTED, on foot it is BUSTED; both wake you at the police
  station.

### 1.1 Owner-approved decisions and tuning (treat as requirements)

Missions and economy
- Name is **Hollowbrook**. Start cash $0. Mission 1 pays $200, Mission 2 pays $500 (total $700).
- Mission 1 stays **simple**: Marcus gives the job in person -> locker 14 at the bus station (press F) -> Dutch at the
  Hollow Garage pays and explains the paint bay -> Mission 2 opens with Marcus at the parking entrance.
- Mission 2 is the owner's supplied story (Alex Carter 27, Marcus Reed 34): Central Bus Station -> Old Harbor Warehouse
  12 (package on the dock) -> gang chase on foot and by car -> police rework -> safe house. Do not rewrite the story text;
  logic patches are marked **[ADDED]** in its MDD.
- No marker ring at the bus station at the start: Marcus is the only first marker.
- Hand-over, payment and the unknown call at the safe house are **one scene inside**, not outside then inside.
- The hand-over stays locked while wanted > 0 ("Lose the cops first"). The gang can only be escaped after it has come
  within 60 m once (`gangEngaged_`). After pickup, failure restarts at the dock with the package and car beside you.
- MDD format: 13 sections in this order - Mission information, Story background, Starting location, Characters
  involved, Mission introduction and cutscene, Detailed objective-by-objective sequence, Character dialogues, Gameplay
  events and encounters, Success conditions, Failure conditions, Mission ending, Rewards, Connection to the next
  mission. Story and gameplay only, no code.

Player, police, vehicles
- Walk 6.2 m/s, sprint 11.5 m/s; gang runners 6.8 m/s; gang cars stay slower than Marcus's sedan.
- Punch: left mouse or Q. Never from a vehicle; hits people in a short front arc.
- Health + armor + car health + wanted stars are in. Wrecked cars explode and throw you out.
- Police never damage the player; cruisers stop ~7 m short in a car, ~15 m on foot. In a car: officers open the door,
  WASTED. On foot: BUSTED. Both = mission failed, wake at the police station.
- Paint bay: drive in, stop, press R, **$100**; roller shutter closes, car is sprayed, shutter opens; stars drop if no
  cop is within 35 m. The player should discover the garage through Mission 1.
- A bike is parked at the coach stop and needs **no key**. It must look and ride like a real motorbike: seated rider,
  hands on the grips, feet on the boards, banks into turns, steering lock fades with speed, stays upright.

Process the owner asked for
- Use polyfork.dev models, never stand-ins. After adding a vehicle type, **check it properly** (several camera angles,
  numbers measured from the model, tests).
- Fix one thing at a time, in the order requested; do not bolt on unrequested features.

## 2. Repo map

| Path | Role |
|---|---|
| `src/core/` | math, RNG, `InputState` (renderer-free) |
| `src/world/` | `CityLayout` (all static city data), `city_gen` (procedural buildings), `building_kit` (enterable interiors) |
| `src/physics/` | `JoltWorld` (world, character, rays, props), `JoltVehicle` + `MakeVehicleSpec` (all vehicle specs and handling) |
| `src/gameplay/` | `DemoWorld` (the game state machine + missions), `TrafficPedDirector` (ambient cars and people) |
| `src/render/` | `WorldRenderer` (baked chunks, shaders, FX), `ActorRenderer` (rigs, vehicles, rider pose) |
| `src/ui/` | `DemoHud` (radar, vitals, wanted, dialogue, map) |
| `src/audio/` | `AudioSystem` (sfx, voice, synthesized engine/siren) |
| `src/main.cpp` | window, fixed-step loop, camera, smoke-test/debug flags |
| `tests/test_city_physics.cpp` | all automated tests (headless) |
| `assets/` | `characters/ vehicles/ props/ sfx/ voice/` (GLB + WAV) |
| `docs/` | `ARCHITECTURE.md`, `missions/` (MDD files + `INDEX.md`) |
| `tools/` | `gen_voice.ps1` (voice clips), `prepare_m1_assets.py` (model prep) |
| `build/`, `out/` | build output / throwaway screenshots (never commit) |

## 3. Architecture rules (the ones that get broken)

1. **Two targets.** `hb_sim` (static lib: core, world, physics, gameplay) has **no raylib dependency**; it must stay
   headless so tests can run it. `hollowbrook` = `hb_sim` + render + ui + audio + main. Never `#include <raylib.h>` from
   `src/core`, `src/world`, `src/physics`, `src/gameplay`.
2. **Simulation is fixed-step, 60 Hz**, driven only through `DemoWorld::UpdateFixed(input, dt)`. Rendering reads state
   through const accessors. Renderers never mutate game state; they may keep presentation-only state (e.g. bike lean
   smoothing in `ActorRenderer`).
3. **`DemoWorld` owns the truth**: player, vehicles, mission stages, wanted level, vitals. Game logic goes there (or in
   `TrafficPedDirector` for ambient life), not in renderers, HUD or `main.cpp`.
4. **Audio is event-driven**: gameplay calls `Emit(SfxKind, ...)`; `AudioSystem` drains `TakeAudioEvents()`.
5. **Debug hooks are the test seam.** Prefer a `Debug*` method on `DemoWorld` (e.g. `DebugSetStage`, `DebugRideBike`)
   over reaching into private state from tests or `main.cpp`.
6. **City data lives in `CityLayout`.** `Generate()` must not call anything that uses `Shared()` (`InBridge`,
   `IsRoadXZ`, `IsWaterXZ`): infinite recursion. Use the local `c.bridges` / `c.roads` instead.
7. **Named anchors, not raw numbers.** Mission positions are `MissionSites` fields (`marcusPos`, `workshopMarker`,
   `harborMarker`, `safeMarker`, ...). Docs and code refer to the anchor name.
8. **No new dependencies** without asking. Dependencies are fetched by CMake `FetchContent` (cached from
   `E:/games/coral-bay-cpp/build/_deps` when present).

Full detail: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## 4. Build, run, test (Windows)

The shell needs the WinLibs MinGW `bin` and the WinGet `Links` folder on `PATH` (the toolchain path is recorded in
`build/CMakeCache.txt`, key `CMAKE_CXX_COMPILER`).

```
cd build
ninja hollowbrook            # game
ninja hollowbrook_tests      # tests
./hollowbrook_tests.exe      # run all (~15-20 s); -tc="Bike*" to filter
cd .. && build\hollowbrook.exe   # run from the project root: assets resolve relative to cwd
```

- If the link fails with **"Permission denied"** on `hollowbrook.exe`, the game is running. Do not kill the user's
  process. Link to a side file (`ninja -t commands hollowbrook`, replace `-o hollowbrook.exe` with
  `-o hollowbrook_new.exe`), smoke-test that, and tell the user the main exe is stale until they close the game.
- Reconfigure only when `CMakeLists.txt` changes.

### Verification (required before saying "done")

1. `hollowbrook_tests.exe` - all cases must pass. Report the real numbers; if something fails, say so.
2. For anything visible, take a **smoke screenshot and look at it**:
   `build\hollowbrook.exe --smoke-test out\x.png --at X Z YawDeg --sim-steps N --no-audio`
   Useful flags: `--stage N`, `--ride`, `--walk N`, `--steer F`, `--wanted N`, `--cam-dist D`, `--pitch D`,
   `--cam-yaw D`, `--fp`, `--map`, `--cutscene SEC`. It prints `SMOKE_OK ...` on success.
   Check from **several angles** (side, front, behind, low) - one flattering angle hides bugs. Perspective fools the
   eye; when in doubt, measure numerically instead of guessing.
3. Delete screenshots from `out/` afterwards.
4. New behaviour gets a test in `tests/test_city_physics.cpp` (headless, deterministic).

## 5. Working rules for agents

- **Read before you edit.** Look at the target and its callers. Make the smallest change that solves the request.
- **Never delete or overwrite files you have not read.** A past session lost most of the test file to a bad scripted
  edit and had to rebuild it from history. Use the editor/Edit tool for C++ edits; avoid regex/heredoc rewriting of
  source with escape sequences (`\n` inside C++ strings gets corrupted). Preserve each file's existing line endings
  (some files are CRLF).
- **No git repo here.** There is no undo: keep changes surgical, and back up a file before a risky rewrite.
- **Do not leave debug code** (`fprintf` probes, `TMP` tests) behind.
- **Do not claim what you did not verify.** "Built" is not "works"; say which check you ran. Audio has never been
  verified by ear; say so if you touch it.
- **Tell the user plainly** when the shipped exe is stale, a test was skipped, or a limitation remains.
- Ask only when the answer changes what you build and cannot be decided from this file, the code or the docs.
- Keep user-facing replies short; keep docs accurate. When behaviour changes, update the matching doc in the same
  change (see section 8).

## 6. Recipes

### Add or change a vehicle (including bikes)

1. Pick a model on polyfork.dev (free CDN: `https://polyfork.dev/cdn/<id>.glb`, metadata at
   `https://polyfork.dev/api/assets/<id>`). Check license = free and the triangle count.
2. Convert with Blender (see the `vehicle-artist` / `blender-modeler` skills): split body and wheel, origin on the
   ground between the wheels, +Z forward, Y up, apply scale. Output `assets/vehicles/<id>_body.glb` and
   `<id>_wheel.glb`. Keep a copy of the source `.glb` and the script outside `assets/`.
3. Add the spec in `MakeVehicleSpec` (`src/physics/vehicle_physics.cpp`: mass, half extents, wheel radius/width, axle
   Z, track, torque, steer). Add handling tweaks keyed on `spec_.id` only if needed.
4. Register the model key in the loader list in `src/render/actor_renderer.cpp`.
5. **Bike/rider-specific:** measure the grip, saddle and footboard positions **from the model's world-space vertices**
   (apply node transforms) and drive the rider with the IK in `BuildRidingPose`. Do not tune by eye. Verify hands on
   grips, feet on boards, and that it stays upright and steers at speed (`Bike*` tests).
6. Add or extend tests: spawns, drives, stays in bays/upright, top speed and turning are sane.
7. Smoke-screenshot from at least four angles.

### Add or change a character, prop or building

Models: `assets/characters|props` (GLB, skinned characters need Idle/Walk/Run/Drive clips - `ResolveClipIndex` matches
by name). Buildings: boxes via `pf::gen::*` in `city_gen`, hand-built clusters in `city_layout.cpp`, interiors in
`building_kit.cpp`. After moving anything, run the layout tests (free ground, trees off roads, enter-every-door).

### Add or change a mission

1. Write/update the MDD first (13 sections, `docs/missions/MDD_FORMAT.md`), pass its logic checklist, update
   `docs/missions/INDEX.md`.
2. Implement in `DemoWorld`: stage constant, `EnterStage`, `FinishDialogue`/`TryTalk`, `TickMission`, fail/retry
   (`FailMission`, `RespawnPoint`), rewards. New anchors go in `MissionSites` (set in `city_layout.cpp`).
3. Add `kMissionObjectives` text, HUD prompt text, voice lines (`tools/gen_voice.ps1` -> `assets/voice/`).
4. Add a start-to-finish headless test plus a fail-and-retry test. Check the HUD completion card names the right
   mission.

### Add a debug or smoke flag

Parse it in `main.cpp`, keep it inert in normal play, document it in section 4 above.

## 7. Skills

Agent skills (instruction packs loaded on demand; names are those installed for the project owner's Claude Code setup)
used or recommended for this repo. If your tool has no skill system, treat the "when" column as a checklist of
disciplines to apply yourself.

| Skill | Use it when |
|---|---|
| `graphify` | Turning this repo/docs into a knowledge graph (`/graphify`). The owner's global rule: when the user types `/graphify`, invoke it first. |
| `vehicle-artist`, `blender-modeler`, `hard-surface`, `asset-optimization`, `export-pipeline` | Preparing vehicle/prop GLBs: splitting body/wheels, pivots, scale, triangle budget, export settings. |
| `character-artist`, `rigging` | Characters and riding/idle poses, bone naming, clip names. |
| `collision-proxy`, `physics-sim` | Colliders for buildings/props; physical plausibility of vehicles and ragdoll-ish effects. |
| `gamedev:physics-tuning` | Vehicle grip, suspension, steering curves, jitter, fixed-timestep issues. |
| `gamedev:camera-systems`, `gamedev:game-feel` | Chase camera, shake, hit feedback, punch weight. |
| `gamedev:game-ai`, `gamedev:ai-behavior-trees-utility-ai` | Police, gang, traffic and pedestrian behaviour. |
| `gamedev:dialogue-systems`, `gamedev:audio-design` | Mission dialogue, voice, mixing, ducking. |
| `gamedev:level-design`, `genre-open-world-sandbox` | Districts, mission routes, pacing, landmarks. |
| `gamedev:game-ui-ux` | HUD, map, prompts, accessibility. |
| `gamedev:game-docs` | Design docs / MDDs. |
| `superpowers:test-driven-development`, `superpowers:systematic-debugging`, `superpowers:verification-before-completion` | Writing a failing test first, debugging root causes, proving a change works before reporting it. |
| `code-review`, `simplify` | Reviewing a finished change. |

Process skills (debugging, verification) outrank implementation skills: use them first.

## 8. Documentation duties

| If you change... | Update... |
|---|---|
| module boundaries, data flow, new subsystem | `docs/ARCHITECTURE.md` |
| mission story, objectives, rewards, order | the mission's MDD + `docs/missions/INDEX.md` |
| build/run/test commands, flags, toolchain | section 4 of this file |
| rules the owner gave you | section 1 of this file |

Docs describe the repo **as it is**. Do not document features that are not built; mark plans as "Planned".

## 9. Known gaps and traps

- `build/hollowbrook.exe` can be stale if it was locked at build time; check timestamps.
- Audio and voice have not been verified by ear in a live session.
- Garage shutter, repaint flow and bike lean are covered by tests and screenshots, but have not been hand-played by the
  owner end to end.
- Mission 2's MDD file is still named `mission-01-the-wrong-delivery.md` (historical); Mission 1's is
  `mission-00-easy-money.md`. `INDEX.md` is the source of truth for numbering.
- `docs/missions/undefined/` is a stray empty folder from tooling; ignore it.
- Third mission ("Trouble at Home") is design-only. Do not build it unprompted.
- Source models are never edited in place under `assets/`; keep originals outside the repo.
