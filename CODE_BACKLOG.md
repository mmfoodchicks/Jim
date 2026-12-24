# Code still to write (22 December 2026)

The user's order, 2026-12-22: **code the whole game first, art later.** Art that
is missing goes on [ART_NEEDED.md](ART_NEEDED.md) and code uses a stand-in.

This list comes from reading the Master GDD v1.5 chapter by chapter against the
code. "Nothing" means no code at all, not "untested". Everything built since the
user's last Unreal build is type-checked offline only.

Marks: `[ ]` not started, `[~]` being built, `[x]` in the code (not yet played).
When a line changes, update it here in the same commit.

## 1. Player and weapons

- [x] 1.1 **Aiming down the real sights**, with raise time, sway, red dot and a melee guard (report 16).
- [x] 1.2 **Each gun keeps its own jam and magazine**; a crafted gun starts empty.
- [x] 1.3 **Stance and noise on the HUD**, one noise rule for animals and raiders (report 15).
- [x] 1.4 **Character creator**: name, how people speak of you, build, skin, clothes and gear on a turning figure; the Wash Stand changes it later (report 30). More heads, hair and a feminine kit are on the art list.
- [x] 1.5 **Sleeping in co-op**: everybody lies down or says yes, a blow wakes everybody (report 29).
- [x] 1.6 **Reaching into a backpack takes time** with danger near, and a fight interrupts it (report 29).
- [x] 1.7 Half-chopped trees and half-butchered bodies are saved (report 32).

## 2. World and exploration

- [x] 2.1 **The map**: your own sheet on M, pins, a Map Board, scouts who report, places people tell you about (report 18).
- [x] 2.1b The late-game HUD map: the Map Eyepiece (report 30).
- [x] 2.2 **Locked wreck compartments**: 20 rooms in nine wrecks with pry bar, torch, power and rope, behind some of them bad air, contamination, cold or radiation, and the sealed suit against it (report 22).
- [x] 2.3 **Weather that matters**: signs, harm in the open, roofs, guns, sight, beds, walls, the grid, scouts; saved, and guests have it too (report 24). People go under a roof, everybody sees less, a storm holds scouts up (report 33).
- [x] 2.4 **Remnant sites as places**: four a world, each about 60 m across, with spots behind dangers, a level from asleep to overclocked, the named Still Choir and Cinderjaw Engine, and who holds a site: garrison, cleared, your relay, taken back, burned (report 28).
- [x] 2.5 **World edge**: dust and wind that get worse towards the rim, a wall nobody passes, and nobody falls out of the world any more (report 32).
- [x] 2.7 **Caves you can walk into**: eight a world, ore in the walls, a roof that creaks and falls, timber frames, falls to dig away, bad air, something at the far end (report 35).
- [x] 2.8 **Light to carry**: a resin torch in the hand, a headlamp in the pack, switched with L, seen by others (report 36).
- [x] 2.9 **32 notes to find**, readable in the journal, and **the side a hit came from** on the screen (report 37).
- [x] 2.6 A way on foot from the start to every depth and every kind of land is looked for when the world is made (report 32).

## 3. Food, plants and animals

- [x] 3.1 **The twelve missing animals** live in their biomes, each with its own habit; herdling milk, a pack animal on a lead, five missions (report 14).
- [x] 3.2 **Crops you can see growing** (report 15). The potato borrows a plant.
- [x] 3.3 **Poison that differs per world**: six poisons and parasites decided by the world, doses that add up, tasting, bench tests, four sicknesses with a cure each, a colony that eats what it knows (report 20).
- [x] 3.4 **Keeping food**: drying rack, sealed crate, cold store on the power grid (report 20). Porters hang food that would spoil and take down what is dry (report 21).
- [x] 3.5 **Predator pressure**: noise, light, meat, food and livestock draw packs to the camp at night (report 25 B).
- [x] 3.6 **Livestock**: pens, trough, waterer, pit, catching with a full trough, trust, sickness, milk, eggs, young, farmers who look after it all (report 25 C).
- [x] 3.7 **Elite animals**: six animals and a plant deep in the map, one per territory and for good (report 25). Bodies of their own are on the art list.
- [x] 3.8 **Herds that walk their routes** (report 25 D) **and a dog that defends you**: guards a person or a spot, fights hunters and raiders, is knocked down instead of killed, works for guests (report 25 E).
- [x] 3.9 **Uses for animal parts**: all 37 have one. Hides and parts stand in for raw hide, sinew, bone, glass and more; wax from marrow, arrows from teeth, vanes and sacs, Shell Vest and Shell Shield, Ironstag Cuirass, Wisp Cloak (report 26 D).

