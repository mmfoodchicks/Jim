# Recipes, fuel and replicated build pieces, 2026-12-22

Builds the decisions taken on `03_crafting_building.md`. Nothing here has been compiled in Unreal or played.
Fuel, the mesh piece actor and the roast counts are new runtime code that has never run.

Paths are under `QuietRiftEnigma/` unless they start with `Audits/`.

## What was checked

| Check | Result |
|---|---|
| `Tools/Tests/fuel_rules.cpp` (new; g++ -std=c++20 -Wall -Wextra -Werror) | pass |
| `Tools/Tests/build_supply.cpp`, `first_night.cpp`, `test_first_night.py` | pass |
| `Tools/Tests/test_progression.py` (extended) | pass: 278 of 278 recipes, 68 of 68 research nodes, 14 stations, 271 of 290 item rows; 19 accepted |
| Same test against the recipe table from before this pass | fails as it should: 18 mass failures, 33 whole-log handles |
| `qr_append_recipe_balance.py` | ran twice; the second run changes nothing. Cells outside Inputs and Output compared before and after: identical |
| `qr_import_datatables.check()` offline | 0 unreachable nodes, 0 unreachable recipes, no unresolved names |
| CompileCheck `--module QRCraftingResearch` | 8 files, 0 errors |
| CompileCheck `--module QRSaveNet` | 5 files, 0 errors |
| CompileCheck `--files` `QRBuildPieceActor.cpp QRBuildModeComponent.cpp QRCraftingBench.cpp QRCraftingWidget.cpp QRWorldGenSpawner.cpp QRResearchWidget.cpp` | 6 files, 0 errors |

Not checked by any tool: `Source/QRItems` (your half-written files; my only change there is `Public/QRCampFood.h`, exercised by `fuel_rules.cpp` and `first_night.cpp`), replication, the Niagara flame switching off and on, a save round trip.

## A. Recipe data

All through `Tools/EditorScripts/qr_append_recipe_balance.py` (sets fixed cell values, appends missing rows).

### Handles (decision A3)

| Recipes | Was | Now |
|---|---|---|
| Metal and crystal swords, axes, spears (21 rows), hatchet, pickaxe | 1 glassbark log | 1 glassbark plank |
| Bench stone axe, bench stone spear | 1 log | 2 branches |
| Bench wooden club | 1 log | 4 branches + 1 fiber (2 branches weigh less than the club) |
| Arrows and bolts, all five | 1 log per 10 | 2 branches per 10 |
| Crossbow | 2 logs | 2 planks |
| Wood shield | 3 logs | 3 planks |
| Shortbow, recurve bow | 1 and 2 logs | unchanged (a stave is one piece) |

Research node and station are unchanged on every row. The test now fails any weapon, tool, armour, equipment, attachment or ammunition recipe that takes a log, bows excepted.

### Mass (decision A2)

Against your current `DT_ItemStats.csv` (planks already at 0.8 to 1.0 kg pass).

| Recipe | Change |
|---|---|
| `RC_MAT_BRICK_FIRED` | 4 clay + 1 ash make 2 bricks (was 3 clay, 6 bricks) |
| `RC_MAT_STONE_BRICK` | makes 2 (was 4) |
| `RC_MAT_CERAMIC_TILE` | makes 3 (was 4) |
| `RC_MAT_GLASS_SHEET` | 5 glass dust + 1 flux make 1 sheet (was 3 dust, 2 sheets) |
| `RC_MAT_BINDING_ROPE` (bench) | 3 fiber for 2 rope (was 2 fiber) |
| `RC_MAT_WOOD_ASH_BAG` | 2 charcoal (was 1) |
| `RC_EQP_LIGHT_ARMOR_VEST` | 2 cloth bolt, 3 leather sheet, 2 buckle sets |
| Magnet chest and legs, sparkstone chest and legs, frostspark chest | a second leather roll; magnet chest 5 ingots; sparkstone chest gains a plate panel |
| Carbine, DMR | a third pipe section; DMR a second screw set |
| Bolt sniper, plasma shield, explosive arrows | one more blackglass plate, heatsink, fuse pack |
| `RC_HAND_STONE_SPEAR` | 4 branches (was 3), in the table and in the built-in list |

Exempt, listed in the test with the reason: `RC_MAT_SOUR_BRINE_JAR` and `RC_MAT_MORTAR_PASTE` take up water. The four plank recipes pass on mass alone; the test names them as owned by the item table if a plank ever exceeds a quarter of its log.

