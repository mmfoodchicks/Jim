# 26 Workshop (backlog 3.9, 6.2, 6.3, 6.4): two stations, taking things apart, special arrows, animal parts, cartridges, power

Written for a reader who has not seen the work. Type-checked offline, never
built or played.

## A. Polymer Vat and Remnant Printer

What a player notices:

- **Polymer Vat** (build menu, Polymers research, needs power, 0.8 kW): cable
  ties, heat-shrink, wire sleeve, gasket sheet, O-ring kit, shot hulls and the
  sealed suit are made here now, not at the Chem Bench. It also pours sheet and
  sealant in bulk: 12 flakes give 4 sheets in 200 s.
- **Remnant Printer** (Remnant Systems Fab research, needs power, 2 kW): the
  remnant blade, axe, spear, plasma shield and the three pieces of remnant
  armour. It works only with a **stabilizer** bolted in, an Inverter Module.
  The panel says so in red with a button; the queue waits with the reason. The
  module is not used up: the same button takes it out again, and it is left on
  the ground when the printer is removed.
- The Remnant Lathe is gone from the build menu. One that stands in an old save
  loads, needs no stabilizer, and what it could make with Remnant Interface
  research it still makes.

Decisions:

- "Stabilizer" is not an item of the design. The Nadir Power Cradle holds a
  "power stabilizer reference", and the part the power research is studied from
  is the Inverter Module (`REF_INVERTER_MODULE`), so that is the part.
- It is a state of the bench, not an item in its storage: haulers fill that
  storage and nothing can take a thing back out of it.
- One Polymer Sheet and the Sealant Tube stay at the Chem Bench too (Field
  Manual table 21). Without them the vat could not be built.
- The two bulk pours are ours; they save labour and flakes are not multiplied.

## B. Taking things apart

What a player notices:

- A **Take apart** button beside the recipe filters at four benches: Camp
  Workbench (gear, clothes, packs, blades, armour, arrows), Armory Bench (guns,
  what fits on them, their inner parts), Grinder (small parts, rounds, wreck
  scrap), Electronics Bench (anything with a circuit in it).
- It lists your own pack. Each row says what comes out now, what a sound one
  would give when yours is worn, and what comes off whole. Things that belong
  at another bench are named with that bench; things that stay whole are named
  with the reason (food, medicine, reference parts, the med key, story things,
  leader tokens, packed kits, raw materials).
- The thing goes from your pack onto the bench when you press the button. Work
  takes 34 to 206 seconds, needs the bench's power like any recipe, and stands
  in the same queue. Parts come to your pack, or lie at the bench if you left.
- Cancel, or clear the queue, and the thing comes back as it was.
- Rounds go in 20 or 30 at a time (shells and sniper rounds 10), arrows and
  bolts 10, screws, rivets and fasteners 2.

Decisions:

- **Nothing is rolled.** The list on the panel is what you get. The first part
  of a list comes out of a ruin too; the others are added in even steps of
  condition.
- **On the bench from the start.** A thing that waited in the pack could be
  sold, dropped or worn out meanwhile, and the queue would have to wait for a
  player who walked off.
- **A bench built into the map** (there is one in `L_DevTest`) is not in the
  save. What lies on it to be taken apart is saved as lying on the ground in
  front of it: the work is lost, the thing is not.
- **Only from the pack**, not from the hands or the body: a gun in the hands
  keeps its count of rounds in the hands.
- **The library could not stand as it is.** Its lists were written without the
  recipes. Rows were cut where they gave more than the thing is made of (a
  glass bottle gave glass for two), where they gave everything back (making a
  thing earns research, so a free round is free research), where they gave a
  material that is not in the thing (metal from a rubber ring), and where a
  camp would have paid more for its own pistol in pieces. Each cut is marked at
  the end of its row in `QRDismantleRules.h`; "ours" marks things the library
  has no row for.
- **Carbine, SMG and DMR give hardware, not a receiver frame.** They have two
  recipes, a cheap one from pipe sections and one from armory parts. With the
  frame in the list, a pipe carbine would have been a machine for frames. The
  pistol, the shotgun and both bolt rifles have only the armory recipe and give
  their frame.
