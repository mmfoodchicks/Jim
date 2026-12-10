# Slice 2 (Game flow, Save, Items) diff sign-off — Fable

Reviewed `02_gameflow_save_items_diff.patch` (all 1418 lines) against
`02_gameflow_save_items_agreed.md` including the implementation notes, plus the touched
files in the working tree. Static only; nothing compiled.

**Verdict: SIGN-OFF. 0 blockers, 3 notes, 4 logged.**

## BLOCKERS

None.

## NOTES (should fix, small)

1. **Mid-session QuickLoad after breaching a tool-gated wreck loses that wreck's loot
   until the game is relaunched.** `AQRGameMode::HandleLoadComplete` resets the looted
   registry to the saved ids and `RestoreWorldItems` wipes the ground, but the live
   `AQRCrashSiteActor` keeps `bUnlocked = true` / `bHasPendingLoot = false`, and the
   world is not regenerated mid-session, so nothing scatters again. A relaunch fixes it
   (the regenerated wreck is not in the registry and re-arms). Only reachable through
   `QR_Load` / QuickLoad within one session, after a breach made since the last save.
   Fix: give `AQRCrashSiteActor` a small `RearmIfNotLooted()` (if its wreck guid is not
   in the registry and it was unlocked this session: `bUnlocked = false;
   bHasPendingLoot = true;`), and call it on every crash site at the end of
   `RestoreWorldItems`. Or log it for the G5 save pass.
2. `QRItems/Public/QRLootLibrary.h`: `struct FQRLootOverflow` was inserted between the
   `UQRLootLibrary` doc comment and its `UCLASS()`, so that comment now documents the
   struct. Move the struct above the comment block.
3. `QRGameMode.cpp`, `HandleLoadComplete`: the size override is applied only when
   generation actually runs. If a level-saved seed actor already generated at another
   size, only the seed mismatch is warned about. Add the size to the same warning
   (`WG->WorldMapSizeKm != WantKm`), one line.

## LOGGED (later or co-op)

- Co-op: `Logout` now saves synchronously, so a client disconnect hitches the host for
  one disk write.
- Co-op: `AQRWorldItem::bHasInstanceState / Durability / SpoilProgress / EdibilityState`
  are not replicated (server-authoritative pickup makes this harmless today).
- A wreck that scatters before `HandleLoadComplete` and is not in the saved registry
  (new POI from a content update, or a level-saved seed actor that generates and spawns
  in BeginPlay) has its loot wiped by `RestoreWorldItems` while staying marked. Edge
  case; goes with the P10 seed-mismatch warning.
- Merge on pickup takes the worse spoil but ignores durability (stackables rarely have
  any). A dead colony dog returns on load, as already recorded.

## Checked and fine

- **Agreed rows.** P1, P2+G4, P3+M1, P4+M2, P6, P7, P8+M6, P10+M3, P11, P12, P13, P14
  and M4 are all implemented. P9: `PrimaryActorTick.TickInterval = 1.0f` is at
  `QRGameMode.cpp:57`, so the deviation is right; the `TObjectIterator` loop filters
  templates and other worlds. M4 as check -> spawn -> consume (with `Destroy` if the
  consume fails) is better than a refund.
- **P1.** Mesh, collision, mobility, root and transform are all set while the component
  is unregistered; `RegisterComponent` is last. The engine's static-mobility refusal
  only applies to registered components, so the order of mobility vs transform inside
  that block does not matter.
- **Load order.** v4: registry import -> bootstrap (marked wrecks skip `PopulateLoot`)
  -> `RestoreWorldItems`. v3 (`bWorldItemsCaptured` false): bootstrap -> import, no
  wipe, so loot re-scatters once and the next save is v4. `PopulateLoot` marks the
  wreck when it scatters, so every v4 save holds both the mark and the unpicked items.
  The wipe is collected into an array before `Destroy`, and skips `AQRWildlifeActor`
  (the only `AQRWorldItem` subclass). `InitializeFrom` sets `ItemId`.
- **Hotbar.** Active slot claims the hand instance first; other slots match the grid,
  then hand / offhand. `RestoreActiveSlot` does not toggle, and `TryEquipToHandSlot`
  returns early when the instance is already held, so the sync is a no-op in the normal
  case.
- **Save paths.** Serialise on the game thread, write on the pool, callback through a
  weak pointer; no UObject is touched off-thread. One writer at a time
  (`WaitForPendingWrite` before every write and before `DeleteSave`). The wait cannot
  deadlock: the worker never needs the game thread. The 1 s collapse is correct for
  Quit -> EndPlay (explicit save runs first, with the pawn alive); a slower travel just
  produces a second full save. `EndPlay` always ends with the wait, which also covers
  the main menu's direct `DeleteGameInSlot`.
- **Compile risks.** `TFuture<bool>` as a plain member of a UCLASS is legal;
  `Async/Future.h` and `Async/Async.h` are included. `RestoreActiveSlot(int32, bool =
  true)` is a legal UFUNCTION default. `Hotbar`, `Inventory`, `HandSlot`, `OffhandSlot`
  are all `TObjectPtr`, so the `.Get()` calls compile. `CaptureWorldItems` being const
  is fine with `TActorIterator`. `FQRSaveSnapshot::ResolveItemDefinition`,
  `HasMaterialsFor`, `HasBeenLooted`, `WG->WorldMapSizeKm / CellSizeMeters` and
  `EQREdibilityState` in `FQRItemSaveData` all exist with matching types.
  `QRWorldItem.h` forward-declares `UQRItemInstance` and now includes `QRTypes.h`.
- **Module direction.** `QRItems` returns plain `FQRLootOverflow` and never names
  `AQRWorldItem`; `QRSaveNet` gained only POD save structs.
- **Items.** Pickup builds its own staging instance, so durability, spoil and
  edibility survive the full, merged and partial paths; `TryAddItem` sets the remainder
  on its failure paths. Loot overflow lands next to the container.
  `/Game/QuietRift/Data/Build/DT_BuildCatalog` exists on disk.

Limits: not compiled; the two PIE checks in the agreed file (placement mobility
warning, PlayerStart not moving) still need the user.
