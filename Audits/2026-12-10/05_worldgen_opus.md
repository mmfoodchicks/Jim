# Slice 5 — Worldgen, POIs, remnants, weather, flora & resources (Opus audit)

Scope read: `QRWorldGenSubsystem`, `QRWorldGenSpawner`, `QRWorldGenSeedActor`,
`QRCrashSiteActor`, `QRCaveEntrance`, `QRRemnantSite` (+ the unreferenced
`QRRemnantStructure`/`QRRemnantArtifact`), `QRDressingStreamer`,
`QRProceduralScatterActor`, `QRBiomeZone`/`QRBiomeProfile`, `QRSkyManager`,
`QRWeatherComponent`, `QRWeatherFXManager`, `QRHarvestableBase` + all 17
`Flora/` classes, the player's E-harvest path (`QRCharacter::DoInteract`),
the GameMode bootstrap (`EnsureWorldBootstrapped`), and the data that feeds
them: `DT_Items_Master.csv`, `DT_Species_Flora.csv`, `DT_POIArchetypes.csv`,
`qr_seed_fauna_rules.py`, `qr_seed_drop_items.py`, the committed item
assets under `Content/QuietRift/Data/Items/`, and the meshes under
`Content/Meshes/` plus the Fab packs.

User decisions that apply here:
- Flora spawns per biome, E gathers it (some yields need the right held
  tool), and it regrows over game hours.
- Single-player first; co-op issues are logged, not fixed.

Severity: **B** = broken for the player · **M** = wrong or degraded ·
**L** = latent / cosmetic.

---

## Part 1 — bugs

### S5-1 (M) The world seed does not change the biome map
The cell grid samples `FMath::PerlinNoise2D` at raw world coordinates for
all four layers: band distortion, macro biome, micro overlay and habitat
flags. None of them gets a seed offset. `BiomeRng` is initialised and
never used. Every seed therefore produces the identical biome layout,
band shape and cave/ruin habitat map; only `POIRng` (and so POI
placement) varies.

A second, smaller issue is distribution. `Sample = V1 + 0.5·V2` with UE
Perlin output of roughly ±0.7 clusters near 0. `PickBiomeForBand` maps
(Sample+1)/2 linearly onto the pool, so the middle biomes of each band
dominate. Pool-edge biomes such as `BasaltShelf`, `CraterFloors`,
`MossFields` and `RidgeShadows` are rare.

**Fix:**
- Derive a per-layer 2D offset from `BiomeRng` once in `Generate`, before
  `GenerateCellGrid`, and add it to every Perlin input.
- Stretch the macro sample (×1.6, clamped) before indexing the pool.

**Save compatibility:** this reshapes every world, which moves POI cells
and so moves wrecks. Wreck looted state is keyed by position, and old
saves would get a different world under the player's base. Gate it:
- Add `int32 WorldGenVersion` to the subsystem. 0 means legacy: no offset,
  no stretch.
- Save it in `FQRGameSaveData`. The field defaults to 0, so v6 and older
  saves deserialize as 0 and keep their exact world.
- New games use the current version (1). Bump the save to v7 with a no-op
  migration.

### S5-2 (L) The bootstrap map is 16 km, not the 8 km the config says
`Generate` clamps `WorldMapSizeKm` to [16, 256]. `AQRGameMode::BootstrapMapSizeKm`
defaults to 8 and several comments say "8 km bootstrap", but every
bootstrap world is really 16 km. Behaviour is consistent, so nothing
breaks; the config and comments are misleading.

**Fix:** set the default to 16 and correct the comments. No behaviour
change, because the clamp already produces 16.

### S5-3 (B) Hero crashes almost never place; the MedBay wreck can stay locked forever
- **One attempt each:** each major and minor crash gets one attempt. A
  start-safe or spacing failure hits `continue`, and that crash is gone
  for the whole world. Remnants and satellites were already converted to
  retry-until-placed; crashes were not.
