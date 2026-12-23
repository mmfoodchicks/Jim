# Quiet Rift: Enigma — GDD ↔ Implementation Status

Start with [the December source audit](DESIGN_COVERAGE.md) and [dated implementation notes](AI_HANDOFF.md). Several older entries below predate the playable systems.

Cross-reference of every system in the GDD Dictionaries against what's
actually built in code. Generated 2026-05-15 after reading all 14 docs
in `GDD_Dictionaries/` plus `GAME_OVERVIEW.md` and
`Content/QuietRift/BLUEPRINT_GUIDE.md`.

Legend: ✅ shipped · 🟡 partial · 🔧 scaffolded only · ❌ missing
"Post" = added in implementation, not yet in GDD.

---

## A. Identity, lore, campaign — Master GDD §2, GAME_OVERVIEW

| GDD item | Implementation | Status |
|---|---|---|
| Setting: Jovian moon, 2057 crash | Told on board, in the pod and in the journal: standing pages on the ship, the moon and its people, and 32 notes to find (report 37) | ✅ |
| Opening pod sequence (MQ_000 Cryo Wake) | Prologue ship scene (`AQRPrologueDirector`, `L_Prologue_Ship`), then the wake inside cradle 614 on the surface: lid release, kit bag, bleeding, daylight, title, flares (`AQRSurfaceWake`, 2026-12-23, report 34). The cradle on the ship and the fall can be seen, in stand-in shapes (`AQRCryoPodActor`, `AQRPrologueCinematic`, report 46). Open: recorded voices, ship models | 🟡 uncompiled |
| Endings | Five: settle, rescue by beacon, escape craft, Root Cause (understand, provoke or quiet the Remnant sites; `QRRootCauseRules.h`, report 28), and Collapse, a colony nobody lives in any more (`UQRLegacyDirector`, report 31). Each has a written record, and the game goes on (2026-12-23) | 🟡 uncompiled |
| Main questline (30 missions) | `UQRStoryDirector` + `QRStoryRules.h`: all 30 playable, read from the live world, shown in the tracker and the journal's Story section for host and guest (reports 12, 17, 28) | 🟡 2026-12-23, uncompiled |
| Solo vs co-op starting NPC count (3/2/1/0) | `AQRGameMode::GetStartingNPCCount` returns the math | ✅ |
| Pre-existing leaders found in the world | SpawnFieldVeterans attempts three veteran strangers in newly generated settlements. | 🟡 |

---

## B. World map, biomes, generation — Master GDD §4

| GDD item | Implementation | Status |
|---|---|---|
| 64 km finite world + hazard belt + hard wall | `UQRWorldGenSubsystem` builds the biome cell grid with an outer HazardBelt ring; `AQRWorldGenSeedActor` drives it from an editor button | ✅ |
| WorldSeed → BiomeSeed / POISeed / EcologySeed / FactionSeed / LootSeed | `UQRWorldGenSubsystem` derives all 5 `FRandomStream`s from one WorldSeed. Since 2026-12-10 (worldgen version 1) BiomeRng seeds per-layer noise offsets, so the seed reshapes the biome map, not just POIs. Each New Game rolls a random seed (`AQRGameMode::bRollWorldSeedOnNewGame`, logged); saves keep seed, size and `WorldGenVersion` (save v7), and v6-and-older saves rebuild with the legacy (v0) rules. EcologyRng / FactionRng / LootRng are still unread | ✅ |
| Macro terrain generation pipeline | `qr_generate_heightmap.py` bakes a heightmap + per-biome ground weightmaps from the cell grid; Landscape import is editor-assisted | 🟡 |
| Macro / Micro / Habitat / Context biome tag layering | `FQRWorldCell` carries MacroBiome + MicroBiome + HabitatFlags + DepthBand per cell | ✅ |
| Canonical biome list (BasaltShelf, WindPlains, WetBasins, etc.) | All 14 created by `qr_seed_biome_profiles.py`; the subsystem assigns them per depth band | ✅ |
| Traversal validation from PlayerStart to each depth band | Checked after the build; a way on foot to each band or a warning in the log (report 32) | ✅ |
| Depth-band gating (surface → mid → deep → remnant) | `EQRDepthBand` per cell in concentric rings; gameplay gating on the band is partial | 🟡 |
| Place order: Remnant → faction capital → wrecks → minor POIs → fauna | `UQRWorldGenSubsystem::PlacePOIs` + `AQRWorldGenSpawner` place in canonical order. v1 (2026-12-10): crashes retry until placed with same-family spacing scaled to the map and a 300 m keep-out around the surface start (`GetSurfaceStartXY`); remnant spacing fits the Remnant band. On a 16 km map the old rules never placed the CommandBridge (the only `TOL_MED_KEY` source); v0 worlds get it back through an append-only repair pass. Fauna loads the `FR_<Biome>` rules at runtime with an alias table for biomes that have none . Minor POIs spawn as `AQRMinorPOIActor` landmarks (Razorstone Ridge, Thermal Vent Field, Flooded Sinkhole, Ice Tunnel, Meteor Impact Field -- formerly "SurveyMarker"); their themed node clusters are resource-streamer slots | ✅ |
| Navmesh + chunk IDs + discovery + save deltas | Harvested plants, ore, trees and bodies saved by chunk; the map keeps what was seen. World Partition itself: open (backlog 8.2) | 🟡 |

**Worldgen Phase 1 + 2 are built** (post-dates the 2026-05-15 audit).
`UQRWorldGenSubsystem` generates the biome-tagged cell grid + POI plan;
`AQRWorldGenSeedActor` drives it; `AQRWorldGenSpawner` spawns POIs /
wrecks / caves / fauna; `AQRProceduralScatterActor` handles flora;
`qr_generate_heightmap.py` bakes the terrain heightmap + biome
weightmaps. The optional height importer needs editor validation.
Paint import, traversal validation and World Partition streaming remain open.

### Canonical biome list (GDD §4 table) — implementation alignment

All 14 canonical biomes ship as `UQRBiomeProfile` assets created by
`qr_seed_biome_profiles.py` under `/Game/QuietRift/Data/Biomes/`:

- **Surface** — BasaltShelf, WindPlains, MeltlineEdges, CraterFloors
- **Mid** — WetBasins, ShallowFens, ThermalCracks, GlassDunes, MossFields
- **Deep** — MagneticRidges, HighRims, ColdBasins, CanyonWebs, RidgeShadows

