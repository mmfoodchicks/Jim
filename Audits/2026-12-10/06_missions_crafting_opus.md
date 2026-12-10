# Slice 6 — Crafting, research, missions, codex, QRCore, Build.cs (Opus audit, IN PROGRESS)

Working notes; will be finalised before the Fable review.

## Findings so far

### S6-1 (B) Crafting is dead at runtime: no recipe table and no item-definition table
- **No recipes:** `UQRCraftingComponent::RecipeTable` is never assigned,
  by C++ or by any editor script. `AQRCraftingBench` creates the
  component bare (`QRCraftingBench.cpp:24`). As a result:
  - The craft widget iterates `RecipeTable->GetRowMap()` and lists
    nothing (`QRCraftingWidget.cpp:181`).
  - `QueueRecipe` fails.
- **No outputs or refunds:** `FindItemDefinition` reads
  `ItemDefinitionTable` (a DataTable with a reflected "Definition"
  column), and no such table exists anywhere in the project. Even with
  recipes:
  - `DeliverOutput` returns without giving the item
    (`QRCraftingComponent.cpp:366`).
  - Cancel and rollback refunds are lost, with a log line
    (`DepositToInputs`).
- **Fix:**
  - Move the asset-registry resolver (now `FQRSaveSnapshot::ResolveItemDefinition`,
    QRSaveNet) down into QRItems as `UQRItemDefinition::FindById(FName)`.
    QRItems gains the "AssetRegistry" dependency.
  - `FQRSaveSnapshot` forwards to it.
  - `FindItemDefinition` uses the table when one is set, otherwise this
    resolver.
  - `UQRCraftingComponent::BeginPlay` soft-loads
    `/Game/QuietRift/Data/DT_Recipes` when `RecipeTable` is null. That
    asset is created by `qr_import_datatables.py`.
  - The widget shows "No recipe table — run qr_import_datatables.py"
    when the table is still null.

### S6-2 (B) Loot containers give nothing: same table problem
`UQRLootLibrary::RollAndDepositWithOverflow` does
`if (!ItemDefinitionTable) continue;` (`QRLootLibrary.cpp:144`).
`UQRLootContainerComponent::ItemDefinitionTable` is never set. Every
container roll is therefore dropped.

**Fix:** fall back to `UQRItemDefinition::FindById` from S6-1. To check
in slice 2's container path: was looting already re-routed? Verify
before fixing.

### S6-3 (B) Research is dead: no tech nodes loaded, no point source, no UI
- **Nodes never loaded:** `UQRResearchComponent::InitializeTechNodes`
  has no caller, and no `UQRTechNode` assets exist (0 `TN_*.uasset`).
  The only tech data is `DT_TechNodes.csv` → `FQRTechNodeRow`, which
  lives in QRCombatThreat and holds strings. `TechNodeStates` is
  therefore empty:
  - `IsTechUnlocked` is always false.
  - Every recipe whose `RequiredTechNodeId` was filled by the importer
    (the reverse map of `UnlockedRecipeIds`) is locked forever, because
    the GameState always carries a Research component.
- **No way to earn points:**
  - `AddResearchPoints` has no caller (`ForceUnlockTechNode` is
    cheat-only).
  - `ResearchPointsPerSecond` only feeds micro-research.
  - There is no research UI.
- **Data mismatch:** `DT_TechNodes` uses family "Energy" (4 rows), which
  `EQRResearchFamily` lacks.
- **Mechanical fix:** the game module builds transient `UQRTechNode`s
  from `DT_TechNodes` in `AQRGameMode::BeginPlay`, before the save
  applies research state. It maps "Energy" to Electronics and splits
  `+`-separated lists, then calls `InitializeTechNodes`.
- **Design question for the user:** how does the player earn research
  points? The GDD has a research catalog (`DT_Research.csv`: supply cost
  plus effort). Without a source, loading the nodes makes the lock real.

### S6-4 (B) No crafting bench exists in a normal game
`AQRCraftingBench` is never spawned, has no build-catalog row, and the
starter colony does not include one. The craft widget only opens from a
bench (`QRCharacter.cpp:810`). Crafting is unreachable outside levels
where a designer hand-placed a bench.

**Fix:**
- Add a "Workbench" gameplay build piece (`ActorClass = AQRCraftingBench`,
  using the `GAMEPLAY_PIECES` pattern from slice 4).
- Put a starter workbench in `SpawnColonyInfrastructure`.