- **Spacing makes hero crashes nearly unplaceable:** the two hero crashes
  check `MinSpacingOK(6 km)` against **all** placements, including the
  capital at the origin, 4 remnants and 8 satellites. On the 16 km
  bootstrap map the Surface band is a ring about 5.6–6.8 km out, and the
  Deep-band satellites sit 1.2–3.2 km out. Almost every Surface cell is
  within 6 km of some satellite or the capital, so the hero crashes
  usually fail. This is the same bug that was fixed for remnants, which
  are now spaced by same type only.
- **Consequence:** `TOL_MED_KEY` is only in the `MajorCrash_CommandBridge`
  template, at a 1.0 chance, and has no recipe. When the CommandBridge
  fails to place, the MedBay minor wreck can never be opened. The hero
  weapon and ammo cache is also lost.
- **`StartSafeRadiusMeters` is a no-op for crashes:** it is measured from
  the origin (the capital), not from the surface-ring player start, and
  the Surface band is never within 1.5 km of the origin.

**Fix:**
- Retry-until-placed, up to 200 tries per crash.
- Hero crashes: same-family spacing (`MajorCrash_*` vs `MajorCrash_*`),
  `min(6 km, MapHalf·0.5)`, plus a small all-type clearance of
  `min(1.5 km, MapHalf·0.15)`.
- Minor crashes: same-family spacing `min(2 km, MapHalf·0.2)` plus the
  same clearance.
- Drop the start-safe check for crashes; wrecks near the start are fine
  and wanted.
- Gate this behind `WorldGenVersion ≥ 1` (S5-1) so legacy saves keep
  their exact POIs.

### S5-4 (L) The SteamVents micro overlay can never be picked
In `PickMicroOverlay` the `> 0.55` SteamVents test comes after the
`> 0.35` VentRims test, so it never fires.

**Fix:** swap the order. This only changes micro labels; no POI or
placement depends on them, so it needs no version gate.

### S5-5 (B) The 20 minor POIs spawn nothing
`PlacePOIs` places 20 minor POIs: SurveyMarker, ThermalVentField,
RazorstoneRidge, FloodedSinkhole and IceTunnel. The spawner only
materialises them through `POIArchetypeTable`, which no code or script
ever assigns. `DT_POIArchetypes.csv` is a status sweep, not a row table
for that struct. So 20 placements are invisible, and they still reserve
800 m of spacing.

Meshes for them already exist under `/Game/Meshes/POIProps/`:
`SM_POI_ThermalVentField`, `SM_POI_RazorstoneRidge`,
`SM_POI_FloodedSinkhole_IceTunnel` and `SM_POI_MeteorImpactField`.

**Fix (Part 2, because it needs the resource node):** spawn a landmark
mesh actor plus a themed resource-node cluster per archetype. See F4.

### S5-6 (M) The minimap texture is editor-only and the PNG export can overrun memory
- **Editor-only:** `BuildMinimapTexture` uses `FImageUtils::CreateTexture2D`,
  which is declared under `WITH_EDITOR`. That is a packaged-build compile
  break waiting to happen.
- **Name collision:** it creates the texture with the fixed name
  `T_QRMinimap` in the transient package, so a second call replaces a
  live object.
- **Memory overrun:** `ExportMinimap` memcpy's `W·H·4` bytes out of
  `PlatformData->Mips[0]`. The editor path compresses the texture (BC1,
  about W·H/2 bytes), so the copy reads past the buffer: garbage at best,
  a crash at worst.

**Fix:**
- Split out `BuildMinimapPixels(PixelsPerCell, OutPixels, OutW, OutH)`,
  a pure function.
- `BuildMinimapTexture` uses `UTexture2D::CreateTransient(W, H,
  PF_B8G8R8A8)` (unique name, runtime-safe): lock mip 0, copy, unlock,
  `UpdateResource`.
- `ExportMinimap` PNG-encodes the raw pixels and never reads them back
  from the texture.

