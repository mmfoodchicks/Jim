# Slice 6: Crafting, Research, Missions, Codex, QRCore, Build.cs (Fable second review)

**Reviewer:** Fable (second pass on `06_missions_crafting_opus.md`)
**Date:** 2026-12-10
**Method:** every cited function opened; callers re-grepped; all four CSVs (`DT_Recipes`, `DT_TechNodes`,
`DT_Research`, `DT_Items_Master`) re-parsed with the importer's own token rules; the merged research graph
simulated from a fresh start (what can ever be unlocked / crafted). Static only.
Paths relative to `QuietRiftEnigma/Source/` unless stated.

**Verdict: AGREE AFTER FIXES.** No finding is refuted. The diagnosis (crafting and research are dead end to
end) is right. But the fix plan as written produces a tree that **still cannot progress past `RS_CAMP_T0`**
(F6-2), loses 5 tech nodes and 27 recipes on import (F6-1, F6-3), and has three implementation blockers
(GC of transient nodes, `ApplyResearch` stomping the tree on every existing save, station check that never
runs on the bench).

**Tally:** 3 AGREE, 8 AMEND, 0 DISAGREE. 11 misses (4 B, 5 M, 2 L).

Two claims are stale or overstated: S6-2 is not live (no actor carries the component), and S6-3
"`AddResearchPoints` has no caller" (slice 5 added `QRRemnantSite.cpp:143`).

---

## Findings

| # | Verdict | Reason |
|---|---|---|
| S6-1 | AGREE, fix AMEND | Confirmed. Resolver move is legal. Three additions below. |
| S6-2 | AMEND | Code is as described, but severity **L**: dead code today. See below. |
| S6-3 | AGREE, fix AMEND | Confirmed. Fix has a GC bug and a save-compat bug. See below. |
| S6-4 | AGREE, fix AMEND | Confirmed (`QRCharacter.cpp:831`). Existing saves never get the bench. See below. |
| S6-5 | AGREE, fix AMEND | Confirmed. Station gate cannot work on the current bench class. See below. |
| S6-6 | AMEND | Confirmed; all four target ids exist in the master CSV. Two gaps below. |
| S6-7 | AMEND | Counts confirmed. Tier mapping is ambiguous and `DT_Research` has no table asset. See below. |
| S6-8 | AMEND | Right feature. Passive points bypass the supply cost as designed. See below. |
| S6-9 | AMEND | Confirmed (0 `REF_*.uasset` on disk, no loot source). Ordering + softlock notes below. |
| S6-10 | AGREE | Confirmed: none of the three ids has an asset. See F6-8 and F6-9 for two more mission bugs. |
| S6-11 | AGREE | Two readers remain: `QRSurvivalComponent.cpp:104` and the fallback timer at `QRHarvestableBase.cpp:206` (only when not `bClockedExternally`). Log only. |

### S6-1: fix AMEND
- **Module check passes.** `AssetRegistry` is a runtime module; QRItems may depend on it. QRSaveNet,
  QRCraftingResearch and `QRLootLibrary` (QRItems) all sit at or above QRItems, so
  `UQRItemDefinition::FindById` is reachable from each. Keep `FQRSaveSnapshot::ResolveItemDefinition` as a
  one-line forwarder (15 call sites). Also fold in the third copy, `QRCharacter.cpp:1063
  QRResolveItemDefinition`.
- **Do not latch a partial scan.** The cache is a function-`static` filled once
  (`QRSaveSnapshotLibrary.cpp:19-35`). Once crafting depends on it: skip setting `bScanned` while
  `Registry.IsLoadingAssets()`, and on a miss re-scan at most once per session-minute. Otherwise items seeded
  in the same editor session never resolve until restart.
- **`DT_Recipes.uasset` is not in the repo** (only the CSV; the importer creates it locally). The widget
  message Opus proposes is therefore the normal first-run state, not an edge case. Keep it.
- **Refund goes to the wrong place.** `DepositToInputs` (`QRCraftingComponent.cpp:279`) returns everything
  to `InputInventory` even when it was drawn from bench storage, and logs-and-loses what does not fit. See
  F6-5 for the shared fix.

### S6-2: AMEND (severity L)
`UQRLootContainerComponent` is never created by C++ (`CreateDefaultSubobject` / `NewObject`: 0 hits) or by
any editor script. Crash sites loot through their own path (`QRCrashSiteActor.cpp:170`, already on the
resolver). The fallback is still correct and costs three lines: in
`RollAndDepositWithOverflow`, `Def = Table ? ResolveDefinition(Table, Id) : nullptr; if (!Def) Def =
UQRItemDefinition::FindById(Id);`. Do it with S6-1; it is not a blocker.

