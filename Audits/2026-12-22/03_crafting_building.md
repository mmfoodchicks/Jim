# Crafting, research and base building audit, 2026-12-22

One pass: walked the slice as a solo New Survival player and as a co-op guest by reading the code, then fixed what was certain.
Nothing here has been compiled in Unreal or played. Every co-op fix is new network code that has never run.

Paths are under `QuietRiftEnigma/Source/` unless they start with `Tools/` or `Content/`. Line numbers are as of this pass.

## What was checked

| Check | Result |
|---|---|
| `Tools/Tests/build_supply.cpp` (g++ -std=c++20 -Wall -Wextra -Werror) | pass |
| `Tools/Tests/test_progression.py` (new) | pass: 268 of 268 recipes, 68 of 68 research nodes, all 14 stations, every build cost; 239 of 290 item rows reachable, the other 51 listed in `Tools/Tests/progression_accepted.txt` |
| Same test with the stone axe removed | fails as it should (19 recipes, 7 nodes, Research Bench blocked on logs) |
| `qr_import_datatables.check()` offline | before: 1 unreachable recipe (`RC_MED_ANTIBIOTIC`). After the data fix: 0 nodes, 0 recipes |
| CompileCheck `--module QRCraftingResearch` | 8 files, 0 errors |
| CompileCheck `--module QRLogistics` | 5 files, 0 errors |
| CompileCheck `--files` on the 8 game-module files I edited (`QRBuildModeComponent`, `QRDepotActor`, `QRBuildPieceSelectorWidget`, `QRCraftingBench`, `QRCraftingWidget`, `QRResearchWidget`, plus the two module files above) | 1 error, not from this pass: `QuietRiftEnigma/Public/QRFieldShelter.h:23` "no matching constructor for AQRFieldShelter" (the bedroll class, unchanged since the last good UE build; a stub gap) |
| Mass and bulk of every recipe against `DT_ItemStats.csv` | script run once; results in "Item numbers" below |

Not machine-checked: RPC wiring (the tool does not model replication), `LoadObject` of `DT_ResearchGraph` on a guest, and anything visual.

## Findings

Severity: **A** breaks the loop, **B** plainly wrong to a player, **C** rough edge.

### Building

| # | Sev | Where | What the player saw | Status |
|---|---|---|---|---|
| 1 | A | `QuietRiftEnigma/Private/QRBuildModeComponent.cpp` `UpdateGhost` | A co-op guest got "Only the host can build." on every piece | Fixed: the guest's ghost stays local; left click sends `Server_RequestPlace` (944) with the piece, eye, aim and yaw. The host solves the pose again with the same code as the ghost (`SolvePlacement`), then checks research, cost, reach and overlap (`PlaceSolved`) and answers with `Client_PlaceResult`. An eye point more than 3 m from the guest's pawn is replaced by the pawn's own |
| 2 | A | same file, `ConsumeMaterials` (795) | Build mode paid only from the pack. A wall is 3 logs; a log is one per stack and three cells, so most pieces could not be carried | Fixed: pack first, then colony depots whose pull radius covers the build site, nearest first (`AQRDepotActor::StoragesServing`, rules in `QRBuildSupplyRules.h`). The plan is made in full before anything is taken |
| 3 | B | readout and `QRBuildPieceSelectorWidget.cpp` | Cost showed "have / need" from the pack only | Fixed: `CostLine` shows what is carried and what the depots in reach hold; the refusal names the item still missing |
| 4 | B | `RequestRemoval` | A guest pressing F on a piece in build mode did nothing | Fixed: `Server_RequestRemoval` (piece within 9 m of the guest), same two-press dismantle, answer comes back as a notice |
| 5 | C | `IsCreative()` | Asked the game mode, which a guest does not have: a guest in a creative game was charged | Fixed: reads the replicated game state |
| 6 | C | overlap refusal | "Blocked" with no hint | Fixed: "Too close to another piece. Move it or rotate with R." |
| 7 | C | `SpawnPlacedPiece` (1047) | Catalog pieces with no actor class spawn as a bare actor that does not replicate: a guest cannot see or collide with them. Cabin frames, benches, depots, shelters and fires do replicate | Open |
| 8 | C | dismantle (1309) | Gives back half of each cost, rounded down; a one-item cost gives nothing. The first press says what comes back | Not changed: reads as intended |

### Benches and hand crafting