### S5-7 (M) Crash loot lists ids that do not exist; ammo matches no gun
Loot entries resolve through `ResolveItemDefinition`. Missing ids log a
warning and the entry is silently dropped.

| Loot id | Problem | Replace with |
|---|---|---|
| `AMM_9MM` | Not defined anywhere | `AMO_PISTOL` |
| `AMM_556` (×2) | Defined by the drop seeder, but no weapon fires it | `AMO_RIFLE` |
| `CLT_JACKET` | Not defined anywhere | `COS_JACKET_DENIM` |
| `CLT_BACKPACK` | Not defined anywhere | `PACK_FIELD_SATCHEL` |
| `CSM_HAT` | Not defined anywhere | `COS_HOODIE` (no hat item exists) |
| `RAW_METAL_SCRAP` | Only an old recipe seeder input | `MAT_SCRAP_METAL` (the master id) |
| `MED_PAINKILLERS` | Only an old recipe seeder output | Keep; add to the drop seeder |

`AMM_556` is the canonical-looking name, but the weapon tables
(`DT_ArmoryWeapons`) use `AMO_PISTOL` and `AMO_RIFLE`, so the armory
wreck's ammo fit no gun.

**Fix:** remap as in the table and add `MED_PAINKILLERS` to
`qr_seed_drop_items.py`. Leave the `AMM_556` definition in place; it is
harmless, and removing it would need the mirror-rule scrub for nothing.

### S5-8 (B) Fauna rules are never loaded in a normal game, so the world is nearly empty
`FaunaRulesPerBiome` is only filled by `qr_create_test_maps.py` on a
level-placed spawner. In a normal game the GameMode bootstrap spawns
the spawner at runtime with an empty map. Every biome then falls to the
5% `WildlifeFallbackClass` roll, so fauna density is about 5% of design
and it is all the generic class.

**Fix:** in `SpawnFauna`, if the map is empty, load
`/Game/QuietRift/Data/FaunaRules/FR_<Biome>` for each biome name the
subsystem uses (see S5-9).

### S5-9 (M) Fauna-rule biome names do not match the worldgen biomes
- **Rules that never match:** the seeder writes rules for `TrenchSystems`,
  `ResonantCaverns`, `AshShelves` and `RiftEdge`, but worldgen never
  produces those biomes. `HazardBelt` has a rule, but those cells are
  skipped.
- **Biomes with no rule:** the worldgen biomes `ShallowFens`,
  `GlassDunes`, `MossFields`, `ColdBasins` and `CanyonWebs` have no rule,
  so they fall back.

**Fix:** a C++ alias table used when a biome has no rule:

| Biome | Uses the rule for |
|---|---|
| ShallowFens | WetBasins |
| MossFields | WetBasins |
| GlassDunes | WindPlains |
| ColdBasins | HighRims |
| CanyonWebs | TrenchSystems |

Applied in the loader, so it works without re-running Python.

### S5-10 (M) Every remnant site gets the SignalSpire mesh
`AQRRemnantSite::BeginPlay` picks the structure mesh from `Kind`. The
comment says the spawner stamps `Kind` "before the first render frame",
but `SpawnActor` runs `BeginPlay` synchronously, before the spawner's
`R->Kind = ...` line. Every site reads the default (`SignalSpire`).

**Fix:**
- Move the mesh pick into public `ApplyKindVisual()`.
- `BeginPlay` still calls it, which covers level-placed sites.
- The spawner calls it again after stamping `Kind`, in both the
  table-override and default branches.

### S5-11 (B) Remnant wake progression is dead
`RiftTechNodeProgression` defaults to empty and nothing sets it, so
`HandleTechUnlocked` always returns and remnants stay Dormant forever.
The comment ("Surface (0) doesn't escalate") also disagrees with the
code, where index 0 maps to Stirring.

Wake state is also not saved: after a reload every site is Dormant
again, even when the research is done.