- The library's rows for the two leader tokens are left out: 20 grams of token
  gave 1.5 kg of scrap.
- No research is needed, and none is earned.

How it is proven, over all 295 recipes (`Tools/Tests/test_dismantle.py`): each
thing gets the least raw mass it can be made from, with the yield studies at
their best. No recipe can raise that figure, and no row of the table gives more
than 98 % of it. The same holds for every raw material by itself, whichever
recipe made the thing. Prices at every kind of camp are checked too.

## C. Smoke, EMP and cryo arrows

What a player notices:

- **Smoke**: a cloud nine metres wide. It fills out in two seconds, stands for
  sixteen and thins for six. Nobody sees through it: animals, raiders, guards
  and a Remnant eye. Whoever is already after you loses you after two seconds
  of smoke between you. Limits: within 2.5 m you are seen anyway, noise goes
  through, four clouds at once, and storms and rain tear it.
- **EMP**: what runs on power within six metres goes dark for 15 seconds:
  generators, batteries, lamps, posts, the beacon, benches that need power,
  cabin lamps, a Remnant eye. It comes back by itself and is then proof
  against the next pulse for 45 seconds. An Ironstag, whose chest plate holds
  a charge, stands locked for four seconds. The hit itself does half damage.
- **Cryo**: whoever is hit is slow for eight seconds, then proof against cold
  for twelve. Up to 150 kg it halves the pace, a heavier animal is slowed less.
  A player who is hit is slow and cold. A burning target stops burning instead,
  a frozen one that is hit by a fire arrow only thaws, and a lit fire within
  1.6 m goes out with its fuel lost.

Decisions:

- The design documents only name these arrows. All numbers are ours and stand
  in `QRArrowFieldRules.h` with a test (`Tools/Tests/arrow_fields.cpp`).
- Smoke is a question ("is there smoke between these two"), not a body in the
  world: a body that stops sight would stop bullets and the F key as well.
  The question is `UQRFieldEffects::SmokeBetween`. Hearing is not asked.
- Cryo does nothing to water: a pool is a flat disc without depth, so ice on
  it would change nothing.
- No enemy camp has a lamp or a machine today. Against other people an EMP
  arrow is for the pieces they stand beside, or for nothing.
- A lamp that is dark when the game is saved is written down as lit.

Six files of other people ask the new questions (their lines were handed over
with this work, tried in a copy of the tree): `QRWildlifeAIController`,
`QRNoise`, `QRDefenceDirector`, `QRRaidPartyAI`, `QRCivilianReactionComponent`
and `QRRemnantSite`. Until those lines are in, the smoke hides nobody, the
cloak of part D does nothing and the eye does not mind an EMP arrow.

## D. Uses for what animals give

28 of the 37 materials that animals give were in no recipe, study, trade or
mission. What a player notices now:

- **Any hide will do.** Where a recipe asks for raw hide it takes a Runner,
  Stalker, Boar or Courser hide as one, a Grazer, Dray or Vault hide as two and a
  Heavy Hauler hide as three. That covers rigs, packs, canteens and leather,
  and with leather and sinew everything a mount wears.
- **Parts that stand in for finds.** The panel names them behind the thing it
  asks for ("Glass Shard or Glasshorn 2/3"), and the search box finds a recipe by
  either name.

| Asked for | Also taken |
|---|---|
| Rubber Strip | Vault Hide (four) |
| Sinew Strand | Filament Cord (two) |
| Membrane Fin | Vane Quill |
| Medium Bone | Boar Tusk; Large Bone (two) |
| Dense Bone | Boar Tusk; Heavy Bone (two) |
| Large Bone | Heavy Bone; Pillar Bone (two) |
| Glass Shard | Glasshorn (two): lenses |
| Clear Grit, Flux Pebble | Mineral Crust, Mineral Shard |
| Magnet Grain | Ferric Antler (two) |
| Filter Membrane | Leech Membrane |
| Ceramic Plate, Shellmaw Plate | Digger Carapace; a Shellmaw Plate for a ceramic one |

