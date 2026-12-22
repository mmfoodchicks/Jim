# 14 The twelve missing animals (2026-12-22)

All twelve animals that the design documents name and the game lacked now live in the
world. Two of them do something new for a colony: one gives milk, one carries loads.
Nothing here was built or played in Unreal. "Ours" marks a number the documents do not give.

## What a player notices

| Animal | Where | What it does |
|---|---|---|
| Pebble Skitter | Basalt, craters, high rims, dunes, canyons | Up to twelve "pebbles" lie still. Step among them and the whole swarm scatters. |
| Gleam Larver | Meltline, wet lowland | One sharp snap away, then it digs in. Step well back and it comes up again after 25 seconds. |
| Basin Treader | Cold basins, plains | Herds of 2 to 6 walk one slow circuit. Good meat, hide and big bone. |
| Milkbladder Herdling | Meltline, plains | Herds of 4 to 10. Walk up without running and press F for milk, about once a day each. The young give none. |
| Bone Lantern | Everywhere | Dark and nearly still by day. At night a cold blue light that drifts to carrion. |
| Latchfin Mites | Wet lowland | A patch hops onto large grazers and mounts. A tame animal gets upset, a Herdling gives no milk. One hit clears it. |
| Crackrunner | Thermal cracks, also basalt, meltline and wet basins | Crawls. Chased, it curls into a hoop and rolls: fast downhill, poor uphill. |
| Tetherback Packgrazer | Basalt, craters, not at the outermost rim | The pack animal, see below. |
| Needle Maw | Moss fields, cold basins, beside herds | A ring of needle tips in the ground. A footstep inside and it stabs everything in the ring once (22 damage, sometimes a bad bleed), then it is gone. Creep across or walk around. |
| Drift Stalker | Dunes, inner plains | Hunts alone. The longer it runs straight, the faster it gets, past a sprint. A sharp turn spills the speed. Its bite can break a leg and slows animals. |
| Glassjaw Cluster | Thermal cracks, canyons | Three to five chains of small jaws. The more of them are on you, the harder each bites (6 up to 12). Kill about half and the rest run for 20 seconds. |
| Silt Hounds | Wet lowland, at the pools | Three to seven lie in the mud with only their backs showing. Come within 7 m of one and the whole pack rises. They nearly keep up with a sprint for three seconds, then a walking person is faster. |

**The pack animal.** Tame it like a Courser: crouch, fodder in the pack, seven feeds at
least 8 game hours apart. It cannot be ridden. F takes or drops its lead, and it follows
at a walking person's pace. Crouch and F loads your materials while there is room
(180 kg); with nothing left to load it empties the packs into a depot within 10 m, or
gives them back. It tears loose when it panics. If it dies the
load lies around the body.

**Milk** (`FOD_HERDLING_MILK`): 220 kcal and 350 mL, turns after 13 hours. The first milk
brings a field note: three grain and one milk boil into two bowls of porridge at a
Cookfire, with no brine. It is carried in a gourd pouch until it has a model.

**Missions.** Five new ones: fetch milk, thin out Crackrunners, break a hound pack, study
a Bone Lantern, study a Tetherback.

## Decisions

- **Biomes, depth and group sizes** are the documents'. An animal whose depth starts
  further in is missing near the rim. Two group sizes are ours: skitter swarms stop at
  12 (documents: 18), because every one counts against the cap, and one Glassjaw body is
  a chain of 16 jaws, so a group is three to five bodies.
- **The new animals come on top.** Every older animal keeps at least 93 % of its former
  numbers. Around one player at night 15 to 32 animals are alive on average, 88 in the
  fullest of 56,000 tested spots. The cap of 90 stays. Several players far apart can
  reach it; then the next groups wait until there is room, as before.
- **Traps are set where somebody walks.** Needle Maws and mites lie 20 m from a herd's
  feeding ground, hounds at the rim of a pool. Placed at random, hardly anybody would meet them.
- **The Needle Maw is rooted** (speed 0 in the newer table) and spares villagers, who
  cannot see it coming. It feels footsteps only: not a crouch, not a person in a saddle.