### S6-3: fix AMEND (two blockers)
- **GC.** `NodeDefinitions` is a plain `TMap<FName, const UQRTechNode*>` (`QRResearchComponent.h`, private,
  no `UPROPERTY`). Transient nodes built with `NewObject` are collected at the next GC and every lookup
  dangles. Add `UPROPERTY(Transient) TArray<TObjectPtr<UQRTechNode>> OwnedNodes;` on the component and fill it
  in `InitializeTechNodes` (outer = the component).
- **Every existing save wipes the tree.** `ApplyResearch` (`QRSaveSnapshotLibrary.cpp:296`) assigns
  `TechNodeStates` wholesale. A v2-v7 save has an empty array there but a non-empty codex map, so the early
  return does not fire and the freshly initialised tree is replaced with nothing. Result: all nodes Locked,
  all gated recipes locked, on every save the user already has. Fix: new
  `UQRResearchComponent::RestoreNodeStates(const TArray<FQRTechNodeRuntime>&)` that merges by id (copy
  points / delivered / state for ids present in both, keep saved ids the tree does not know, keep tree ids
  the save does not know), then re-derives `Locked → ResearchPending` where prerequisites are met.
  `ApplyResearch` calls it instead of assigning.
- **Init order is fine.** `ApplyResearch` runs from `ApplyLoadedDataToPlayer` (`QRGameMode.cpp:436`), after
  `BeginPlay`. Build the tree right after the Research component is found (`QRGameMode.cpp:137`), before
  worldgen, because `SpawnAll` reads research (`QRWorldGenSpawner.cpp:287`).
- **Zero-cost roots never unlock.** `InitializeTechNodes` sets `ResearchPending` but never calls
  `TryUnlockNode`. Call it once per root at the end of init.
- "Energy" → Electronics is fine. `FQRTechNodeRow.Family` is an `FString`, so the import itself is safe.

### S6-4: fix AMEND
- **Old saves.** The starter kit is gated by `bColonyInfraSeeded` (`QRGameMode.cpp:494`), already true in
  every v6/v7 save. Seed the workbench separately: on load with `SaveVersion < 8`, run a bench-only pass
  (the per-class `HasNear` guard already makes it idempotent).
- **C++ fallback.** Add the station piece ids to `ResolvePieceClass` (`QRBuildModeComponent.cpp:412`) like
  the three existing ids, so benches restore before `DT_BuildCatalog` is reseeded.
- **Stamp the station before `FinishSpawning`.** One class serves 12 pieces. In `SpawnPlacedPiece`
  (`:427-430`), between `SpawnActorDeferred` and `FinishSpawning`, set the bench's station from `PieceId`.
  New placement and `RestoreFromSave` (`:566`) both go through this function.
- **Build gate.** `DT_Research` unlocks stations ("Stations: Anvil Forge"). Nothing in build mode checks
  research. Add `RequiredTechNodeId` to `FQRBuildPieceRow` (or a small id→node map beside the fallback) and
  hide locked stations. Without it the player places all 12 stations on day one.
- "Remnant Lathe" (7 recipes) is unlocked by no research ("Remnant Printer" and "Polymer Vat" are unlocked
  but have no recipes). Gate the Lathe piece on `TN_REMNANT_INTERFACE_T2`; skip Printer and Vat.

### S6-5: fix AMEND
- **The station check never runs.** `CanCraft` only tests the tag when the owner is an `AQRStationBase`
  (`QRCraftingComponent.cpp:139`). `AQRCraftingBench` derives from `AActor`. Move the tag onto the
  component: `UPROPERTY() FGameplayTag StationTag;` on `UQRCraftingComponent`, checked in `CanCraft` and in
  `QueueRecipe`, and used as the widget's list filter.
- **Tags must exist first.** `RequiredStation` is an `FGameplayTag`. Only `Station.Workbench`,
  `Station.AnvilForge`, `Station.Kiln` exist natively (`QRCore/Private/QRGameplayTags.cpp:144-153`). Add 12
  native tags, compile, then reimport; an unregistered tag imports as empty and the filter silently turns
  off. Write the CSV cell as `(TagName="Station.CampWorkbench")`.
- **Reusable inputs.** The importer hardcodes `IngredientNReusable = False` (`qr_import_datatables.py:166`).
  Set it from the master CSV category "Reference Component" / the `TOL_` prefix so tools are not eaten.