Each profile carries its depth band, a scatter palette (tier-correct
trees + themed plants), suggested density, and a landscape material.
The legacy placeholders (AlienJungle / PolarTundra / DesertSand) are
deleted on seeder run.

---

## C. Flora & fauna — Visual World Bible §5–6 + GDD §14

### Trees (depth-progressed wood sources)

| GDD species | Biome | Tier / role | Implementation |
|---|---|---|---|
| Glassbark | BasaltShelf, MeltlineEdges, WindPlains | Surface / general wood | ✅ gatherable `AQRFlora_GlasbarkTree` (`SM_TRE_GLASSBARK`) streamed by `AQRResourceStreamer` |
| Velvetspine | WindPlains, RidgeShadows | Mid / fibrous long-grain | 🟡 gatherable, borrowed `SM_Jungle_Trunk1` mesh (no bespoke mesh) |
| Slagroot | ThermalCracks, CraterFloors | Mid / dense structural | ✅ gatherable `AQRFlora_SlagrootTree` (`SM_TRE_SLAGROOT`) |
| Asterbark | MagneticRidges, HighRims | **Deep / premium** | ✅ gatherable `AQRFlora_AsterbarkTree` (`SM_TRE_ASTERBARK`) |

The "trees get progressively different as you go deeper" thread —
canonically Glassbark→Velvetspine→Slagroot→Asterbark with palette
shift visible at distance. Three of the four tree meshes now exist
(`SM_TRE_GLASSBARK / SLAGROOT / ASTERBARK`) and `qr_seed_biome_profiles.py`
wires them into the biome scatter palettes by depth band; Velvetspine
has no mesh yet. Since 2026-12-10 (slice 5 part 2) the trees are real
gatherables: `AQRResourceStreamer` spawns all 17 flora classes and 13
ground-node kinds (`AQRMineralNode`: stone, razorstone, ore veins, scrap,
tar, fiber...) per biome around the player, F gathers with the right tool
(axe = Chop, pickaxe = Mine), and the decoration scatter no longer uses the
harvestable species' meshes. Their yield items exist once the user runs
`qr_seed_master_items.py` (145 missing master rows).

### Flora pool (Visual World Bible §5, 17 plants + 4 trees)

Lattice Bulb / Spiral Reed / Meltpod Rind / Ember Lace / Nullmint Nodes
/ Knifeleaf Fan / Resin Chimney / Silk Cyst Vine / Mawcap Bloom /
Threadmold Sheet / Ferric Bloom / Crystal Lichen / Cinder Thorn /
Ironbrine Cups / (+ trees above).
All of them stand in the world since 2026-12-23 (report 43): Knifeleaf Fan, Silk Cyst Vine,
Threadmold Sheet, Ember Lace and Crystal Lichen with stand-in bodies. Knifeleaf cuts, meltpods open at
dusk, resin chimneys blow, work gloves protect the hands (`QRPlantRules.h`).

| Implementation | Status |
|---|---|
| `DT_Species_Flora.csv` exists w/ 9 plants (Smokebark, Blackstem, etc.) | 🟡 legacy names from pre-v1.5 |
| Item definitions for each as `UQRItemDefinition` | 🟡 `qr_seed_master_items.py` (2026-12-10) creates every missing `DT_Items_Master` row; run it in the editor |
| Edibility state machine (Unknown → Observed → Sampled → Researched) | Study, taste, wait, test at a bench; shared by the whole camp (report 20) | ✅ |

### Fauna (Visual World Bible §6, ~17 animals + 9 predators + 4 mounts)

| GDD species | Implementation |
|---|---|
| Pebble Skitter, Gleam Larver, Shardback Grazer, Silt Strider, Pillarback Hauler, Basin Treader, Nestweaver Drifter, Milkbladder Herdling, Bone Lantern, Latchfin Mite, Crackrunner | 🟡 All eleven have C++ actors with AI and live in their biomes; the last seven came 2026-12-22 (uncompiled, report 14) |
| Ridge Courser, Vaultback Dray, Tetherback Packgrazer (mounts) | 🟡 Courser and Dray: feeding, taming, stress, riding, carry weight, saved (2026-12-22, uncompiled). Tetherback: tamed the same way, led, never ridden, carries 180 kg, unloads into a depot, load saved (report 14). Saddles, packs, barding, pens, breeding and milk since 2026-12-23 (report 25). In harness they pull a sled or cart, and go on rounds with a porter (report 43) |
| Suture Wisp, Needle Maw, Drift Stalker, Vane Rippers, Glassjaw Cluster, Silt Hounds, Trench Diggers, Carrion Choir, Fogleech Swarm, Ironstag Stalker, Shellmaw Ambusher (predators) | 🟡 Ten of eleven driven by `AQRWildlifeAIController`: Suture Wisp, Needle Maw, Drift Stalker, Vane Rippers, Glassjaw Cluster, Silt Hounds, Trench Diggers, Fogleech Swarm, Ironstag Stalker, Shellmaw Ambusher (plus Hookjaw Stalker). Carrion Choir is a form of `AQRScavengerFlight` |
| `AQRWildlifeActor` placeholder for everything | Only a place marker since 2026-12-23: old maps still hold one, and it becomes a real animal when the world starts. 30 species classes derive from `AQRWildlifeBase` |
| `DT_Species_Wildlife.csv` with 9 placeholder rows | 🟡 legacy names |
| Herds across the 64 km map | 🟡 `AQRFaunaStreamer`: 9 to 20 animals per km² by biome around every player, cap 90, 384 m territories, kills remembered (one back per 36 game hours, saved), hunters twice as common at night (2026-12-22, uncompiled) |
| Butchering | 🟡 `AQRCarcassBody` for bodies of 8 kg or more: one stroke, one cut; knife or flake takes everything, axe or pick meat and bone, hands a scrap; meat spoils and scavengers eat it (2026-12-22, uncompiled) |

**Elite variants** (Mawcap Bloom Prime, Pillarback Titan, Ridge Courser
Stormline, Vaultback Dray Bastion, Suture Wisp Prime, Vane Rippers
Galepack, Trench Diggers Sapper): ✅ `QREliteRules.h`, `QRWildlife_Elites.cpp` (report 25).

---

## D. Player systems

### Character & input

