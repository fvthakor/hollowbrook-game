# Mission M001 - The Wrong Delivery

> Rewritten 2026-12-09 from the owner's new story (Alex Carter / Marcus Reed / Neon Bay). Replaces the earlier Rook / Marcus Vale draft.
> Lines marked **[ADDED]** are logic or mystery patches added to the owner's text. Everything else is the owner's story, reorganised into the 13 MDD sections.
> Built in game (2026-12-09): names, objectives, dialogue, voice, worker NPC (talk first, runs when the gang arrives), non-blocking phone-call screen (drive call + escape call), 38 s skippable opening cutscene with title card. Models from polyfork.dev: Marcus = `poker-pro`, worker = `construction-worker` (hi-vis), car = `boxy-sedan-70s` (dark blue), coach = `city-bus` (leaves in the cutscene), package = `tool-case`. Gang members on foot are built: when a gang car skids up next to you on foot, its crew (2 per car, casino-security and outlaw models) piles out and runs you down at 5.6 m/s; sprint (10 m/s) or get into a car and they give up. Marcus now waits on the porch outside the safe house: press F to hand him the package (4 lines), he carries it in, you follow for the payment scene. **Post-pickup rework (2026-12-09):** the package now sits on the Warehouse 12 loading dock beside the parked car; lifting it triggers Marcus's warning call ("They're coming, get out!") and the gang cars spawn ~190 m up the avenue (12-15 s head start). No police during the gang scene; the handover stays locked while wanted > 0 ("Lose the cops first"). Police never hit you: cruisers stop 7 m (in a car) / 15 m (on foot) short. In a car: officers walk up, open the door, drag you out, WASTED. On foot: officers get out and arrest you, BUSTED. Both = MISSION FAILED and you restart at the last checkpoint (parking lot with keys before the harbor; Warehouse 12 dock with the package and car beside you after pickup). Walk speed 5.4, sprint 10 m/s. **Flow trim (2026-12-09):** no bus-station ring (the first marker is Marcus); Marcus waits inside the safe house and hand-over, payment and the unknown call are one scene. Walk 6.2 / sprint 11.5 m/s, gang runners 6.8 m/s.

## 1. Mission information
| Field | Value |
|---|---|
| Mission ID | M001 |
| Name | The Wrong Delivery |
| Chapter | Chapter 1 - New Beginnings |
| Type | Introduction / Exploration / Driving / Delivery / Escape |
| Difficulty | Easy |
| Duration | 10-15 min |
| Start | Central Bus Station |
| Main destination | Old Harbor Warehouse (Warehouse 12) |
| Final destination | Safe House |
| Main character | Alex Carter |
| Supporting character | Marcus Reed |
| Reward | $500 |
| Time of day | Late afternoon (warm coastal sunset) -> night at the end |
| Objectives | 8 |

## 2. Story background
Alex Carter, 27, arrives in Neon Bay for a fresh start after leaving his old life behind. He has limited money, one travel bag, no car, no home, no reputation, and one contact: **Marcus Reed**, an old acquaintance who has lived in the city for years. Before the trip Alex called Marcus and asked for work. Marcus promised to arrange something.

Marcus offers a $500 delivery. He will not say what is in the package or who owns it. It becomes Alex's first touch of Neon Bay's criminal underworld.

**Mystery ledger**
| Known to player | Suspected | Hidden (paid off later) |
|---|---|---|
| Marcus will pay $500 for a pickup and drop | Marcus knew the job was dangerous | **[ADDED]** The package was taken from the gang's own shipment. The "worker" at Warehouse 12 is Marcus's inside man |
| Gang says "That's ours!" | The car and the address are not Marcus's | **[ADDED]** The gang found the theft and tracked the pickup. Marcus guessed they would come, not when |
| Unknown caller says the package belongs to them | The caller is the gang boss | Caller identity is revealed in a later mission |
| Marcus avoids eye contact at the end | Marcus is hiding what is inside | Contents are not revealed in M001 |

**Logic patches [ADDED]**
1. *Why Alex?* Nobody in Neon Bay knows his face. The gang watches Marcus's regular helpers.
2. *Why a borrowed car?* The sedan is not registered to Marcus, so the gang cannot trace the car back to him.
3. *How does Marcus get to the safe house first?* He leaves the harbor job to Alex, takes a cab straight there, and texts the address during the escape.
4. *Why does the worker hand over the box so easily?* He is paid by Marcus and vanishes when the gang arrives (never seen again in M001).
5. *Why does the gang arrive after the pickup?* They are tailing the worker's phone. They arrive about 20 s after Alex lifts the box.

