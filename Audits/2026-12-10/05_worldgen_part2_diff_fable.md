# Slice 5 part 2 — diff review of a882637f (Fable)

**Verdict: SIGN OFF AFTER BLOCKERS** — one compile break (B1). Everything else in F1–F5 / M5 / M6 matches the agreed list.

Static review only; nothing was compiled. Paths are under `QuietRiftEnigma/Source/`.

## Blockers

### B1 — `QRUI/Private/QRHUD.cpp:166` and `:170`: `FText` passed where `AHUD` wants `FString`
- `InteractPrompt` is an `FText` (`QRHUD.h:141`).
- `AHUD::GetTextSize` and `AHUD::DrawText` both take `const FString&`, and `FText` has no implicit conversion to `FString`. Both calls fail to compile (C2664).
- The toast code a few lines below compiles because `FQRHUDToast::Text` is an `FString`.
- **Fix:** pass `InteractPrompt.ToString()` in both calls, or store the prompt as an `FString` (build it with `FText::Format(...).ToString()` in `ShowInteractionPrompt`, clear it with `Reset()`, test with `IsEmpty()`).

## What was checked and holds

| Item | Result |
|---|---|
| F1 body | Sphere blocks Visibility only; mesh has no collision unless `bBlocksPawns`; nav-affect off otherwise. Stump offset `-MeshBaseLocalZ * S` keeps the base on the ground for any pivot. |
| F1 / F2 mesh paths | All 17 flora meshes and every `GetKindMeshPaths` entry exist on disk, including the irregular `SM_Debris_Dry_Rocks1` / `_2..4`. The four `SM_POI_*` landmark meshes exist. |
| F2 init order | `Kind` / `Variant` / `NodeId` / `bClockedExternally` are stamped between `SpawnActorDeferred` and `FinishSpawning`; `ConfigureFromKind` runs before `Super::BeginPlay`. |
| F2 cut kinds | BrinePool is gone. BrineCrust and Vitrified were kept and given meshes (`SM_Rock_Flake1..3`, `SM_Rock_Shard_1..5`), which meets "cut until they have meshes". |
| F3 ground trace | Object-type trace; the first hit must be a static mesh actor, brush or landscape; a miss or a steep slope leaves the slot empty. No Z = 0 path. Spawn uses `AlwaysSpawn`. |
| F3 stable keys | Every random slot draws the same five numbers before any `continue`. Starter and POI slots use their own index ranges and a separate RNG. |
| F3 persistence | Partial charges are stored as a fraction. Capture syncs live nodes first and prunes expired entries. Regrowth is saved as hours left. |
| F3 load order | `ApplyChunkDeltas` runs after `EnsureWorldBootstrapped` (so the regeneration wipe comes first) and after `WorldTimeSeconds` is restored (`QRGameMode.cpp:379` then `:396`). The seed actor will not regenerate later (`QRWorldGenSeedActor.cpp:23`). |
| F3 other | Starter cluster, unload at radius + 1, mesh preload, and game-hour regrowth through `GetTotalGameHours` (time skips count) are all present. |
| F4 | Landmark only, archetype stamped before `BeginPlay`, clusters are streamer slots, `SurveyMarker` has no remaining references. |
| M5 / M6 | Scatter filter and focus prompt are in. The prompt key `[F]` matches the binding (`QRInputDefaults.cpp:101`). |
| Iteration safety | Unload collects tiles before destroying; no node callback mutates `LiveTiles`; nodes are held by weak pointer. |
| Other compile checks | Roster biome names match the subsystem. All mineral yield ids are in `DT_Items_Master.csv`. No shadowed locals, no non-literal `Printf` formats, no unity-build name clashes found. |

## Notes (non-blocking)