| GDD item | Implementation | Status |
|---|---|---|
| FP character with vault / lean / sprint / crouch / interact | `AQRCharacter`, full input map | ✅ |
| ADS, sway, FOV punch, lean | `UQRFPViewComponent` | ✅ |
| Identity (name + pronouns + voice) | `FQRPlayerIdentity`, `UQRPronounLibrary` | ✅ |
| Character appearance customizer | `UQRCreatorWidget`, `UQRLookComponent`, `QRLookRules.h`, `AQRWashStand` (report 30) | 🟡 coded, not played; feminine kit, heads and hair need art |
| Photoreal NPC bodies + persistent looks (villagers, raiders) | `FQRNPCAppearance` + `QRAppearance::DressNPC` (QuantumCharacter pieces on a hidden mannequin leader), saved v14, uniform by job | 🟡 2026-12-18, uncompiled; no feminine kit yet |
| Spatial inventory (Body / ChestRig / Backpack grids) | `UQRInventoryComponent`, full spatial placement + rotate + move | ✅ |
| Inventory grid UMG | `UQRInventoryGridWidget` (I key) | ✅ Post |
| Hotbar (1–9 + scroll) | `UQRHotbarComponent` + `UQRHotbarHUDWidget` | ✅ |
| Quick-access binding + visible swap (2026-12-18) | Slots hold real item instances (bind from pockets / rig / pack; save v15 GUIDs); ~1 s lower → swap → raise, replicated, attacks blocked; rules in `QRHotbarLogic.h` (tested). Grid actions go through the server for co-op guests (2026-12-21) | 🟡 uncompiled |
| Physical harvesting (2026-12-18) | LMB swings the held tool (`QRCharacterTools.cpp`): reach + tool check at contact, wear, impact sound; axe hits fell a tree once (`AQRHarvestableBase::Fell` + replicated topple); pick chips ore; F stays bare hands | 🟡 uncompiled |
| Locomotion facing / backpedal / chase disengage (2026-12-18) | `QRLocomotion.h`, `QRMeshFacing`, `AQRWildlifeAIController::DisengageTarget`; only a hurt animal flees, reach is retested (2026-12-21) | 🟡 uncompiled |
| Hand slot states (Empty / Occupied) | `EQRHandsSlotState` + replicated logic. Shoulder stacks and bulk items are not in the game: weight, sleds and haulers carry the heavy loads | ✅ |
| Encumbrance + sprint cutoff at E≥0.85 | `UQRInventoryComponent::IsSprintBlocked`, load slows walking and drains breath faster (GDD formulas, `QRSurvivalRules.h`), 2026-12-22 | ✅ |
| Footstep cadence + surface SFX | `QRCharacterMotion.cpp`: stride from speed and stance, sound from the ground underfoot, landing sounds (`foot_rules` test) | ✅ Post |
| Item numbers | `DT_ItemStats.csv` (512 rows): weight, volume, stack, size, durability, armour, food, packs. Read as text at startup; wins over item assets (2026-12-22) | ✅ |
| Item descriptions | `DT_ItemText.csv`: the sentence on each card, read the same way (2026-12-23) | ✅ |
| Inventory feel | Stacks top up and merge, packs swap with their contents, clothes and armour can be worn and wear out, repair, use, eat, drink, fit gun parts and choose arrows from the item menu (2026-12-22) | 🟡 uncompiled |
| First-person hands | Held items float in the air. Hand model about 80 % done, parked with the other art (`Tools/BlenderScripts/wip_fp_hands/`) | ❌ art, parked |
| Aiming down the sights | `QRAimRules.h`: each gun's own front sight lands on the middle of the screen, raise time by class and optic, sway, red dot, melee guard (2026-12-22) | ✅ not yet played |

### Survival vitals

| GDD item | Implementation | Status |
|---|---|---|
| Health, Hunger, Thirst, Fatigue, Oxygen, CoreTemperature | `UQRSurvivalComponent` | ✅ |
| Vitals HUD | `UQRVitalsHUDWidget` | ✅ Post |
| Eat / heal / drink / rest APIs | `ConsumeFood`, `ApplyHealing`, `DrinkWater`, `Rest` | ✅ |
| Water sources (2026-12-10) | `AQRWaterSource` (Fresh Pool) / `AQRWaterSource_Brine`: streamed by `AQRResourceStreamer` (one roll per tile in wet biomes, brine in Thermal Cracks, starter pool 30 m from the start, pools in Flooded Sinkhole / Ice Tunnel POIs). F drinks 250 mL (raw brine 125); unfiltered water rolls the 25% infection | ✅ |
| Canteen + purification (2026-12-10) | `EQP_CANTEEN` (1 L, `LiquidCapacityML`); instance `LiquidML` / `bLiquidSafe` saved since v9. F at a pool fills it (safe only with an `EQP_WATER_FILTER` carried; brine refused without one); use-held drinks; F at a fire station boils; Filter Pellets Pouch purifies. Survival New Game starts with one canteen, 500 mL safe. Hotbar + inspect show "600 mL, unsafe" | ✅ |
| Death + respawn flow | `OnDied` → `AQRGameMode::HandlePlayerDied` → death screen → timer → `RestartPlayer` | ✅ Post |
| Injuries (Bleed / Fracture / Infection / Burn / Hypothermia / Heatstroke) | `EQRInjuryType` enum + `AddInjury / TreatInjury` | ✅ |
| Food edibility state machine | See above: `UQRFoodLore`, tasting a crumb, tests, poison that differs by world (report 20) | ✅ |
| Status tags (Bleeding / Hungry / etc.) | `FGameplayTagContainer ActiveStatusTags` | ✅ |

### Combat

| GDD item | Implementation | Status |
|---|---|---|
| Fire / reload / jam / fouling / suppressor | `UQRWeaponComponent` full system. Only firearms foul and jam; clearing takes 4 s; gun cleaning kit (2026-12-22) | ✅ |
| Survival vs creative ammo (2026-12-10) | Survival: reloads draw the weapon's `AmmoItemId` (AMO_*) from the pack, each gun keeps its `LoadedRounds` (saved v9), R while jammed clears the jam, "No {ammo}" when out. Creative (and Sling / no-ammo weapons): free, HUD shows ∞ | ✅ |
| New Survival / New Creative (2026-12-10) | Main menu buttons pass `?Mode=`; `AQRGameState::bCreativeMode` (replicated, saved v9; pre-v9 saves load as creative; PIE without the option = creative). Item browser is creative-only | ✅ |
| Spread cone + recoil + ADS multiplier | `TryFireFromTrace` | ✅ |
| Muzzle flash + impact + tracer Niagara FX | Replicated multicast | ✅ Post |
| Weapon fire SFX | Free_Sounds_Pack Gunshot_1-1 | ✅ Post |
| Reload anim notify | `UQRReloadFinishNotify` | ✅ Post |
| Long-range scope / optics (v8 patch) | `UQRFPViewComponent::ScopeZoomMultiplier`, 4X to 16X, `UQRScopeOverlayWidget` | ✅ |
| Attachments | Nine parts fit real slots per gun from the item menu, stay on the gun when dropped, saved v16 (2026-12-22) | 🟡 uncompiled |
| Ammo types (Standard / Dirty / Match) | Rough, good and match rounds as they were made, arrow and bolt types with an effect (report 26) | ✅ |

