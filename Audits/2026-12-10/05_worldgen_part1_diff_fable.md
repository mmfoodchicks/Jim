# Slice 5 part 1 — diff sign-off (Fable)

Commit reviewed: `c2691967` ("Audit slice 5 part 1"). Read-only review, nothing compiled.

**Verdict: SIGN OFF AFTER BLOCKERS** — one probable compile break (a missing include). The logic matches the agreed list.

## Blockers

| # | File:line | What breaks | Exact fix |
|---|---|---|---|
| B1 | `QuietRiftEnigma/Source/QuietRiftEnigma/Private/QRWorldGenSubsystem.cpp:682-693` | `BuildMinimapTexture` now uses `Tex->GetPlatformData()->Mips`, `FTexture2DMipMap`, `BulkData.Lock` and `LOCK_READ_WRITE`. The file includes only `Engine/Texture2D.h`. Both targets set `IncludeOrderVersion = Latest`, and under that setting `Texture.h` no longer pulls in `TextureResource.h`. Expected error: C2027 "use of undefined type `FTexturePlatformData`". A unity build may hide it. | Add `#include "TextureResource.h"` under `#include "Engine/Texture2D.h"`. Harmless if it turns out not to be needed. |

I found no other compile break. Checked and clean:
- No shadowed locals in the new lambdas (`PlaceCrashV1`, `StartSafeOK`, `MinSpacingOKPrefix`, the deferred-spawn lambdas, `Bind`, `LoadRule`, `CopyTemplate`).
- UHT: `static constexpr` in the UCLASS, the `= -1` UFUNCTION default, and the inline `GetTotalGameHours` are all fine.
- `TFunctionRef`, `SpawnActorDeferred` and `FinishSpawning` are used correctly.
- `LoadObject` with four arguments matches existing calls in `QRUISound.cpp`.
- `QRUI` is already a dependency, so `QRHUD.h` and `PushNotification(FText, float, bool)` resolve.
- `Research` is a public `TObjectPtr` on the GameMode. `EQRResearchFamily::Remnant`, `IsTechUnlocked`, `AddResearchPoints` and `UQRCodexSubsystem::Record` all exist with matching signatures.
- No editor-only API is left in runtime code.
- Braces and parentheses balance in all seven changed `.cpp` files.

## Behaviour against the agreed list

- **v0 world is reproduced.**
  - The four noise samples add a zero offset, the distortion stays at 4000 m, and the sample multiplier is 1.0.
  - `BiomeRng` is not drawn in v0.
  - Remnants: same spacing and same `POIRng` draws.
  - Crashes: the legacy block is byte-identical to the parent commit.
  - The repair runs after the minor POIs and uses its own stream, so it is append-only.
- **`GetSurfaceStartXY`** uses the same seed XOR, the same single `FRandRange`, and the same 0.78 ring. See N6 for a sub-millimetre rounding difference.
- **Regeneration.** A fresh New Game and a resume both end with one world, and the POIs are on it. This holds with or without a level seed actor, and in either BeginPlay order.
  - The seed actor now skips its own generate when the subsystem is already generated.
  - A seed actor the GameMode spawns does not auto-generate (the default is false).
  - Leftover paths are in N1 to N3.
- **Remnants.**
  - Kind and SiteId are stamped before BeginPlay.
  - Wake state is re-derived at the end of `SpawnAll` and after `ApplyResearch`.
  - `WorldTimeSeconds` is monotonic, so the cooldown survives day rollover.
  - Cooldowns are restored after `SpawnAll`, so the sites exist.
- **Save v7.** The migration is a no-op and a missing version reads 0. Capture writes the subsystem's version, so a v0 world stays v0 on the next save.
- **Other callers.** `Generate`, `EnsureWorldBootstrapped`, `BuildMinimapTexture`, `HandleWeatherEnded` and `SpawnAt` have no other broken callers. The Python scripts call the seed actor, not the subsystem.
- **Content.** The remapped loot ids, the two tech nodes, the weather FX and sound assets, and the `FR_` rule assets all exist in `Content/`.

## Notes (non-blocking)

