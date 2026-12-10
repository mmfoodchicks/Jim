# Slice 5: Worldgen, POIs, Remnants, Weather, Flora & Resources (Fable second review)

**Reviewer:** Fable (second pass on `05_worldgen_opus.md`)
**Date:** 2026-12-10
**Method:** every cited function opened; callers re-grepped; every proposed asset path checked against
`Content/` on disk; S5-3 spacing rules re-run as a Monte Carlo (200 seeds). Static only.
Paths relative to `QuietRiftEnigma/Source/QuietRiftEnigma/` unless stated.

**Verdict: AGREE AFTER FIXES.** No finding is refuted outright. Part 1 is accurate; four of its fixes do not
work as written (S5-1/3 gate, S5-10, S5-11, S5-12). Part 2 is the right feature but the wrong collision
model, and it has a "which plant is real?" problem that makes it close to unusable as designed.

**Tally:** 6 AGREE, 16 AMEND, 0 DISAGREE (17 findings + 5 features). 9 misses.

Two claims in the audit are wrong as stated: S5-6 "compile break" (it is a runtime Fatal) and S5-16
"timer keeps running while paused" (UE timers stop on pause). S5-13 and S5-8 are overstated.

---

## Part 1: findings

| # | Verdict | Reason |
|---|---|---|
| S5-1 | AMEND | Finding true, severity L today. Gate needs three changes. See below. |
| S5-2 | AMEND | True for GameMode worlds only. See below. |
| S5-3 | AGREE, fix AMEND | Worse than stated: hero crashes **never** place on 16 km. See below. |
| S5-4 | AGREE | `QRWorldGenSubsystem.cpp:242-243`. Nothing reads `MicroBiome`, so no gate needed. |
| S5-5 | AGREE | `POIArchetypeTable` has no setter anywhere; the CSV has no matching columns. |
| S5-6 | AMEND | Overrun real. "Compile break" is wrong. See below. |
| S5-7 | AMEND | Table is complete (I re-derived the same 6 undefined ids + `AMM_556`). Ordering problem below. |
| S5-8 | AMEND | True; the number is ~23%, not 5%. See below. |
| S5-9 | AGREE | 14 `FR_*.uasset` on disk match the seeder names; alias table is sound. |
| S5-10 | AMEND | Confirmed. The fix as written is a no-op. See below. |
| S5-11 | AMEND | Confirmed. The reload half of the fix runs before research is restored. See below. |
| S5-12 | AMEND | Asset paths all exist. Two problems with the toast. See below. |
| S5-13 | AMEND | Real hazard, not live. Severity L. See below. |
| S5-14 | AGREE | `AddResearchPoints(float, EQRResearchFamily)` exists. One note below. |
| S5-15 | AGREE | Only self-references. |
| S5-16 | AMEND | Two knobs confirmed. The pause claim is wrong. See below. |
| S5-17 | AGREE | Recounted: 145 of 277 master rows have no asset (67 MAT, 53 CMP, 18 REF, 4 FOD, 3 PLACE). |

### S5-1: AMEND
- Confirmed: `BiomeRng` is initialised at `:107` and never read. So are `EcologyRng`, `FactionRng`, `LootRng`.
- **No player can see this bug today.** `BootstrapWorldSeed` is 1337 (`QRGameMode.h:137`) and nothing in
  `Source/`, `Tools/` or `Config/` ever sets it. Every New Game is the same world. Severity L until New Game
  rolls a seed (see M1).
- **The gate is sound against save v6 and the snapshot rule.** `WorldSeed` / `WorldMapSizeKm` are already
  captured directly in the GameMode (`QRGameMode.cpp:955-964`), so one more int beside them follows
  precedent. Tagged-property defaults give v6 saves 0. A no-op v7 migration step is right.
