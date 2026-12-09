# Mission 03 - Trouble at Home

> Design draft from the Mission 2 outline. Design only; not implemented. The watcher and final reveal remain provisional for owner review.

## 1. Mission information
| Field | Value |
|---|---|
| Mission ID | M002 |
| Name | Trouble at Home |
| Chapter | Chapter 1 - New Beginnings |
| Type | Investigation / Exploration / Driving |
| Difficulty | Easy to moderate |
| Duration | 10-15 min (proposal) |
| Prerequisite | Mission 2, The Wrong Delivery |
| Start | Safe House, the morning after Mission 2 |
| Main locations | Safe House, nearby streets, city observation route (TBD) |
| Main character | Alex Carter |
| Supporting character | Marcus Reed; watcher identity TBD |
| Reward | TBD |
| Time of day | Morning |

## 2. Story background
The night before, Alex delivered a package to Marcus at the safe house. An unknown caller claimed the package belonged to them and told Alex to ask Marcus what he took. The next morning, Alex notices a vehicle that appears to have been parked near the property for a long time. Marcus says the previous night's incident has caused a problem. Alex sets out to identify who is watching the house and why.

**Mystery ledger**
| Known to Alex | Suspected | Hidden / unresolved |
|---|---|---|
| Someone has kept a vehicle near the safe house for a long time. | The watcher is connected to the gang that followed Marcus's sedan from Warehouse 12. | The unknown caller's identity remains unresolved. |
| Marcus says last night's incident caused a problem. | The watcher is looking for Marcus, Alex, the package, or something Marcus took. | The package's contents and what Marcus took remain unresolved. |
| The gang recognised the package at the warehouse. | The watcher may be monitoring the safe house on the gang's behalf. | Whether the watcher is directly working for the gang is provisional pending owner approval. |

## 3. Starting location
- **Safe House interior.** Morning after Mission 2. Alex wakes inside; a suspicious vehicle can be seen from the property or nearby street.
- Alex: on foot, Mission 2 cash and state carried forward, no new weapon or vehicle grant, wanted level 0.
- The vehicle should be visible as environmental evidence, not a start-of-mission destination ring. The first clear action is to call Marcus.

## 4. Characters involved
| Character | Role | Motive | Secret | 3D model / vehicle |
|---|---|---|---|---|
| Alex Carter | Protagonist, investigator | Find out who is watching the safe house and protect his new home | Does not know what Marcus took | `characters/hero.glb` |
| Marcus Reed | Contact, gives context by phone | Contain the fallout from the previous night's job | Knows more about the package and its theft than he has admitted | `characters/marcus.glb`; phone voice |
| Property watcher | Subject of investigation; identity and allegiance TBD | Observe the property for an unknown party | Provisional: connected to the gang that followed the sedan | `[NEW: watcher character model]`; closest substitute `characters/gang_a.glb` |
| Ambient residents / traffic | Establish a normal morning around the safe house | None | None | Existing ambient character and vehicle models |

## 5. Mission introduction and cutscene
Location: Safe House, morning. Short, skippable opening.

| # | Shot | 3D components | Action |
|---|---|---|---|
| 1 | Interior wide | Safe House interior, Alex | Morning light; Alex wakes and gets up. |
| 2 | Alex's view through window | Safe House window, parked vehicle | A vehicle sits near the property; it appears unattended. |
| 3 | Exterior detail | Vehicle, quiet street | Hold briefly on the vehicle, then show it has not moved as ordinary traffic passes. |
| 4 | Return to Alex | Alex, phone | Alex calls Marcus. Control returns after the call and the objective becomes investigating the vehicle. |

Dialogue (draft):
- ALEX: "That car's been out there since last night."
- ALEX: "Marcus, we have a problem."
- MARCUS: "I know. Last night's incident brought attention we didn't need."
- ALEX: "Who is watching the house?"
- MARCUS: "Find out. Keep your distance, and don't bring them back here."
- ALEX: "You know who they are."
- MARCUS: "I know who might be looking. I need proof before I say more."
- **TITLE CARD:** TROUBLE AT HOME

## 6. Detailed objective-by-objective sequence

### Objective 1 - Call Marcus
- **Location:** Safe House interior.
- **Goal:** Call Marcus and learn why last night's incident matters.
- **Why:** The parked vehicle suggests the safe house is being watched; Marcus connects it to the previous night's events.
- **Player action:** Interact with the phone or use the marked call prompt.
- **3D:** Alex, safe house interior, phone prop if available.
- **Triggered events:** Marcus tells Alex to investigate from a distance and report what he finds.
- **On complete:** Objective 2; player can inspect the street and leave by foot or vehicle.

### Objective 2 - Check the parked vehicle
- **Location:** Safe House street.
- **Goal:** Observe the vehicle without confronting its occupant.
- **Why:** Alex needs a detail that can identify or trace the watcher.
- **Player action:** Approach the vehicle or a nearby vantage point, inspect visible clues, and avoid alerting the watcher.
- **3D:** Parked vehicle; watcher presence may be suggested through silhouette, movement, or a departing car. Exact presentation TBD.
- **Triggered events:** Alex finds a traceable clue (proposed: a distinctive vehicle feature, plate fragment, or route) and sees the car leave or learns its likely direction.
- **On complete:** Objective 3, follow the lead through the city.