**Fix:**
- Default the progression to `{TN_REMNANT_STUDY_T1, TN_REMNANT_INTERFACE_T2}`.
  These are the two real remnant tech nodes. The first unlock gives
  Stirring, the second gives Active.
- At the end of `SpawnAll`, re-derive the state from
  `Research->IsTechUnlocked` (the highest unlocked index wins). That keeps
  reloads consistent with no new save field.
- Fix the comment.
- Hostile and Subsiding stay reachable through `BumpAllRemnantsToState`
  (CallInEditor) and the site's own auto-subside.

### S5-12 (M) Weather events are invisible
`AQRWeatherFXManager::Bindings` is empty by default and no script fills
it. The weather sim rolls a Dust Storm, Acid Rain and so on every 12–48
game hours, and the player sees, hears and is told nothing.

**Fix:**
- Default bindings in the constructor from Fab content already in the
  project:

  | Event | FX | Sound |
  |---|---|---|
  | AcidRain | `/Game/ScifiJungle/Effects/NS_Rain` | `/Game/Free_Sounds_Pack/cue/Ambient_Rain_Moderate_Loop_1_Cue` |
  | DustStorm | `NS_MovingDust` | `Ambient_Wind_Loop_1_Cue` |
  | VentEruption | `/Game/DeepWaterStation/Niagara/NS_Dust` | `Ambient_Wind_Loop_1_Cue` |
  | IceFog | `NS_DustyParticles` | `Ambient_Wind_Loop_1_Cue` |
  | MagneticStorm | none | wind |
  | HeatWave | none | none |

