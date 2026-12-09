# Hollowbrook Mission Design Document (MDD) - Format

Reusable template. Every mission = one file `mission-NN-slug.md` in this folder, same 13 sections, same order.
Scope: **story + gameplay only**. No code, no engine notes. 3D components are named per objective (section 6) and per encounter (section 8) using polyfork GLBs.

## Rules for every MDD

1. **One mission = one chain of cause and effect.** Every objective must exist because of the previous one. No "go here because the HUD says so".
2. **Mystery ledger.** Each mission lists: what the player knows, what the player suspects, what stays hidden, what the next mission reveals. (Section 2 + 13.)
3. **Logic check before sign-off** (all must be yes):
   - Why does the NPC give this job to THIS player?
   - Why now, why here, why this route?
   - Why does the enemy show up exactly at that moment?
   - Can the player fail / die / get arrested at every step, and is there a clean retry point?
   - Does the ending change something (cash, key, vehicle, knowledge, enemy)?
   - Does the next mission start from that change?
4. **3D components rule.** Use only models from `assets/` (polyfork). Characters: `characters/*.glb`. Vehicles: `vehicles/*_body.glb + *_wheel.glb`. Props: `props/*.glb`. If a needed model does not exist, mark it `[NEW]` and name the closest substitute.
5. **Wanted/police rule.** Mission failure from police = Busted/Wasted flow (wake at police station). Mission objects are never lost silently - state what happens to them.
6. **Dialogue format.** `SPEAKER (voice id): line`. Max ~20 words per line. Branches only if they change gameplay.
7. **Coordinates** are named anchors from `CityLayout` (e.g. `busStation`, `marcusPos`, `harborMarker`, `safeMarker`), never raw numbers.

## Template (copy this)

```
# Mission NN - <Title>

## 1. Mission information
Title | Giver | Type (story/side) | Chapter | Est. length | Prerequisite | Difficulty | District(s) | Time of day / weather

## 2. Story background
What happened BEFORE the mission (public facts). Mystery ledger: Known / Suspected / Hidden.

## 3. Starting location
Anchor name, district, player state (cash, vehicle, weapons, wanted), what is on screen.

## 4. Characters involved
Table: name | role | motive | secret | 3D model | vehicle

## 5. Mission introduction and cutscene
Shot list: camera, 3D components in frame, action, line, duration, skip/input.

## 6. Detailed objective-by-objective sequence
For each objective: Goal | Why (cause) | Marker/anchor | Player action | 3D components | Triggered events | On complete -> next

## 7. Character dialogues
Full script per scene, with voice ids and conditions.

## 8. Gameplay events and encounters
Scripted events, enemy waves, chases, ambient hooks. Trigger | Spawn | Behavior | Counter-play | 3D components.

## 9. Success conditions
Exact, testable list.

## 10. Failure conditions
Exact list + what the player sees + retry point + what is reset.

## 11. Mission ending
Final scene, last line, state left in the world.

## 12. Rewards
Cash, items, unlocks, world changes, reputation.

## 13. Connection to the next mission
Open threads, new hook, who calls, where the player stands, what the next mission must resolve.
```