### Objective 3 - Follow the lead
- **Location:** City streets; route and destination anchor TBD.
- **Goal:** Use the clue to find where the watcher went or who they contacted.
- **Why:** The vehicle's departure provides a lead; following it can reveal who ordered the surveillance.
- **Player action:** Explore and drive to likely stops, using environmental clues rather than a single unexplained marker. The player may lose sight of the vehicle and recover the trail from its route.
- **3D:** Existing city streets, ambient traffic, watcher vehicle `[NEW if a distinct model is needed]`.
- **Triggered events:** Alex discovers evidence linking the watcher to the gang that followed Marcus's sedan (provisional story answer), while the watcher escapes or leaves evidence behind.
- **On complete:** Objective 4; call Marcus with the finding.

### Objective 4 - Report back to Marcus
- **Location:** Safe House or a safe public location (TBD).
- **Goal:** Tell Marcus what Alex found and get his response.
- **Why:** Alex needs to confirm whether the surveillance connects to the harbor job.
- **Player action:** Call Marcus after reaching a safe location; no need to bring the watcher to the safe house.
- **3D:** Alex, phone UI; Marcus remains voice-only unless a later scene is approved.
- **Triggered events:** Marcus confirms the watcher is likely connected to the gang, but deflects questions about what he took. The mission closes on the fact that the safe house may no longer be safe.
- **On complete:** Mission success and ending scene.

## 7. Character dialogues
**Scene 1 - Morning call**
- ALEX: "That car's been out there since last night."
- MARCUS: "I know. Last night's incident brought attention we didn't need."
- ALEX: "Who is watching the house?"
- MARCUS: "Find out. Keep your distance, and don't bring them back here."
- ALEX: "You know who they are."
- MARCUS: "I know who might be looking. I need proof before I say more."

**Scene 2 - Observation**
- ALEX: "Someone's keeping tabs on this place."
- ALEX: "Let's see where they go."

**Scene 3 - Report call (draft; content depends on approved reveal)**
- ALEX: "I found the trail. It leads back to the people from the harbor."
- MARCUS: "Then they know where we are."
- ALEX: "What did you take, Marcus?"
- MARCUS: "Not over the phone. Get clear of the house."
- ALEX: "You keep saying that."
- MARCUS: "Because this time, I mean it."

## 8. Gameplay events and encounters
| Event | Trigger | Behaviour | Counter-play | 3D |
|---|---|---|---|---|
| Long-term parked vehicle | Opening | Vehicle is placed near the property and presented as suspicious | Observe before approaching | Existing vehicle model or `[NEW]` watcher car |
| Watcher reaction | Player approaches too closely or blocks the vehicle (proposal) | Watcher leaves; does not attack | Keep distance, follow discreetly, recover the route from clues | Watcher vehicle, ambient traffic |
| Investigation trail | Objective 2 complete | Clues guide the player through exploration and driving | Search likely route/stops; no combat required | City props and street environment |
| Gang connection | Trail completed | Evidence points to the gang from Mission 2; exact proof TBD | Report from a safe location | Gang character/vehicle models if shown |
| Police / wanted | Ordinary world rules | Standard wanted and arrest behaviour only if player causes a wanted event | Lose wanted level; police never damage Alex | Existing police assets |

## 9. Success conditions
1. Alex calls Marcus after noticing the vehicle.
2. Alex investigates the parked vehicle without forcing a confrontation.
3. Alex follows the resulting clue and finds evidence about who is watching the property.
4. Alex reports the finding to Marcus from a safe location.
5. Mission ending confirms the safe house is compromised or under observation.

The identity/allegiance reveal and exact final state are provisional and require owner approval before implementation.

## 10. Failure conditions
| Condition | Result | Retry point |
|---|---|---|
| Alex dies | Mission Failed; standard respawn and mission retry | Latest investigation checkpoint (proposal: after finding the vehicle clue) |
| Alex is Busted or Wasted | Mission Failed; wakes at police station under the established police flow | Latest investigation checkpoint |
| Watcher escapes before Alex obtains the first clue | Lead becomes unrecoverable for this attempt; mission fails cleanly | Restart at Safe House with the watcher vehicle present |
| Alex alerts the watcher by approaching too closely (if stealth alert is approved) | Watcher leaves early; mission fails with clear feedback | Restart at Safe House with the watcher vehicle present |

No combat is required. Mission-critical clues are restored on retry; they are never silently lost. Exact alert/fail tuning is TBD.

## 11. Mission ending
**Provisional ending:** Alex confirms the watcher is connected to the gang from the harbor job and calls Marcus from away from the safe house. Marcus tells Alex not to return until he has checked the property. Alex asks again what Marcus took; Marcus refuses to answer over the phone. The mission ends with Alex away from home and the central theft mystery unresolved.

This ending advances the surveillance threat but does not identify the unknown caller or reveal the package contents. The watcher identity and whether Alex relocates are open design decisions for owner review.

## 12. Rewards
- Cash: TBD; no amount is set by the outline.
- Items / vehicle: none specified.
- Knowledge: evidence that someone connected to the harbor incident is watching the safe house (provisional).
- World change: safe house is treated as compromised for the next story beat (provisional; implementation not specified).
- Reputation / unlocks: none specified.

## 13. Connection to the next mission
- **Threads carried into this mission:** the unknown caller's identity; the package's contents; what Marcus took; the likely gang surveillance of the safe house.
- **This mission resolves:** who was watching the property, subject to owner approval; it should establish the immediate danger without resolving the caller or package mystery.
- **Next hook:** Marcus's refusal to explain what he took creates the next mission's reason to press him or investigate the stolen item. The next mission, its location, and its giver are not yet designed.
- **Player state:** Alex finishes away from the safe house, with the Mission 2 cash and vehicle state carried forward. Any relocation, reward, or new contact remains TBD.