- **What goes on the pack animal:** materials, parts, fuel, seeds, hides, raw meat. Tools,
  weapons, medicine, water and ready food stay with you, so one key press never strips you.
- **Saved** (v16): the tame Tetherback, its load and how far the load has spoiled. Not the lead.
- **Milk comes from the living animal only**, not from the body.
- An animal that is led or walks a circuit now notices when it is stuck and goes around.
- Raw hide instead of grazer hide from the Tetherback, because grazer hide has no use yet.

## Where

One class per animal in `Wildlife/QRWildlife_*`; numbers and decisions in
`QRFaunaTraits.h` (habits) and `QRFaunaCells.h` (placing), both tested without Unreal.
Who lives where: `qr_seed_fauna_rules.py`. Bodies and clips: `qr_import_wildlife_rigged.py`,
`qr_wildlife_motion.py`. Milk, recipe, field note and missions: `qr_append_fauna_rows.py`.

## Open

- No rope and no pack frame are drawn on the Tetherback. No window to pick single stacks.
- The Needle Maw and the hounds rise by moving the whole body; there is no strike clip.
- No voices of their own: the shared pack sound, pitched by weight.
- Colonists do not milk, lead or load. No pens, no breeding.
- Who was milked is not saved. A herd that comes into view has milk in about four of ten.
- 28 animal parts are in no recipe and no study. Most come from older animals; of the new
  ones it is buoyant sacs, mineral teeth and the two largest bones.
- The older animals still show "Forest" as their home in the journal.

## Checks

- The last commit plus only this job's files went through the offline check: 412 sources, name
  clashes and linking included, 0 errors. The same files are clean as a shipping build. That check
  uses stand-ins for the engine, so it is not a real build.
- Tests: all 60 in C++ and 16 of 17 in Python pass. `test_scene_materials` already fails on the
  last commit, because its stand-in for the editor lacks one function.
- New: `fauna_traits` (habits), `fauna_cells` (placing), `test_fauna_rosters` (biomes, group
  sizes, rarity, the cap of 90).

## Check in the editor

Run `qr_update.py` first (it imports the twelve bodies, the fauna rules and the tables), then restart.
`qr_wildlife_setup.py` bakes extra feeding and resting clips for four of the twelve. It needs Blender
and can wait: without it they stand while they feed.

1. `qr.FaunaStream.Log 1`, new survival world, walk 1 km inward. The log names new animals,
   and none stand in the air, sink or slide.
2. New creative world: take each of the twelve from the item browser and set it down with G.
   The Needle Maw shows only its tips. A Silt Hound rises at once when you stand this close; get
   away, and some 15 seconds later only its back shows. Shoot both while they are down.
3. Walk up to a Herdling, F twice: milk, then "No milk yet". Cook the porridge.
4. Tame a Tetherback (`QRAdvanceTime 8` between feeds). Lead it over a slope and around rocks
   and a wall. Load it, unload it at the depot, save with a load on its back, load the game.
5. Needle Maw: creep over the ring, then walk over it. Lead an animal across.
6. Silt Hounds at a pool in the wet lowland: walk in, then sprint away. They fall behind within
   five seconds. Drift Stalker: run straight, then turn hard.
7. Hold V on several of the twelve: each has its own journal text.
8. With a guest: milk, take the lead, load, get stabbed. The guest sees the same bodies rise and sink.

## Review (Fable) and what was fixed

- An animal you had begun to tame was let go with its herd when you walked home between
  two feeds. It stays now, like a tame one.
- Beside a depot the pack animal only ever unloaded. It loads first while there is room.
- Silt hounds could settle on dry land because the pools stream in later. The pack now
  waits for the ground around it.
- A drift stalker's bite broke a leg even when a shield or a guard stopped it.
- The journal promised that the Basin Treader's herd can be found further along its
  circuit. It starts at the same place each time you meet it, so the sentence went.
- The pack load is saved as a whole inventory: wear, water, rounds and fitted parts stay.
