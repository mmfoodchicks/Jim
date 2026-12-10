# Slice 5 — agreed fix list (Opus + Fable)

Fable's review (`05_worldgen_fable.md`) refuted no finding; Opus accepts every
amendment. User decisions are in `00_user_decisions.md`: roll a seed per New
Game (M1); drop harvestable species from decoration (M5).

## Part 1 — worldgen fixes (implement now)
1. **Trivial fixes.**
   - S5-13: copy the crash template before `Add`.
   - S5-4: put the SteamVents check before VentRims.
   - S5-2: bootstrap default and comments say 16 km; note that the level
     seed actor defaults to 64 km.
2. **World version.**
   - `Generate(Seed, Km, Cell, Version)` stores `WorldGenVersion` on the
     subsystem; the default is the current version (1).
   - Saved in `FQRGameSaveData::WorldGenVersion`. A missing field reads as
     0, so v6 and older saves stay legacy. Save v7 with a no-op migration.
   - `EnsureWorldBootstrapped` **regenerates** when the world was already
     generated with a different seed, size or version (M4). Today it only
     warns.
   - Fresh starts pass the current version.
3. **Rolled seed (M1).** A New Game with no save rolls a random seed and
   logs it. A resumed save uses its saved seed.
4. **Behind version ≥ 1:**
   - S5-1: per-layer seeded noise offsets, plus the macro sample stretch.
   - S5-3: retry-until-placed crashes, with same-family spacing scaled to
     the map, an all-type clearance, and a ≥ 300 m keep-out from the real
     surface start. The subsystem derives the start from the same seed
     formula.
   - M2: remnant spacing scaled to the Remnant band; the start-safe radius
     is measured from the surface start, not the origin.
   - M3: band distortion scaled to the map half-size.
5. **Version 0 repair.** Append-only: if a hero crash is missing after
   placement, place it with the new rules from a separate `FRandomStream`.
6. **Remnants.**
   - S5-10: deferred spawn — stamp `Kind`, then `FinishSpawning`.
     `ApplyKindVisual` also fixes the guard, so an auto-assigned mesh can
     be replaced.
   - S5-11: default progression `{TN_REMNANT_STUDY_T1, TN_REMNANT_INTERFACE_T2}`.
     `RefreshRemnantWakeFromResearch()` is called after `ApplyResearch` and
     at the end of `SpawnAll`.
   - S5-14: E → Study the site. Per-site last-study hours are saved in v7.
7. **Fauna.** S5-8 + S5-9: load the `FR_<Biome>` rules when the map is
   empty, with an alias table for biomes that have no rule.
8. **Minimap.** S5-6: `BuildMinimapPixels`; a transient
   `B8G8R8A8` / SRGB / `TF_Nearest` texture; PNG export from raw pixels.
9. **Weather.** S5-12:
   - Default FX bindings.
   - Teardown split from the delegate handler.
   - Neutral start and end toasts, with no promised effects (M7: weather
     effects are unwired; logged in the status doc).
   - A per-binding offset field.
10. **Crash loot.** S5-7 lands with F5 (in Part 2). In Part 1, keep
    `RAW_METAL_SCRAP` and add it and `MED_PAINKILLERS` to the drop seeder.
    Remap the five dead ids (`AMM_9MM`, `AMM_556`, `CLT_JACKET`,
    `CLT_BACKPACK`, `CSM_HAT`).

## Part 2 — world resources (after the Part 1 sign-off)
1. **F5.** `qr_seed_master_items.py`: a mesh-less definition for every
   `DT_Items_Master` row that has none. The user runs it and commits the
   assets.
2. **F1.** Harvestable body:
   - A Visibility-only interact sphere sized from the mesh bounds; the mesh
     itself has no collision.
   - Trees and large rocks opt in to pawn blocking.
   - Nav-affect is off on the rest.
   - Corrected Fab paths.
   - An interact focus prompt (M6).
3. **F2.** `AQRMineralNode`:
   - Deferred spawn, or `InitNode` before `BeginPlay`.
   - Corrected rock paths.
   - BrinePool (moved to the water task), BrineCrust and Vitrified are cut
     until they have meshes.
4. **F3.** `AQRResourceStreamer`:
   - The dressing streamer and scatter skip harvestable meshes (M5).
   - Object-type ground trace that rejects non-ground actors; no Z = 0
     spawns; stable slot keys.
   - Charges persist through the existing `FQRChunkDelta` /
     `FQRHarvestNodeSaveData`, with expired entries pruned.
   - A starter cluster near the surface start.
   - Unload at radius + 1 (hysteresis).
   - Roster meshes preloaded.
   - Game-hour regrowth (S5-16).
5. **F4.** `AQRMinorPOIActor` is a landmark only; its node clusters are
   extra F3 slots. The SurveyMarker naming is fixed.

## Logged, not fixed
- Weather gameplay effects are unwired (M7).
- Ground coverage depends on the map: no ground means no POIs or nodes
  (M9).
- Hostile wake state is unreachable in play with the two-node progression.
- `AQRRemnantStructure` / `AQRRemnantArtifact` are dead (S5-15).
- Co-op: the sky manager reads `GetAuthGameMode`.