| # | Sev | Where | Note |
|---|---|---|---|
| N1 | Medium | `Tools/EditorScripts/qr_world_dressing.py:739` (`run_full`), `QRGameMode.cpp` regen path | `run_full` presses `SpawnAll` in the editor. If that map is saved, the POI actors stay in the level for seed 1337. `SpawnedActors` is transient, so at runtime `HasPopulated()` is false and the GameMode spawns a second set. Before this commit both sets used seed 1337 and overlapped. With a rolled seed the saved set sits on a different world than the subsystem. Fix options: tag spawned actors and destroy tagged leftovers at the start of a runtime `SpawnAll`, or turn `bRollWorldSeedOnNewGame` off on such maps. |
| N2 | Medium | `QRProceduralScatterActor.cpp:190`, `qr_generate_heightmap.py:369` | Level-placed scatter tiles with `bUseWorldGenSubsystem` pick their biome palette in BeginPlay, from the level seed actor's world. Only the dressing streamer rebuilds after a regeneration, so these tiles keep the old biomes. A heightmap baked from the level seed has the same mismatch with a rolled seed. Visual only. |
| N3 | Low | `QRGameMode.cpp:1298-1308` | The "populated, cannot rebuild" branch still only warns. It is reachable when a level spawner has `bSpawnOnBeginPlay = true` and a level seed actor auto-generates. The world and its POIs stay consistent with each other, but a resumed save is silently moved to the level seed. |
| N4 | Low | `QRWorldGenSubsystem.cpp:118` | `FVector2D(BiomeRng.FRandRange(..), BiomeRng.FRandRange(..))` has unspecified argument order. MSVC is self-consistent, but another compiler could swap X and Y for the same seed. Draw X and Y in two statements. |
| N5 | Low | `QRWorldGenSubsystem.cpp:277-279` | The SteamVents reorder is not version-gated, as agreed. v0 worlds get SteamVents cells where VentRims was. No RNG or POI effect. |
| N6 | Low | `QRWorldGenSubsystem.cpp:153-154` | The surface start multiplies in float before widening. The old code multiplied in double. The difference is under 0.1 cm. |
| N7 | Low | `QRWorldGenSpawner.cpp:420-431` | SiteIds are counted per successful spawn. If one remnant spawn ever returned null, later ids would shift and the cooldowns would move to the wrong sites. Using the POI's index would be stable. |
| N8 | Low | `QRGameMode.cpp:1287-1316` | With `bRollWorldSeedOnNewGame = false`, a New Game now regenerates to `BootstrapWorldSeed` even when a level seed actor carries a different seed. Before, the level actor's seed won. |
| N9 | Info | `QRDressingStreamer` | The streamer's own `WorldSeed` (per-tile scatter seed) is not updated on regeneration. Tiles use the new biomes but the level's scatter seed. |

## Could not verify statically

- B1 depends on engine headers that are not in this checkout. The fix is safe either way.
- Whether the `SM_REM_STR_*` meshes have collision. Study needs the Visibility line trace to hit `StructureMesh`. Without collision the site cannot be focused with E.
- Whether the level-placed actors' BeginPlay runs before the GameMode's. I checked both orders and both work.
- That the `NS_*` Niagara systems look right when attached to the pawn, and that the rain offset of 600 cm is enough.
- That `UTexture2D::CreateTransient` plus `TF_Nearest` renders correctly. Nothing calls `BuildMinimapTexture` from C++ today.
- That v1 always places all eight wrecks and four remnants on 16 km and 64 km. The spacing numbers allow it, but it is a random search with 400 and 200 tries.
- Whether the saved level actually contains editor-spawned POIs (N1).

## Opus: applied

| Item | Action |
|---|---|
| Blocker (minimap mip access) | Added `#include "TextureResource.h"` to `QRWorldGenSubsystem.cpp`. |
| N4 | Noise-offset X and Y drawn in two statements. No v1 world has been built yet, so this fixes the order before any save depends on it. |
| N7 | Remnant ids are claimed per remnant POI before the spawn (`StampRemnant`), so a failed spawn cannot shift later ids. |
| N9 | `AQRDressingStreamer::HandleWorldGenComplete` copies the regenerated seed into the streamer's `WorldSeed`. |
| N1, N2, N3 | Logged under "Open worldgen gaps" in `GDD_IMPLEMENTATION_STATUS.md` (tag-and-clear or turn the roll off on hand-dressed maps). |
| N5, N6 | Accepted as-is (agreed ungated reorder; sub-millimetre). |
| N8 | Accepted: with the roll off, `BootstrapWorldSeed` is the documented New Game seed. |
