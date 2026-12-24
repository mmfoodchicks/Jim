# 43 Rounds between depots, crops and plants, new places

On screen a round between two depots is called a **supply run**. This report and the code say round.

2026-12-23. Backlog 9.21, 9.22, 9.23, 9.25. Rules are tested, the code is type-checked offline.
Nothing here has been built in Unreal or played.

## 9.21 Rounds between two depots, animals in harness, a cart

**What a player gets**

- At a depot: "New run to another depot". Six lines, each turned on with a press: where to, what
  goes there, what comes back, how it is carried, who goes, start. Up to six rounds at a time,
  80 m to 3 km long. The panel shows where the porter is, what they carry and why nobody leaves.
- The porter fetches the sled or the animal, loads, walks, unloads, loads the other goods and comes home.
  Near a player they do it in plain sight, sled or animal behind them. Out of sight the way is a clock.
- Long rounds start in the morning, never with a storm on the way or raiders about. A storm holds
  them up out there.
- Robbers can wait on a leg of 300 m or more, more so when a camp that has something against us
  lies within 1.5 km of the line. They take 40 to 70 % of the load and hurt the porter.
  A player within 200 m keeps them away.
- An animal in harness pulls a sled or a cart. Lead it there, crouch, F. The same again unhitches it.
- Hand Cart (Camp Workbench, Metalwork 1): 260 kg, easier than a sled on the level, slow on slopes,
  caught by trees sooner.

**Numbers** (all ours; the design only says that distant hauling follows a route)

| | |
|---|---|
| One kilometre there and back with a full sled | 20 game hours |
| Three kilometres | 60 game hours |
| Pace in sight | 1.8 m/s, 38 % less with a full sled, 15 % less with an animal |
| Robbed on one leg | 2 % a km, plus 4 to 14 % near a hostile camp, 25 % at most, up to 48 % less with practice |
| Left behind | half of the food and of the medicine |
| An animal pulls | Courser 180 kg, Tetherback 280 kg, Dray 400 kg before it is at its slowest (60 %) |

**How it is wired**

- `QRRouteRules.h` (numbers, `Tools/Tests/route_rules.cpp`), `UQRRouteDirector` on the game mode, looked
  at once a second from `UQRMissionDirector::PublishBoard`. Orders 33 to 35 of `QRSettlement` through
  `Server_Order`. Guests read `Routes` and `Stores` on the colony board, because far depots are not
  replicated to them.
- `AQRNPCColonist::RoutePace` marks somebody on a round: they count as on a trip, so no other job takes them.
- `AQRDragSled::Team` holds an animal or a porter at the rope, `UQRMountHusbandryComponent::SetDrover`
  lets an animal follow a porter. The cart is a third row in `QRSledRules.h`.
- Goods lie in the pack, on the sled and on the animal all the time, so a save in the middle of a
  round keeps them. Saved (v16): `FQRRoutesSaveData Routes`.
- Data: `qr_append_routes_crops_items.py`.

**Check in the editor**

1. Two depots 300 m apart, one hauler, a drag sled beside the first. Set a round, watch it once on foot.
2. Walk 200 m away and back while they are on the way: they and the sled must stand where they should.
3. Save while the porter is out, load: the round goes on with sled and goods.
4. A Dray in harness with a cart, led and ridden, on a slope and between trees.
5. A guest sets a round to a depot far from them.

**Open**

- An animal that is fetched from a shut pen appears beside the porter, and is put back the same way.
  After a load in the middle of a round it is not put back but stays near the depot.
- Out of sight the way is a straight line, across water as well.
- The cart is the drag sled on two cylinders.

## 9.22 Trial beds and more crops

**What a player gets**

- Eight foods grow in a bed: tubers and potatoes as before, and reed grain, lantern berries, meltpod gel,
  nullmint, mawcap and rustcap. One piece is the seed.
- Sow with the food in your hand (F on a bare bed, crouch and F on a planted one) or from the depot
  panel, which lists every food in stock that grows and says what it would replace.
- A wild food that nobody has tasted or tested is sown as a trial. The bed gives one piece when it is
  ripe, and everybody is told what the food does. A poison that no fire takes out is not sown again;
  anything else stays in the bed and gives a full crop from then on.
- A trial dusts the beds within 15 m until it is ripe. Potatoes suffer from that.
- Reed grain, meltpod and mawcap grow a quarter faster with water in reach and a fifth slower without.
- F on a ripe bed picks it. Until now only a farmer could.

