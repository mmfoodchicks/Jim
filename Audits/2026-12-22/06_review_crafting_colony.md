# 06 Review: crafting, building and colony code in 0dcd0d54

Reviewer: Fable (subagent), 2026-12-22. Static review only. Nothing here has run in the engine.
"Compiled" below means `Tools/CompileCheck/check.py --files` reported 0 errors and 0 warnings
for the edited file. No rule header was changed, so no rule test needed a rerun.

## Findings

| # | Finding | File:line | What goes wrong for the player | Status |
|---|---------|-----------|--------------------------------|--------|
| 1 | A guest's relay could target another player's hand-crafting component. `RelayReaches` only checked distance, and a hand crafter has reach 0, which the check read as "no limit". | QRCraftingComponent.cpp:378 | Co-op: a guest can queue a hand recipe on another player from anywhere. Ingredients come from the guest's pocket and then the other player's pack; the output goes to the guest. The guest can also cancel or clear the other player's hand queue. | Fixed, compiled. A relay now refuses any target owned by a pawn other than its own. |
| 2 | `DeliverOutput` did nothing when there was neither a reachable pocket nor an inventory on the owner, yet still listed the item as delivered. | QRCraftingComponent.cpp:1022 | A finished item vanishes. Benches have Storage, so today this only hits a crafting component on an actor without an inventory. | Fixed, compiled. That case now goes to `EmitOverflow` (the ground). |
| 3 | The build cost readout and `HasMaterialsAt` counted every depot in reach; `ConsumeMaterials` pays from the nearest 8 only. | QRBuildModeComponent.cpp:714 | With more than 8 depots in reach the ghost shows green and "12/12", then placement is refused with no clear reason. Nothing is lost (the plan refuses before taking). | Fixed, compiled. The cached depot list is cut to `MaxDepots`, so count and payment read the same list. |
| 4 | A live department request is only measured, completed or withdrawn by its own desk's head. If the head dies, is demoted or the office is dismantled, nothing ever looks at it again. | QRLeaderDirectives.cpp:253, QRDepartment.cpp:264 | The request stays on the HUD for good, cannot be answered even when the goal is met, holds one of the two request slots (two such and no desk asks again), and the colony leader loses morale every patience period for ever. The old timber and stone orders had no morale cost, so this is worse than c582bc00. | Fixed, compiled. New `UQRMissionDirector::ReleaseHeadlessDesks` (called from `AdvanceTeams`) withdraws a request after 6 game hours without a head, with a HUD line and no penalty. The wait is not saved, so a load restarts it. |
| 5 | A farm bed's F press is given to the nearest player within 6 m, because `OnInteract` does not say who pressed. | QRFarmPlotActor.cpp:413, 425 | Co-op: if another player stands closer, their held ash bag or canteen is used, not the presser's. Solo is unaffected. | Needs you. `AQRCharacter::OnInteract` would have to carry the character; the bed then uses it in `HandlePlayerInteract(AActor* Target)` in place of `NearestPlayer()`. |
| 6 | Farm bed and directive toasts go through the host's HUD only (`QRFarmPlot::Tell`, `HookedPlayer->NotifyHUD`). | QRFarmPlotActor.cpp:72, QRLeaderDirectives.cpp:263 | A guest's water or ash is taken but the guest sees no line; guests see no directive lines. | Needs you (a client notice on QRCharacter). The author already noted the bed case. |
| 7 | `RoastSpoil` is one unsaved member on the crafting component. | QRCraftingComponent.cpp:583 | Cancel a camp roast after a load and the meat comes back fresh. Small gain, no loss. | Not fixed, listed. A save field (float per bench, beside `CraftRecipeId`) would close it. |
| 8 | Any player in reach can cancel or clear a whole bench queue, including other players' tasks. | QRCraftingComponent.cpp `Server_Cancel` | The refund goes to the payer if they are at the bench, else to bench storage or the ground. No item is lost. | Not a defect (design choice; say if you want per-player cancel). |
| 9 | Rollback and cancel refunds go to the pocket or bench storage, not back to the depot they were drawn from. | QRCraftingComponent.cpp `DepositToInputs` | Stock moves from a depot to the bench. Still usable by that bench; dismantling drops it on the ground. | Not a defect. |
| 10 | `ConsumeMaterials` returns false after a partial take without refunding. | QRBuildModeComponent.cpp:823 | None found: the plan and the take read the same counts in the same call, and `TryRemoveItem` only fails when `CountItem` is short (read in QRInventoryComponent.cpp:343, 517; hand slots are counted and drained alike). | Not a defect. |
| 11 | Dismantling a bench with a queue, a running craft, research or stored inputs. | QRBuildModeComponent.cpp:68, 117, 1272 | Checked: craft, queue and research block the dismantle with a reason; stored inputs are set on the ground; haulers are released. | Not a defect. A bench destroyed by any other path (none found in the files I read) would lose its paid task. |
| 12 | A guest within 9 m can dismantle any build piece. | QRBuildModeComponent.cpp `Server_RequestRemoval` | Co-op griefing only. The actor is checked: it must carry `UQRBuildPieceTag` and be a frame, shelter or station. | Not a defect (the author's open design question 6). |
| 13 | Cost of the directive board. Once a second each head copies every table row, parses three clause lists per row and walks depots, walls or colonists for each clause. | QRLeaderDirectives.cpp:268, QRDepartment.cpp:264 | Small with the 2 fallback rows. DT_LeaderDirectiveBindings.csv has 124 rows; if most import, that is about 870 row copies a second plus the reads. Probably still well under a millisecond, but not measured. | Listed, not changed. |
| 14 | A blocked bench calls `AQRDepotActor::StoragesServing` (all depots, sorted) per ingredient at 10 Hz; an unfuelled fire does the same in `TryAutoRefuel`. | QRCraftingComponent.cpp, QRDepotActor.cpp | Small at 50 depots and a few blocked benches. | Listed, not changed. |
| 15 | A bench on a guest falls back to the Camp Workbench look until its tag replicates, and the mesh is not swapped on a later OnRep. | QRCraftingBench.cpp `BeginPlay` | Wrong bench mesh for a guest in some join orders. Present before 0dcd0d54. | Listed, not changed. |
| 16 | Sowing potato from the depot panel destroys a standing crop on one press (burn takes two). | QRSettlementWidget.cpp `SowPotato` | The option's text says the crop is lost; a ripe crop goes too. | Not a defect; say if you want the two-press rule here. |

## What I read

In full: QRCraftingComponent.cpp, QRCraftingBench.cpp, QRBuildSupplyRules.h, QRDepotActor.cpp,
QRBuildPieceActor.cpp, QRFarmPlotActor.cpp, QRLeaderDirectives.cpp, QRRemovalRules.h (blocker part),
03_crafting_building.md.

In part: QRBuildModeComponent.cpp (lines 40-170, 692-1000, 1095-1182, 1255-1336: counting, payment,
placement and removal requests, dismantle, piece save and restore). QRDepartment.cpp (`AdvanceTeams`).
QRDirectiveRules.h (list parsing, limits). QRInventoryComponent.cpp `CountItem` / `TryRemoveItem` (read only).

As the diff against c582bc00 only: QRResearchComponent.h/.cpp, QRCraftingWidget.h/.cpp,
QRResearchWidget.h/.cpp, QRLeaderComponent.h/.cpp, QRWorkOrders.cpp, QRSettlementWidget.cpp,
QRMissionDirector.h/.cpp, QRNPCColonist.h/.cpp. No defects found in those diffs beyond the table.

## What I did not read

QRCraftingComponent.h and QRCraftingBench.h beyond greps; QRFuelRules.h; QRCropRules.h;
QRBuildPieceActor.h; QRBuildPieceSelectorWidget.cpp; QRDepotActor.h; the rest of QRBuildModeComponent.cpp
(ghost, snapping, `SolvePlacement`, `ValidatePlacement`, `RestoreFromSave`); 05_recipes_fuel.md;
Audits/2026-12-21/02_colony_build.md. Raid and damage code was not searched for other ways a bench can be destroyed.

## Edits

- Source/QRCraftingResearch/Private/QRCraftingComponent.cpp: findings 1 and 2.
- Source/QuietRiftEnigma/Private/QRBuildModeComponent.cpp: finding 3.
- Source/QuietRiftEnigma/Public/QRMissionDirector.h, Private/QRLeaderDirectives.cpp, Private/QRDepartment.cpp: finding 4.

Checked with check.py: those five files plus QRMissionDirector.cpp and QRWorkOrders.cpp, 0 errors, 0 warnings.
No whole-tree run this time. No commits.