### S6-5 (M) Every bench offers all 243 recipes, with no station filter or ingredient list
- **No station filter:** the importer writes `RequiredStation = ''` for
  every row (`qr_import_datatables.py:152`), so all 12 station types
  (Camp Workbench, Machine Bench, Anvil Forge, …) collapse into one.
- **No list detail:** the widget lists every row with just a name and
  "Queue". It shows no inputs, no lock state and no reason a craft
  would fail.
- **Design question:** one universal bench for now, or per-station
  benches?

## User answers (2026-12-10)
- Research: **both** — Research Bench (supply items) + passive points from crafting / harvesting / remnant study.
- Stations: **real stations** — per-recipe station, 12 build pieces, starter Camp Workbench.

## Questions for the user (slice 6) — answered above
1. **Research loop:** how should research points be earned?
   - (a) A Research Bench where you spend supply items, per `DT_Research`.
   - (b) Passive points from doing the thing: crafting, harvesting,
     studying remnants.
   - (c) Both.
2. **Stations:** one universal workbench for v1, or real per-station
   benches (12 types)?

## Part 2 of the audit (read 2026-12-10, after the user answers)

### S6-6 (B) Tech nodes require reference parts that do not exist
`DT_TechNodes` gates four nodes on `REF_BASIC_TOOLING`, `REF_METALWORK_SCHEMA`,
`REF_POWER_REGULATOR` and `REF_OPTICS_BENCH`. None of these ids is in
`DT_Items_Master` (its 18 REF_ rows have other names). `TN_BASIC_TOOLING` is a
prerequisite of most of the tree, so nearly every node is unreachable even
after S6-3 loads them. `DeliverReferenceComponent` also has no caller.

**Fix:**
- Remap in the CSV: `REF_BASIC_TOOLING` → `REF_TOOLMAKING_JIG`,
  `REF_METALWORK_SCHEMA` → `REF_FORGE_DIE_SET`, `REF_POWER_REGULATOR` →
  `REF_INVERTER_MODULE`, `REF_OPTICS_BENCH` → `REF_OPTICS_CALIBRATION_PRISM`.
- The Research Bench (S6-8) delivers a held REF item to the node that wants
  it. Delivery does not consume the item: reference parts are reused across
  many projects (`bIsReusableCraftingInput`).

### S6-7 (B) Two research catalogs; recipes point at both and the importer reads neither
- `DT_TechNodes` (21 `TN_` nodes: family + points) and `DT_Research` (38
  projects: supply cost, required reference parts, effort, prerequisites by
  name) are separate graphs.
- `DT_Recipes."Unlocked By"` holds 100 `TN_` ids, about 85 `DT_Research`
  names (`Firearms`, `Ammo`, `Optics`, ...), and 77 `—` / `T0 Primitive`.
  Dangling values: `Tailoring T0/T1/T2` (9 recipes, no such research),
  `Metalwork T2` (3), `TECH_OPTICS_T2` and `TECH_OPTICS_T2, TECH_POWERGRID_T1` (4).
- The importer ignores that column. It fills `RequiredTechNodeId` from the
  reverse map of `TN.UnlockedRecipeIds`, which only 5 nodes fill. So about
  180 intended locks are lost, and the ~30 that remain sit behind the dead
  tree (S6-6).

**Fix: one runtime graph.**
- The game module builds transient `UQRTechNode`s from both tables in
  `AQRGameMode::BeginPlay`, before a save applies research state.
  - `TN_` rows as written; family "Energy" → Electronics.
  - Each `DT_Research` row → `RS_<NAME>_T<tier>` (e.g. `RS_OPTICS_T2`).
    Effort → `ResearchPointsRequired`. Family from a name table
    (Optics/Electronics/Powergrid/Thermal → Electronics; Firearms/Ammo*/
    Wpn*/Armory/Accessories/Grip/Muzzle/Magazines/Armor → Military;
    Cooking → Food; Chemistry/Polymers/Seals/Tanning/Ceramics → Materials;
    Metalwork/Machining/Finishing/Tools/Woodwork/Camp/Field Kit →
    Metalwork; Remnant Systems Fab → Remnant).
  - Prerequisite names resolve to the next-lower tier of the same name, else
    the lowest tier of that name.
  - Supply cost and required reference parts go into a side table the bench
    reads.
