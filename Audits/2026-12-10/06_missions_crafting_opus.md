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

## Still to read
- `QRResearchComponent.cpp`: tech init source, points, unlock flow.
- How the player reaches a craft bench: are `AQRCraftingBench` and
  `AQRStationBase` placed or buildable?
- `QRMissionDirector.cpp`, beyond the slice 4 part 2 touch.
- `QRCodexSubsystem` and `QRCodexWidget`.
- `QRCore`: `QRMath`, `QRValidationSubsystem`, gameplay tags.
- The Build.cs dependency graph: check it for cycles.