| # | Sev | Where | What the player saw | Status |
|---|---|---|---|---|
| 9 | A | `QuietRiftEnigma/Private/QRCraftingWidget.cpp` queue, cancel and clear buttons | A guest could not craft anything, by hand or at a bench: the buttons called host-only functions on the guest's machine and nothing happened | Fixed: `UQRCraftingComponent::RequestQueue` / `RequestCancel` (`QRCraftingResearch/Private/QRCraftingComponent.cpp` 261). A guest's request goes through their own hand-crafting component (the only one they may call the host on); the host checks they stand at the station and that the recipe is researched. Refusals come back and show in the work panel |
| 10 | A | `QRCraftingComponent.cpp` `TickComponent` (991) | The queue also ran on guests: a guest's copy could start a recipe and take items from its local pack | Fixed: the queue runs on the host only |
| 11 | B | `InputInventory` / `OutputInventory` (one pair per bench) | Two players at one bench: whoever opened it last paid for, and received, everything in the queue | Fixed: each queued recipe remembers who asked (`QueueRecipeFor`, 413). It is paid from and delivered to that player's pack, then bench storage. If they walked away the result goes to bench storage or drops at the bench, never to another player |
| 12 | B | `CountAvailable` (552) | Benches counted only the pack and their own storage. The depot path went through a station class nothing uses, so "colony stores" never fed a bench | Fixed: benches also count and draw from depots that reach them, after the pack and bench storage. Research supply costs use the same pool |
| 13 | C | `StartNextRecipe` (884) | A blocked recipe fired its failure message ten times a second | Fixed: once per new reason |
| 14 | C | queue | No limit on queue length | Fixed: 20, with a message |
| 15 | C | walking away | A bench keeps working with nobody there; hand crafting continues while you walk. Cancel refunds inputs | Checked by reading, not changed |
| 16 | C | power and fuel | No station needs fuel or power; the cookfire never burns down | Not changed: design question 5 |

### Research

| # | Sev | Where | What the player saw | Status |
|---|---|---|---|---|
| 17 | A | `QuietRiftEnigma/Private/QRResearchWidget.cpp` start, stop, study | A guest's Research Bench buttons called the bench directly on the guest's machine: nothing reached the host | Fixed: `RequestCommand` through the same relay; the bench acts for that player's pack (`StartProjectFor`, `StudyPartsFor` in `QRCraftingBench.cpp`) and answers with the line to show |
| 18 | B | `QRCraftingResearch/Private/QRResearchComponent.cpp` | The tree's definitions were built only by the game mode. A guest's Research Bench listed nothing, and lock hints could not name the research a recipe needs | Fixed: a guest builds the definitions from `DT_ResearchGraph` at start (`BuildDefinitionsForClient`, 31); states still arrive by replication |
| 19 | B | same | "Handled items" lived in a map that does not replicate: a guest's Field Notes showed every discovery as missing | Fixed: replicated `DiscoveredItemIds`, filled on the host as items are handled and after a load |
| 20 | B | `QuietRiftEnigma/Private/QRCharacter.cpp` 628 | The "new idea" toast is bound only on the host | Half fixed: guests now get `OnTechNodeUnlocked` (`OnRep_TechNodeStates`, 43). The binding itself is in a file I may not edit: see "Needed from the coordinator" |
| 21 | C | research in normal play | Field Notes unlock by picking things up; bench projects show supplies as have / need, parts as Studied / Ready / Missing, and list what each unlocks. The starter depot holds the manual, jig and fasteners | Checked by reading, not changed |

### Data

| # | Sev | Where | What | Status |
|---|---|---|---|---|
| 22 | B | `Content/QuietRift/Data/DT_Recipes.csv` `RC_MED_ANTIBIOTIC` | Asked for `FOD_MAWCAP_CAP`, which nothing drops. The mawcap plant gives `MAT_MAWCAP_CAP` | Fixed: one cell. The appender that wrote the row still has the old id (see below) |
| 23 | C | `DT_Items_Master.csv` | 51 item rows have no drop and no recipe. None is an input to anything | Listed in `Tools/Tests/progression_accepted.txt` with reasons; design questions 1 to 3 |
| 24 | C | `QuietRiftEnigma/Private/QRWorldGenSpawner.cpp` 258 | Loot template `EngineeringWreck` is used by no placed wreck | Open: harmless, its parts are on the Engineering Core hero wreck |

### Item numbers (against the coordinator's `DT_ItemStats.csv`)

| # | Sev | What becomes silly | Suggestion |
|---|---|---|---|
| 25 | B | A 3.5 kg log saws into 4 planks weighing 7.2 to 8.4 kg (all four wood types) | 2 planks per log, or planks near 0.9 kg |
| 26 | B | `RC_MAT_BRICK_FIRED` 3.5 kg in, 12.6 kg out; `RC_MAT_GLASS_SHEET` 1.2 in, 3.0 out; `RC_MAT_STONE_BRICK` 4.4 in, 8.0 out | Lower the output count or the item mass |
| 27 | C | A whole log is the handle of every sword, axe, spear and pick, the body of a 1.5 kg club, and the shafts of 10 arrows or bolts (35 recipes) | Branches or one plank |
| 28 | C | Woodwork research asks for 8 logs: 26 cells, three trips with a sling | Fine now that benches draw from depots; say so in the hint |
| 29 | C | Walls 3 logs, foundations 4, Sawbench 6, Research Bench 4. Planks are not used by any building | Fine with depot payment; planks for walls is a design call |

