# Quiet Rift: Enigma — Patch 0.7 "Second Pair of Eyes"

*Every system was audited twice: once by Opus, once by Fable. Nothing
shipped until both agreed.*

---

## Headline changes

- **Survival and Creative are now separate games.** The main menu has
  **New Survival Game** and **New Creative Game**. Creative keeps free
  ammo and the item browser. In Survival, guns reload from the rounds
  in your pack.
- **Water is real.** Fresh pools now appear in wet biomes, and brine
  pools in the thermal cracks. You start next to one with a canteen of
  clean water. Fill the canteen at a pool. Then boil it at a fire, run
  it through a filter, or drop in filter pellets before you trust it.
- **Crafting runs on real stations.** There are 13 stations, from the
  Camp Workbench and Cookfire to the Anvil Forge and Remnant Lathe.
  Each one shows only its own recipes. The research tree decides which
  stations you can build. Every recipe in the game can now actually be
  reached from a fresh start.
- **The world finally grows things you can harvest.** Trees, bushes,
  fungi, reeds and 13 kinds of rock and ore node now spawn around you
  in every biome. Press **F** to Chop, Mine or Gather. Picked-clean
  plants leave a stump and grow back over in-game hours. What you've
  harvested is remembered across saves.
- **Raids hit your colony, and your colonists fight back.** Raiders
  march on your depot and village. You get a warning when a raid
  launches, and the party arrives a few game hours later. Brave
  colonists run to the weapon rack, grab a kit and fight. Nervous ones
  hide. Shaken ones flee.
- **Every New Game is a new world.** The seed rolls per New Game and
  reshapes the biome map, crash sites and remnants.
- **Predators actually hunt you now.** They used to run away from the
  player every single think.

---

## Survival

- Eating restores food again. Every meal used to restore nothing.
- Medicine treats what it says it treats:
  - bandages and sutures stop bleeding;
  - antibiotics clear infection;
  - antitoxin clears toxins;
  - splints set fractures.
- Medicine is no longer wasted when there's nothing to treat.
- Fall damage, with a fracture chance on hard landings.
- Stamina regenerates while resting. Sprint stops when you can't keep
  it up.
- Oxygen drains in hazard zones and refills once you're out.
- Movement speed now accounts for sprint, carry weight and injuries
  together.
- Bleeding only opens on real hits (8+ damage). Bleeding no longer
  makes the hit sound every tick.

## Water and canteens (new)

- **Fresh Pools** appear in Wet Basins, Shallow Fens, Meltline Edges
  and Moss Fields. **Brine Pools** appear in the Thermal Cracks. The
  Flooded Sinkhole and Ice Tunnel landmarks each have one too. A
  guaranteed fresh pool sits about 40 m from your start.
- Press **F** at a pool to drink. Raw pool water can make you sick, and
  raw brine quenches only half as much. Carry a **Portable Water
  Filter** and both are safe.
- **Canteen** (1 L): F at a pool fills it. It's safe only if you carry a
  filter. Brine can't go in without one ("Too salty to carry").
  Topping up clean water with dirty water spoils the lot. Use it (RMB)
  to drink 250 mL.
- To make water safe:
  - **Boil it:** F at a Cookfire, kiln or forge while holding the
    canteen.
  - **Filter Pellets Pouch:** use it to purify your canteen.
- The canteen shows its level and safety on the hotbar and in Inspect,
  for example "600 mL, unsafe".
- A Survival start gives you one canteen with 500 mL of clean water. You
  craft more at the Camp Workbench: Raw Hide x2, Smokebark Resin x1,
  Fiber Bundle x2.
- "You're not thirsty" stops you from wasting water or rolling the
  sickness chance at full hydration.

## Combat

- Every gun has its real magazine and reload time:
  - pistol 15 rounds;
  - SMG and carbine 30;
  - DMR 20;
  - snipers 5;
  - pump shotgun 6 shells.
- Melee weapons and shields never jam and never use ammo.
- Shield blocks need you aiming down sights and facing the hit. Energy
  shields have a regenerating pool.