- Widget detail (inputs with have/need, lock reason from `CanCraft`): agree.

### S6-6: AMEND
- Remap is correct. The same four dead ids also appear in `DT_MainQuests.csv:11`,
  `DT_MissionsMainQuestline.csv:13` and `DT_MicroResearch.csv:15`. Remap them in the same commit.
- See F6-1: the CSV has a worse problem on the rows just below.
- Deliver without consuming: agree, but see S6-9 (record the delivery, do not re-check the item).

### S6-7: AMEND
- **`DT_Research` has no row struct and no table asset.** The importer's `TABLES` list does not include
  it, and its headers ("Supply Cost", "Research Effort") cannot map to properties. Do the whole resolution
  in Python, as `_convert_recipes_to_struct_csv` does for recipes: emit one struct CSV
  (`DT_ResearchGraph`: NodeId, DisplayName, Tier, Family, Prerequisites, RequiredReferenceIds, SupplyCost
  as `ID:qty+ID:qty`, Points, UnlockedRecipeIds, UnlockedStationIds) covering both `TN_` and `RS_` rows.
  Put the row struct in **QRCraftingResearch** (not QRCombatThreat). C++ then only splits on `+`.
- **Tier is ambiguous for four names.** "Tools" (T0/T1/T2), "Ammo" (T1/T2/T3), "Optics" (T1/T2/T3) and
  "Armor" (T1/T2) carry no tier in `Unlocked By`. A lowest-tier default unlocks Sniper Rounds and the
  Precision tools with the first project. `DT_Research."Unlocks"` lists recipe outputs per tier
  ("T3 Recipes: Sniper Rounds"); match the recipe's output name against it, fall back to lowest tier, log.