### Build mode

| GDD item | Implementation | Status |
|---|---|---|
| Ghost placement + snap + rotate + cancel | `UQRBuildModeComponent` | ✅ |
| BuildPieceCatalog DataTable | `FQRBuildPieceRow`, seeder populates 19 BLD_ pieces | ✅ |
| Build piece selector widget | `UQRBuildPieceSelectorWidget` | ✅ Post |
| Buildable health / repair / decay | QRFramePiece has age, paid repair and upkeep for solid, window and half walls. Any placed piece can be taken down for part of its cost (2026-12-22). Walls can be swapped for stronger ones where they stand, stairs and a ladder lead to the upper floor, and power pieces and powered benches wear and break down (report 42). Other structures do not decay. | 🟡 |
| Snap profiles per piece (Wall / Floor / Door / Roof / Structural) | `EQRBuildCategory`; snap logic in build component | ✅ |
| Storage stations w/ pull radius + priority | Local depot actors with pull priority and worker access. Separate QRLogistics station layer remains. | 🟡 |

### Vault / parkour

| `UQRVaultComponent` (vault over obstacles in jump) | ✅ |

---

## E. Crafting, stations, research

| GDD item | Implementation | Status |
|---|---|---|
| Crafting queue + ingredient consume + station tag check | `UQRCraftingComponent`: station + research gate in `QueueRecipe`/`CanCraft` with readable reasons; the bound player inventory only counts within 6 m; outputs/refunds overflow player → bench storage → ground (slice 6) | ✅ |
| Recipe DataTable | `DT_Recipes.csv` (design format) → `qr_import_datatables` converts to `FQRRecipeTableRow` (12 ingredient slots, `Station.*` tags, reusable REF/TOL inputs) and validates reachability (0 unreachable) | ✅ |
| Crafting bench actor + widget | `AQRCraftingBench` + `UQRCraftingWidget`: lists only the **known** (researched) recipes for that station, grouped by category, have/need per ingredient; a footer names the next nodes to research and how (pick up X / bring a part / study). Creative also lists locked ones. Build... opens the piece picker (2026-12-11) | ✅ |
| Everything needs research | Every recipe is gated: its own `RequiredTechNodeId`, else the node that lists it (`UQRResearchComponent::FindRecipeNode`); the importer gives every recipe a node (station default / output prefix, cycle breaker) -- 0 unreachable (2026-12-11) | ✅ |
| Primitive tier (sticks, stones, fiber) | Ground forage nodes `Sticks` / `Pebbles` (`AQRMineralNode`, streamed 14 per tile + a ring around the start). Bare hands on a tree give 2 dead twigs, not the tree; bark / resin / fiber need a cutting edge (stone flake), logs an axe. Hand crafting (B, `Station.Hand`): cordage, stone flake, club, stone axe / pick / spear. Recipes `RC_HAND_*`, nodes `TN_PRIM_*` (2026-12-11) | ✅ |
| Field Notes research (learn by handling) | `UQRTechNode::RequiredDiscoveries`: picking up every listed item (codex Observed) auto-unlocks a 0-point node -- Cordage (fiber), Knapping (stone + sparkstone), Hafting (sticks), Fire (all three, unlocks the Cookfire). C++ fallbacks work before the tables are reimported (2026-12-11) | ✅ |
| Station list | 13 crafting stations + Research Bench as build pieces through one bench class (`AQRCraftingBench::GetStationSpecs`, mirrored by `STATION_PIECES` in `qr_seed_data_tables.py`); placement research-gated; starter Camp Workbench by the depot. Fires, forge and kilns burn fuel (`QRFuelRules.h`); Electronics, Chem, Polymer Vat and Remnant Printer need power, the printer also a stabilizer (2026-12-22). The old Remnant Lathe only stands in old saves. Things come apart at four benches (`QRDismantleRules.h`, `FQRApart`, report 26) | ✅ |
| Electric power | `AQRPowerPiece` (`PL_*`): generator, solar, wind, battery, relay, floodlight, heater; `QRPowerRules.h` (tested): links of 12 m, brownout 25 to 100 %, breaker below 25 %, stored charge saved v16; panels and spires want open sky, one overview of every grid, slept hours run on the grid (report 26 F). Models are stand-ins; no cables (2026-12-23) | 🟡 uncompiled |
| Tech tree (TechNodes + unlock by Reference Components) | `DT_ResearchGraph` (generated from `DT_Research` + `DT_TechNodes`) builds the tree at boot: prerequisites, supply cost (paid at a Research Bench), colony-known reference parts, effort points. Start unlock `RS_CAMP_T0`. Saved states merge by id (save v8) | ✅ |
| Research Bench | `BLD_STATION_RESEARCH_BENCH` → `UQRResearchWidget`: Pay + Start / Resume a project (1 pt/s), Study Parts (learn held REF parts, kept) | ✅ |
| Micro-research stacking (repeatable family research) | Studies tab at the Research Bench: 21 studies, three proposed at a time (what the camp lacks, what fits it, any other), the list changed once a day (`QRMicroResearchRules.h`, `QRStudyRules.h`, report 40) | 🟡 uncompiled |
| Passive learning | Family points from every finished craft (recipe's family), every harvest (plants → Ecology, ore → Materials) and remnant study; they reach free or paid nodes only | ✅ |
| Reference Components (haul physical objects to unlock) | REF parts in crash loot by wreck type (hero crashes guarantee the T0 ones), starter depot kit, first Active remnant study gives the Printhead; Study Parts at the Research Bench teaches them | ✅ |

---

## F. NPCs, leadership, AI

| GDD item | Implementation | Status |
|---|---|---|
| NPC base class | `AQRNPCActor` + `AQRNPCSpawner` | ✅ Post |
| NPC role component | `UQRNPCRoleComponent` | ✅ |
| Talk to villagers + recruit (MQ_002 "Voices in the Debris") | F on a villager opens `UQRColonistTalkWidget`. In survival the starter village are unrecruited survivors: no job, no colony record, don't eat from the depots. Trust (`Rapport`) rises from talking (once a day), food (2 a day) and meeting their name-seeded need (food / clean water / medicine / tool / weapon); Join at 50 makes them colony members who follow you home. Follow me / Wait here / Back to routine / Change job. Saved in `FQRNPCSaveData` (save v10). The villager capsule now blocks the QRInteract trace -- before that no NPC could be focused at all (2026-12-11) | ✅ |
| Leader component (Aptitudes + Morale + Issues) | `UQRLeaderComponent` + `FQRLeaderSaveData` | ✅ |
| Water, homes and health of the crew | `UQRCampLife`, `AQRCampPiece`: casks, dew and rain, boiling, thirst; four grades of a home, mess table; camp fever, sickbed, latrine (report 39) | 🟡 uncompiled |
| Personal traits, former trades, what people believe in | 25 traits, three trades for each craft, eight axes a camp is known for (`QRTraitRules.h`, `QRCreedRules.h`, report 40) | 🟡 uncompiled |
| Conditions of heads, memorial | Nine states with cause, effect and remedy; "Favoritism" is open (`QRStrainRules.h`, report 40) | 🟡 uncompiled |
| People to find, people drawn to the camp | Somebody at two in five far wrecks, strangers who heard of a good camp, fewer starters with more players (`QRFindRules.h`, report 40) | 🟡 uncompiled |
| Faction component | `UQRFactionComponent` | ✅ |
| Dialogue | `UQRDialogueComponent` + `UQRDialogueWidget` + pronoun substitution | ✅ |
| AI Behavior Tree | By design none: animals, colonists, raiders and guards run on state machines in C++ | ✅ (other way) |
| Worker / labor scheduling (assignment by role-fit) | Departments, specialties, tiredness, mistakes, XP, heads that move idle hands (reports 21, 33) | ✅ |
| Hauling / depot pull (auto-move stockpile → station) | Real worker packs, depots by kind of goods, demand from the benches (report 21). Rounds between far depots with a sled, a cart or an animal, robbers and storms on the way (report 43, uncompiled) | 🟡 |
| Civilian raid response (panic / fight / hide) | By morale; rally points, safe rooms, racks and lockers (report 23) | ✅ |
| Leader directives → side missions | `QRLeaderDirectives.cpp` + `DT_LeaderDirectiveBindings.csv` offer 110 of the sheet's 124 directives (the other 14 have a reason each in `Audits/2026-12-21/leader_directives_coverage.md`), plus the QRWorkOrders work orders. Saved v16 | 🟡 uncompiled |

---

## G. Factions & Concordat — Master GDD §13

| GDD item | Implementation | Status |
|---|---|---|
| Vanguard Concordat as hardcoded mega-faction | `AQRVanguardColony` actor (located by class) | ✅ |
| Satellite outposts (rings of difficulty) | Up to eight posts round the capital, guarded; each one lost makes raids rarer or smaller (report 17). Half are empty at first and manned one after the other; a lost one is manned again after 10 to 14 days unless burned out; camps join, move and split (report 41) | ✅ |
| Raid scheduler (weather-aware, base-aware) | From every camp's sim: weather, the camp's defence score, spoils; parties choose their target and steal (reports 23, 24) | ✅ |
| Faction contracts (DT_MissionsFactionContracts) | 24 contracts of other camps (report 27) | ✅ |
| Hostility decay + cooldowns | `VanguardConcordat->AdvanceTime` ticked from GameMode | ✅ |
| Imrie as leader (Fanatic-tier guard) | Leads the Concordat; speaks through his standing orders (report 37) and stands at the garrison camp in person: he can fall, give his word or be taken prisoner (report 41) | ✅ |
| Camps with people in them, prisoners, commanders | Guards, walkers and a leader at every camp while a player is near; people give up, are held, asked, won over or sent home; commanders at posts and sites (report 41) | ✅ |

---

## H. Remnants — Master GDD §13 (lower half)

| GDD item | Implementation | Status |
|---|---|---|
| Signal Spires / Power Cores / Data Archives / Resonance Chambers | `AQRRemnantSite` (one per Remnant-band POI, kind cycled; the spawner stamps `Kind` before BeginPlay so each shows its own `SM_REM_STR_<Kind>` mesh). E on a site = Study: `BaseStudyPoints × wake yield` Remnant research points + a codex entry, once per site per game day (cooldown saved in v7). `AQRRemnantStructure` / `AQRRemnantArtifact` are dead classes | ✅ |
| Wake states: Dormant, Warm, Active, Overclock, Dead | `AQRRemnantSite` + `QRRemnantRules.h` (tested): a level from 0 to 100, raised by what players do (coming deep, noise, power, taking, reading, damage) and calming when they leave. Research no longer sets it. A site is a place of about 60 m with 3 to 5 spots behind dangers (`QRRemnantLayout.h`), a heart and an eye; who holds it (garrison, cleared, relay, taken back, burned) in `QRRemnantHold.cpp`. Report `Audits/2026-12-22/28_remnants_and_endings.md` | 🟡 uncompiled |
| Artifacts: Data Shards / Power Cells / Signal Fragments / Memory Cores | Item definitions exist (REM_ART_*) | 🟡 |
| Codex lore pages | 32 notes, logs and orders at wrecks, caves, posts and Remnant sites; read once, kept for everybody, saved (report 37). Data Cores give leads to the capital instead | ✅ |

---

## I. Save / persistence — Master GDD §16

| GDD item | Implementation | Status |
|---|---|---|
| Save player vitals + inventory + identity + location | `AQRGameMode::QuickSave` | ✅ Post |
| Restore on load | `FQRSessionSave` guards QuickSave until `ApplyLoadedDataToPlayer` finishes. Bad reads disable writes for the session. New Game skips the old slot until it saves. Each write keeps the previous file as `_bak` (2026-12-22). | Standalone state tests passed, PIE pending |
| Periodic autosave | Every 3 min once it is calm (`QRAutosaveRules.h`); the last eight are kept in turn, the main menu lists them with day, time and place (`QRSaveShelf.h`, report 29) | 🟡 uncompiled |
| Logout / EndPlay autosave | Hooks | ✅ Post |
| Co-op save authority (listen-server / dedi) | The host's save holds every guest's character by name (v16, 2026-12-22) | 🟡 uncompiled |
| Looted-container registry persistence | `FQRGameSaveData::LootedContainerIds`, saved and restored since 2026-06-11 | ✅ |
| Buildable persistence | `ColonyBuildables` ↔ `UQRBuildModeComponent::RestoreFromSave`, with per-piece state | ✅ |
| Chunk delta saves | `FQRChunkDelta.HarvestNodes`: harvested / partly gathered resource nodes per 250 m tile (`AQRResourceStreamer`, captured by the GameMode, 2026-12-10). Buildables / destroyed actors in deltas: unused | 🟡 |
| Save migration (version → version) | `MigrateToCurrentVersion` steps v1 → v16 | ✅ |

---

## J. UI / UX — Master GDD §15

| GDD item | Implementation | Status |
|---|---|---|
| Hotbar + vitals HUD | both shipped | ✅ Post |
| Hit direction | A red arc on the side a blow came from, thicker for a heavier one, gone after two seconds (`QRHitSide.h`, report 37) | ✅ |
| Inventory grid (Tarkov-style) | shipped | ✅ Post |
| Pause / Main / Settings menus | shipped | ✅ Post |
| Crafting widget | shipped | ✅ Post |
| Dialogue widget | shipped | ✅ Post |
| Build piece selector | shipped | ✅ Post |
| Death screen | shipped | ✅ Post |
| Creative-mode item browser | shipped; creative games only since 2026-12-10 | ✅ Post |
| Codex UI (species discovery / lore) | `UQRCodexWidget` (K): species, items, places, guides, main story | ✅ |
| Codex tracking back-end | `UQRCodexSubsystem`, saved. Places are written when a player reaches a wreck, landmark, Remnant site or camp (2026-12-22) | ✅ |
| Damage / hit indicator | None (audio only) | 🟡 |
| Mini-map / compass | None by design (GDD: no compass or minimap by default) | — |
| Crafting requirements explanation (CanCraft reason text) | Shown in the crafting widget, with have / need per ingredient and what research is missing | ✅ |
| Settings: sensitivity / FOV / volume | shipped | ✅ Post |
| Co-op lobby / session UI | Main menu: Host and Join by address (2026-12-22). Guests run the settlement, depots, missions and recruiting from their own panels. No online service | 🟡 uncompiled |

---

## K. Audio — Visual World Bible §2

| GDD item | Implementation | Status |
|---|---|---|
| UI feedback (click / confirm / deny) | `QRUISound` helper | ✅ Post |
| Surface-aware footstep cues (10 surfaces × gait) | `QRUISound::PlayFootstep` w/ EQRFootSurface + EQRFootGait | ✅ Post |
| Weapon fire SFX | Gunshot_1-1 wired to multicast | ✅ Post |
| Hit / death cries | PlayHitImpact + PlayDeathCry | ✅ Post |
| Ambient loops per biome (wind / rain / birds / drone) | Played on entering a biome (`QRCharacterMotion.cpp`) | ✅ |
| Predator audio signatures | Stalk, charge and warning voices (`AQRWildlifeBase::Voice`), one set of sounds per kind of voice, not per species | 🟡 |

---

## L. Procedural generation — POST-GDD addition

| Implementation feature | Notes | Status |
|---|---|---|
| `UQRWorldGenSubsystem` | Seed → 14-biome cell grid + depth bands + POI plan + minimap texture | ✅ Post |
| `AQRWorldGenSeedActor` | Editor-button driver — Generate + ExportMinimap | ✅ Post |
| `AQRWorldGenSpawner` | Spawns POIs / wrecks / caves / fauna from the POI plan. Since version 6 also a rover bay, a comms relay that opens 2 km of map, a pod bank and up to six abandoned camps (report 43) | ✅ Post |
| `AQRProceduralScatterActor` | Box volume + palette + slope/trace + HISM packing; biome-aware via the subsystem | ✅ Post |
| `UQRBiomeProfile` data asset | Palette + density + landscape mat + sky + ambient | ✅ Post |
| `AQRBiomeZone` | Designer-placed biome override zone (priority over the worldgen cell) | ✅ Post |
| `qr_seed_biome_profiles.py` | Creates all 14 canonical biome profiles | ✅ Post |
| `qr_generate_heightmap.py` | Bakes heightmap + per-biome ground weightmaps from the cell grid | ✅ Post |
| `qr_create_proc_world_map.py` | Builds L_ProcTest with one scatter + ScifiJungle PCG manager | ✅ Post |
| ScifiJungle PCG integration | Coexists with scatter; works alongside | ✅ |
| Codex art packs (Art/Forest Shelf01–04, Art/Crash Impact01 / Rib02 / Bore03) | `qr_import_art_packs.run()` imports + re-seeds palettes; `QRCodexArt` (`qr.CodexArt`); harvestable `BodyVariants`; Ring B on MinorCrash_Galley (POI_GALLEY_RIB_03), Bore Eight by the first RazorstoneRidge (POI_ENGINEERING_BORE); First Impact props + creek banks in the clearing | 🟡 2026-12-18, uncompiled |

**Open worldgen gaps:**
- Ground coverage: POIs and fauna need real ground under each cell. Off the
  scripted floor, POIs spawn at Z = 0 and fauna is skipped.
- Rolled seed vs level-baked content: a map saved after `run_full` keeps
  seed-1337 POI actors, and level-placed scatter tiles / a baked heightmap
  keep the level seed's biomes, so they disagree with a rolled New Game
  world. Fix: tag `SpawnAll` actors and clear tagged leftovers at runtime,
  or set `bRollWorldSeedOnNewGame = false` on hand-dressed maps. If a level
  spawner populated first, a resumed save's seed only warns (slice 5 N1-N3).
- Gatherable streaming follow-ups (slice 5 part 2 sign-off, logged):
  mineral `Kind`/`Variant` not replicated and client `BeginPlay` resets
  charges (co-op); resource tiles follow player 0 only (co-op); the ground
  test accepts any `AStaticMeshActor` (nodes can sit on props); the
  dressing filter skips `SM_TRE_`, `SM_PLT_` and mature `SM_FLR_` meshes.
  Check `SM_Jungle_*` and rock look-alikes for gatherable duplicates.
- Codex art (2026-12-18): PIE-check creek-bank wading and wildlife access,
  Ring B nav and frame cost, Bore Eight stairs and nav, and the torpor
  kit's facing.
- Validate the optional QRTerrainEditor importer and automate paint layers
- Landscape layer-blend material consuming the biome weightmaps
- Traversal validation PlayerStart → each depth band
- World-partition streaming + chunk delta saves

---

## M. Things in CODE that aren't yet in any GDD (post-additions)

These were built during implementation but don't yet appear in the
GDDs. Each should either get a GDD entry or be marked as
implementation-only detail:

1. **Programmatic C++ UMG pattern** — every widget is constructed in
   C++ via `WidgetTree` so the project plays without WBP authoring.
   GDD §15 should note the swap-in pattern (designer subclasses to
   replace with polished WBP_).
2. **Editor Python script pipeline** — 9 scripts under
   `Tools/EditorScripts/` automate import / material assignment /
   anim retarget / DataTable seeding / map creation / biome profiles.
   Should be acknowledged in §17 (Implementation Backbone) as the
   canonical asset-pipeline.
3. **Fab pack borrowing** — 40 Fab packs provide stand-in materials,
   sounds, anims, FX. The GDD assumes final art; we have placeholder
   art now. Worth a §17 sub-section "Asset stand-ins (pre-final-art)".
4. **`UQRBiomeProfile` data asset** — concrete vehicle for the
   biome catalog in GDD §4. Replaces / formalizes the rows in the
   biome catalog table.
5. **Footstep surface enum mapped to Project Settings Physical
   Surfaces** — implementation detail of audio §K.
6. **Reload anim notify** + **player AnimInstance C++ class** —
   bridge between Master GDD §17 (Data Asset Plan) and actual
   animation authoring. Worth a "ABP_QRPlayer parent class is
   UQRPlayerAnimInstance" line in §17.
7. **Save/load lifecycle hooks** (EndPlay / Logout / 5min timer) —
   §16 describes save data structure but not when save runs.
   Should add a "save triggers" sub-section.
8. **Manual editor tasks checklist** — `MANUAL_EDITOR_TASKS.md`
   exists as a build doc. Worth pointing at from §17.

---

## N. The biggest open gaps — priority order (reconciled 2026-07-08, updated 2026-12-23)

**Doc state warning:** reconciled twice — 2026-05-24 (survey) and
2026-07-08 (this section had drifted behind CLAUDE.md: the 2026-06-11
sprint closed items 2, 4-9 but only CLAUDE.md said so). CLAUDE.md's
"Active priorities" mirrors this list; both move together.

### Genuinely missing (work to do, in priority order)

1. **AI behavior trees** — 🟡 partial, biggest chunk closed 2026-07-08.
   Wildlife: `AQRWildlifeAIController` code-only FSM (4 Hz think,
   NavMesh `MoveToLocation`, role branching, herd alert, per-species
   sizing/gravity/damage — see 2026-06-05 notes in git history).
   NPC villagers: `UQRNPCBrainComponent` wander/work/sleep/socialize
   FSM + single-node anims (idle/walk/run/sleep/work/talk/death/attack).
   **NEW 2026-07-08:** colonist JOB AI — farmers harvest/replant
   `AQRFarmPlotActor` tiles + deposit to depots + feed husbandry
   animals; guards patrol build-piece waypoint loops; medics triage +
   heal the most-wounded survival component in range. Raiders: the
   brain yields movement to `UQRRaidPartyAI` (lazy re-probe — the FSM
   attaches post-spawn) while painting anims, and flashes the melee
   swing (`FlashAttack`) on each attack tick. Wildlife can now carry
   skinned bodies + single-node anims via `DefaultBodyMesh`/Idle/Walk/
   Run/DeathAnim slots on `AQRWildlifeBase` (first user:
   `AQRWildlife_ColonyDog`, fully skinned German Shepherd).
   2026-12-22: herds stream around every player, predators stalk and
   hunt more at night, the dog follows and warns.
   2026-12-23: elites, herds on routes, hunters drawn to the camp, a dog
   that defends you (report 25); people walk round walls and through doors
   and go under a roof in a storm (report 33).
   **Still missing:** leader-level BTs.
2. **Mission generator + RewardSourceValidation** — ✅ closed 2026-06-11.
   `InstantiateMission` runs the `MissionLocationFallbackRule` cascade;
   `GrantRewards` enforces No-Pocket-OP per `EQRRewardSource`;
   `UQRMissionHUDWidget` surfaces active missions. 2026-12-23: 25 side
   quests, 12 repeatable kinds, 24 contracts of other camps (report 27).
3. **Hauler / depot pull logic** — ✅ v1 closed 2026-06-11
   (`GetCurrentDemandItem` drives demand). v2 open:
   `StorageDeficitMod` weighting across multiple stalled stations.
4. **Long-range optics + sniper (patch v8)** — ✅ closed 2026-06-11.
   `WPN_LONGRANGE_SNIPER` in `ConfigureForWeaponId`;
   `UQRFPViewComponent::ScopeZoomMultiplier` gives 8X/16X tiers.
5. **Cross-contamination crop mutation** — ✅ closed 2026-06-11.
   `AQRFarmPlotActor` runs `UQRMath::CrossContamExposure` per grow
   cycle, branches yield to `MUT_<original>`, propagates SporeLoad.
   2026-07-08: farmer NPCs now actually drive the loop (harvest/replant).
   2026-12-22: the four inputs are real; liming, clean water, burn order;
   the bed shows its crop growing, sick or mutated.
   2026-12-23: eight foods can be sown, unknown ones as a trial bed (report 43).
6. **Mount husbandry loop** — ✅ closed 2026-06-11.
   `UQRMountHusbandryComponent` (BaseTameDays, stress pool, panic);
   Courser + Dray subclassed. 2026-07-08: farmer NPCs FeedOrPet daily.
   2026-12-22: the player can feed, tame and ride one; tame animals are
   saved. The Tetherback follows on a lead and carries 180 kg.
   2026-12-23: gear that shows, pens, breeding, milk, whistle (report 25).
7. **Leader directive chains + Moral Compass** — ✅ closed 2026-12-10
   (slice 4 part 2). `AQRGameState::ColonyLeader` is clocked in game
   hours by the GameMode and fed one blocker (depot food below
   `FoodBlockerDays`); its QuestIssued edge reaches the mission director
   through `BindColonyLeader` and issues a FetchItem directive. Daily
   rations come out of the depots; a shortfall costs colony morale.
   Saved in `LeaderStates` (v6). 110 of the sheet's 124 directives are
   offered (`QRLeaderDirectives.cpp`), saved v16; heads act between them.
8. **Faction raid experience bands** — ✅ closed 2026-06-11.
   `FQRRaidPlan::Experience` via `DetermineRaidTier`; raid AI restamps
   perception/speed/damage/retreat per tier.
9. **Civilian Fight mode** — ✅ closed 2026-12-10 (slice 4 part 2).
   Proximity trigger (live raider within `TriggerRadiusCm`); morale
   decides: ≥65 fight after collecting a kit at an
   `AQRArmoryRackActor`, 35–65 hide, <35 or injured flee. Per-colonist
   morale = registry record + name temperament + guard bonus.
10. **Codex save persistence** — ✅ closed (verified 2026-12-10 audit).
    Research-side codex states persist via `FQRSaveSnapshot` (save v2),
    and the game-module `UQRCodexSubsystem::Entries` map (SeenCount /
    FirstSeen) persists through `ExportEntries` / `ImportEntries` into
    `FQRGameSaveData::CodexEntries`, wired in `AQRGameMode`.
11. **Co-op transaction-ID safety net** — ✅ coded 2026-12-23
    (`QRRequestRules.h`, report 29): every guest request that changes an
    inventory has a number and is done once and in order.
12. **Programmatic Landscape import** — optional preview geometry plugin
    pending editor test. Paint import and partitioned terrain remain open.
13. **World partition streaming + chunk delta saves** — 🟡 the VISUAL
    side is addressed 2026-07-08 by `AQRDressingStreamer` (a moving
    (2R+1)² scatter-tile bubble that follows the player, one tile per
    0.25 s, deterministic per-tile seeds — the whole 64 km map reads
    dressed at ~9k live instances). 2026-12-10: `AQRResourceStreamer`
    streams gatherable plants / ore nodes the same way and saves their
    depletion in `FQRChunkDelta.HarvestNodes`. 2026-12-22: gatherables
    and fauna stream around every player. True World Partition actor
    streaming remains open.
14. **First-person hands** — art, parked 2026-12-22. Held items float.
15. **Story systems** — ✅ coded 2026-12-23: camps that trade, refugees,
    outposts, beacon, escape craft (report 17), Root Cause (28), people who
    break away and the end of a colony (31). All 30 missions playable.
    Camp life, other camps' people, prisoners, supply runs, crops, new
    places, the player's side: reports 39 to 44.
16. **Prologue** — people, stations, lockers (report 45), cradle and fall
    (report 46) coded 2026-12-23. Open: recorded voices, ship models.
17. **Models** — everything in `ART_NEEDED.md`, with its stand-in.
18. **First Unreal build and play test** of everything since `0099a3c3`.

### Build-blockers (urgent — gameplay fails without these)

- **No NavMesh on any test level** — AI components exist but can't
  path. Manual editor task: drop `NavMeshBoundsVolume` on
  `L_DevTest`. Now scriptable via `qr_dev_test_dressup.py`.
- **AnimBP state machine empty** — deferred 2026-06-05 and largely
  moot since 2026-07-02: the game is first-person (own body hidden via
  `OwnerNoSee`) and the third-person body + all NPCs/wildlife now
  animate through single-node `PlayAnimation` (no AnimBP needed).
  Revisit only if co-op testing shows the TP body needs blending.
- ~~Buildable + looted-container save/load glue~~ — ✅ closed
  2026-06-11 (`UQRBuildModeComponent::RestoreFromSave` +
  `LootedContainerIds`).
- **DataTable rows seeded but empty** — `DT_BuildCatalog`,
  `DT_Recipes`, `DT_NPC_Greetings`, `DT_LootTables`. Now bulk-seeded
  by `qr_seed_starter_datatables.py`. **User note 2026-06:** CSVs may
  not be IMPORTED into the editor yet — run `qr_import_datatables.py`
  then reimport in UE.

### Already built (no longer count as gaps — fix the prior priority list)

| Was listed missing | Actually in code |
|---|---|
| Codex aggregator + UI | `UQRCodexSubsystem` + `UQRCodexWidget` (K key) |
| Mission director | `UQRMissionDirector` (template-fed, runtime-active) |
| Remnant wake-state FSM | `AQRRemnantSite` 5-state FSM (Dormant→Warm→Active→Overclock→Dead), a place of 60 m with holders since 2026-12-23 (report 28) |
| Raid sources | `AQRFactionCamp` + `UQRCampSimComponent` (the Concordat garrison is one); `AQRRaidScheduler` was removed 2026-12-10 |
| Faction component + camps | `UQRFactionComponent`, `AQRFactionCamp`, `UQRCampSimComponent` |
| Civilian reaction component | `UQRCivilianReactionComponent` (morale-driven fight / hide / flee; fighters arm at an `AQRArmoryRackActor`) |
| Main story and leader directives | `UQRStoryDirector`, `QRLeaderDirectives.cpp` (2026-12-22) |
| Hauler component | `UQRHaulerComponent` (demand-driven since 2026-06-11; aborts on raids / blocked paths) |

### Doc maintenance rule

**When a big gap closes, update this list in the same PR/commit.**
Stale priority lists are how teams waste time fixing already-done
things. CLAUDE.md mirrors the top of this list; update both.

---

## O. Glossary deltas (legacy → v1.5 canonical)

Some terms changed across GDD revisions. Code currently mixes both.
This list is what to search-and-replace when normalizing:

| Legacy (in code/CSV) | v1.5 canonical |
|---|---|
| Smokebark | Glassbark |
| Phase / VerticalSlice | Tier / Surface,Mid,Deep |
| AlienJungle (placeholder) | BasaltShelf / WindPlains / MeltlineEdges |
| PolarTundra (placeholder) | ColdBasins / IceCaves / HighRims |
| DesertSand (placeholder) | GlassDunes / SulfurRock |
| Ridge Courser Gale (alias) | Ridge Courser Stormline |
| Vaultback Dray Stonevault (alias) | Vaultback Dray Bastion |

---

## P. What I'm about to commit (this pass)

1. This document.
2. Updated `qr_seed_biome_profiles.py` to create the **14 canonical
   biomes** with depth-band metadata, replacing the 3 placeholders.
3. New `EQRDepthBand` enum + `DepthBand` field on `UQRBiomeProfile`
   for the GDD's "trees get progressively different as you go deeper"
   thread.
4. Updated `PROCEDURAL_WORLD_PLAN.md` to reference canonical biomes
   instead of placeholders.

Anything in sections N (biggest missing) is its own follow-up pass —
each is substantial enough to be a dedicated commit.