- Muzzle FX now match the weapon: no gun flash on a bow swing.
- Plants and ground nodes no longer stop bullets. Trees and boulders
  still give cover.
- **Survival ammo:** reloading takes rounds from your pack (pistol,
  SMG, rifle, DMR, sniper, shotgun, bolts, arrows). Each gun remembers
  how many rounds are loaded, even after you swap, drop it or reload a
  save. With no rounds you get a "No Pistol Rounds" message instead of
  a free magazine.
- Reloading a full magazine does nothing. Single-shot weapons reload
  themselves. **R** on a jammed gun clears the jam.
- The ammo HUD shows the rounds in your pack. In Creative, or for
  no-ammo weapons like the sling, it shows ∞.
- One reload path for both the timer and the animation, so a reload can
  no longer finish twice.

## Movement and camera

- Crouch and ADS no longer drift the camera off your head.
- Vaulting clears waist-high walls, thin fences and tall ledges.

## Wildlife

- Shots and hits alert animals properly. Prey bolts, predators come
  for the shooter, and the herd reacts together.
- Predators no longer maul your corpse.
- Animals more than 350 m from every player go to sleep and wake up
  at 300 m. This gives a big performance win on large maps.
- Death drops land on the ground instead of floating at waist height.
- Ironstag swipes no longer hit their own herd or your dog.

## Colony and NPCs

- **Colonists, raiders and restored villagers are visible again.**
  They were invisible bodies.
- NPCs walk over terrain properly: they step, slide along walls and
  give up on blocked paths.
- The starter village comes with a stocked food depot, six planted farm
  plots and a weapon rack. All of them are saved.
- The colony leader tracks food and hands out ration directives when
  stores run low. Colonists eat daily from the depots.
- Haulers return their cargo when a run fails, and they carry packs.
- Dead colonists stop working. Corpses no longer block doorways.
- Raids always end, through timeouts on stuck raiders. Camps can't
  double-count a raid or re-recruit the same fighters.
- The Concordat now raids from a garrison camp.

## World

- Crash sites always place, including the Command Bridge, which holds
  the only Med Key and never placed on 16 km maps. Wrecks stay at
  least 300 m from your start.
- Each Remnant shows its own structure. Press F to **Study** one for
  research points and a codex entry, once per site per game day.
- Small landmark POIs now appear in the world:
  - Razorstone Ridge;
  - Thermal Vent Field;
  - Flooded Sinkhole;
  - Ice Tunnel;
  - Meteor Impact Field.

  Each one has its own resource cluster.
- Weather events now show effects, play sound and announce
  themselves.
- Decorative scatter no longer uses meshes that look harvestable but
  aren't.
- Wildlife spawn rules load per biome at runtime.

## Crafting and research

- One bench class covers 13 stations:
  - Camp Workbench, Sawbench, Cookfire, Anvil Forge;
  - Kiln Furnace, Kiln Oven, Grinder;
  - Chem, Armory, Machine and Electronics benches;
  - Remnant Lathe, Research Bench.
- Each bench lists only its own recipes, unlocked ones first. It shows
  have/need for every ingredient and the reason a recipe is locked. A
  **Build...** button on the bench opens the build picker.
- Research gates what you can build. Locked stations are greyed out in
  the picker.
- **Research Bench:** pay a project's supplies, then it researches one
  point per second. Study Parts teaches the reference parts you're
  holding (you keep them).
- **Passive research:** every finished craft, harvest and remnant study
  earns points in its field.
- Crash wrecks carry the reference parts the research tree needs. Hero
  crashes always carry the early ones. Your starting depot holds a
  Survival Manual, a Toolmaking Jig and 2 Fastener Sets.
- **Every one of the 59 research nodes and 253 recipes can be reached**
  from what the world actually spawns (it was 30 of 59 unreachable).
  Missing materials gained a source:
  - wreck loot: rubber strips, polymer flakes, cloth;
  - animals: raw meat, sinew, hide, wax;
  - silica sand from clear-grit rock;
  - refining recipes for stone blocks, pitch, glass, ingots, leather,
    rubber and polymer.