## 4. Colony and defence

- [x] 4.1 **Watch posts, safe room, rally point, ammunition locker, gate**, used by guards, militia and people who hide (report 23). Gun nest, sentry turret and the change of guard at dusk and dawn are in as well. No traps, on purpose.
- [x] 4.2 **Raids that choose**, break in, steal and run, with a report afterwards (report 23). Left: climbing, fire, explosives.
- [x] 4.3 **Jobs that do work**: hunter, researcher, engineer and cook (report 21), scouts (report 18).
- [x] 4.4 Skill, tiredness and mistakes at work (report 21).
- [x] 4.5 **Splinter groups** when morale collapses, and the Collapse ending (report 31). Refusing, giving notice and leaving are in report 21.
- [x] 4.8 **People find their way** round walls, rocks and whole camps, and through doors and gates (report 33).
- [x] 4.6 **Depots by kind**, sorting by porters, deliveries by shortage (report 21).
- [x] 4.7 **Heads that act between directives** (report 21).

## 5. Factions and story

- [x] 5.1 **Trade and trust at camps**: an envoy at the edge of each camp that talks, barter by value, trust in words, aid and trade (MQ_017).
- [x] 5.2 **The 24 faction contracts**: offered at the gate, by couriers and by our own people; paid off the camp's real shelf; treaty, bell, border and broken word stay; steps on the map (report 27, part three).
- [x] 5.3 **Refugees**: one group at a time at your camp, take them in or send them on (MQ_022).
- [x] 5.4 **Outposts that stand and fall**: up to eight posts around the capital; each lost one makes raids rarer or smaller (MQ_023).
- [x] 5.5 **The beacon and the Rescue ending** (MQ_024).
- [x] 5.6 **The Escape Craft and the Escape ending** (MQ_025): three ship parts, two hours of fitting each, a dawn beside it (report 17).
- [x] 5.7 **The Root Cause ending**: 19 leads to Obscura, then All at Once: up to three sites held together, people at the relays, a storm, other camps, three ways (understand, provoke, quiet), failure that can be tried again, three closing pages (report 28, sections 7 and 11 to 14).
- [x] 5.8 **25 side quests and 12 repeatable mission kinds** (report 27).
- [x] 5.9 More of the 124 leader requests as the systems they name appear. 110 run (machines serviced, spare parts, prisoners, supply runs, more crops, a seed vault, newcomers); the other 14 have a reason each in `Audits/2026-12-21/leader_directives_coverage.md`.

## 6. Crafting and items

- [x] 6.1 **Travois and drag sled** (report 15). Colonists and animals do not pull them yet.
- [x] 6.2 **Polymer Vat and Remnant Printer**, with the stabilizer (Inverter Module) the printer needs (report 26).
- [x] 6.3 **Taking items apart** at four benches (GDD 20.8), tested so that no round gains anything (report 26). Colonists do not do it on their own yet.
- [x] 6.4 **Smoke, EMP and cryo arrows** do what their name says (report 26 C), and **cartridges** are rough, good or match (report 26 E).
- [x] 6.5 **Power leftovers**: panels and spires want open sky, one overview of every grid (crouch and F), a slept night runs on the grid (report 26 F). No cables are drawn.
- [x] 6.6 Saddle, harness, pack frame, reins, calm band, hoof pads, hobble kit; the respirator and barding for animals work; whistle on H (report 25 C).

## 7. Co-op and saving

- [x] 7.1 **Numbers on every item move of a guest**, so nothing doubles or vanishes on a bad connection (report 29).
- [x] 7.2 **No autosave in a fight, just after damage or mid-move**; every 3 minutes otherwise, the last eight kept in turn and listed in the main menu (report 29).
- [x] 7.3 Guests: sprint that agrees with the host, woods and plants round a guest far from the host, "Somebody else was first." (report 29).

## 8. Opening and terrain

- [x] 8.1 **The full escape-pod scene** (MQ_000): you wake inside, lid, kit bag, bleeding, daylight, flares, reload in the middle (report 34).
- [ ] 8.2 Real terrain (Landscape import) and World Partition. Needs an Unreal build to prove anything.
- [ ] 8.3 ATLAS held terminal: parked by the user.
- [x] 8.4 **The ship's people, stations and lockers** (Track B of `PROLOGUE_DESIGN.md` 11.4). Eleven people who talk, fourteen stations that check what you do, lockers, range, strike pad (report 45). Found on 23 December: the director passed the whole assessment by itself, because nothing of this existed.
- [x] 8.5 **Your cradle on the ship and the fall** (Track C, 11.5): you lie in 614, see the stone come and fall to the moon, all in stand-in shapes (report 46).