**Numbers** (ours; the encyclopedia, Farming 4.5, asks for a quarantine plot and sterile zones)

| Crop | Hours | Pieces, on a tuber's 4 | Water |
|---|---|---|---|
| Lattice Tuber, Potato | 72 | 4 | no matter |
| Reed Grain | 84 | 7 | wanted |
| Lantern Berry | 60 | 12 | no matter |
| Meltpod Gel | 84 | 6 | wanted |
| Nullmint | 96 | 4 | no matter |
| Mawcap | 96 | 4 | wanted |
| Rustcap | 72 | 8 | no matter |

**How it is wired**: `QRCrop::Crops`, `Pace`, `TrialSpores` in `QRCropRules.h` (test `crop_rules.cpp`);
`AQRFarmPlotActor::CycleHours`, `Pieces`, `SettleTrial`; `UQRFoodLore::Prove`; the order `Sow` carries the
food as its record and the server checks it again. Saved (v16): `bTrial`, `bDropAfter` on
`FQRPlotHygieneSaveData`.

**Check in the editor**: sow reed grain by hand and from the panel in a survival world that does not know
it; set the clock on; read the line that everybody gets; look at the bed afterwards. Do it with a food that
is poison in that world (`qr.Food` lists them). Save in between. Pick a ripe bed with a full pack.

## 9.23 Five plants, three that act, work gloves

**What a player gets**

- Knifeleaf Fan (glass dunes, wind plains): long fiber and glass shards. Running through it costs 6 health
  every 2.5 s; walking, crouching and leg armour are safe.
- Silk Cyst Vine (canyon webs): filament cord and fiber, with a blade.
- Threadmold Sheet (caves): fiber and spore dust with a blade. Every step on it lifts spores for 8 s.
- Ember Lace (ridge shadows, crater floors): one sheet or two, medicine or poison by the world.
  Two sheets make painkillers.
- Crystal Lichen (high rims, cold basins, caves in cold country): a gel by hand, bitter crystals
  with a pick. The gel is more likely than other plants to turn the head.
- Meltpod Rind opens from 16:48 to 20:24, glows, and gives nearly twice as much. Then the gel is hot.
- Resin Chimney blows for 6 s and rests 18 s. In the mist there is no breath to be had.
- Cinder Thorn dusts whoever stands within 1.5 m of it when it is picked. Velvetspine pricks whoever strips it.
- Work Gloves (Camp Workbench, Basic Tooling; one leather sheet, one sinew strand) take thorns, spines, blades, sap
  and hot gel while they are anywhere on you. 120 uses, repaired with a leather sheet. In your hand they pull
  spines from a velvetspine.

Bare hands pay: Cinder Thorn 15, Knifeleaf 12, Velvetspine 10, Meltpod 8, Ember Lace 4.

**How it is wired**: numbers in `QRPlantRules.h` (test `plant_rules.cpp`), hands and dust in
`QRPlantTouch.*`, the plants in `Flora/QRFlora_FarPlants.*`. A rare plant stands in for one in so many of
a biome's plants by a draw of its own, so no other plant moved. Mold and lichen in caves have the last
twelve of a cave's 32 numbers (`QRCave::Growth`). Nothing new is saved. Data: `qr_append_routes_crops_items.py`.

**Check in the editor**: run and walk through knifeleaf in the dunes; pick a cinder thorn with and
without gloves; stand by a meltpod at 16:00 and at 18:00; cut a resin chimney between two puffs; go
into a cave of the cold basins for mold and lichen.

**Open**: animals and villagers walk through all of this unharmed. An axe on a velvetspine does not prick.
All five bodies are stand-ins.

## 9.25 Four more kinds of place

**What a player gets**

- A Rover Bay, 1.2 to 4.5 km from the start: bearings, gears, rubber, batteries, for which a pry bar
  is enough. Two locked rooms, the Parts Cage (pry bar) and the Service Pit (cutting torch).
- A Fallen Comms Relay, 1.8 to 6 km out, on high ground where there is some. No lock on the wreck.
  The Dish Platform needs a rope reel, the Transmitter a power coupler and a cell. With the Transmitter
  open, the land and the places 2 km around it are on everybody's map and on the board.
- A Pod Bank, 2.5 to 9 km out, in cold or wet country where there is some: bandages, vials, warm
  liners. The Recovery Kit Store needs a pry bar, the Cold Row a coupler and warm clothes.
- Up to six Abandoned Camps: half a hut with a fallen roof and a crate, scrap and Threadmold beside it,
  and an Old Supply Locker that opens by hand and holds a few things of the first three tiers.