## 3. Starting location
- **Central Bus Station.** Bus terminal, waiting area, taxi parking, street vendors, benches, nearby shops, pedestrians, main city road.
- Player: Alex, on foot, travel bag, limited cash (HUD shows $0 until payment unless the owner sets a start value), no weapons, wanted level 0.
- Sky: late afternoon, palm trees, distant skyscrapers.

Other mission locations: **Public Parking Area** (parked cars, security booth, streetlights, entrance, commercial buildings), **Old Harbor Warehouse** (containers, warehouse buildings, loading areas, cargo trucks, harbor water, security lights, abandoned vehicles), **Safe House** (small house: entrance, living room, bedroom, kitchen, garage, driveway, quiet residential street).

## 4. Characters involved
| Character | Role | Motive | Secret | 3D model |
|---|---|---|---|---|
| **Alex Carter** (27) | Protagonist. Independent, confident, practical | Find work, build a new life | None yet | `characters/hero.glb` |
| **Marcus Reed** (34) | Supporting. Friendly, secretive, street-smart, well connected | Get the package to the safe house without being seen | Stole it from the gang; knows the risk | `characters/marcus.glb` (polyfork poker-pro) |
| **Warehouse worker** | Hand-off contact | Take Marcus's money, hand over the box | Marcus's inside man **[ADDED]** | `characters/worker.glb` (polyfork construction-worker) |
| **Gang members** (2 cars, 4 men) | Hostile. Aggressive, suspicious | Recover the package | Linked to the package's real owner | `characters/gang_a.glb` (polyfork casino-security-officer), `gang_b.glb` (outlaw); cars `vehicles/muscle_car_*`, `vehicles/pickup_truck_*` |
| **Unknown caller** | Mystery voice. Warns and claims | Mark Alex | Identity hidden | phone only |
| **Pedestrians / traffic** | Ambient | - | - | `characters/npc_shopper.glb`, `vehicles/city_taxi_*`, `hatchback_*` |
| **Police** | World law | Arrest, impound | - | `characters/npc_police.glb`, `vehicles/police_cruiser_*` |

Mission vehicle: **used dark-blue sedan, fuel 75 %, owner unknown** -> closest polyfork model `vehicles/wedge_coupe_*` or `hatchback_*` painted dark blue `[NEW: sedan]`.

## 5. Mission introduction and cutscene
Location: Central Bus Station. Late afternoon. Skippable.

| # | Shot | 3D components | Action |
|---|---|---|---|
| 1 | Wide establishing | bus, palm trees, street lamps, skyline, traffic | Bus arrives, passengers leave |
| 2 | Medium on door | bus, `hero.glb` | Alex steps out with his travel bag |
| 3 | City sweep | palm trees, vehicles, shops, warm sunset | Alex looks around, takes in the city |
| 4 | Two-shot | `hero.glb`, Marcus | Marcus spots and approaches him |

Dialogue (owner script):
- MARCUS: "Alex! Over here!"
- ALEX: "Marcus! It's been a long time."
- MARCUS: "Welcome to Neon Bay. How was the journey?"
- ALEX: "Long. I'm just glad to finally be here."
- MARCUS: "Come on. Let's get out of here."
- ALEX: "First, tell me. Do you have any work for me?"
- MARCUS: "Actually, I might have something."
- **TITLE CARD:** THE WRONG DELIVERY

## 6. Detailed objective-by-objective sequence

### Objective 1 - Meet Marcus
- **Location:** Central Bus Station -> parking entrance.
- **Goal:** find Marcus near the parking entrance.
- **Why:** Marcus wants to talk away from the busy terminal.
- **Player action:** Alex gains control, explores, approaches Marcus (marker ring on Marcus), press F.
- **3D:** `hero.glb`, Marcus, benches, vendors, taxis, `props/street_lamp.glb`, `props/trash_can.glb`.
- **On complete:** interact with Marcus -> Objective 2.

### Objective 2 - Accept the delivery job
- **Location:** Bus Station Parking Entrance.
- **Story:** someone needs a package collected from the old harbor and brought to a residential address. $500.
- **Player action:** listen, accept (dialogue scene 2).
- **On complete:** Alex accepts -> Objective 3.

### Objective 3 - Collect the vehicle keys
- **Location:** Public Parking Area.
- **Story:** Marcus walks to an older sedan and gives Alex the keys. **[ADDED]** They swap phone numbers so Marcus can call during the drive.
- **Vehicle:** sedan, dark blue, used, fuel 75 %, owner unknown.
- **3D:** sedan, parked cars, security booth, streetlights.
- **On complete:** Alex has the keys -> Objective 4. Other cars stay locked until this point **[ADDED]**.

