# Slice 6 — agreed fix list (Opus audit + Fable review reconciled)

Sources:
- `06_missions_crafting_opus.md`.
- `06_missions_crafting_fable.md`, verdict AGREE AFTER FIXES.

User decisions:
- Research uses **both** a Research Bench and passive points.
- Stations are **real**, per recipe.
- Standing instruction: take the recommended options.

Opus accepts every Fable amendment and all eleven new findings. There
are no open disagreements.

## Part 1 — data, importer, resolver

| id | fix |
|---|---|
| F6-1 | `DT_TechNodes.csv` rows 17-22: row name = `TechNodeId`, embedded quotes dropped. Both appenders (`qr_append_crude_arsenal_recipes.py`, `qr_append_entry_tool_recipes.py`) write the id as the row name. |
| S6-6 | REF remap (`REF_BASIC_TOOLING` → `REF_TOOLMAKING_JIG`, `REF_METALWORK_SCHEMA` → `REF_FORGE_DIE_SET`, `REF_POWER_REGULATOR` → `REF_INVERTER_MODULE`, `REF_OPTICS_BENCH` → `REF_OPTICS_CALIBRATION_PRISM`) in `DT_TechNodes`, `DT_MainQuests`, `DT_MissionsMainQuestline`, `DT_MicroResearch`. |
| F6-10 | Dedupe identical recipe rows; the importer reports repeats. |
| F6-3 | The importer's name→id map adds the three armory CSVs (DisplayName → id) plus an explicit alias dict for the six leftover names; an unresolved name is a loud failure in the report. |
| F6-4 | `FQRRecipeTableRow` grows to 12 ingredient slots; the importer reports overflow. |
| S6-5 (data) | 12 native `Station.*` tags. The importer writes `RequiredStation` as `(TagName="Station.X")` and sets `IngredientNReusable` for Reference Component / `TOL_` inputs. |
| S6-7 (Python) | The importer emits `DT_ResearchGraph` (struct CSV: NodeId, DisplayName, Tier, Family, Prerequisites, RequiredReferenceIds, SupplyCost `ID:qty+…`, Points, UnlockedRecipeIds, UnlockedStationIds) from `DT_TechNodes` + `DT_Research`. Tier disambiguation uses the `Unlocks` text; `TECH_<NAME>_T<n>` → `RS_<NAME>_T<n>`. Each recipe's `Unlocked By` maps to one node id. |
| F6-2 | `validate_research_graph()` in the importer: reachability from a fresh start, printing every unreachable node or recipe. |
| S6-1 | `UQRItemDefinition::FindById` in QRItems (AssetRegistry). `FQRSaveSnapshot::ResolveItemDefinition` and `QRResolveItemDefinition` forward to it. No partial-scan latch; a miss re-scans at most once a minute. The crafting component soft-loads `DT_Recipes` when unset; the widget explains a missing table. |
| S6-2 | Loot library falls back to `FindById` (severity L). |

## Part 2 — research graph + stations (C++)

| id | fix |
|---|---|
| S6-3/S6-7 | `FQRResearchGraphRow` in QRCraftingResearch. The game module builds transient nodes from `DT_ResearchGraph` right after the Research component is found, before worldgen. `UPROPERTY(Transient) OwnedNodes` holds them. Zero-cost roots `TryUnlockNode` at init. `RestoreNodeStates` merges by id, and `ApplyResearch` calls it. `RS_CAMP_T0` is set Unlocked directly. |
| S6-5 | `UQRCraftingComponent::StationTag`, checked in `CanCraft` / `QueueRecipe` and used as the widget filter. The widget shows inputs (have/need) and the lock reason. |
| S6-4 | Station build pieces through one bench class; the station is stamped between `SpawnActorDeferred` and `FinishSpawning` (new placement + restore). `ResolvePieceClass` fallback ids. Build gate via `RequiredTechNodeId`. Remnant Lathe gated on `TN_REMNANT_INTERFACE_T2`; Printer/Vat skipped. A starter Camp Workbench, also seeded into `SaveVersion < 8` saves. |

## Part 3 — Research Bench, points, save v8, loot

| id | fix |
|---|---|
| S6-8 | `AQRResearchBench` + `UQRResearchWidget`: start a paid `RS_` project; direct effort at a pending `TN_` node; deliver REF parts. Family points only reach nodes that are paid or free. Crafting award in `CompleteCurrentRecipe`; harvest awards. A paid, interrupted project shows Resume. |
| save v8 | One bump: `bSupplyPaid`, `KnownReferenceIds`, bench craft queue + in-flight (F6-6), active mission TargetId/Quantity (F6-9). |
| S6-9 + F6-2 | REF parts and bootstrap salvage in crash loot by wreck type; starter depot: `REF_SURVIVAL_MANUAL`, `REF_TOOLMAKING_JIG`, 2× Fastener Set (also seeded into old saves). The first Active remnant study guarantees the printhead. A missing-id warning. The validator must report 0 unreachable before sign-off. |
| F6-5 | Output and refunds overflow to bench storage, then to the ground. |
| F6-7 | A bench refuses to start a queued craft when the bound inventory is more than 6 m away. |
| F6-8 | `OnItemQuantityAdded(ItemId, Delta)` on stack merges; the director listens to it. |
| F6-9 | (in save v8 above) |

**Logged only:**
- S6-11 (day-length knobs).
- F6-11 (OnFailed spam, the depot tag-equality comment, dead micro-research, co-op client-side queue calls).

The user hand-off must say: run `qr_seed_master_items.py`, then
`qr_import_datatables.py`, then reimport.
