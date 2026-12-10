# Slice 2: Game flow, save/load, items, loot, build mode (Fable second review)

**Reviewer:** Fable (second pass on `02_gameflow_save_items_opus.md`)
**Date:** 2026-12-10
**Method:** cited lines opened and traced, greps re-run. Static only. Where a verdict rests on
engine behaviour rather than repo code, a confidence figure is given.
Paths relative to `QuietRiftEnigma/Source/`. Some line numbers in the Opus file are a few
lines off the current tree, so the code is quoted where it matters.

---

## Part A: Defects

### S2-P1: AGREE (about 85% confident it reproduces)
The order in `SpawnPlacedPiece` is as described:
`NewObject<UStaticMeshComponent>(Piece)` → `SMC->RegisterComponent()` → `SetStaticMesh` →
`SetCollisionEnabled` → `SMC->SetMobility(EComponentMobility::Static)` →
`Piece->SetRootComponent(SMC)` → `SMC->SetWorldTransform(Xform)`.

Engine reasoning, step by step:
1. `SpawnActor<AActor>(AActor::StaticClass(), Xform, ...)`: a bare `AActor` has no root
   component, and `PostSpawnInitialize` only applies the spawn transform to a root. The
   transform is dropped. High confidence.
2. A `NewObject` scene component starts at identity relative transform with no parent.
3. After `SetMobility(Static)` the component is registered and non-Movable.
4. `SetWorldTransform` → `SetRelativeTransform` → `MoveComponent` →
   `UPrimitiveComponent::MoveComponentImpl`, whose first test is
   `CheckStaticMobilityAndWarn(...)`. From memory of the 5.x source that function returns
   true (and the move is abandoned) when all of these hold: mobility is not Movable, the
   component `IsRegistered()`, the world is a game world and initialised, the owner is not
   running a construction script, and the owner `IsActorInitialized()`. All hold here: the
   actor finished `PostActorConstruction` inside `SpawnActor`.
5. So location and rotation stay identity. Scale is set through a separate path that I do
   not believe is gated, but the catalog transform has unit scale anyway.

Where the 15% doubt sits: I am recalling the gate conditions, not reading them, and a symptom
this loud (every piece at the origin) would normally have been reported. The PIE message
"Mobility of ... has to be 'Movable' if you'd like to move" settles it in one placement.

Even if the gate were different, the fix is right: configure, root, transform, then register.
Notes on the fix:
- Call `SetStaticMesh` before `SetMobility(Static)`. On an unregistered component either
  order works, but mesh-first also survives someone later moving `RegisterComponent` back up
  (a registered Static component refuses `SetStaticMesh`).
- If the bug is live, existing saves already hold origin positions: `QuickSave` records
  `B.Location = It->GetActorLocation()`. Those cannot be recovered; say so in the commit.
- The same engine rule very likely bites `PlacePlayerAtSurfaceStart` (see S2-P4).

### S2-P2: AGREE-WITH-CHANGE
Ordering verified:
- `BeginPlay`: when a save exists, the bootstrap is skipped and `LoadGame` (async) starts.
- `HandleLoadComplete`: sets `PendingLoadedData`, then
  `EnsureWorldBootstrapped(Data.WorldSeed)` → `WSpawner->SpawnAll()` →
  `Crash->PopulateLoot(...)` (`QRWorldGenSpawner.cpp:336,340,429`).
- `PopulateLoot`: `if (Registry->HasBeenLooted(WreckGuid)) return; Registry->MarkLooted(WreckGuid);`
  The registry is a fresh world subsystem and is empty at this point.
- `ApplyLoadedDataToPlayer` runs only after that (it needs `bHasPendingLoadedData`) and is the
  only caller of `ImportLootedIds`, which does `LootedIds.Reset()` first.

So every wreck re-scatters on every resume. Confirmed. One wording fix: the import does not
"hide" anything in the next save; the wreck ids were already in the saved list from the first
session. They are simply consulted too late.