- **Wax from marrow** at a Cookfire: two large bones, one clump. Sixteen
  recipes want wax, and only drifters and salvage gave it. Field Notes teach it
  with the first big bone.
- **Fang and Blade** (research, 90 points): suture kits from a Hookjaw fang and
  Filament Cord, broadheads with Vane Blades, armour-piercing arrows with
  Mineral Teeth, smoke arrows with Buoyant Sacs. All at the Camp Workbench, so
  no forge and no Chem Bench.
- **Shell Work** (100 points): a **Shell Vest** (stops 19 %, no metal in it,
  chips early) and a **Shell Shield** (stops 58 %; wood and scrap 45, riot 70).
- **Trophy Gear** (220 points, after Shell Work and Tailoring 1): the
  **Ironstag Cuirass** (stops 29 %, 8.6 kg, outlasts every other vest but the
  remnant plate) and the **Wisp Cloak**, worn instead of armour: animals and
  raiders pick you out at 60 % of the distance. They hear you as before.

Decisions:

- The plain thing is always used first. A piece is not cut in two: one Vault
  Hide for one strip wastes three.
- Cancel gives back what was really taken. After a load it gives back what the
  recipe names, because the save does not hold the difference.
- An Ironstag's hide and plate and a Wisp's ribbons stand in for nothing, so
  nobody finds one cut up for a satchel.
- Whoever handles a part has handled what it stands in for, in Field Notes.
- Armour-piercing arrows no longer give a blackglass plate when taken apart:
  their tips may be teeth. They give a branch and a fin.
- The design documents count every animal as "Hide: N units" and call the
  Glasshorn an optics resource. The rest is ours: the counts go by weight.
- The table is `QRStandInRules.h`; `stand_ins.cpp`, `test_dismantle.py` and the
  new `test_animal_parts.py` watch it. The last one fails when an animal gives
  something without a use.

## E. Rough, good and match cartridges

What a player notices:

| | Rough | Good | Match |
|---|---|---|---|
| Made at | Camp Workbench, Ammunition Reloading research | Anvil Forge and Armory Bench, as before; all rounds you find | Armory Bench, Ammo research |
| Costs | scrap, a strike chip, charcoal; no casing set | as before | the casing set of a full batch, a magnet ingot and clear grit, for half as many |
| Fouls the gun | five times as fast | normal | normal |
| Jams | three times as often | normal | half as often |
| Spread | 25 % wider, and a little even when aimed | normal | a third tighter, 20 % more range |
| Sold to a camp | half | full | double |

- The rounds keep their name and icon. The pack, the hotbar, the bench and the
  item card put "Rough" or "Match" in front, and the card says in a sentence
  what that means. A gun's card says what is in its magazine.
- **R never mixes.** It loads more of what is in the magazine. When those are
  gone and the gun is empty, it takes the next kind on its own and says so.
  **T** (or the item menu, "Load Rough Rifle Rounds") changes the kind; what was
  loaded goes back into the pack.
- The Service Pistol takes subsonic rounds now: 22 % quieter, 8 % weaker
  (encyclopedia). Before this no gun could fire them.
- Rough and good rounds do not stack together, nor does a gun with a sight
  stack with one without.
- Taken apart, rough rounds give one piece of scrap for a batch, no more.
- Raiders carry rough rounds; only fanatics have better.
- Fighters of the colony take good rounds first, then rough, then match. With
  rough ones they hit a tenth less and now and then stand four seconds with a
  jammed gun.

Decisions:

- **One word on the stack, nothing else.** `FittedParts` of an item already goes
  through stacks, saves, guests, ground items, lockers and trade. A stack of
  rounds holds `LOAD_ROUGH` or `LOAD_MATCH` there (nothing = good), a gun holds the
  word for what is in its magazine. No new item, save field or stats row.
- The recipe decides (`QRCartridge::LoadOfRecipe`): an id that ends in `_ROUGH` or
  `_MATCH`, and Marksman Rounds (REC_018), which the design calls match rounds.