- Each cave keeps its size when one before it finds no place, and the log names the one that is missing.

**How it is wired**: world generator version 6. The new places are laid out last and by dice of their own, so
nothing that was there before moves; a world saved with version 5 or older has none of them and keeps
its caves as they are numbered. Placement in `UQRWorldGenSubsystem::PlacePOIs` (part 7), `FQRPOIPlacement::Number`
for caves, loot in `AQRWorldGenSpawner`'s templates, rooms at the end of `QRWreck::Rooms` in `QRWreckRules.h`,
`UQRMapDirector::Survey`, `AQRMinorPOIActor::BuildOldCamp`. A camp on ground steeper than 16 degrees is
left out. What is opened and taken is in `UQRLootedRegistry` like everything else; no new save field.
The story's certain things are never in these places. Tests: `wreck_rules`, `test_wreck_loot`,
`test_progression`, `test_caves`.

**Check in the editor**: a new world; the log line `no place for` should not come on the 16 km map. Go to each
place (creative, the map). Open the Transmitter as a guest and look at the host's map. Look at a hut on a
slope from below. Load an older save: no new places, the same caves.

**Open**: no frost haze, name tags or venting gas at the pods, no papers of their own in the four places,
and no survivors placed there yet.

Rules and data are tested, the code is type-checked offline. None of it has been built in Unreal or played.

## Decisions for the user

Paths are under `QuietRiftEnigma/Source/QuietRiftEnigma/`.

| Decided | The other way | Where |
|---|---|---|
| Rounds go between two depots within 3 km, six at once | further, more | the constants in `Public/QRRouteRules.h` |
| Robbers strike only out of sight and never within 200 m of a player; they hurt a porter to 60 % and never kill | an ambush one can walk into, deaths | same file |
| Out of sight the way is a straight clock, also across water | real walking all the time | `Private/QRRouteDirector.cpp` |
| Half of the food and medicine always stays in the store a round loads from | take all | `MayTake` in `Public/QRRouteRules.h` |
| The third sled kind is a Hand Cart (Metalwork 1, Camp Workbench). The design goes on to an engine cart and a rover, on the list for later (`CODE_BACKLOG.md`, part 10) | an engine cart | `Private/QRSledRules.h` |
| Animals pull 180, 280 and 400 kg | lighter, heavier | `PullsKg` in the same file |
| Growing times, yields and the effect of water are ours | the design gives none | `Crops` in `Private/QRCropRules.h` |
| Trial bed: one piece, dust over 15 m, and a poison no fire takes out is not sown again | a separate quarantine plot | `TrialSpores` there, `SettleTrial` in `Private/QRFarmPlotActor.cpp` |
| Players may pick a ripe bed by hand | farmers only | `AQRFarmPlotActor::Interact` |
| How rare the five new plants are | more, fewer | `Stands` in `Private/QRPlantRules.h` |
| Work Gloves work from anywhere in the pack, 120 uses | a slot for hands | `Private/QRPlantTouch.cpp` |
| Damage to bare hands 4 to 15, 6 for running through knifeleaf | softer | `QRPlantRules.h` |
| Meltpod open 16:48 to 20:24, 1.8 times the yield; resin chimney 6 s in 24 | other times | `QRPlantRules.h` |
| Animals and villagers are not hurt by plants | they are | `QRPlantTouch.cpp` |
| Ember Lace also makes painkillers; what each new plant gives | medicine only | `Tools/EditorScripts/qr_append_routes_crops_items.py` |
| One rover bay, one relay, one pod bank and up to six old camps in a world | several, by map size | part 7 of `PlacePOIs` in `Private/QRWorldGenSubsystem.cpp` |
| The relay shows 2 km of map to everybody | only to the one who opened it, or further | `SurveyM` in `Private/QRWreckRules.h` |
| Old worlds do not get the new places | add them on load; they could land on a base | `CurrentWorldGenVersion` in `Public/QRWorldGenSubsystem.h` |
| Left out: frost haze, name tags and gas at the pods, papers and survivors in the new places | later, with the art | here |

New items: Hand Cart, Work Gloves, Ember Lace, Lichen Gel. New names on the map: Rover Bay, Fallen Comms Relay,
Pod Bank, Abandoned Camp; new rooms: Parts Cage, Service Pit, Dish Platform, Transmitter, Recovery Kit
Store, Cold Row, Old Supply Locker. They say what the thing is; none is a name somebody gave it. No names
of people, no new keys.