No stat rows are needed from you today. Rule to keep: a plank at most a quarter of its log.

### Rows that had no source (decision A4)

| Item | Source now |
|---|---|
| 17 clothing rows | Crew luggage wreck (0.30 each); four of them also in the Command Bridge crew lockers, which needs no tool |
| `FOD_MRE`, `FOD_SHIPBOARD_FOOD`, `FOD_FIELD_RATION`, `FOD_TUBER_CRATE` | Galley wreck and Command Bridge; field ration also in luggage |
| `TEC_INTEL_FRAGMENT` | Avionics wreck and Command Bridge |
| `FOD_GRAIN_SACK` | 4 reed grain + 1 cloth patch, Camp Workbench, `TN_AGRICULTURE_T1` |
| `FOD_AROMA_POD` | 1 nullmint + 1 hollow shell, Camp Workbench, `TN_ECOLOGY_FAUNA` |
| Gourd pouch, resin pouch, scrap plastic tub | Camp Workbench, `RS_FIELD_KIT_T0` |
| Boiled leather vest | Camp Workbench, `RS_ARMOR_T1` (beside the light armor vest) |
| Scavenger composite vest | Machine Bench, `RS_ARMOR_T2` (beside the composite vest) |
| Heavy barding | Anvil Forge, `RS_ARMOR_T2` |
| Beast respirator | Camp Workbench, `TN_ECOLOGY_FAUNA` |
| Militia kit | Armory Bench, `RS_ARMORY_T0`: a service pistol, 15 rounds, 2 leather rolls |

Mirror rule: every new recipe names its node; the two `TN_` nodes list their recipes in `UnlockedRecipeIds`; the ten item rows had their "Crafted At" and "Recipe Unlocked By" cells filled. Loot is in `Source/QuietRiftEnigma/Private/QRWorldGenSpawner.cpp`, 38 added lines in four loot templates, no other change to that file.

Still out, each with its reason in `Tools/Tests/progression_accepted.txt` (19 rows):

- Eight bark and sap rows, mawcap cap, nullmint node: sheet ids that duplicate a real drop.
- Three `PLACE_` rows: the game builds these as build-mode pieces.
- **Travois, drag sled, bulk meat sack: no code reads them.** Nothing in `Source/` names either id; there is no hauling behaviour. Smallest useful behaviour: while a travois is in the hand slot, it holds one extra 3 by 4 grid (four logs) and the player cannot sprint. That is an inventory container, which is `Source/QRItems`: yours. With that in, the recipe is 4 branches + 2 rope by hand under `TN_PRIM_CORDAGE`.
- Stone dust: a by-product nothing makes or uses.
- Doctrine seal, remnant module: remnant and faction drops; they need a line in the remnant study ladder (`QRRemnantSite.cpp`), outside this slice.

The militia kit and the three pouches are now obtainable but still do nothing when used. Say if you would rather they stayed out.

## B. Fuel

Rules: `Source/QRCraftingResearch/Public/QRFuelRules.h`. Fuel is counted in seconds of station work, the unit craft times use. On the default 20 minute day one second is 1.2 game minutes.

| Fuel | Worth | In game time |
|---|---|---|
| Bark flake or fleck | 10 s | 12 min |
| Branch | 30 s | 36 min: one cooked meat, or five camp roasts |
| Resin nodule | 45 s | 54 min |
| Plank | 75 s | 1.5 h (four planks equal their log) |
| Charcoal | 240 s | 4.8 h |
| Log | 300 s | 6 h: an evening of cooking |