- The design gives the jam formula and "dirty ammunition fouls five times as
  fast". All other numbers in `QRCartridgeRules.h` are ours.
- A Militia Kit is made with good rounds only and a rack loads only good ones,
  because a kit does not remember what was put in.

## F. Power: open sky, one overview, nights that cost something

What a player notices:

- **Open sky.** A Solar Array gives 40 % under trees and nothing under a roof, a
  Wind Spire half and a tenth. The prompt says what it gives now, why it is less
  and what to do: "gives 0.4 of 1.2 kW / trees take 60 % of its sun: fell them, or
  build it in the open". After a tree falls it takes up to nine seconds to show.
- **One overview.** Crouch and press F at any power piece. For every grid: what it
  can make, what it needs, what is stored and for how long, what stands still for
  want of power, what would help (the easiest first, with the kW it brings) and
  every source and user by name. The grid in front of you comes first. Lamps and
  benches on no grid have a page of their own. F alone switches or fuels, as before.
- **A night costs what it costs.** Hours slept through go over the grid in
  quarter hours, each with its own sun, wind and weather. Generators burn fuel
  and take more from depots in reach, banks drain, lamps and heaters go out with
  the power. In the morning a line says when the power went out and why.
- The **beacon** counts those hours, and its count runs back in the ones without
  power. The **cold store** stays cold or warms up hour by hour, and the food in it
  ages by that; the **drying rack** dries faster only while a heater near it ran.
- **Taking down** a generator gives back the fuel that is not lit, as the pieces
  that were put in. A battery bank's charge flows into the other banks of its grid;
  what does not fit is lost. The first press says which.

Decisions:

- The design puts panels and spires outdoors only. Here they may stand anywhere and
  give less, so a roof built later is no error to sort out. The shares are ours.
- What stands over a piece is looked at only while somebody is within 100 m:
  trees are only there then. With nobody near, the last look holds. It is not
  saved; after a load the first look comes within two seconds.
- Benches stand by in hours slept through and draw a tenth: nothing is made in
  them, as before.
- Banks that last less than four hours count as short in the overview (ours).
- The fuel comes back best first, as if the poorer pieces had burned, and never more
  than was put in, so branches do not turn into charcoal. It is saved in the
  piece's `StoredItems`; there is no new field.
- Checked by `power_rules.cpp` (a whole night in steps) and `fuel_rules.cpp`.

## Stand-ins for the art list

The sizes keep the footprint of the mesh that stands in, so stations already
placed keep their room.

| What | Size | Stands in today |
|---|---|---|
| Polymer Vat: a heated steel vat with a pouring lip, moulds beside it | 2.0 x 0.9 x 1.4 m | `SM_ST_CHEM_BENCH` |
| Remnant Printer: a dark frame with a printing bed and a bolted-in module on the side | 2.2 x 1.0 x 1.6 m | `SM_ST_MACHINE_BENCH` |
| Sounds: taking apart, grinding, the vat pouring | - | the crafting sounds of the panel |
| Shell Vest: grey ceramic plates laced on hide | 45 x 30 x 50 cm | `SM_EQP_SCAVENGER_COMPOSITE_VEST` |
| Shell Shield: two curved shell plates on a hide grip | 55 x 12 x 60 cm | `SM_WPN_WOOD_SHIELD` |
| Ironstag Cuirass: one ribbed iron breast plate on dark hide | 45 x 32 x 52 cm | `SM_EQP_COMPOSITE_VEST` |
| Wisp Cloak: long, of ribbons with an oily sheen | 60 x 15 x 110 cm | `SM_EQP_FIELD_JACKET` |
| Nine kinds of hide, folded | 40 x 30 x 10 cm, the heavy one 60 x 45 x 15 | `SM_MAT_RAW_HIDE` |
| Filament Cord, Wisp Ribbon: coiled | 15 x 15 x 4 cm | `SM_MAT_SINEW_STRAND` |
| Tusk, bones, sac, plates, carapace, antler, horn, fang, membrane, crust, shard, tooth, vane blade and quill | 8 to 60 cm | the resin pouch every item without a model gets, as before |
| Smoke of an arrow: thick, grey-white, a ball 9 m wide | 9 m | seven `P_Myst_Strong` of the Polar pack and `Whoosh_4-1` |
| EMP arrow: a ring of sparks and a falling hum | 6 m around | a blue light for a quarter of a second and `Sci-Fi_Interface_8-1`, slowed down |
| Frost on a body | the size of the body | a pale blue light on it |
| Rough and match rounds: their own box or a mark on it | as the good round | the good round's model and icon |