- **Three changes it needs:**
  1. **Generation does not only happen in the GameMode.** `qr_world_dressing.enable_streaming()` sets
     `auto_generate_on_begin_play = True` on the level's seed actor (`qr_world_dressing.py:834`). That actor
     generates in its own BeginPlay, before the async load completes. `EnsureWorldBootstrapped` then sees
     `bGenerated` and **only logs a warning** on mismatch (`QRGameMode.cpp:1222-1233`). So on the user's
     dressed map the gate is bypassed. Fix: make the version a `Generate()` parameter stored on the
     subsystem, default = current; and when the world is already generated with a different seed, size or
     version, **regenerate** instead of warning. On resume nothing is spawned yet, so that is cheap.
  2. Fresh-start fallbacks (`QRGameMode.cpp:294`, `:312`) must pass the current version, not the struct default.
  3. Legacy (v0) worlds keep S5-3 forever under this gate. See S5-3.

### S5-2: AMEND
- Clamp confirmed (`QRWorldGenSubsystem.cpp:99`); header says 8 (`QRGameMode.h:144`).
- "Every bootstrap world is 16 km" holds only when the GameMode generates. The level seed actor defaults to
  **64 km** (`QRWorldGenSeedActor.h:33`) and wins on a streaming-enabled map (see S5-1 point 1). The save
  records whichever ran. Say so in the comment fix.