- Benches only use your pack while you stand within 6 m of them.
  Finished items you can't carry drop at the bench, so nothing
  vanishes.
- The bench queue, the item being crafted and research projects all
  save.
- The build catalog is now seeded where the game reads it, with real
  costs for every wall, floor, roof and door.

## Saves

- Items you drop on the ground are saved.
- Looted wrecks stay looted after a load. They used to re-fill every
  time.
- Your hotbar and held item come back correctly after a load.
- Quitting (Esc → Quit, or closing the game) saves synchronously, so
  the last save can't be cut off.
- New saves keep: faction camps, colony infrastructure, the leader,
  the worldgen version, remnant study cooldowns and your harvested
  nodes.
- New saves also keep: bench queues and storage, research projects,
  known reference parts, mission targets, canteen water, each gun's
  loaded rounds, and whether the game is Survival or Creative.
- Save version is now **v9**. Older saves migrate automatically and
  load as Creative games, because they were played with free ammo.
  Start a **New Survival Game** for the full experience. Pre-v8 saves
  miss the new wreck loot, so a new game is recommended.

## UI

- An interact prompt appears under the crosshair:
  - **[F] Chop Smokebark Tree**;
  - **[F] Pick up Stone Chunk x3**;
  - **[F] Search Wreck**;
  - **[F] Talk**.
- Toast notifications actually render. They were silently dropped
  before.
- **No more menu soft-locks.** Every menu enters and leaves UI mode
  the same way, so closing one always gives you back your mouse and
  keys.
- New Game asks before it overwrites your save. Pause → Save tells you
  it saved.
- The inventory grid gains **Drop** and a confirmed **Destroy**. Tools
  equip straight from the grid. The hotbar forgets items that are gone.
- Item names read as real names ("Stone Chunk", not `MAT_STONE_CHUNK`).
- The item browser (backtick) is Creative-only. In Survival it says
  "Creative mode only".
- UI sounds stop going silent after a while, and footsteps stop
  spamming the log.

## Tools (editor scripts)

- 21 broken Fab asset paths fixed in the dressing and biome scripts.
  There's a new offline checker:
  `python Tools/qr_check_asset_paths.py`.
- The data importer's `--check` scans the C++ for world sources. It
  flags any id that nothing in the game produces.
- New appenders: `qr_append_refine_recipes.py` and
  `qr_append_water_recipes.py`. They're idempotent and only append.

## Known issues (logged for later)

- Co-op is not tested yet. Several systems are single-player-first.
- Weather has no gameplay effect yet. It is visual and audio only.
- Food values are placeholders until the nutrition table is authored.
- Temperature is deferred.
- A canteen stored in a depot or bench storage loses its water on
  reload. Carried canteens keep it.
- Weapon fouling is off until a cleaning kit exists.
- In co-op, water and reload messages show on the host only.

## Editor steps after pulling

1. Build (Ctrl+B).
2. In the UE Python console, run these in order (paste each pair):
   ```
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_seed_master_items.py').read())
   run()
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_seed_drop_items.py').read())
   run(overwrite=True)
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_seed_items.py').read())
   run()
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_import_datatables.py').read())
   run(overwrite=True)
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_seed_data_tables.py').read())
   run(overwrite=True)
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_seed_biome_profiles.py').read())
   run()
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_world_dressing.py').read())
   everything()
   ```
   `qr_seed_items run()` creates the new Canteen. The recipe CSVs are
   already updated, so you don't need to run the `qr_append_*` scripts.
3. In the Content Browser, delete the stale
   `/Game/QuietRift/Data/DT_BuildCatalog`. The live one is
   `/Game/QuietRift/Data/Build/DT_BuildCatalog`.
4. Save all (Ctrl+Shift+S) and commit the new assets.
5. Play from the main menu: **New Survival Game**.