## Open

- Nothing here has been built or played.
- The thing on the bench is not shown on the model.
- How thick the smoke looks and what it costs in frames is unknown; its puffs
  are in one table in `QRSmokeCloud.cpp`.
- Porters fetch only the very thing a bench asks for. What stands in for it
  counts from a pack, the bench's own storage and every depot in reach, not from
  a depot farther off. Repairs ask for the very thing, too.
- Hunters of the colony take any rounds and hunt no better or worse with them.
- On the ground rough and good rounds look and read the same; the pack tells them
  apart. A colonist's or raider's kind of rounds needs lines in files of others,
  returned with this job.
- An open fire does not burn down in hours slept through, as before; only the
  power grid and the food stores go through them.
- People asleep in a bunk count as warm or cold by how the heater stands in the
  morning, not hour by hour.
- What stands over a panel or spire is not saved. One that is far from every
  player after a load counts as standing in the open until somebody comes by.
- Rounds beyond what a gun holds are lost when an extended magazine is taken off
  a gun that lies in the pack; in the hands they come back. That was so before.
- A villager at the bench speeds the work up, as with recipes. Nobody takes
  things apart on their own.
- The item menu of the pack does not say where a thing comes apart.
- A thing that comes back after Cancel counts as picked up for a mission that
  asks for it, as cancelled ingredients and dropped things already do.
- A recipe in the making at the bench that is built into `L_DevTest` is still
  lost on a load, with what was paid for it, as before. That bench is no placed
  piece, so the save does not hold it.

## Play test

1. Creative: build a Polymer Vat and a generator. Without power it says so;
   with power, pour sheets.
2. Build a Remnant Printer. Queue the plasma shield: the queue waits and names
   the Inverter Module. Bolt one in: it runs. Take it out in the middle: the
   work stops and goes on when the module is back. Save and load with it in.
3. Load an old save with a Remnant Lathe: it stands, works, and the build menu
   does not offer another.
4. Armory Bench, Take apart: a worn and a sound pistol show different lists. Fit
   a red dot, load 7 rounds, put the gun in the pack, take it apart: the sight
   and 7 rounds come out with the parts.
5. Queue three things, cancel the first, clear the rest: all three are back,
   with their wear and rounds.
6. Queue two things, save in the middle of the first, load: the first goes on
   where it was, both give their parts once, the pack holds neither.
7. The same at the bench that stands in `L_DevTest` from the start: after the
   load both things lie on the ground in front of it, and its queue is empty.
8. Queue one and walk 20 m away: the parts lie at the bench.
9. As a guest: the same list from the guest's own pack; take a gun apart while
   the host has the same bench open.
10. Smoke: take smoke arrows, let a predator or a raider come, shoot the ground
    between you and step aside inside the cloud. An animal goes to where it saw you
    last, a raider marches on. Run, and they come after the noise. Shoot five: the first cloud goes.
11. EMP: a generator, a lamp post, a powered bench and a cabin lamp within six
    metres. One arrow: all dark, a message with the count, all back after 15
    seconds. A second arrow at once does nothing. Save while it is dark, load: the
    cabin lamp is lit.
12. Cryo: hit a runner, an Ironstag, a raider and, with a second player, each
    other. Hit a burning animal, a frozen one with a fire arrow, and a Cookfire.
13. Animal parts: with one Grazer Hide, a Bitter Crystal and no raw hide queue a
    Leather Sheet. The panel says "Raw Hide or any common hide 2/2". Cancel: the Grazer Hide is back.
14. Pick up a Pillar Bone in a new survival game: Field Notes teach Marrow Wax.
15. Wear a Wisp Cloak and walk up to a predator, then without it. Hold the Shell
    Shield up against a raider and look at the damage.

