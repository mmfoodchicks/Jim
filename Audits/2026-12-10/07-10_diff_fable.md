# Slices 7–10 — diff sign-off (Fable)

**Verdict: NOT SIGNED OFF — one certain compile error (F710D-1, a two-line fix). Everything else reads clean and matches the agreed plan; sign-off follows once F710D-1 is applied.**

Reviewed statically, against `07-10_agreed.md` steps 1–5 and 7–10:
3049eb30, 248d943b, 98f1b7e8, 4d3aaf06, b54ff3b6, ffbcf9b1, 4a6df845, be7711b4, a7c4f3bc
(466a2c8c / 18d26193 not reviewed — other slice). Line numbers are at `a7c4f3bc`.

Checks run:
- `qr_check_asset_paths.py`: 0 missing, 78 allowlisted, exit 0.
- `qr_import_datatables.py --check`: 59 nodes, 253 recipes, 0 unreachable. `RC_EQP_CANTEEN` lands in `RS_CAMP_T0`'s `UnlockedRecipeIds`.
- `py_compile` on the six touched editor scripts: clean.

## BLOCKERS

| id | file:line | problem | exact fix |
|---|---|---|---|
| F710D-1 | `QuietRiftEnigma/Private/QRMainMenuWidget.cpp:82-83`, `:106`; `Public/QRMainMenuWidget.h:65` | **Compile error.** `MakeMenuButton(..., UTextBlock** OutLabel)` is called with `&NewGameLabel` / `&NewCreativeLabel`. Both members are `TObjectPtr<UTextBlock>`, so the argument is a `TObjectPtr<UTextBlock>*`, which does not convert to `UTextBlock**` (`TObjectPtr` has no `operator&`). Introduced in step 5, repeated in step 8. Nothing else in the repo uses a `T**` out-param, so there is no precedent that it builds. | Change the parameter type in both places; the body (`if (OutLabel) *OutLabel = TB;`) stays as is. Header line 65: `UButton* MakeMenuButton(UVerticalBox* Parent, const FString& Label, TObjectPtr<UTextBlock>* OutLabel = nullptr);` Cpp line 106: `UButton* UQRMainMenuWidget::MakeMenuButton(UVerticalBox* Parent, const FString& Label, TObjectPtr<UTextBlock>* OutLabel)` |

## NON-BLOCKERS

- **Continue is creative until the async load lands.** `InitGame` defaults to creative with no `?Mode=`; `HandleLoadComplete` then applies the saved flag. In that window B opens the item browser on a survival save. Cheap fix if wanted: gate `OnCreativeBrowserPressed` on the game mode's `bLoadInFlight` too.
- **Build picker is in `GetTopOpenModal`.** `ReturnToGame` then calls `SetWidgetToFocus` on a non-focusable widget; UE logs a warning each time, nothing breaks. Passing `nullptr` focus for the picker avoids the log.
- **`UQRReloadFinishNotify` calls `CompleteReload` on every machine** (anim notifies run on clients). Co-op only; guard with `Owner->HasAuthority()` when co-op is tested.
- **Ammo HUD infinity glyph** (`QRAmmoHUDWidget.cpp:243`, U+221E) shows as a box if the HUD font lacks it. Check once in PIE.
- **Starter pool ring is 40 m, the same radius as the villager ring.** Pools are walk-through, so cosmetic only.
- **`QRWaterSource.cpp:95`** passes `UE_ARRAY_COUNT(...) - 1` (`size_t`) to `RandRange(int32, int32)`. Same narrowing as the existing `const int32 N = UE_ARRAY_COUNT(Starters)`; add `static_cast<int32>` if the build has shortening warnings on.
- **Hand-off.** The user must run `qr_seed_items` `run()` (creates the `EQP_CANTEEN` asset with `LiquidCapacityML`) and re-import the data tables. Without the asset a survival New Game logs a warning and starts with no canteen.

## Checked and found consistent