| id | sev | file:line | finding | fix |
|---|---|---|---|---|
| N1 | M | `QuietRiftEnigma/Private/QRHarvestableBase.cpp:26`; `QRCombatThreat/Private/QRWeaponComponent.cpp:612-616` | Weapon traces and melee sweeps use `ECC_Visibility`, so every walk-through plant and ground node stops bullets with an invisible sphere of 25–90 cm radius. AI sight on Visibility is blocked the same way. This is the agreed F1 pattern, but there are now about 19 nodes per tile. | Add a dedicated Interact trace channel for the sphere and the F-trace, or make weapon traces skip harvestables whose `bBlocksPawns` is false. |
| N2 | M (co-op only) | `QuietRiftEnigma/Public/QRMineralNode.h:46-51`; `Private/QRHarvestableBase.cpp:127` | `Kind` and `Variant` are not replicated, so every mineral node is a Stone Outcrop (mesh, name, verb) on clients. `BeginPlay` also resets `RemainingCharges` on clients, over the replicated value. | Replicate `Kind` / `Variant` and configure in an OnRep; guard the charge reset with `HasAuthority()`. |
| N3 | L | `Private/QRResourceStreamer.cpp:395` | `IsA<ABrush>()` also accepts volumes. An object-type trace ignores responses, so any query-enabled volume over the map counts as ground and nodes spawn on its top face. No custom volume classes exist in source today. | Add `&& !A->IsA<AVolume>()`. |
| N4 | L | `Private/QRResourceStreamer.cpp:395` | Any `AStaticMeshActor` counts as ground, so nodes can spawn on top of hand-placed props and rocks. | Accept only actors tagged as ground, or reject hits well above the landscape. |
| N5 | L | `Private/QRProceduralScatterActor.cpp:216-221` | The filter matches only `SM_TRE_` / `SM_PLT_` names. Nine flora species and the Fiber node use `SM_Jungle_*` meshes, and the rock nodes use ScifiJungle rocks; a palette holding those still scatters look-alikes. | Build the skip set from the flora CDOs' `DefaultMesh` plus `GetKindMeshPaths`. |
| N6 | L | `Private/QRResourceStreamer.cpp:494-499` | A partly harvested node never refills; only a fully depleted one regrows. Those memory entries are never pruned. | Give partial entries a regrow hour too, or accept as design. |
| N7 | L | `Private/QRResourceStreamer.cpp:206-213` | The start anchor is latched once. If the surface start is not computed by the first tick, the starter cluster sits at the PlayerStart for the session. Both current call paths compute it in time. | Latch only when the GameMode reports a computed start. |
| N8 | L | `Private/QRCharacter.cpp:774-778`, `:1274-1278` | The prompt refreshes only on focus change or the player's own interaction: a node that regrows while focused keeps "Picked clean:", and that line still shows `[F]`. The verb also ignores the held tool ("Chop" without an axe). | Refresh on a slow timer while focused; drop the key hint when nothing can be done. |
| N9 | L | `Private/QRResourceStreamer.cpp:201` | Tiles follow player 0 only. Co-op guests away from the host get no nodes. | Union the rings of all player pawns when co-op is taken up. |
| N10 | L | `Private/QRResourceStreamer.cpp:167` | `FMath::FloorToInt(double)` returns `int64`, narrowed into `FIntPoint`. Same pattern as `QRDressingStreamer.cpp:72`, so it compiles under the current warning settings. | Use `FloorToInt32`. |

## Could not verify statically
- **Simple collision on the tree and rock meshes.** `bBlocksPawns` only blocks if the asset has simple collision (assets are LFS pointers here). Without it, trees are walk-through and only the sphere answers F.
- **Mesh pivots and bounds** of the generated `SM_TRE_*` / `SM_PLT_*` / `SM_POI_*` FBX imports: the height normalisation and landmark scale depend on them.
- **What the dressing palettes contain** (see N5); they are data assets.
- **Ground actor classes on the real maps.** If the playable ground is neither a static mesh actor, a brush nor a landscape, every slot is rejected and no node spawns (M9 still applies).
- **Anything above the terrain with query collision** (sky dome, Jupiter mesh) would be the first hit of the trace from Z = +1 km and empty the slots below it.
- **Save on quit:** `BuildSaveData` finds the streamer with `TActorIterator` during `EndPlay`. This should hold during normal teardown; memory is at most one second stale either way.

## Opus: applied

| id | action |
|---|---|
| B1 | **Fixed.** `QRHUD.cpp`: the prompt is converted once to `FString PromptStr` and passed to `GetTextSize` / `DrawText`. |
| N1 | **Fixed.** New trace channel `QRInteract` (`ECC_GameTraceChannel1`, default **Ignore**) in `Config/DefaultEngine.ini`, exposed as `AQRHarvestableBase::InteractTraceChannel`. The interact sphere blocks only that channel; it no longer blocks Visibility. `ScanForInteractable` traces both Visibility and QRInteract and takes the node hit only when it is at least as near as the Visibility hit, so a plant behind a wall can't be gathered. Bullets, melee, AI sight, build placement and item-drop traces now pass through walk-through plants. Trees and rocks (`bBlocksPawns`) still block Visibility through their mesh. Default Ignore means no existing collision profile changes. |
| N2 | Logged (co-op only; the single-player-first decision). Replicate `Kind` / `Variant`, configure in an OnRep, and guard the client charge reset in `BeginPlay`. |
| N3 | **Fixed.** `!A->IsA<AVolume>()` added to the ground test. |
| N4 | Logged. A ground tag on map actors is a level-authoring change; current maps have no hand-placed props in the playable bowl. |
| N5 | Logged. The skip set should come from flora CDO `DefaultMesh` + `GetKindMeshPaths` once the dressing palettes are audited (slice 8, data). |
| N6 | **Fixed.** A partly picked node now gets a refill hour (last pick + `RegrowthTimeHours`) and tops back up when it is reached. Emptying a partial node restarts the clock. `TickRegrowth` refills partial nodes too. Respawn charges key off `Fraction`, not the clock. `ApplyChunkDeltas` keeps the hours left for partial entries; an a882637f-era partial entry (0 h) gets a clock on its first sync. |
| N7 | Logged. Both call paths compute the start before the first tick today. |
| N8 | **Fixed** (prompt part). `ShowInteractionPrompt` gains `bShowKey` (default true); "Picked clean:" shows without `[F]`. The prompt also re-reads every 0.5 s while the focus stays the same (`LastPromptRefreshTime`). The verb still ignores the held tool; the gather attempt already tells the player which tool is missing. |
| N9 | Logged (co-op). |
| N10 | **Fixed.** `FMath::FloorToInt32`. |