Cartridges and power (E and F):

1. Research Ammunition Reloading, make Rough Rifle Rounds at a Camp Workbench. The
   panel, the pack and the card say "Rough" and what that means.
2. With 20 good and 20 rough rifle rounds: fire, press R, see that only the same
   kind goes in. Press T: the rough ones go in, the good ones are back in the pack.
   Fire all good ones: the empty gun takes the rough ones and says so.
3. Fire 60 rough rounds, then 60 good ones from a clean gun. The first fouls about
   five times as fast and jams.
4. Take a stack of rough and one of good rounds apart at the Grinder or Armory Bench.
5. Save with rough rounds in the pack, in a locker and in the gun; load. As a guest:
   the same names, the same spread.
6. Build a Solar Array under a tree, look at it at noon, fell the tree, look again.
   Build a roof over a Wind Spire.
7. Crouch and F at a relay with a generator, a floodlight and a Chem Bench on it.
   Let the fuel run out: read what stands still and what would help. As a guest, too.
8. One charcoal piece in the generator, a floodlight, sleep the night: the fuel is
   nearly gone. With a Chem Bench, a heater and a cold store and one branch: the morning says
   when the power went out, and the cold store is warming up.
9. Beacon on the air with fuel for half the night: sleep, and the hours sent have gone
   up and come down again.
10. Take a generator down with three charcoal pieces in it, one of two battery banks,
    and then the last one. Read the first press each time.

## For the next builder

- Anything that looks for somebody asks `UQRFieldEffects::SmokeBetween(this,
  From, To)` after its own test for walls; whoever is in a chase asks
  `LostInSmoke(Me, Them)` every step. Anything new that runs on power asks
  `IsDark(this, Where)`. `ShownShare(Who)` goes into a distance to be seen from.
  All are cheap when nothing is in the air. The first three are for the server;
  on a guest they answer no.
- `UQRWeaponComponent::ShowArrow(Point, Kind, Target, Seconds)` shows an arrow's
  flash or glow on every machine.
- A new part an animal gives: a line in `QRStandInRules.h`, or a recipe, and its
  sentence in the item table (`qr_append_animal_parts.py` has the list).
- `Crafting->GetAvailableCount(Id)` counts stand-ins; `WantedName(Id)` names them.
- `FQRApart::Of(Item)` (QRDismantle.h) says what comes out of one thing now, at
  which bench, and why not. `FQRApart::List(...)` writes it as text. For a
  tooltip or a crew job, use these; do not read the table yourself.
- Queue a job with `Bench->Crafting->RequestQueue(FQRApart::RequestFor(Item),
  Player->HandCrafting)`; it works for host and guest. A job in the queue has no
  recipe row: `GetRecipe` returns null for it, `FQRApart::IsJob(Id)` tells.
- `OnCompleted` is silent for these jobs. It means "something was made".
- A new craftable item needs a row in `QRDismantleRules.h` or a reason in
  `test_dismantle.py`, or that test fails. A new gun also goes into `Magazines`.
- A station state that is not in Storage goes through
  `AQRCraftingBench::CaptureWork`, `RestoreWork` and `SpillWork`, never into
  the build component.
- Rounds: `Pack->TakeRounds(Id, Count, OutLoad)` takes one kind, good ones first,
  and says which; `AddLoad(Def, Count, Load)` puts them back as they were.
  `TryAddByDefinition` makes good ones. `Item->GetShownName()` has the word in
  front, `DescribeLoad()` the sentence for a card.
- What has to follow the power through a slept night gets its hours in
  `UQRPowerGridSubsystem::PassHours`, as `AQRFoodStore::PassHours` does. It runs
  before the clock moves and before food ages.
- `UQRColonyBoardComponent::Grids` has the finished lines of the overview for every
  machine; a new kind of source or user gets its line in `QRPowerOverview.cpp`.
- `bNeedsStabilizer` is set from `QRPower::NeedsStabilizer(tag)`; another
  station that needs the part takes one line there.