### Objective 4 - Drive to the Old Harbor
- **Location:** city roads. **Goal:** reach Warehouse 12.
- **Environment:** residential streets, downtown intersections, commercial buildings, traffic signals, moving vehicles, pedestrians, coastal boulevard, industrial roads.
- **Optional:** explore streets, gas station, a shop, alternate routes, radio.
- **Phone call:** Marcus checks in (scene 4).
- **3D:** sedan, traffic, `props/traffic_light.glb`, `props/traffic_cone.glb`, `props/tire.glb`, industrial props.
- **On complete:** Alex reaches the Old Harbor Warehouse entrance -> Objective 5.

### Objective 5 - Find the mysterious package
- **Location:** Warehouse 12.
- **Story:** Alex parks outside, enters the loading area. A worker approaches, points to a black package near the shipping containers.
- **Player action:** talk to worker, walk to the package, pick it up.
- **Story event:** as he lifts it, engines are heard outside. Two unfamiliar vehicles arrive, gang members get out and recognise the package.
- **3D:** warehouse, containers, black package `[NEW: package.glb]` (substitute: flattened `props/trash_can.glb`), worker, gang cars, security lights.
- **On complete:** package collected -> objective updates to ESCAPE FROM THE GANG.

### Objective 6 - Escape from the gang
- **Location:** Old Harbor.
- **Gameplay:** (1) reach the parked sedan, (2) enter it, (3) leave the warehouse area, (4) escape the gang, (5) reach the safe zone.
- **Phone call:** Marcus panics, sends the address (scene 6).
- **Rule [ADDED]:** the escape counts only after the gang has come within 60 m, then is lost (120 m+ for 12 s) or disabled.
- **3D:** sedan, `muscle_car_*`, `pickup_truck_*`, skid/spark effects, containers, abandoned vehicles.
- **On complete:** Alex leaves the harbor with the package -> Objective 7.

### Objective 7 - Deliver the package
- **Location:** residential district.
- **Story:** the area gets quieter. A small house at the end of a street. Marcus waits outside **[ADDED: arrived by cab]**. Alex parks, gets out, hands over the package, Marcus carries it in, Alex follows.
- **Rule [ADDED]:** if wanted > 0, the handover marker stays locked until police are lost.
- **3D:** house, driveway, streetlights, sedan, Marcus.
- **On complete:** package delivered -> Objective 8.

### Objective 8 - Receive payment
- **Location:** Safe House interior.
- **Story:** Marcus sets the package down, hands Alex $500. Alex presses him for answers. The phone rings.
- **3D:** living room, table, lamp, Marcus, phone prop.
- **On complete:** payment received -> ending.

## 7. Character dialogues
**Scene 1 - Meet Marcus (Objective 1)**
- MARCUS: "Come on. Let's talk somewhere quieter."
- ALEX: "Sure. What's the job?"

**Scene 2 - The offer (Objective 2)**
- MARCUS: "I have a small delivery job."
- ALEX: "What kind of delivery?"
- MARCUS: "Just a package. Pick it up from the harbor and bring it to an address."
- ALEX: "What's inside?"
- MARCUS: "Nothing you need to worry about."
- ALEX: "How much?"
- MARCUS: "Five hundred dollars."
- ALEX: "Fine. I need the money anyway."
- MARCUS: "Good. Let's get you a car."

**Scene 3 - The keys (Objective 3)**
- MARCUS: "Take this car. It should get the job done."
- ALEX: "Whose car is it?"
- MARCUS: "Don't worry about that."
- ALEX: "You always have something mysterious going on."
- MARCUS: "Just get the package and come back."
- **[ADDED]** MARCUS: "Put my number in your phone. I'll call when you're close."

**Scene 4 - Drive call (Objective 4)**
- MARCUS: "You on your way?"
- ALEX: "Yeah. I'm heading there now."
- MARCUS: "Look for Warehouse 12. Someone will be waiting."
- ALEX: "Got it."
- MARCUS: "And Alex?"
- ALEX: "What?"
- MARCUS: "Don't waste time. Just collect the package and leave."
- ALEX: "Understood."

**Scene 5 - Warehouse (Objective 5)**
- WORKER: "You're here for the delivery?"
- ALEX: "Yeah. Marcus sent me."
- WORKER: "Take that box."
- ALEX: "Is this the package?"
- WORKER: "Yes. Don't open it."
- ALEX: "I wasn't planning to."
- GANG MEMBER: "Hey! That's ours!"
- SECOND GANG MEMBER: "Stop him! Don't let him leave!"
- ALEX: "What the hell?"

**Scene 6 - Escape call (Objective 6)**
- ALEX: "Marcus, what the hell is going on?"
- MARCUS: "Just get out of there!"
- ALEX: "You said this was an easy delivery!"
- MARCUS: "I'll explain everything later. Just drive!"
- ALEX: "You better have some answers!"
- MARCUS: "Get to the address I sent you."
- (call ends)