- **`TECH_<NAME>_T<n>` is the `DT_Research` naming scheme** (the armory CSVs use `TECH_AMMO_T1`,
  `TECH_MUZZLE_…`). Map it to `RS_<NAME>_T<n>`, else the lowest tier of that name. That covers
  `TECH_FIREARMS_T1` (1 recipe, missing from Opus's list) and sends `TECH_OPTICS_T2` to `RS_OPTICS_T2`
  instead of the parallel `TN_OPTICS_T2`.
- Prerequisite rule checked against all 38 rows: every name resolves, no self-loops. Good.
- Pre-unlock `RS_CAMP_T0`: do not use `ForceUnlockTechNode` (it stores `FLT_MAX` points into the save). Set
  state Unlocked directly.

### S6-8: AMEND
- **Passive points finish paid projects for free.** `AddResearchPoints` adds the full amount to *every*
  pending node of the family (`QRResearchComponent.cpp:79-91`; it does not "spread"). `RS_` nodes of that
  family would complete without supply or reference parts. Rule: a node with a supply cost takes points
  only after `bSupplyPaid`; family points skip unpaid nodes.
- **`TN_` nodes have no workable source.** Four families get no passive points at all (Water, Medicine,
  Food until Cooking is researched, Military until Armory). `TN_BASIC_TOOLING` (100 pts, gate of 13 nodes)
  would need about 100 crafts at 1 point each. Let the bench also direct effort at a pending `TN_` node
  (no supply cost). Passive points stay as a bonus.
- Hook the crafting award inside `UQRCraftingComponent::CompleteCurrentRecipe` (same module as research;
  it already finds the component for `CanCraft`). Add a public `GetNodeFamily(FName, EQRResearchFamily&)`.
- Save v8: add `bSupplyPaid` to `FQRTechNodeRuntime` as a `UPROPERTY`; old saves default to false. The
  migration step is a version bump only; the real work is the merge in S6-3.
- The bench's active project is not saved. After a load, a paid project must show **Resume** (free).

### S6-9: AMEND
- **Depends on slice 5 F5.** No `REF_*` asset exists until the user runs `qr_seed_master_items.py`. Loot
  entries and the depot seed resolve through the registry and are skipped silently without it. Log a
  warning per missing id.
- **Softlock.** `REF_TOOLMAKING_JIG` is required by about 25 projects and comes from one-time loot. If the
  player loses it, the tree is dead. Record each reference part the first time it is presented at the bench
  in a saved colony set (`KnownReferenceIds`, save v8); after that the item is not needed.
- Existing saves never get the depot seed (`bColonyInfraSeeded`). Seed the two starter parts in the same
  `SaveVersion < 8` pass as the workbench.
- 10% at Active wake can roll never. Guarantee the printhead on the first Active wake.

---

## New findings

### F6-1 (B) Six tech nodes share the row name `---`; five are lost on import
`DT_TechNodes.csv` rows 17-22 (`TN_METALWORK_T2`, `TN_CHEMISTRY_T1`, `TN_ELECTRONICS_T1`, `TN_CRYO_T2`,
`TN_ENERGETICS_T2`, `TN_DECRYPTION`) have the literal `---` in the row-name column, written by
`qr_append_crude_arsenal_recipes.py:224` and `qr_append_entry_tool_recipes.py:60`. A DataTable keeps one row
per name, so five of the six are dropped. Their names also carry literal quotes (`"""Metalwork Tier 2"""`).
The Python importer reads the CSV directly, so it still stamps these ids into 36 recipes' `RequiredTechNodeId`.
Once S6-3 loads nodes from the table, those 36 recipes (all crude-arsenal tiers and the decrypt spike) lock
forever. **Fix:** row name = `TechNodeId` in both appenders and the six CSV rows; drop the embedded quotes.

### F6-2 (B) The research tree deadlocks at the first project
Simulated with S6-6/7/8/9 applied and real stations: only `RS_CAMP_T0` (pre-unlocked) is ever reachable;
201 of 243 recipes can never be crafted.
- `RS_TOOLS_T0` (prerequisite of nearly everything) costs `CMP_FASTENER_SET`, crafted only at the Anvil
  Forge, which `RS_METALWORK_T0` unlocks, which needs `RS_TOOLS_T0` and costs `CMP_PLATE_PANEL` (crafted at
  the Anvil Forge, unlocked by Metalwork).
- Same shape: Chemistry costs Sealant Tube (Chem Bench, Chemistry); Ceramics costs a Ceramic Crucible (Kiln);
  Cooking costs Ceramic Tile + Charcoal; Armory costs Receiver Frame / Barrel Blank / Trigger Group (Firearms
  T2, which needs Armory).
- No loot table, node or reward gives any of these (grepped all C++ and scripts).

**Fix (data, no design change):** treat supply items that are produced only behind the project they pay for
as salvage. Add them to crash loot by wreck type (Engineering: Fastener Set, Plate Panel, Terminal Block;
MedBay / Galley: Sealant Tube, Ceramic Tile, Ceramic Crucible, Charcoal; Armory: Receiver Frame, Barrel
Blank, Trigger Group) and put 2 Fastener Sets in the starter depot. Add a `validate_research_graph()` step to
the importer that runs this reachability check and prints every unreachable node; it is 40 lines of Python.

### F6-3 (B) The importer silently drops 27 recipes: every firearm, ammo type and attachment
`resolve_token` looks names up in `DT_Items_Master` only. "Service Pistol", "Pistol Rounds", "Suppressor",
"Red Dot" and the rest live in `DT_ArmoryWeapons / Ammo / Attachments` (`DisplayName` → id). 27 rows go to
the `DROPPED` report and never reach the table. **Fix:** add the three armory CSVs to `items_by_name`. Six
names still will not resolve after that (`Rifle Carbine`, `Field Carbine`, `Marksman Rifle`, `DMR Rounds`,
`Marksman Rounds`, `Subsonic Pistol Rounds`): add an explicit alias dict and fail loudly on a miss.

### F6-4 (B) Ten recipes lose inputs beyond the sixth
`ings = ings[:6]` (`qr_import_datatables.py:144`) with no report line. `REC_024` (long-range sniper) has 11
inputs; `RC_WPN_BOLT_SNIPER`, `RC_WPN_PUMP_SHOTGUN`, `REC_014/015/016/023` have 8; three more have 7. The
top-tier weapons become the cheapest to build. **Fix:** extend `FQRRecipeTableRow` to 12 ingredient slots
(the table is reimported anyway) and report any overflow.

### F6-5 (M) Crafted output and refunds vanish when the pack is full
`DeliverOutput` ignores `Remainder` (`QRCraftingComponent.cpp:369-372`); `DepositToInputs` logs and drops
it. With weight and volume caps this is the common case for heavy outputs: ingredients gone, nothing
delivered. **Fix:** overflow goes to the bench `Storage`, then to a new
`OnOutputOverflow(UQRItemDefinition*, int32)` delegate that `AQRCraftingBench` answers by spawning an
`AQRWorldItem` (the pattern in `QRLootContainerComponent.cpp:84-100`). Use `SpawnActorDeferred` if
`InitializeFrom` must precede BeginPlay.

### F6-6 (M) Queue and in-flight craft are not saved
Nothing in `QRSaveNet` captures `RecipeQueue` / `CurrentRecipeId` / time remaining. Inputs are consumed at
start, so saving and quitting mid-craft destroys them. **Fix:** add the three fields to the piece state
(`CapturePieceState` / `ApplyPieceState`, `QRBuildModeComponent.cpp:475/495`) in the v8 bump. Bench `Storage`
contents need the same check.

### F6-7 (M) A bench keeps draining the last user's pack from any distance
`Bind` sets `InputInventory = PlayerInv` and nothing clears it. A queue blocked on missing inputs retries at
10 Hz and consumes them the moment the player picks them up anywhere on the map. **Fix:** in
`StartNextRecipe`, block with "Out of range" when the bound inventory's owner is farther than ~6 m from the
bench; in-flight crafts still finish.

### F6-8 (M) Fetch missions miss stacked pickups
`HandleItemAdded` is driven by `OnItemAdded`, which `TryAddItem` broadcasts only for a **new** stack
(`QRInventoryComponent.cpp:149`); the merge path (`:108-124`) broadcasts nothing. Six fibers picked up one
at a time count as 1. **Fix:** broadcast a delta event on merge (new `OnItemQuantityAdded(ItemId, Delta)`)
and have the director listen to that instead. Related, log only: dropping and re-picking an item counts
again, and items are not handed in on completion.

### F6-9 (M) A leader's food directive turns into a fiber run after reload
`IssueDirectiveMission` patches `TargetId` on a copy of the template (`QRMissionDirector.cpp:126-131`). The
save stores only id → progress (`QRGameMode.cpp:1043`); load calls `StartMissionById`, which rebuilds from
the unpatched row. **Fix:** save `TargetId` and `TargetQuantity` per active mission (v8) and reapply them.

### F6-10 (L) Duplicate recipe rows
`RC_EQP_HATCHET_T2/T3` and `RC_EQP_PICKAXE_T2/T3` each appear twice (identical rows, e.g. lines 94-95).
`REC_014..023` duplicate `RC_` recipes for the same outputs. Dedupe in the CSV; make the importer report
repeats.

### F6-11 (L) Small ones, log only
- `OnFailed` fires at 10 Hz while a queue is blocked (`:399`). No listener today; a toast would spam.
- `FindNearbyDepots(FGameplayTag())` matches by equality (`QRStationBase.cpp:82`), so the "all depots"
  comment in `CountAvailable` is wrong. Dormant: no crafting owner is an `AQRStationBase`.
- `MicroResearchDefinitions` has no setter; micro-research is dead. Out of the agreed scope; note for later.
- Co-op: the widget calls `QueueRecipe` / `CancelCurrentTask` directly on the client. Logged, not fixed.

### Checked, no issue
- Build.cs graph is acyclic and matches the stated order. `QRCoreSettings.h` includes
  `Engine/DeveloperSettings.h` with only a private dependency in QRCore; this compiles for other modules
  because Engine re-exports the module, so leave it.
- Codex subsystem: `Record` is monotonic, export/import merge is monotonic. Nothing new.
- `RollNewMission` weighted pick and `CompleteMission` copy-before-remove are correct.

---

## Recommended implementation order (amended)

1. **Data first** (no compile needed, unblocks everything): F6-1 row names; S6-6 remap in four CSVs; F6-10
   dedupe; F6-3 armory name map; F6-2 `validate_research_graph()` in the importer.
2. **S6-1** resolver move (+ S6-2 fallback, scan-latch fix) and recipe-table default.
3. **S6-5 + S6-4 together:** 12 native station tags, `StationTag` on the component, importer station /
   reusable / `Unlocked By` mapping (S6-7 Python side), F6-4 slots, station pieces with pre-`FinishSpawning`
   stamp, build gate, starter bench incl. old saves. Widget filter and detail.
4. **S6-3 + S6-7 C++ side:** graph row struct in QRCraftingResearch, `OwnedNodes`, `RestoreNodeStates`
   merge. This must land before or with step 5; never ship node loading without the merge.
5. **S6-8** Research Bench, paid-only points rule, `TN_` effort, `KnownReferenceIds`; **save v8** in one
   bump: `bSupplyPaid`, known references, craft queue (F6-6), mission target (F6-9).
6. **S6-9 + F6-2 loot:** reference parts and bootstrap salvage in crash loot and the starter depot. Re-run
   the validator; it must report zero unreachable nodes before this slice is signed off.
7. F6-5, F6-7, F6-8 (independent, small).

Step 6 needs the user to have run `qr_seed_master_items.py` (slice 5 F5); say so in the hand-off.