Change: do not ship the reorder without S2-G4 in the same commit. With the guard working and
ground items unsaved, any wreck loot not yet picked up is gone after one reload. The code's
own comment says a wreck holds "the only TOL_MED_KEY", so that is a progression lock, which is
worse than the exploit. If G4 must wait, the interim rule should be "mark the wreck looted
when its last scattered item is picked up", not at scatter time.

### S2-P3: AGREE-WITH-CHANGE
Confirmed. `TryEquipToHandSlot` does `Items.RemoveAt(SlotIdx)`, `ApplyInventory` equips the
saved hand entry before the rebind, and the rebind loop scans `Player->Inventory->Items`
only. `SelectSlot(WantActive)` then finds a null slot and `ApplyActiveSlotToHand` calls
`ClearHandSlot`.

Changes:
- Do not finish with `SelectSlot`. It toggles:
  `const int32 NewIndex = (SlotIndex == ActiveSlotIndex) ? -1 : SlotIndex;`. On a mid-session
  QuickLoad where the active slot equals the saved one, the hand is emptied. Set
  `ActiveSlotIndex` directly, call `ApplyActiveSlotToHand`, and broadcast.
- Bind the saved active slot to the `HandSlot` instance first, then fill the rest. With two
  identical items, first-match can otherwise give the held instance to a different slot.

### S2-P4: AGREE-WITH-CHANGE
Confirmed that `PlacePlayerAtSurfaceStart` is not called on the resume path and that
`HandlePlayerDied` uses `FindPlayerStart`. Dog: confirmed, it is spawned as
`AQRWildlifeBase` and only `AQRNPCActor`s are captured.

Changes:
- Do not rely on moving the `APlayerStart` at all. Its root capsule is Static as far as I
  recall (about 70%), so `It->SetActorLocation(Start)` on a level-placed PlayerStart is
  blocked by the same mobility rule as S2-P1, on fresh boots too. A map with no PlayerStart
  has no anchor either. Store the computed surface start in a game-mode member and have
  `HandlePlayerDied` use it, falling back to `FindPlayerStart`.
- "Respawn a dog if none exists" brings a dead dog back on every load. Acceptable for now,
  but state it; a saved flag can ride the v4 bump.

### S2-P5: AGREE
Same defect I raised as M7 in slice 1. Use the shared `ConsumeInstance`.

### S2-P6: AGREE
Confirmed: `TryPickup` calls `TryAddByDefinition`, which builds a fresh staging instance via
`Initialize`; the new-stack path copies `SpoilProgress` and `EdibilityState` but not
`Durability`. Details for the fix: keep the partial-pickup branch (`Quantity = Remainder`)
carrying the same state, and the merge path currently takes no state at all from the incoming
item, so the "max spoil" rule needs adding there, not adjusting.

### S2-P7: AGREE
Confirmed at `RollAndDeposit` (`Target->TryAddByDefinition(Def, R.Quantity, Remainder);` then
the remainder is only subtracted from the count) and `TryLoot` (marks looted regardless).

### S2-P8: AGREE-WITH-CHANGE
Confirmed: `SaveGame` always uses `AsyncSaveGameToSlot`; both quit handlers call
`QuickSave()` and `EndPlay` calls it again.

Changes:
- The "two concurrent writers" consequence is probably overstated. As I recall, UE 5.x runs
  async save-game work through a single task pipe, so the two writes queue rather than
  overlap (about 70%). The exit-before-write risk is the real one and is enough to justify
  the fix.
- The proposed sync save creates the overlap it is meant to remove: a periodic autosave can
  be in flight when `EndPlay` writes the same file directly. The sync path must check the
  in-flight latch and either wait for it or skip the async result.
- Keep one explicit sync save in Quit to Desktop instead of relying only on `EndPlay`. I am
  not certain every exit path delivers `EndPlay` before the process goes; guard `EndPlay`
  against a second save in the same frame.

### S2-P9: AGREE
Three iterators per frame confirmed, including `TActorIterator<AActor>` with
`FindComponentByClass`. Accumulating hours and running at 4 Hz is safe because all three
consumers take elapsed game-hours.