- The importer maps `Unlocked By` per recipe: a `TN_` id as is; a research
  name (with optional `T<n>`) → its `RS_` id; `TECH_OPTICS_T2` →
  `TN_OPTICS_T2`; `TECH_POWERGRID_T1` → `RS_POWERGRID_T1`; `Metalwork T2` →
  `TN_METALWORK_T2`; `Tailoring *` → none, logged; `—` / `T0 Primitive` →
  none. A comma list keeps its first id (the row has one field), logged.
- New Game pre-unlocks `RS_CAMP_T0`: the colony starts with a Camp
  Workbench, which is what that project unlocks.

### S6-8 (B) Research Bench + passive points (user decision: both)
- `AQRResearchBench`, a station build piece. A programmatic
  `UQRResearchWidget` lists:
  - `RS_` projects whose prerequisites are met, with supply cost, required
    reference parts (have / missing) and effort. **Start** consumes the
    supply cost from the player's pack and marks the project paid. The
    bench then adds `BenchEffortPerSecond` (default 1) to that node while
    the game runs.
  - `TN_` nodes waiting on a reference part, with a **Deliver** button.
- New `UQRResearchComponent::AddPointsToNode(NodeId, Points)` (the family
  version spreads over every pending node).
- Passive points (`AddResearchPoints` by family):
  - Crafting: 1 point per 30 s of craft time (minimum 1) to the family of
    the recipe's unlock node, else Materials.
  - Harvesting flora: 0.5 Ecology. Farm plot harvest: 0.5 Agriculture.
  - Remnant study: Remnant (landed in slice 5).
- Save: `AccumulatedResearchPoints` already persists. "Supply paid" needs a
  new runtime bool and save field (save v8).

### S6-9 (B) Reference parts have no source in the world
The 18 `REF_` items are "Found" items, but no loot table, node or reward
gives one. Even with S6-6 fixed, the tree stops at the first reference part.

**Fix:**
- Add REF items to crash loot following the CSV "Where to Find" column:
  - Engineering (hero + minor PowerCore): Forge Die Set, Machine Bench
    Guide Rail, Inverter Module.
  - Avionics: Electronics Diagnostic Tester, Optics Calibration Prism.
  - Galley: Galley Burner Head. MedBay: Reactor Glass Set.
  - Armory: Receiver Alignment Jig, Primer Die Set.
  - Command Bridge: Encrypted Core Capsule.
- The starter depot seeds `REF_SURVIVAL_MANUAL` and `REF_TOOLMAKING_JIG`,
  since the first projects need them.
- Remnant study has a 10% chance to give `REF_REMNANT_PRINTHEAD` at Active
  wake.
- The remaining REF items (Kiln Thermocouple, Grinding Wheel Core, Sawblade
  Pattern, Polymer Extruder Nozzle, Thermal Coupler) join the closest wreck
  table at low chance.

### S6-10 (M) Mission fetch targets have no item asset
`DT_MissionTemplates` asks for `MAT_FIBER_BUNDLE`, `MAT_CLOTH_PATCH` and
`CMP_BUCKLE_SET`. None has a definition asset, so those missions can never
complete. Fixed by slice 5 F5 (`qr_seed_master_items.py`) once the user runs
it. No code change.

### S6-11 (L) Two day-length knobs
`UQRCoreSettings::DayLengthSeconds` (harvest regrowth) and
`AQRGameMode::DayLengthRealSeconds` (world clock) are both 1200 but are
separate. Covered by slice 5 S5-16 (regrowth moves to game hours).

### Checked, no issue
- Build.cs graph is acyclic: QRCore ← QRItems ← {QRSurvival, QRLogistics}
  ← QRCraftingResearch ← QRColonyAI ← QRCombatThreat; QRSaveNet and QRUI
  sit above those; the game module is on top.
- `UQRMissionDirector` gets its table from a constructor `FObjectFinder`
  (`QRGameMode.cpp:96`). Its 8 templates rely on defaults for reward source
  and location rule, which is fine.
- Codex persistence was verified in slice 2.

## Recommended implementation order (standing instruction: recommended options)
1. S6-1 resolver move + recipe-table default; S6-5 importer station mapping
   and widget filter / detail.
2. S6-6 CSV remap; S6-7 graph build + importer `Unlocked By` mapping.
3. S6-4 + stations: 12 station build pieces (mesh fallbacks), starter Camp
   Workbench; recipes filtered by the bench's station.
4. S6-8 Research Bench, widget, passive points, save v8.
5. S6-9 REF sources.
6. S6-2 loot container table.