- **Step 1.** Checker is case-folded, reads the allowlist, exits non-zero only on non-allowlisted misses. ICE/FROST/SNOW rule gone, regen bat and POI generator notes present. `SM_Water_Plane`, the four waterlilies and `SM_CON_SOLVENT_BOTTLE` exist under `Content/`.
- **Step 2.** Every close path removes its widget first, then calls `ReturnToGame`. All `GetTopOpenModal` members exist with full includes in `QRCharacter.cpp`; the creative browser is tested with `IsOpen()`. `ReturnToGame` is only called from open/close handlers, never at construct, so the "no QR pawn = UIOnly" branch cannot fire at spawn. The pawn stays possessed through death. Codex and grid are focusable; codex Esc swallows repeats.
- **Step 3.** `GetEquippedInstances` includes hand and offhand, and no inventory path broadcasts while an instance is in neither `Items` nor an equip slot (`TryEquipToHandSlot`, `ClearHandSlot`, `ConsumeInstance` checked), so the prune cannot eat a live slot. Both `OnSlotChanged` listeners handle index -1. Creative assignment goes through `ForceAddByDefinition`, so those instances are in `Items`. Load order (inventory, then slots) is safe. Destroy confirm returns before `CloseContextMenu`; Drop destroys the spawned world item when nothing left the inventory.
- **Step 4.** Rooting, negative cache and the footstep tried-table are consistent with the Concrete/Walk fallback recursion. HUD overlay is a member `UPROPERTY`.
- **Step 5.** `QuickSave` has no timer or delegate binding that needs `void`. `OnSaveComplete` is `(bool)`; the completion comes back through a game-thread `AsyncTask`, so it fires while paused. The widget unbinds in `NativeDestruct`.
- **Step 7.** Capture/apply pair for the three item fields; instance fields are applied before the equip call on load, so a loaded gun configures with its saved rounds. World items carry the fields through drop, pickup and the ground-item save. v8 to v9 migration sets creative. `InitGameState` pushes the flag before any pawn exists.
- **Step 8.** `OpenLevel(..., true, "Mode=...")` matches `ParseOption(Options, "Mode")`. Re-arm only on hand-instance change; nothing else writes `WeaponState`. `FinishReload` broadcasts `OnAmmoChanged`, so `LoadedRounds` is written back after a reload. Auto-nock runs with the state already `Empty`, so `BeginReload` is not refused. All eight ammo ids resolve (six in the master CSV, arrows/bolts via `qr_seed_crude_arsenal.py`) and each has a recipe. No other caller of `BeginReload`.
- **Step 9.** Water branch precedes the harvest branch in `DoInteract` and in the prompt. Mixing rule and brine refusal match F10-8. `Durability` is -1 on items with no durability, so `IsBroken()` does not reject a filter. Pool roll uses its own stream; POI pools are appended last (6 entries max, under the 16-slot stride). `Plant` and `FQRResourceSlot::FloraClass` are plain `UClass*`, so a non-flora class spawns correctly. Pools take the non-depleted branch of `SyncMemory`. `PlacePlayerAtSurfaceStart` teleports (no new pawn), so the starter canteen is not lost. Canteen use sits after the release early-return in `DoUseHeld`, so one press is one sip.
- **Step 10.** `WantsToBoilAt` is checked before the bench menu opens and F falls through to `DoInteract`; `HandSlot` is non-null there by the same check. Pellets branch is before the category switch.
- New anonymous-namespace and file-static names are unique across the module (unity build). `QRITEMS_API` covers the new `UQRItemInstance` methods called from other modules; `QRCombatThreat` already depends on `QRItems`.

## Opus: applied

| id | status | change |
|---|---|---|
| F710D-1 | applied | `MakeMenuButton`'s out-param is `TObjectPtr<UTextBlock>* OutLabel` in `QRMainMenuWidget.h:65` and `.cpp:106`; body unchanged. |
| QRWaterSource.cpp:95 narrowing | applied | `static_cast<int32>(UE_ARRAY_COUNT(QRLilyPaths)) - 1`. |
| Starter pool on the villager ring (from the hand-back) | applied | Starter pool radius 40 m → 30 m (`QRResourceStreamer.cpp`); docs and patch notes updated. |
| Hand-off (`qr_seed_items run()` + reimport) | in the patch notes' editor steps and `MANUAL_EDITOR_TASKS.md` Phase 1. |
| Continue briefly creative before the load lands; build picker focus warning; notify on clients; ∞ glyph | logged, not changed (cosmetic or co-op-only; if ∞ shows as a box in PIE, swap it for "inf"). |

With F710D-1 applied, the 07-10 slice is signed off per the verdict above.
