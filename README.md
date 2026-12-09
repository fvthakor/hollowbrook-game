# Hollowbrook

An original open-city action game written in C++20. Walk or drive around a coastal island city, take two story
missions, evade the police, repaint your car, and ride a motorbike.

- **Engine stack:** [raylib](https://www.raylib.com/) 5.5 (rendering, audio, input), [Jolt Physics](https://github.com/jrouwe/JoltPhysics) 5.2 (vehicles, character, props), [doctest](https://github.com/doctest/doctest) (tests), nlohmann/json
- **Platform:** Windows (MinGW-w64 + Ninja). Other platforms are untested.
- **Models:** free GLB assets from [polyfork.dev](https://polyfork.dev)

## What is in it

- A large procedural city: districts, street grid with diagonal boulevards, islands joined by bridges, beach, enterable buildings
- **Mission 1 "Easy Money"** - Marcus gives you a quick job; locker 14 at the bus station; Dutch at the Hollow Garage pays $200
- **Mission 2 "The Wrong Delivery"** - a $500 package run that goes wrong: gang chase on foot and by car, police, safe house
- Wanted stars, police arrests (BUSTED / WASTED), health, armor, pickups, car damage and explosions
- Hollow Garage paint bay: roller shutter, respray for $100, wanted stars drop
- A motorbike you can ride without a key (rider pose, leaning, speed-sensitive steering)
- Ambient traffic and pedestrians with traffic lights, a map and radar, voiced dialogue, phone calls, an opening cutscene

## Requirements

| Tool | Notes |
|---|---|
| CMake 3.22+ | |
| Ninja | |
| MinGW-w64 GCC (WinLibs, UCRT) | `g++` with C++20 support; put its `bin` folder on `PATH` |
| Internet on first configure | CMake downloads raylib, Jolt, nlohmann_json and doctest (see below to reuse a local cache) |
| Blender, Python 3 *(optional)* | only for converting new models (`tools/`) |

## Build

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target hollowbrook hollowbrook_tests
```

Dependencies are fetched with CMake `FetchContent`. `CMakeLists.txt` reuses a local cache at
`E:/games/coral-bay-cpp/build/_deps` if it exists; otherwise it downloads them. Edit or remove that path if your
machine differs.

If linking fails with "Permission denied" on `hollowbrook.exe`, the game is still running - close it and rebuild.

## Run

Run from the project root (assets are found relative to the working directory):

```
build\hollowbrook.exe
```

or double-click `run.bat`.

### Controls

| Key | Action |
|---|---|
| W A S D / arrows | Move, or throttle / steer in a vehicle |
| Shift | Sprint |
| Space | Jump (on foot) / handbrake (vehicle) |
| F | Talk, open, pick up, enter / exit vehicle, advance dialogue |
| Left mouse / Q | Punch |
| R | Repaint your car (inside the Hollow Garage bay, $100) |
| H | Horn |
| Mouse | Look |
| V | First / third person |
| C or B (hold) | Look behind while driving |
| M or Esc | Map / pause |
| F3 | Debug overlay |
| F11 | Borderless window |

### Command-line options

| Flag | Effect |
|---|---|
| `--smoke-test out\x.png` | Render one frame to a PNG, print `SMOKE_OK`, exit |
| `--at X Z YawDeg` | Start at a position and facing |
| `--sim-steps N` | Simulation steps (1/60 s) before the screenshot |
| `--stage N` | Jump to a mission objective |
| `--ride` / `--walk N` / `--steer F` | Get on the bike / hold forward N steps / hold steering |
| `--wanted N` | Start with N wanted stars |
| `--cam-dist D` `--pitch D` `--cam-yaw D` | Screenshot camera distance, pitch, orbit |
| `--fp` `--map` `--cutscene SEC` | First person, full map, intro cutscene at a time |
| `--no-audio` | Skip audio |

## Tests

```
build\hollowbrook_tests.exe              # everything, about 15-20 s
build\hollowbrook_tests.exe -tc="Bike*"  # filter by test-case name
```

The tests run the simulation headless (no window): layout validity, both missions start to finish, police, vitals,
vehicles, bike handling, traffic and more.

## Project layout

```
src/core/       math, RNG, input state
src/world/      city layout and procedural buildings
src/physics/    Jolt world and vehicle handling
src/gameplay/   game state, missions, police, traffic and pedestrians
src/render/     world and actor rendering
src/ui/         HUD, map, dialogue
src/audio/      sound effects, voice, synthesized engine
tests/          doctest suite
assets/         characters, vehicles, props, sfx, voice
docs/           architecture and mission design documents
tools/          voice generation and model preparation scripts
```

## Documentation

- [AGENTS.md](AGENTS.md) - rules and workflows for AI coding agents and contributors
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) - how the code fits together
- [docs/missions/INDEX.md](docs/missions/INDEX.md) - mission design documents and format

## Assets and licences

- 3D models: free assets from polyfork.dev. Check their terms before redistributing.
- Sound effects: CC0 kit, licence in `assets/sfx/LICENSE-sfx-kit-CC0.txt`.
- Voice lines: generated with Windows text-to-speech (`tools/gen_voice.ps1`).
- Third-party libraries keep their own licences (raylib, Jolt Physics, nlohmann_json, doctest).
- No project licence has been chosen yet. Add a `LICENSE` file before publishing.

## Status

Playable prototype. Audio and voice have not been verified by ear in a live session. Mission 3 ("Trouble at Home")
is designed only, not built.