## 9. The last sweep of the design texts (23 December 2026)

Details, sources and proposals: `Audits/2026-12-22/38_last_sweep.md`.

- [x] 9.1 (report 44) **Difficulty**: a difficulty setting.
- [x] 9.2 (report 44) **Lying prone**: lying prone.
- [x] 9.3 (report 44) **Downed in co-op, lost days**: co-op downed state: a team-mate gets you up, bleeding out, and a lost day when all are down.
- [x] 9.4 (report 44) **Changing the keys, controller**: changing the keys, and playing with a controller.
- [x] 9.5 (report 44) **The Director's guard**: Imrie never sends anybody himself: the Concordat's anger is counted and read by nothing.
- [x] 9.6 (report 44) **Dangerous country**: dangerous country is only dangerous when the weather is bad.
- [x] 9.7 (report 44) **Wrecks picked clean**: others reach the wrecks first: sites get picked clean as days pass.
- [x] 9.8 (report 44) **Spare magazines**: spare magazines are not things.
- [x] 9.9 **Water for the colony**: the colony never needs water. (report 39)
- [x] 9.10 **Traits and former trades**: personal traits and former trades of colonists. (report 40)
- [x] 9.11 **What the camp stands for**: what people believe in, and what the camp stands for, has no effect inside the camp. (report 40)
- [x] 9.12 **Conditions of heads, memorial**: a leader's bad days: the named leader conditions. (report 40)
- [x] 9.13 **Illness that spreads, sickbed, latrine**: sickness does not come from dirt, crowding or a sick neighbour, and there is no sick room. (report 39)
- [x] 9.14 **Homes that differ**: housing is a yes or no: no better beds, no comfort. (report 39)
- [x] 9.15 **People to find, people drawn to the camp**: no people out in the world to find, and nobody drawn by a camp that does well. (report 40)
- [x] 9.16 **Small studies: a choice of three**: small studies are a fixed shop list, not a choice of three. (report 40)
- [x] 9.17 **Camps with people in them, the capital and Imrie**: other camps and the capital are empty: nobody lives in them, nobody defends them. (report 41)
- [x] 9.18 **Prisoners, captives, commanders**: prisoners, captives to free, people who surrender, commanders to capture or win over. (report 41)
- [x] 9.19 (report 42) **Stairs, ladder, better walls in place**: no stairs or ladder for the upper floor, and no piece can be upgraded.
- [x] 9.20 (report 42) **Wear and breakdown of machines**: machines, benches and power pieces wear and break down (maintenance debt).
- [x] 9.21 (report 43) **Routes between depots, animals in harness, cart**: nobody hauls between distant places by themselves.
- [x] 9.22 (report 43) **Trial beds, more crops**: only two crops: trial beds for unknown plants, then growing the safe ones.
- [x] 9.23 (report 43) **Five plants, three that act**: five plants of the design do not exist, and three existing ones do not do what they should.
- [x] 9.24 (report 41) **Posts that wake again, camps that found, move and join**: other camps do nothing to each other and never move, grow a second place or dig in.
- [x] 9.25 (report 43) **Four more kinds of place**: four kinds of place are never put in the world: rover bay wreck, comms relay, pod banks, abandoned structures.

Left out on purpose: body temperature (user: "Later"); camps that raid each other (user, 2026-12-10).

## 10. After the first play test (from the review of the decisions, 2026-12-24)

Do not start these before the user has played and says so.

- [ ] 10.1 **Rations, theft and favoritism in the camp**: LD_CIVIC_004 The Fair Share Problem, LD_FARMER_010 Dry Day Rationing, LD_CIVIC_007 Justice After Theft, COND_FAVORITISM. Needs quarrels between two people first. (DECISIONS L1, C11)
- [ ] 10.2 **Remnant barrier**: the top wall of the design (T6, 5600 HP), a reward for clearing Remnant sites. Needs its model. (DECISIONS B4)
- [ ] 10.3 **Engine cart, then a rover**: the design's line is hand carry, sled, engine cart, rover. Needs vehicle models. (DECISIONS W5)