No recipe needs more than 13 cells of inputs at once.

## What changed

- New: `QuietRiftEnigma/Private/QRBuildSupplyRules.h`, `Tools/Tests/build_supply.cpp`, `Tools/Tests/test_progression.py`, `Tools/Tests/progression_accepted.txt`.
- `QuietRiftEnigma/{Public,Private}/QRBuildModeComponent.*`: depot payment, guest place and remove requests, clearer refusals. The component now replicates (no replicated fields; it needs the channel for its requests).
- `QuietRiftEnigma/{Public,Private}/QRDepotActor.*`: `StoragesServing`.
- `QuietRiftEnigma/Private/QRBuildPieceSelectorWidget.cpp`: cost text.
- `QRCraftingResearch/{Public,Private}/QRCraftingComponent.*`: requests, per-recipe requester, host-only queue, depot stockpiles, queue limit, quieter failures.
- `QRCraftingResearch/{Public,Private}/QRResearchComponent.*`: guest definitions, unlock event on guests, `DiscoveredItemIds`.
- `QuietRiftEnigma/{Public,Private}/QRCraftingBench.*`, `QRCraftingWidget.*`, `QRResearchWidget.*`: use the requests; show the host's answer.
- `Content/QuietRift/Data/DT_Recipes.csv`: one cell (finding 22). No item, recipe or research row was added or removed.

No save format change. Who asked for a queued recipe is not saved: after a load, a queued recipe is paid by whoever opens the bench, as before.

## Needed from the coordinator

1. `QuietRiftEnigma/Private/QRCharacter.cpp` 628: the unlock toast is bound with `if (IsLocallyControlled() && HasAuthority())`. Drop `&& HasAuthority()` so a guest sees "new idea" lines. The game state may not exist yet in a guest's `BeginPlay`; bind again on possession if it was null.
2. `Tools/EditorScripts/qr_append_medical_combat.py` 113 still writes `FOD_MAWCAP_CAP x2`. Change it to `MAT_MAWCAP_CAP x2` so a rebuilt table matches. The script skips rows that exist, so it will not undo the fix.
3. After pulling: reimport the data tables (`qr_import_datatables.run(overwrite=True)`).
4. `AQRCharacter::HandCrafting` and `Build` must stay replicated components on the pawn: both now carry the guest's requests.
5. Depot and settlement panels are still host-only ("Settlement controls are host-only."). A guest can build from a depot and craft from it but cannot open it. Not in my files.

## Left open

- Finding 7: plain catalog pieces do not replicate.
- A guest still cannot open depot storage (above).
- Design questions:
  1. 36 item rows (17 clothes, plus vests, barding, kits, pouches, placeables) have no source. Add loot or recipes, or drop the rows?
  2. Mount feed `FOD_GRAIN_SACK` and `FOD_AROMA_POD`, and boar bait `FOD_FIELD_RATION`, are named by code but cannot be obtained. Which real foods should stand in?
  3. Travois and drag sled have no recipe. With logs one per stack, should one of them be the early hauling tool?
  4. Planks: 2 per log, or lighter planks (finding 25)? Should walls cost planks once a Sawbench exists?
  5. Should the cookfire, kiln and forge burn fuel?
  6. Should a guest be allowed to dismantle pieces the host placed? They can now.

## PIE checks

1. Solo, New Survival: with 3 logs in the Colony Stores depot and none carried, place a timber wall within 25 m of the depot. Readout shows the depot count; the logs leave the depot.
2. Same wall 40 m from any depot: refusal names the log and says "carried or in a depot within reach".
3. Carry 1 log, depot holds 5: a wall takes the carried log first, then 2 from the depot.
4. Camp Workbench beside the depot, inputs only in the depot: the recipe shows them as held and crafts.
5. Queue a recipe, walk 10 m away: it finishes; the result is in bench storage or on the ground at the bench.
6. Queue with a missing input: one "missing" message, not a stream; add the input and it starts.
7. Co-op, guest: B, craft cordage. It queues, finishes and lands in the guest's pack.
8. Co-op: host and guest both queue at one workbench. Each pays from and receives into their own pack.
9. Co-op, guest: place a cookfire and a wall. Both appear for both players; the guest's pack or the depot is charged once.
10. Co-op, guest: aim at a spot that overlaps another piece and click. Refusal text appears; nothing is charged.
11. Co-op, guest: F twice on a wall in build mode. It is dismantled; salvage goes to the guest.
12. Co-op, guest: open the Research Bench. Projects are listed; Study, Start and Stop work and show the host's answer.
13. Co-op: host finishes a project. After the coordinator's line 628 change, the guest sees the unlock toast.
14. Co-op, guest: pick up a new item, open Field Notes. The discovery shows as found.
15. Queue 21 recipes: the 21st is refused with "The queue is full."
16. Save with a recipe queued, load: the queue is still there and runs.