### S2-P10: AGREE
`FQRGameSaveData` has `WorldSeed` only (`QRSaveTypes.h:246`). See M3 for a related hole in
the same function.

### S2-P11: AGREE-WITH-CHANGE
`PieceCatalog` has no native default and both build entry and `RestoreFromSave` depend on
it (a null catalog sends the whole base to "carried forward"). `DT_BuildCatalog.uasset`
exists in `Content/QuietRift/Data/Build/`.
Change: load it lazily in `BeginPlay` with `LoadObject` when unset, not with
`ConstructorHelpers`. `QRWeaponComponent`'s constructor comment records that this project
already removed `FObjectFinder` use because a missing asset spams load errors at CDO time.

### S2-P12: AGREE
`BeginPlay` is the only registry read. The lazy check in `TryLoot` is right and is still
needed after S2-P2 for level-placed containers.

### S2-P13: AGREE
The spoil loop is `for (UQRItemInstance* Inst : Items)` only.

### S2-P14: AGREE
Export at `QRCodexSubsystem.cpp:83`, import at `:102`, captured in `QuickSave`
(`Codex->ExportEntries(Data.CodexEntries)`) and applied in `ApplyLoadedDataToPlayer`.

---

## Part B: Gaps

- **S2-G1: AGREE.** No player-side depot reference exists (only colonist, hauler, mission
  director). Needs the user call.
- **S2-G2: AGREE.** The only non-self reference to `UQRLootContainerComponent` is the
  character's interact branch; nothing spawns one. `ResolveDefinition` does expect a
  `Definition` object column. Moving the resolver into QRItems keeps module direction legal.
  For the new crate, derive `UniqueId` from position like the wrecks do; the component's
  path-name hash depends on spawn order.
- **S2-G3: AGREE.**
- **S2-G4: AGREE, and tie it to S2-P2** (see above). Destroy-then-respawn on load also
  handles level-placed items correctly.
- **S2-G5, S2-G6, S2-G7: AGREE.**

---

## Missed by Opus (cited files only)

- **M1 [medium]: `SelectSlot` toggle on load.** `QRGameMode.cpp`, hotbar rebind block ends with
  `Player->Hotbar->SelectSlot(WantActive);`. Described under S2-P3.
- **M2 [medium, engine-dependent]: the respawn anchor probably never moves.**
  `PlacePlayerAtSurfaceStart`: `It->SetActorLocation(Start);` on an `APlayerStart`.
  Described under S2-P4.
- **M3 [medium]: the saved seed is ignored if the world is already generated.**
  `EnsureWorldBootstrapped` tests only `if (!WG->bGenerated)`. If generation already ran with
  another seed (a level seed actor with `bAutoGenerateOnBeginPlay` on, or a mid-session
  QuickLoad of a different world), the save is applied on top of the wrong world with no
  warning. Compare `WG->WorldSeed` with `Seed` and at least log.
- **M4 [low]: materials are consumed before the spawn can fail.** `TryConfirmPlacement` calls
  `ConsumeMaterials` and then returns false if `SpawnPlacedPiece` returns null; nothing is
  refunded.
- **M5 [low]: placement validity is only as fresh as the last ghost tick**, and
  `ValidatePlacement` rejects only other build pieces, so pieces can be placed inside
  terrain, NPCs or the player.
- **M6 [low]: Quit to Menu then New Game can resurrect the old save.** `HandleNewGame` deletes
  the slot synchronously while an async save from the previous level may still be queued.
  The sync save in S2-P8 closes this.

---

## Overall verdict

**AGREE AFTER FIXES.**
- Change requested: S2-P2 (ship with G4), S2-P3 (no `SelectSlot`), S2-P4 (member anchor),
  S2-P8 (latch covers the sync path), S2-P11 (lazy load).
- Agreed as written: S2-P1, P5, P6, P7, P9, P10, P12, P13, P14, G1 to G7.
- Needs one PIE check each: S2-P1 mobility warning on placement; whether the PlayerStart
  actually moves on a fresh boot.
