# Slice 2: agreed fix list (Opus + Fable)

Opus accepts every Fable change and all six misses (M1–M6). There are no open disagreements.

## Implement now

| Id | Fix |
|---|---|
| S2-P1 | `SpawnPlacedPiece`: set the mesh, collision, root and transform first, then mobility Static, then `RegisterComponent` last. The commit notes that saves made while the bug was live hold origin positions and can't be recovered. |
| S2-P2 + S2-G4 | Import the looted ids **before** `EnsureWorldBootstrapped`. In the **same commit**, save ground items (`AQRWorldItem`: id, qty, durability, spoil, edibility, transform). On load, destroy the live world items and respawn them from the save. Save version 3 → 4 with a migration step. |
| S2-P3 + M1 | Hotbar rebind on load: bind the saved active slot to the `HandSlot` instance first, then match the other slots against Items. Set `ActiveSlotIndex` directly and call `ApplyActiveSlotToHand`, never the toggling `SelectSlot`. |
| S2-P4 + M2 | Keep the surface start in a game-mode member, `SurfaceStartLocation`, and never move the `APlayerStart`. Call `PlacePlayerAtSurfaceStart` on the resume path too. `HandlePlayerDied` uses the member and falls back to `FindPlayerStart`. Respawn the colony dog if none exists. Known side effect: a dead dog comes back on load. |
| S2-P5 | Already done in the slice-1 commit (`ConsumeInstance`, Fable's M7). |
| S2-P6 | Pickup and drop keep durability, spoil and edibility, on both the merge and the partial-pickup paths. |
| S2-P7 | Loot overflow goes to the ground as an `AQRWorldItem` instead of being deleted. |
| S2-P8 + M6 | Shutdown saves are synchronous: one explicit save in Quit-to-Desktop, and `EndPlay` guarded against a second save in the same frame. The in-flight async latch covers the sync path. `HandleNewGame` waits for, or invalidates, a queued async save. |
| S2-P9 | The game mode's world sim runs on an accumulator at 4 Hz instead of every frame. The husbandry loop iterates `UQRMountHusbandryComponent` owners from a cached list, with no `TActorIterator<AActor>`. |
| S2-P10 + M3 | Save the map size and cell size. `EnsureWorldBootstrapped` compares the seed with the one already generated and logs a warning if they differ. |
| S2-P11 | Lazily `LoadObject` `DT_BuildCatalog` in `BeginPlay` when `PieceCatalog` is unset. No ConstructorHelpers. |
| S2-P12 | `TryLoot` re-checks the looted registry. |
| S2-P13 | The spoil tick also covers `HandSlot` and `OffhandSlot`. |
| S2-P14 | Docs: codex persistence is ✅ (CLAUDE.md priority #10). |
| M4 | Refund the consumed materials when `SpawnPlacedPiece` fails. |

## Deferred or gated on the user

- **S2-G1** depot UI (style question for the user).
- **S2-G2** loot containers in the world. Needs a decision on the crate source; the `ResolveDefinition` move goes with slice 6.
- **S2-G3** demolish (feature).
- **S2-G5** saving farm plots, husbandry and camps. Larger work; the v5 bump.
- **S2-G6** weapon state save. Gated on the ammo-scarcity question.
- **S2-G7** BLD_ pieces are creative-only (design question).
- **M5** placement validity vs pawns and terrain. Low priority; logged.

PIE checks for the user: S2-P1, whether a mobility warning appears on placement and the piece lands at the origin; S2-P4, whether the PlayerStart moves on a fresh boot.

## Implementation notes (Opus, recorded for the diff review)

- **S2-P9 deviation:** the game mode already ticks at 1 Hz (`PrimaryActorTick.TickInterval = 1.0f` in the constructor), which both audits missed. No accumulator was added. Only the husbandry loop changed: `TObjectIterator<UQRMountHusbandryComponent>`, filtered by world and `IsTemplate`, replaces `TActorIterator<AActor>` + `FindComponentByClass`.
- **M4:** materials are checked before the spawn and consumed only after it succeeds, so a failed spawn never takes anything. There is nothing to refund.
- **S2-P2 for v3 saves:** a new `bWorldItemsCaptured` marker separates "no ground items" from "never saved ground items". A v3 save keeps the old order (bootstrap first, then import), so its wrecks re-scatter one last time rather than the player losing loot they hadn't picked up. Its next save is v4.
- **S2-P4:** on the resume path, `ComputeSurfaceStart` runs without moving the pawn, because the saved location wins. The surface start is used only when the saved location is zero. The colony dog spawns next to the first restored colonist, or at the anchor. `RestartPlayer` is not overridden: pawns already exist at `BeginPlay` (AGameModeBase spawns them in PostLogin), so moving the live pawn is enough for single-player.
- **S2-P3:** the slots are written directly, with an `OnSlotChanged` broadcast for each, instead of through `AssignSlot`, which re-equips when the index is the stale active one. The new `UQRHotbarComponent::RestoreActiveSlot(Index, bSyncHand)` sets the index without the toggle. The hand is synced only when the active slot actually bound.
- **S2-P8 + M6:** `QuickSaveBlocking` collapses calls made within 1 s into a wait. Quit to Menu is blocking too, because OpenLevel tears the world down and the menu's New Game delete would race an async write. `EndPlay` always ends with `WaitForPendingWrite`.
- **S2-P10:** saved sizes are also applied to a seed actor saved into the level, so a resumed world regenerates at the size it was made with.
- **Extra:** the load-failed fallback now also spawns the village and the fauna burst, matching the legacy-save path.