- **Which stations:** Cookfire, Kiln Oven, Anvil Forge, Kiln Furnace. In the forge and the furnace everything but charcoal gives half. A log burned raw in the forge gives 150 s; the two charcoal it makes give 480 s.
- **When it burns:** one second per second of work. The cookfire also burns down at a quarter rate when idle, because it gives light and warmth: a night beside it costs five branches. Forge and kilns keep their fuel when idle.
- **A new cookfire** starts with 120 s, the four sticks it is built from: twenty roasts, or four cooked meats, before anyone adds anything.
- **Running out:** a job in flight keeps its progress and its inputs and waits. The queue starts nothing. The work panel shows the reason once. Fuel arriving resumes it. Cancel still refunds.
- **Where fuel comes from:** the station first takes from its own storage and from depots in reach, in order branches, bark, charcoal, logs (charcoal first at a forge). It never takes planks or resin unasked. The player adds one piece at a time with the new **Add fuel** button, which names what it will burn, what that adds, and how many are carried. Guests use the same request path as crafting. The firebox holds 1800 s.
- **The screen:** "FIRE burning · 36 min of work left", or "The fire is out. Add branches, bark, resin, planks, logs or charcoal." (the forge line names charcoal first).
- **Light and flames:** the cookfire's glow and Niagara flames follow the fuel on host and guest. Kilns and the forge have no flame or sound assets, so nothing to switch.
- **Boiling and warmth:** `AQRCraftingBench::HasOpenFire()` is now true only while lit, so boiling water (`QRCharacter.cpp` `WantsToBoilAt`) and the warmth and `FIELD_FIRE` checks in `QRCharacterCamp.cpp` follow the fire without a change to those files. With an unlit fire, F opens the fire's screen, which says what to add. Boiling itself costs no fuel.
- **Save:** one field, `FuelSeconds = -1` in the build piece struct (`Source/QRSaveNet/Public/QRSaveTypes.h`, after `ResearchProjectId`), captured and applied beside the craft queue in `QRBuildModeComponent.cpp`. No version change. A save without it: a cookfire gets its starting sticks; a forge or kiln starts cold.

## C. Mesh-only build pieces

`Source/QuietRiftEnigma/{Public,Private}/QRBuildPieceActor.*`: a replicated actor with one static mesh component. `SpawnPlacedPiece` uses it for catalog rows with no class. The host sets the mesh before the actor finishes spawning; a guest receives the mesh reference and applies it. The build system still finds pieces by their tag component, so capture, restore and old saves are unchanged.

## Camp food (your one fix in `QRCampFood.h`)

`Ingredient` has `Count` and `Roasts`. Berries 5 for one roast, tubers 2, small cuts 1, the three large cuts 1 for two roasts. The recipe builder and the roast selection in `QRCraftingComponent.cpp` use them; servings may come from several stacks, and the roast takes the age of the oldest. Cancel refunds the full count.

## Needed from the coordinator

1. `Source/QuietRiftEnigma/Private/QRMissionHUDWidget.cpp` about line 107: `bRaw` turns true on a single berry, and the hint then says "Cook a meal". Count usable units and compare with `Food.Count`.
2. Same file, the Dawn hints (about line 124): "stay warm by a fire" should say the fire needs feeding.
3. `Tools/EditorScripts/qr_append_medical_combat.py` line 113: `FOD_MAWCAP_CAP` to `MAT_MAWCAP_CAP` (carried over from report 03).
4. `Source/QuietRiftEnigma/Private/QRCharacter.cpp` about line 628: drop `&& HasAuthority()` on the unlock toast (carried over).
5. Reimport the data tables: `qr_import_datatables.run(overwrite=True)`. `DT_BuildCatalog` is unchanged.
6. `qr_append_crude_arsenal_recipes.py` still holds the log handles. It skips rows that exist; if it is ever run with overwrite, run `qr_append_recipe_balance.py` after it.
7. CLAUDE.md save note: the build piece struct gained `FuelSeconds` inside v16.
8. Travois: decide on the container behaviour above; I will add the recipe when it exists.

## PIE checks

1. New Survival: pick up sticks and stones, place a cookfire. It is lit. Roast five berries without adding fuel.
2. Leave the cookfire idle for eight real minutes: glow and flames go out; F opens its screen with "The fire is out".
3. Queue cooked meat on a dead fire: one "fire is out" line; press Add fuel with a branch in the pack: the meat cooks and the flames return.
4. Let the fire die halfway through a 60 s recipe: progress stops; add fuel; it finishes; inputs were taken once.
5. Dead cookfire, branches in a depot within 25 m: queue a recipe; it takes one branch from the depot and starts.
6. Forge: add a log (reads about half of the cookfire figure), then charcoal.
7. Hold a canteen of unsafe water at a dead fire: F opens the screen; after fuel, F boils.
8. Save with a lit cookfire and a half-fuelled forge; load: both keep their fuel.
9. Load a save from before this change: cookfire lit, benches as before, mesh-only pieces present.
10. Co-op: host places a mesh-only catalog piece; the guest sees it and cannot walk through it.
11. Co-op, guest: Add fuel at the host's cookfire; the guest's branch is taken and both see the fire.
12. One berry at the fire: the roast row refuses with "Needs 5 unspoiled servings"; a large cut gives two roasts.
13. Workbench: a ferric axe asks for a plank; ten arrows ask for two branches.
14. Open a luggage wreck and the Command Bridge: clothes, sealed food and intel fragments appear.