### S5-3: AGREE on the finding, AMEND the fix
**Pressure test of the spacing math (item 1).** Model: the code's rules, 125×125 cells, generic Perlin for the
band distortion (not UE's table, so rates are approximate), 200 seeds.

| 16 km map | Result |
|---|---|
| Surface cells that pass the hero 6 km check vs capital + remnants + satellites | **0.00%, in all 200 worlds** |
| CommandBridge placed | **0 / 200** |
| MedBay wreck placed | 70% of worlds, always without the bridge |
| Minor crashes placed | 3.9 of 6 |
| Remnants placed | 2.5 of 4 |

- Why zero: the capital at the origin forces `DistM ≥ 6.0 km`, and the hazard belt starts at 6.8 km. Inside
  that 800 m sliver, each satellite blanks about ±68° of arc, and there are 8 of them.
- "Almost never" should read "never". On a 64 km map the same rules work (hero 1.75 of 2, minors 6 of 6).
  The bug is specific to small maps.
- `StartSafe` no-op for crashes: confirmed (`:403`, `:415`).

**Fix changes:**
- **Do not drop start protection; move it.** Wrecks are 18 m BlockAll meshes on the same ring as the player
  start (`ComputeSurfaceStart`, 0.78 × radius, `QRGameMode.cpp:1306`) and the 40 m village. Keep crashes
  ≥ 300 m from the real surface start. The subsystem can derive it from the same seed formula.
- **Legacy saves:** under the gate a v0 world never gets a CommandBridge, so the MedBay stays locked in the
  user's existing save. Add an append-only repair for v0: after step 5, if a hero crash is missing, place
  it with the new rules from a **separate** `FRandomStream`. Nothing already placed moves, and
  `PopulateLoot` scatters it once (`QRCrashSiteActor.cpp:150-155`).
- Proposed spacings are feasible on 16 km (4 km hero, 1.6 km minor, 1.2 km clearance in ~47 km² of ring).

### S5-6: AMEND
- **Not `WITH_EDITOR`-declared, as far as I recall the engine source.** `FImageUtils::CreateTexture2D` is
  declared unconditionally; its body is `#if WITH_EDITOR … #else UE_LOG(Fatal, "not supported on console")`.
  A packaged build compiles and **crashes when called**. Verify against the 5.7 header before writing the
  commit message. It has one caller, the editor-only export, so severity is L until a minimap UI uses it.
- **Overrun is real.** Default params give BC1, about `W·H/2` bytes; the code copies `W·H·4`
  (`QRWorldGenSeedActor.cpp:77`). The other likely outcome is a null lock and an all-black PNG. Either way
  the export is broken.
- Fix is right. Set `SRGB` and `TF_Nearest` on the transient texture.

### S5-7: AMEND (ordering)
`MAT_SCRAP_METAL` has a master row but **no asset** until F5 runs. If Part 1 lands alone, the engineering
wreck loses scrap metal exactly as it does today. Land S5-7 with F5, or keep `RAW_METAL_SCRAP` and add it to
the drop seeder beside `MED_PAINKILLERS`.

### S5-8: AMEND
- Confirmed: the runtime spawner gets only `FaunaPerKm2Base` (`QRGameMode.cpp:1276`).
- The fallback is not 5% of design. Attempts are capped at 8× the budget (`QRWorldGenSpawner.cpp:498`), so
  about 8 × 0.05 × 0.57 (non-hazard share) ≈ **23%**, roughly 350 of 1,536 animals, all the generic class.
- After the fix all 1,536 spawn at bootstrap (6/km² × 256 km², `QRGameMode.h:155`). AI cost is covered by the
  dormancy LOD (`QRWildlifeAIController.cpp:100-126`). The spawn itself is one frame; expect a hitch.

### S5-10: AMEND (pressure-test item 4: yes)
- `SpawnActor` runs `BeginPlay` synchronously here. `SpawnAll` is called from `AQRGameMode::BeginPlay`
  (`QRGameMode.cpp:196`) or later, when the world has already begun play. `Kind` is stamped after
  (`QRWorldGenSpawner.cpp:325`, `:379`).
- **The fix does nothing as written.** The mesh pick is guarded by `!StructureMesh->GetStaticMesh()`
  (`QRRemnantSite.cpp:57`). On the second call the SignalSpire mesh is already set. Track
  "mesh was auto-assigned" in a bool and let `ApplyKindVisual()` replace it; keep the guard only for
  designer-set meshes.
- Cleaner alternative: `SpawnActorDeferred`, stamp `Kind`, `FinishSpawning`. F2 and F4 need the same pattern.

### S5-11: AMEND
- Confirmed (`:63-64`); TN ids exist (`DT_TechNodes.csv:13-14`).
- **"Re-derive at the end of `SpawnAll`" fails on every reload.** `SpawnAll` runs in `HandleLoadComplete`
  (`QRGameMode.cpp:343`). Research is restored later, in `ApplyLoadedDataToPlayer` (`:406`), and
  `ApplyResearch` assigns the maps without broadcasting (`QRSaveSnapshotLibrary.cpp:286-300`). The re-derive
  sees an empty tree. Expose `RefreshRemnantWakeFromResearch()` and call it after `ApplyResearch`, and at the
  end of `SpawnAll` for new games.
- With a two-node progression, Hostile is unreachable in play. Fine for now; say so in the status doc.

### S5-12: AMEND
- All six asset paths exist on disk.
- `HandleWeatherStarted` calls `HandleWeatherEnded` first (`QRWeatherFXManager.cpp:88`). A toast inside
  `HandleWeatherEnded` fires a false "ended" on every start. Split teardown from the delegate handler.
- **The toast text promises effects that do not exist.** `GetAcidRainDamageRate`, `GetFoulingMultiplier` and
  `GetTemperatureModifier` have no callers. "Get under cover" is false. Use neutral text ("Acid rain is
  falling.") until the effects are wired.
- FX attach at the pawn root with zero offset (`:97-100`). Rain will likely emit from waist height. Add a
  per-binding offset field; cannot verify statically.

### S5-13: AMEND (severity L)
The pattern is a real hazard, but it does not fire today. The map holds 9 entries, then 6 copies. UE's
array growth goes 4 → 22 → 47, so no reallocation happens between entry 10 and 15. It becomes live when
the template count crosses 22. The one-line fix is still right.

### S5-14: AGREE
`StructureMesh` is BlockAll (`QRRemnantSite.cpp:27`), so the E-trace can hit it if the mesh has simple
collision. A cooldown that resets on reload allows repeat study by quit-and-resume. Since v7 is being bumped
anyway, a small `TMap<FName, float>` of last-study hours is cheap. Optional.

### S5-16: AMEND
- Two knobs confirmed (`QRHarvestableBase.cpp:91-93` vs `QRGameMode.h:36`).
- UE timers do **not** run while the game is paused, and the pause menu uses `SetGamePaused`
  (`QRCharacter.cpp:1551`). The actual defect is the opposite: the timer ignores time skips (sleep).
  Game-hour clocking fixes that.

---

## Part 2: features

**Shape verdict:** keep F5, F1, F2 and F3. Fold F4's clusters into F3. Change the collision model, add an
interact prompt, and resolve the decorative-twin problem before building rosters.

### F1: AMEND
- **Interact channel:** the E-trace is a 250 cm line trace on `ECC_Visibility` from the camera
  (`QRCharacter.cpp:769`, `QRCharacter.h:203`).
- **BlockAll on the mesh is the wrong model.**
  - It only answers the trace if the mesh has simple collision. Borrowed foliage usually has none. The
    assets are LFS pointers here, so this cannot be checked.
  - Every fern becomes a wall for the player, NPCs, wildlife and bullets.
  - It blocks the `ECC_WorldStatic` ground traces used by the spawner, the scatter and the raid AI.
  - Nav is `RuntimeGeneration=Dynamic` with invokers (`Config/DefaultEngine.ini:84-87`). Each spawn, despawn
    and stump rescale dirties nav tiles.
- **Use the pattern the project already has:** a sphere root that blocks only Visibility, mesh with no
  collision (`QRWorldItem.cpp:17-27`, `QRCaveEntrance.cpp:13-18`). Size the sphere from the mesh bounds.
  Opt trees and large rocks into pawn blocking per class. `SetCanEverAffectNavigation(false)` on the rest.
- **Path errors in the table.** The bespoke `/Game/Meshes/Flora/...` paths are right. The borrowed ones are
  not: the real path is `/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_*`, not
  `/Game/ScifiJungle/Jungle/`. A soft load of the short form returns null and the node is invisible.
- Spawn with `AlwaysSpawn`, not `AdjustIfPossible`, or positions drift with whatever is nearby.

### F2: AMEND
- **Same path errors.** Real paths: `/Game/ScifiJungle/Models/Nature/Rocks/SM_Cave_Hexa1..8`,
  `SM_Medium_Rock_1..9`, `SM_Mineral1`, `SM_Cave_Spike*`; debris under `.../Rocks/Debris/` with irregular
  names (`SM_Debris_Dry_Rocks1` but `_2`, `_3`, `_4`); rocks at
  `/Game/Rock_Collection_04/Meshes/Rock_0N/StaticMeshes/SM_Rock_0N` (01–07).
- **`EQRNodeKind` must be set before `BeginPlay`.** This is S5-10 again. `BeginPlay` also resets
  `RemainingCharges` (`QRHarvestableBase.cpp:22`). Use deferred spawn or an explicit `InitNode(Kind)`.
- **BrinePool, BrineCrust and Vitrified have "mesh: none".** No body means no trace hit and nothing to see.
  Give them a mesh or cut them. BrinePool overlaps the water task (#9); defer it there.
- Pickaxe is obtainable (`EQP_PICKAXE_T1` asset exists, and "PICK" maps to `Tool.Pickaxe` at
  `QRCharacter.cpp:1078`). Fine.

### F3: AMEND
- **The player cannot tell a harvestable from decoration.** The dressing palettes scatter the *same*
  meshes as HISM instances: `SM_TRE_GLASSBARK`, `SM_TRE_SLAGROOT`, `SM_TRE_ASTERBARK` and all five
  `SM_PLT_*` (`qr_seed_biome_profiles.py:31-39`), at 350 instances per 500 m tile. F3 adds about 16 real
  ones per 250 m tile. Those instances also have collision (`QRProceduralScatterActor.cpp:245`), so E on a
  decorative Glasbark hits the scatter actor and does nothing. Pick one:
  1. The dressing streamer skips palette entries whose mesh belongs to a harvestable species, and F3's
     density goes up to compensate. Runtime filter, no Python re-run. **Recommended.**
  2. Harvest decorative instances directly. Bigger change.
- **There is no interact prompt.** `OnInteractableFound` is an empty native event (`QRCharacter.h:300-301`).
  Add a HUD line on focus ("E: gather Smokebark"). Without it F1–F3 are guesswork for the player.
- **Ground trace:** a WorldStatic channel trace from above lands on dressing canopies, rocks, wrecks, pawns
  and the player's roof. Trace by object type and reject hits on scatter actors, harvestables and build
  pieces. Skip the slot on a miss; never spawn at Z = 0. Always consume the slot index so keys stay stable.
- **Depletion memory must store charges, not only "depleted".** As designed: take 4 of 5 charges, walk two
  tiles away, come back to 5. The record is only written at depletion (`QRHarvestableBase.cpp:56-63`).
- **Reuse the save structs that already exist.** `FQRChunkDelta { ChunkCoord, HarvestNodes }` and
  `FQRHarvestNodeSaveData { NodeGuid, RemainingYield, RegrowthTimeHours }` are in `QRSaveTypes.h:181-188`,
  `:248-256`, `:335`, with no reader or writer. Use them (chunk = tile, GUID from tile + slot) instead of a
  parallel `FQRNodeDepletion`. That also starts CLAUDE.md priority 13. GameMode capture/apply is consistent
  with the documented exception. Drop expired entries at capture so the array stays bounded.
- **Start guarantee:** band distortion (M3) can put the surface start in a Mid biome, where three of five
  rosters have no tree. Place a fixed starter cluster near the surface start instead of relying on the roll.
- **Performance:** 25 tiles × 16 = 400 replicated actors is fine. Risks:
  - nav churn (see F1);
  - no hysteresis: tiles are destroyed the moment they leave the ring
    (`QRDressingStreamer.cpp:64-75` has the same flaw), so pacing along a tile edge respawns 80 actors per
    crossing. Unload at radius + 1;
  - first-use synchronous mesh loads; preload the roster meshes when the streamer starts.
- `NodeId` is a random GUID per BeginPlay (`QRHarvestableBase.cpp:23`); the stable key should replace it.

### F4: AMEND (reshape)
- Keep `AQRMinorPOIActor` as landmark mesh + name only.
- **Let the F3 streamer own the cluster.** When a tile holds a minor POI, add its themed nodes as extra
  slots. That gives streaming and depletion memory for free. As designed, 100–140 actors live forever and
  reset on reload, which is a reload-for-strike-chips loop.
- Archetype must be stamped before `BeginPlay` (S5-10 again).
- Most of the 20 placements fall through to `SurveyMarker` (`QRWorldGenSubsystem.cpp:430`), so most POIs
  will be the meteor-field mesh labelled "Survey Marker". Rename one or the other.
- The 20 tries are single-attempt with 800 m all-type spacing, so fewer than 20 place. Acceptable.

### F5: AMEND (minor: order and file name)
- Do it **first**. Until the user runs the script and commits the assets, every node yields nothing, and
  `Harvest()` still spends the charge (`QRCharacter.cpp:1153-1167`).
- 141 of the 145 ids are in no seeder at all. Put the master pass in its own `qr_seed_master_items.py`;
  "drop items" is the wrong name for 53 `CMP_` and 18 `REF_` craftables.

---

## MISSED

| # | Sev | Finding |
|---|---|---|
| M1 | M | **Every New Game is seed 1337.** `QRGameMode.h:137`; no caller sets it. `UQRCoreSettings::WorldSeed` exists and is unused. Needs a user decision: fixed world or rolled seed. It decides whether S5-1 matters at all. |
| M2 | M | **Only about half the remnants place, on any map size.** Sim: 2.5 of 4 on 16 km, 2.0 of 4 on 64 km. On 16 km the nominal Remnant band (≤ 1.2 km) lies entirely inside the 1.5 km start-safe radius (`:342`), so remnants only exist where noise bends the band outward. On 64 km, 8 km same-type spacing inside a 4.8 km disc caps it at 2. Scale spacing to the band radius; gate with the version. |
| M3 | M | **Band distortion is not scaled to the map.** `MNoise * 4000 m` (`:162`) was sized for 64 km. On 16 km the bands are 1.2–2.4 km wide, so ±2 km of noise scrambles them. The surface start (6.24 km) is a Surface cell only when the noise there is above −0.16. Scale with map half-size; gate with the version. |
| M4 | M | **Load path only warns on a world mismatch.** `QRGameMode.cpp:1222-1233`. Covered under S5-1; it is an existing bug independent of the gate. |
| M5 | M | **Harvestables are indistinguishable from dressing.** Covered under F3. |
| M6 | M | **No interact prompt exists.** `QRCharacter.h:300-301`. Covered under F3. |
| M7 | L | **Weather has no gameplay effect.** The three getters have no callers. Covered under S5-12; log it in the status doc. |
| M8 | L | **Minor crashes are also single-attempt against all placements.** 3.9 of 6 place on 16 km. Opus's retry fix covers it; the audit understates how many are lost today. |
| M9 | L | **Ground coverage is unverified.** The scripted test maps have a 100 m floor. Off-floor, POIs spawn at Z = 0 (`QRWorldGenSpawner.cpp:291-293`) and fauna is skipped. F3 does nothing where there is no ground. State this to the user. |

---

## Agreed fix list (recommended)

**Part 1, in order**
1. S5-13, S5-4, S5-2 (trivial; S5-2 comment mentions the 64 km seed-actor case).
2. World version: `Generate()` parameter, subsystem default = current, saved in v7; **regenerate on
   mismatch** (M4); fresh-start fallbacks pass current.
3. Behind version ≥ 1: S5-1 offsets and stretch, S5-3 new crash rules with a 300 m keep-out from the surface
   start, M2 remnant spacing, M3 distortion scaling. For version 0: append-only hero-crash repair.
4. S5-10 with the guard fix (or deferred spawn). S5-11 with the refresh call after `ApplyResearch`.
5. S5-8 + S5-9. S5-6. S5-12 with neutral toast text and split teardown. S5-14.
6. S5-7 together with F5.

**Part 2, in order**
1. F5 as `qr_seed_master_items.py`; user runs it and commits the assets.
2. F1 with the interact-sphere model, the corrected paths and the focus prompt (M6).
3. F2 with deferred spawn; cut or defer the three mesh-less kinds.
4. F3 with: dressing filter for harvestable meshes (M5), object-type ground trace, charge persistence,
   `ChunkDeltas` reuse, starter cluster, unload hysteresis.
5. F4 as landmark only; clusters through F3.

**Ask the user**
- M1: fixed seed or rolled seed per New Game?
- M5: remove harvestable species from decoration (recommended), or make decoration harvestable?

**Docs in the implementing commit:** `GDD_IMPLEMENTATION_STATUS.md` and CLAUDE.md priority 13 (chunk delta
saves started), save rule line (v7), and a note that weather effects are unwired.

## What I could not verify
- Engine internals from memory: the `CreateTexture2D` guard location (S5-6) and `TArray` growth numbers (S5-13).
- Mesh collision and pivots: every `.uasset` here is an LFS pointer.
- BeginPlay order between a level-saved seed actor and the GameMode. I expect the level actor first; the
  regenerate-on-mismatch change makes the order irrelevant.
- The sim uses generic Perlin, not UE's permutation table. The hero-crash result does not depend on it
  (0% with and without distortion); the remnant and minor-crash rates do.
