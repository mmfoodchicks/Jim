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