**Scene 7 - Handover (Objective 7)**
- MARCUS: "You made it."
- ALEX: "I want some answers."
- MARCUS: "First, let's finish the job."
- ALEX: "Here. Take your package."

**Scene 8 - Payment and the call (Objective 8)**
- MARCUS: "Here's your five hundred."
- ALEX: "You owe me an explanation."
- MARCUS: "You got paid. That's what matters."
- ALEX: "Those guys weren't ordinary people."
- MARCUS: "Welcome to Neon Bay, Alex. Things aren't always what they seem."
- ALEX: "I don't want trouble."
- MARCUS: "Then stay out of other people's business."
- (phone rings, unknown number)
- UNKNOWN CALLER: "You have something that belongs to us."
- ALEX: "Who is this?"
- UNKNOWN CALLER: "We'll meet soon."
- **[ADDED]** UNKNOWN CALLER: "Ask your friend what he took." (the warning, matching the owner's note that the caller warns Alex)
- (call ends; Marcus avoids eye contact)

## 8. Gameplay events and encounters
| Event | Trigger | Behaviour | Counter-play | 3D |
|---|---|---|---|---|
| Ambient traffic and pedestrians | Always | Normal city flow | Drive carefully | vehicles, `npc_shopper` |
| Locked cars | Before keys | "Locked" prompt | Take keys first | any vehicle |
| Phone call 1 | Drive starts (Obj 4) | Marcus check-in | - | phone UI |
| Gang ambush | Package lifted (Obj 5) | 2 cars arrive at the entrance, gang on foot chases Alex | Run to sedan | `muscle_car_*`, `pickup_truck_*` |
| Phone call 2 | Leaving the harbor | Marcus gives the address | - | phone UI |
| Chase | Gang engaged (<60 m) | Cars pursue over the road grid | Outdrive, shortcuts, ram | gang cars |
| Wanted escalation | Crashes / carjack | Police cruisers pursue | Lose the cops | police assets |
| Final call | After payment | Unknown caller | - | phone UI |

## 9. Success conditions
1. Alex meets Marcus.
2. Alex accepts the delivery job.
3. Alex collects the vehicle keys.
4. Alex reaches the harbor.
5. Alex collects the mysterious package.
6. Alex escapes the gang.
7. Alex reaches the safe house.
8. Alex delivers the package.
9. Alex receives $500.

## 10. Failure conditions
| Condition | Result | Retry point |
|---|---|---|
| Alex dies | Mission Failed screen | Latest major checkpoint |
| Alex abandons the package (leaves it > 60 m, or leaves the car behind for good) | Mission Failed | Warehouse 12 checkpoint |
| Alex loses the package (destroyed / lost in water) | Mission Failed | Warehouse 12 checkpoint |
| Alex fails to escape the gang (caught, disabled) | Mission Failed | Warehouse 12 checkpoint |
| Alex destroys the assigned vehicle before delivery | Mission Failed | Warehouse 12 checkpoint |
| Busted / Wasted by police | MISSION FAILED banner, restart from the last checkpoint **[ADDED]** | Last checkpoint |

Checkpoints: after keys (Obj 3), at the warehouse (Obj 5), at the safe house (Obj 7). Failure shows the Mission Failed screen and offers Retry.

## 11. Mission ending
- Location: safe house exterior. Time: night.
- Alex walks outside and looks at the skyline. Traffic moves on the distant boulevard, city lights wash the coastal buildings.
- VO ALEX: "I came here looking for a fresh start. Maybe this city has other plans for me."
- Camera rises over the city at night.
- Banner: **MISSION PASSED - THE WRONG DELIVERY - +$500**

## 12. Rewards
- **+$500** cash
- First vehicle access (all cars unlocked)
- Safe House unlocked (home / save / respawn point)
- Marcus added to contacts
- Residential district discovered
- Story state: Alex now has a place to stay; Marcus is an important contact; the criminal organisation is introduced; the unknown caller becomes a recurring character; Alex is involved in the underworld.

Optional activities (no story effect): explore the bus station, talk to pedestrians, visit a shop, explore downtown, gas station, coastal boulevard, harbor surroundings, in-game radio.

## 13. Connection to the next mission
**M002 - Trouble at Home**
- Next morning Alex wakes at the safe house and notices a vehicle parked near the property for a long time.
- He calls Marcus. Marcus says last night's incident created a problem.
- Alex must find out who is watching the property.
- Type: Investigation / Exploration / Driving.
- Threads carried in: who the caller is, what the package is, what Marcus took **[ADDED]**, who sent the watcher (likely the gang tailing the sedan **[ADDED]**).

## Summary
Objectives 8 | Main characters 2 | Main locations 4 | Cutscenes 2 | Phone calls 3 (drive, escape, final) | Driving sequences 2 | Escape sequence 1 | Reward $500.