- A HUD toast when each event starts and ends ("Acid rain is falling —
  get under cover.").
- Soft paths only: a missing asset loads null, which is a no-op.
- Not fixed: weather state is not saved, which is low impact, and its
  temperature effects wait for the later temperature work.

### S5-13 (M) Copying a crash template can read freed memory
`PopulateDefaultCrashTemplates` does
`CrashLootTemplates.Add("MinorCrash_X", *P)`, where `P` points into the
same map. If the add grows the sparse array, `*P` is read after the
reallocation. It runs in the constructor (the CDO), on every load.

**Fix:** copy to a local first.

### S5-14 (M) Remnant sites have no player interaction
`CurrentResearchYieldScalar()` and `ResearchYieldByState` have no caller.
Walking up to a site does nothing unless it is Hostile, which is never
reached (S5-11).

**Fix:** E on a site runs "Study":
- Grants `BaseStudyPoints (40) × CurrentResearchYieldScalar()` Remnant
  research points through `AQRGameMode::Research->AddResearchPoints`.
- Records a codex entry (category "Remnant", Observed).
- Toast: "Studied the Signal Spire (+52 Remnant research)".
- Cooldown: one study per site per game day, tracked by game hour on the
  site. It resets on reload, which is acceptable.
- Hostile sites refuse ("Too dangerous to approach").

### S5-15 (L) `AQRRemnantStructure` and `AQRRemnantArtifact` are dead
Nothing spawns or references them. `AQRRemnantStructure` holds a second,
richer five-state wake FSM that duplicates the site's.

**Decision:** leave them, because designers may place them. Note them in
`SYSTEM_COHESION_AUDIT.md`.

### S5-16 (L) Flora regrowth uses a second day-length setting
`AQRHarvestableBase::OnDepleted` converts hours to real seconds with
`UQRCoreSettings::DayLengthSeconds`, which defaults to 1200. The game
clock is `AQRGameMode::DayLengthRealSeconds`, also 1200. They agree by
default but are separate knobs. The real-time timer also keeps running
while paused, but stops if the node streams out.

**Fix (Part 2):** regrowth is clocked by the resource streamer in game
hours (F3).

### Co-op notes (logged, not fixed)
- `AQRSkyManager` reads `GetAuthGameMode`, so clients see a frozen sun.
- `AQRWeatherFXManager` attaches to the local camera, which is fine; the
  event replication is fine.

---

## Part 2 — world resources (the "spawn + tools" decision, plus a gap I found)

### S5-17 (B) There are no mineral or resource nodes in the world, and 145 master items have no definition
- **No node source:** `DT_Items_Master.csv` says about 21 materials come
  from nodes: `Node_Stone`, `Node_Razorstone`, `Node_ClearGrit`,
  `Node_Fluxstone`, Magnet, Sunwire, Frostspark, Darkglass, `Node_TarSeep`,
  `Node_BrinePool`, `Node_BrineCrust`, `Node_VitrifiedField`,
  `Node_Scrap` and `Node_Fiber`. No node class exists in code, and no
  loot, drop or recipe produces them.
  - Every ammo recipe needs Strike Chip and Clear Grit.
  - Stone Chunk, Gravel, Sand and Clay feed masonry.
  - These materials are therefore unobtainable outside creative mode.
- **Missing definitions:** 145 of the 277 master rows (67 `MAT_`,
  53 `CMP_`, 18 `REF_`, 4 `FOD_`, 3 `PLACE_`) have no committed
  `UQRItemDefinition` asset and no seeder that creates one. Item seeding
  is mesh-driven (`qr_seed_items.py`, one definition per `SM_<Id>.fbx`)
  plus the drop-id list (`qr_seed_drop_items.py`). Master rows with no
  mesh fall through both. Even if a node yielded them, `QRResolveItemDefinition`
  would return null.

**Fix:**
- **F5:** extend `qr_seed_drop_items.run()` with a master pass. Read
  `DT_Items_Master.csv` and create a mesh-less definition for every row
  that has none:
  - Category from the Category column, falling back to the id prefix.
  - DisplayName from the Item column.
  - Description from the description column.
  - Idempotent.
  - This also closes most of the data-integrity slice (8) for items.
- **F2 / F3:** add the node actors and spawn them (below).

### F1 Harvestables need a body
`AQRHarvestableBase` has no root or mesh component. A spawned flora
actor is an invisible point with no collision, so the E-trace can never
hit it.

**Fix:**
- Add `UStaticMeshComponent* NodeMesh` as the root: QueryAndPhysics, the
  `BlockAll` profile, so it blocks Visibility for the interact trace.
- Add `TSoftObjectPtr<UStaticMesh> DefaultMesh`, `float TargetHeightCm`
  and `ApplyBodyMesh()` (load and normalise scale to the target height).
- Depleted visual: scale the mesh to 35% (a "stump"). Collision stays,
  so E still answers "Picked clean".
- `OnRegrown` restores the scale.

Per-class meshes:

| Species | Mesh |
|---|---|
| CinderThorn | `/Game/Meshes/Flora/Flora/SM_PLT_CINDER_THORN` |
| IronbrineCups | `/Game/Meshes/Flora/Flora/SM_PLT_IRONBRINE_CUPS` |
| LatticeBulb | `/Game/Meshes/Flora/Flora/SM_PLT_LATTICE_BULB` |
| MawcapBloom | `/Game/Meshes/Flora/Flora/SM_PLT_MAWCAP_BLOOM` |
| SpiralReed | `/Game/Meshes/Flora/Flora/SM_PLT_SPIRAL_REED` |
| Asterbark | `/Game/Meshes/Flora/Trees/SM_TRE_ASTERBARK` |
| Glasbark | `/Game/Meshes/Flora/Trees/SM_TRE_GLASSBARK` |
| Slagroot | `/Game/Meshes/Flora/Trees/SM_TRE_SLAGROOT` |
| Smokebark | `/Game/ScifiJungle/Jungle/SM_Jungle_Pine1` (borrowed) |
| Velvetspine | `/Game/ScifiJungle/Jungle/SM_Jungle_Trunk1` (borrowed) |
| SourLanternBerry | `/Game/ScifiJungle/Jungle/SM_Jungle_BigLeaf_Bush1` (borrowed) |
| RustcapFungus | `/Game/ScifiJungle/Jungle/SM_Jungle_Spore1` (borrowed) |
| FerricBloom | `/Game/ScifiJungle/Jungle/SM_Jungle_PolypeFlower1` (borrowed) |
| NullmintNodes | `/Game/ScifiJungle/Jungle/SM_Jungle_RoundFernBush1` (borrowed) |
| MeltpodRind | `/Game/ScifiJungle/Jungle/SM_Jungle_PolypeFlower2` (borrowed) |
| ResinChimney | `/Game/ScifiJungle/Jungle/SM_Jungle_Spore2` (borrowed) |
| BlackstemReed | `/Game/ScifiJungle/Jungle/SM_Jungle_LongLeaf_Bush1` (borrowed) |

### F2 `AQRMineralNode : AQRHarvestableBase`
`EQRNodeKind` selects the yields: a small bare-hand yield, plus more with
the right tool (usually `Tool.Pickaxe`).

| Kind | Yields | Mesh |
|---|---|---|
| Stone | STONE_CHUNK, GRAVEL_SHARP, SAND_GRIT, CLAY_BINDING | `Rock_Collection_04/StaticMeshes/SM_Rock_0x` |
| Razorstone | RAZOR_SHARD, STRIKE_CHIP, SPARKSTONE_SHARD, SPARKSTONE_CORE (pick) | `ScifiJungle/Rocks/SM_Cave_Hexa*` |
| ClearGrit | CLEAR_GRIT, SAND_GRIT | `SM_Debris_Dry_Rocks*` |
| Fluxstone | FLUX_PEBBLE | `SM_Medium_Rock_*` |
| Magnet | MAGNET_GRAIN (pick) | `SM_Mineral1` |
| Sunwire | SUNWIRE_VEIN (pick) | `SM_Mineral1` |
| Frostspark | FROSTSPARK_NODULE (pick) | `SM_Cave_Hexa*` |
| Darkglass | DARKGLASS_CHUNK, BLACKGLASS_PLATE (pick) | `SM_Cave_Spike*` |
| Scrap | SCRAP_METAL | `SM_Debris_Shore_Rocks*` |
| TarSeep | TAR_GLOB | `SM_Debris_Jungle_Rocks*` |
| BrinePool | SOUR_BRINE_JAR | none |
| BrineCrust | BITTER_CRYSTAL | none |
| Vitrified | VITRIFIED_NODULE | none |
| Fiber | FIBER_BUNDLE (bare hand) | `SM_Jungle_BushGrass1` |

### F3 `AQRResourceStreamer`: always on, deterministic, regrows in game hours
The GameMode spawns it in `EnsureWorldBootstrapped`, beside the worldgen
spawner.
- **Tiles:** 250 m tiles in a ring of radius 2 (5×5 tiles, about 1.25 km
  across) around the player. One tile is generated per 0.2 s, nearest
  first, and tiles that fall off the ring are destroyed. Same pattern as
  `AQRDressingStreamer`, but C++-only and independent of the Python
  dressing.
- **Per-tile content:** the seed is `hash(tile, WorldSeed)`. The tile
  places about 10 flora and about 6 nodes. Each one asks
  `GetBiomeAt(point)`, picks from a **C++ biome roster**
  (macro biome → weighted flora classes and node kinds, below), traces to
  WorldStatic ground, and skips HazardBelt.
- **Depletion memory:** each spawned node gets a stable key (tile x, y and
  slot index). When a node depletes, the streamer records
  `RegrowAtGameHour = now + RegrowthTimeHours`. On tile regeneration a
  remembered node spawns depleted until that hour, and the streamer
  regrows live nodes when their hour passes (checked at 1 Hz). Leaving
  and coming back therefore does not reset harvests.
- **Save:** the depletion map is saved in v7 as `TArray<FQRNodeDepletion>`
  of {Key, RegrowAtGameHour}, bundled with the S5-1 version bump. Capture
  and apply live in the GameMode, the documented exception, because the
  streamer is a game-module actor.
- **Regrowth clock:** `AQRHarvestableBase` stops using its real-time timer
  when streamer-owned (`bClockedExternally`). Unowned or level-placed
  nodes keep the timer.
- **Interaction:** none new. `DoInteract` already harvests any
  `AQRHarvestableBase`.

Biome rosters (from the species header comments):

| Biome | Flora | Nodes |
|---|---|---|
| BasaltShelf | Glasbark, LatticeBulb, Smokebark | Stone, Razorstone |
| WindPlains | SpiralReed, Velvetspine, Smokebark | Stone, ClearGrit, Fiber |
| MeltlineEdges | Glasbark, LatticeBulb, Smokebark | Stone, Fluxstone, Sunwire |
| CraterFloors | Slagroot, CinderThorn, Smokebark | Stone, Scrap, Vitrified, ClearGrit |
| WetBasins | IronbrineCups, MawcapBloom, BlackstemReed | Stone, BrinePool, TarSeep |
| ShallowFens | SpiralReed, BlackstemReed, MawcapBloom | Stone, BrinePool, Fiber |
| ThermalCracks | MeltpodRind, Slagroot, CinderThorn, ResinChimney | Fluxstone, TarSeep, Stone |
| GlassDunes | LatticeBulb, SpiralReed | ClearGrit, Vitrified, Stone |
| MossFields | NullmintNodes, RustcapFungus, SourLanternBerry | Stone, Fiber |
| MagneticRidges | Asterbark, FerricBloom | Magnet, Razorstone, Stone |
| HighRims | Asterbark, Velvetspine | Darkglass, Sunwire, Stone |
| ColdBasins | NullmintNodes | Frostspark, BrineCrust, Stone |
| CanyonWebs | RustcapFungus, Velvetspine | Razorstone, Darkglass, Stone |
| RidgeShadows | Velvetspine, SourLanternBerry, Smokebark | Darkglass, Stone |

Smokebark (core lumber, bare-hand resin and branches) appears in all four
Surface biomes so a fresh start always has wood.

### F4 Minor POIs (closes S5-5)
`AQRMinorPOIActor`: a landmark static mesh plus a display name. On
`BeginPlay` (authority) it spawns a seeded cluster of 4–7
`AQRMineralNode`s and flora around itself. The spawner materialises
every minor POI placement through it.

| POI | Mesh | Cluster |
|---|---|---|
| RazorstoneRidge | SM_POI_RazorstoneRidge | Razorstone ×5 |
| ThermalVentField | SM_POI_ThermalVentField | Fluxstone, TarSeep, MeltpodRind |
| FloodedSinkhole | SM_POI_FloodedSinkhole_IceTunnel | BrinePool, Mawcap, BlackstemReed |
| IceTunnel | SM_POI_FloodedSinkhole_IceTunnel | Frostspark, BrineCrust |
| SurveyMarker | SM_POI_MeteorImpactField | Scrap ×3, Vitrified; codex "Survey Marker" |

Cluster depletion is not persisted; these POIs regrow on reload, which
is acceptable.

---

## Proposed order
- **Part 1:** S5-1/2/3/4/6/7/8/9/10/11/12/13/14, plus save v7 for the
  `WorldGenVersion` field.
- **Part 2:** F1–F5 (including S5-5, S5-16 and S5-17), adding the
  depletion map to v7. Water sources, such as the FloodedSinkhole as a
  drink point, are left for the separate water/canteen feature
  (task #9), which can reuse F4.

## What I could not verify statically
- That the soft paths load: the Fab and Meshes paths were checked
  against `Content/` on disk, but asset names inside packages are
  assumed to equal file names.
- That `NS_Rain` and the other systems look right attached to the camera.
- Mesh pivots and scale (normalising to a target height hides most of it).
