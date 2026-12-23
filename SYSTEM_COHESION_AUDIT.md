# Quiet Rift: Enigma — System Cohesion Audit

End-of-session sanity sweep after the strategy / worldgen / UI build-out.
Every system below has its file paths, integration points, and known
gaps. Read this before opening the project to know what should work
and what's deferred.

---

## A. Compile-time integrity

| Check | Result |
|---|---|
| Offline type check of `Source/` + `Plugins/` against UE 5.7 stubs (`Tools/CompileCheck`, 2026-12-22) | ✅ 376 files, 0 errors |
| Python syntax across `Tools/EditorScripts/*.py` | ✅ all parse |
| Rule tests (`Tools/Tests`, engine-free) | ✅ all pass |
| Module dependency list (`QuietRiftEnigma.Build.cs`) | ✅ Niagara + AIModule + NavigationSystem + all QR* modules declared |
| `QRCombatThreat` module has `Niagara` dep | ✅ added earlier |
| No mismatched UFUNCTION signatures vs delegate signatures | ✅ checked by the same tool |

Not proof of an Unreal build: see `Tools/CompileCheck/README.md`.

---

## B. Data-flow integrity (system → system)

### Worldgen → Spawner → Camps → Raids → Civilian Reaction

```
AQRWorldGenSeedActor.Generate()
   ↓ feeds
UQRWorldGenSubsystem (cells + POI placements)
   ↓ read by
AQRWorldGenSpawner.SpawnAll()
   ↓ creates
AQRFactionCamp (one per FactionSatellite POI)
   ↓ ticks
UQRCampSimComponent.AdvanceGameHours()  ← driven by AQRGameMode.Tick
   ↓ decides
OnRaidLaunched(FQRRaidPlan)
   ↓ subscribed by
   ├─ AQRFactionCamp.HandleRaidLaunched → spawns AQRNPCActor +s with UQRRaidPartyAI
   └─ UQRCivilianReactionComponent.HandleRaidLaunched → Fight/Flee/Hide
```

**Verified.** `OnRaidLaunched` has two subscribers. Each raid spawn
re-uses the same plan, and the civilian-side trigger only fires when
distance to TargetLocation is within `TriggerRadiusCm`.

### Player → Codex → Mission director

```
AQRWorldItem.TryPickup() → UQRCodexSubsystem.Record(Item, Sampled)
AQRCharacter field study (hold the study key on an animal) → Codex.Record(Species)
AQRCharacter.ApplyBiomeProfile() → Codex.Record(Biome, Observed)
AQRCharacter.QR_StudyItem(Id) → Codex.Record(Id, Researched)
   ↓ broadcasts
UQRCodexSubsystem.OnEntryUpdated
   ↓ subscribed by
UQRMissionDirector.HandleCodexUpdated → ResearchItem mission progress

UQRInventoryComponent.OnItemAdded
   ↓ subscribed by
UQRMissionDirector.HandleItemAdded → FetchItem mission progress

AQRWildlifeBase death
   ↓ calls static
UQRMissionDirector::ReportSpeciesKilled → KillTarget mission progress
```

**Verified.** Three event surfaces, three director handlers, all
hooked in `UQRMissionDirector::BeginPlay` + the static helper.

### Atmosphere

```
AQRGameMode.BeginPlay() →
  auto-spawns AQRSkyManager (rotates sun based on GetDayProgress)
  auto-spawns AQRWeatherFXManager (subscribes to UQRWeatherComponent
                                   on GameState; spawns Niagara FX per
                                   weather event)
```

Since 2026-12-10 the weather manager ships default bindings (Fab rain /
dust Niagara + rain / wind loops) and toasts each event's start and end
with neutral text. Weather still has no gameplay effect (the weather
component's damage / fouling / temperature getters have no callers).

World generation runs once per session through
`AQRGameMode::EnsureWorldBootstrapped`. A New Game rolls a seed; a resume
passes the saved seed, size and worldgen version (save v7). A world that a
level seed actor already generated with different values is regenerated
while nothing is populated yet; `AQRDressingStreamer` drops and rebuilds
its tiles on `OnWorldGenComplete`.

**Verified.** Both managers fall back to no-ops if their dependencies
aren't present — sky finds no DirectionalLight = idle; weather has no
component = idle.

### Save / load

```
AQRGameMode.BeginPlay() → FQRSessionSave selects fresh world or async LoadGame
  → OnLoadComplete → ApplyLoadedDataToPlayer (restores vitals + inventory
                                              + identity + location)
AQRGameMode.EndPlay  → QuickSave (autosave on quit/level travel/PIE-stop)
AQRGameMode.Logout   → QuickSave (per-PC exit)
AQRGameMode periodic timer → QuickSave every 5 min
Pause menu Save button → QuickSave
Main menu Continue → enabled iff QuickSave slot exists
```

**2026-12-13.** Explicit New Game leaves QuickSave intact through travel and boot. Continue
and direct play with a slot wait for the read and host restore. Failed startup loads create
a temporary world with saving disabled. A failed manual QuickLoad leaves the world in place.
Field Notes restore in dependency order (codex state, research nodes, inventory).
The state transitions have standalone C++ tests. Unreal lifecycle tests remain open.

### Art pipeline: photoreal meshes (2026-12-10)

```
Tools/BlenderScripts/qr_build_photoreal_{guns,melee,ammo_att,items,creatures}.py
  (headless bpy; shared toolkit qr_pbr_pipeline.py)
  → CC0 sources cached in Saved/QRArtCache (Poly Haven scans + ambientCG PBR)
  → model / scan at real metres, bake one atlas: T_<Mesh>_{BC, N(DirectX), ORM}
  → export Content/Meshes/<folder>/SM_<id>.fbx  (SOCKET_Grip at origin,
       SOCKET_Muzzle on guns, UCX_ hull) or wildlife_rigged/SK_<sid>.fbx
       (skeleton + takes A_Idle/A_Walk/A_Run/A_Death)
  → record Content/Meshes/QR_PBR_Manifest.json (folder, bucket, slots,
       size_cm, sockets, kind, skeletal + ue_path)
UE: qr_import_wildlife_rigged.run(fresh=True) → /Game/Meshes/WildlifeRigged/<sid>
      + stamps AQRWildlife_* CDOs (default_body_mesh, idle/walk/run/death_anim)
    qr_apply_pbr_manifest.run() → /Game/Meshes/<Bucket>/SM_* + M_QR_PBR MIs
    qr_seed_items / qr_build_qr_materials skip manifest-owned meshes
Runtime: AQRCharacter::RefreshHeldItemMesh holds Grip-socket meshes at scale 1
      (per-class hand anchor); legacy meshes keep the 60 cm fit.
    AQRWildlifeBase: skinned DefaultBodyMesh, else static
      /Game/Meshes/{wildlife,Wildlife}/SM_{ANM_,ANI_,PRD_}<Species>.
```

Sources and credits: `ART_CREDITS.md`.

---

## C. Per-system reference

| System | File(s) | Lives on | Wired via |
|---|---|---|---|
| Survival vitals | `QRSurvivalComponent` | AQRCharacter | `Survival->OnHealthChanged` → vitals HUD |
| Vitals HUD | `QRVitalsHUDWidget` | Local PC viewport | `AQRCharacter::BeginPlay` |
| Hotbar | `QRHotbarComponent` + `QRHotbarHUDWidget` (+ pure rules `QRHotbarLogic.h`) | AQRCharacter | Input map 1–9 + scroll. Slots hold real `UQRItemInstance`s, one slot per item (bind: inventory grid hover + 1–9 or right-click → Quick slot; `RequestBind`). `SelectSlot` runs the replicated swap: lower 0.45 s → hand changes at `OnSwapMidpoint` → raise 0.55 s (`SwapPhase` / `SwapTargetSlot`; `GetLowerAlpha` drives `AQRCharacter::UpdateHeldPose`). Consumed stacks refill from the same item id; drops don't. Saved by instance GUID (v15, `AQRGameMode::RestoreHotbar`). `AQRCharacter::IsMenuBlockingHotbar` gates input. Draw indicator: `GetSwapProgress` → `UQRHotbarHUDWidget::UpdateDrawIndicator` fills the slot's gold rule |
| VERA assistant (2026-12-18) | `QRVeraSubsystem` (+ pure rules `QRVeraLogic.h`, lines `QRVeraLines.cpp`) | Each ULocalPlayer | Prefs in GameUserSettings.ini `[/Script/QuietRiftEnigma.VeraSettings]` (`Tone.<n>`, `Frequency.<n>`, `Subtitles.<n>`, `AllowFlirtatious.<n>`). Core ticker (0.1 s) polls health → `VERA.HealthCritical` at 20 %, re-arm 35 %. `AQRCharacter::LogFieldStudy` → `NotifyStudyCompleted` (first time Known only). `AQRCharacter::OnCodexPressed` → `NotifyJournalOpened`. One line at a time, urgent cuts lower priorities; `OnLine` / `OnLineEnded` for the UI, HUD toast fallback when unbound. `qr.Vera` console command. No save data. Contract: `Docs/UI/ATLAS/VERA_UI_CONTRACT.md` |
| Tool swing / harvest (2026-12-18) | `QRCharacterTools.cpp` (`TryToolSwing` → `Server_ToolSwing` → `BeginToolSwing` → `ResolveToolSwing` at contact), `QRHarvestRules.h` | AQRCharacter | LMB with a Tool-category item (`WantsToolSwing`). Server sweep on Visibility + interact channel; `AQRHarvestableBase::AddWork` / `Fell` (replicated `Multicast_Topple`) / `Harvest`; wear via `ApplyDurabilityDamage`; `Multicast_ToolSwingImpact` sound, `Client_ToolSwingResult` jolt + HUD line; `SwingSerial` replays the third-person arc. F (`DoInteract`) stays bare hands |
| Locomotion facing + gait (2026-12-18) | `QRLocomotion.h` (pure, `Tools/Tests/locomotion.cpp`), `QRMeshFacing.h/.cpp` | Wildlife, villagers, player TP body | `PickGait` / `ClipRate` (reverse walk when backing up), `QRMeshFacing::Apply` on mesh set, `qr.DebugLocomotion 1` arrows. Wildlife chase stall → `AQRWildlifeAIController::DisengageTarget` (`[QRChase]` log, 25 s unreachable memory) |
| Wreck collision diagnostics (2026-12-18) | `QRCollisionCheck.h/.cpp`, `Tools/EditorScripts/qr_check_art_collision.py` | Clearing + wreck pieces | `GuardPawnCollision` on spawned pieces; console `qr.DiagnoseWrecks [m]`; editor `report()` / `run()` (UCX import, Complex As Simple for walk-in wrecks, slot / checkerboard / UV checks) |
| Inventory grid | `QRInventoryGridWidget` | Local PC | `I` key toggle |
| Codex | `QRCodexSubsystem` + `QRCodexWidget` | UWorld + local PC | `K` key toggle |
| Pause menu | `QRPauseMenuWidget` | Local PC | `Esc` |
| Main menu | `QRMainMenuWidget` + `QRMainMenuGameMode` | `L_MainMenu` | Game default map |
| Settings | `QRSettingsWidget` | Local PC | `QR_OpenSettings` exec from pause/main |
| Creative browser | `QRCreativeBrowserWidget` | Local PC | Tab; refuses unless `AQRGameState::IsCreativeMode` |
| Game mode (survival / creative) | `AQRGameMode::bCreativeMode` → `AQRGameState::bCreativeMode` (replicated) | GameMode + GameState | `?Mode=Survival/Creative` from the main menu's New buttons (`InitGame`); saved in `FQRGameSaveData::bCreativeMode` (v9); no option = creative |
| Ammo + reload | `UQRWeaponComponent` (`AmmoItemId`, `BeginReload` / `CompleteReload`) + `AQRCharacter::ConfigureWeaponForHand` | AQRCharacter | Survival draws AMO_* from the pack; per-gun `UQRItemInstance::LoadedRounds` (v9); creative / no-ammo weapons are free (`bUnlimitedAmmo`) |
| Water + canteen | `AQRWaterSource` (+ `_Brine`), `EQP_CANTEEN` (`UQRItemDefinition::LiquidCapacityML`, instance `LiquidML` / `bLiquidSafe`) | Streamer slots 900 / 1009 / POI clusters | F at a pool: `AQRCharacter::InteractWithWater` (fill / drink, before the harvest branch); use-held `DrinkFromCanteen`; boil at a fire bench (`WantsToBoilAt`, before the menu opens); pellets `UsePurifyPellets`. Survival starter canteen: `AQRGameMode::GrantPendingStarterKit` |
| Death screen | `QRDeathScreenWidget` | Local PC | `AQRGameMode::HandlePlayerDied` |
| Scope overlay | `QRScopeOverlayWidget` | Local PC | Bound to FPView; visible while scope ADS |
| Crafting bench | `AQRCraftingBench` + `QRCraftingWidget` | Level / build piece (13 station ids) | F-interact opens the station's **known** recipes (gate: `RequiredTechNodeId`, else `UQRResearchComponent::FindRecipeNode`); footer lists the next nodes to research; a Research Bench opens `UQRResearchWidget` |
| Hand crafting | `AQRCharacter::HandCrafting` (`UQRCraftingComponent`, `Station.Hand`, pack in + out) + the same widget via `BindComponent` | AQRCharacter | B toggles it. Built-in `RC_HAND_*` recipes (`UQRCraftingComponent::GetBuiltinRecipes`) work before DT_Recipes is reimported; the table wins |
| Field Notes research | `UQRTechNode::RequiredDiscoveries` + `UQRResearchComponent::NotifyItemDiscovered` / `AppendBuiltinPrimitiveNodes` | Research on GameState | Inventory `OnItemAdded` / `OnItemQuantityAdded` → `AQRCharacter::NoteItemDiscovered` → codex Observed → `RefreshNodeStates` auto-unlocks 0-point `TN_PRIM_*` nodes; the unlock toast says "Press B" |
| Item fallbacks | `FQRItemCatalog` (`QRItems`) | `UQRItemDefinition::FindById` | Synthesizes a transient definition for a known id (built-in specs + `DT_Items_Master.csv` + `SM_<Id>` mesh) when no seeded asset exists, so primitive items work before `qr_seed_items` |
| Ground forage | `AQRMineralNode` kinds `Sticks` / `Pebbles` | `AQRResourceStreamer` (14 per tile, forage stream 0xF0A6E5A1, slots 100000+) + 8 starter slots | Bare-hand pick-up: sticks (+fiber), stones (+sparkstone) |
| NPC dialogue | `AQRNPCActor` + `UQRDialogueComponent` + `QRDialogueWidget` | Level + PC | F-interact starts a conversation -- only when the component has a table + start node (most NPCs carry an empty one) |
| Villager talk + recruit | `AQRNPCColonist` (`bRecruited`, `Rapport`, `Need`, `HandleTalk`) + `UQRColonistTalkWidget` + brain orders (`OrderFollow` / `OrderHold` / `ClearOrders`) | AQRCharacter (`RequestColonistTalk` → `Server_ColonistTalk` → `Client_ColonistReply`) | F on a living colonist. The NPC capsule blocks QRInteract (`ECC_GameTraceChannel1`) so the trace can focus it. Unrecruited colonists: no registry record, no job, not fed. Saved v10 |
| NPC appearance (2026-12-18, uncompiled) | `FQRNPCAppearance` + `QRAppearance::DressNPC` (`QRNPCAppearance.h/.cpp`), `AQRNPCActor::Appearance` (replicated, `OnRep_Appearance`) + `RefreshOutfit` / `RefreshUniform`, colonist `MakeDefaultAppearance` / `ComputeUniform` | Every `AQRNPCActor`; raiders via `AQRFactionCamp::HandleRaidArrived` (deferred spawn, Raider uniform); save v14 via `FQRSaveSnapshot::Capture/ApplyAppearance` in the GameMode NPC loop | `MeshComp` keeps the ControlRig mannequin as a hidden animation leader (AlwaysTickPoseAndRefreshBones, forced LOD 0); QuantumCharacter pieces follow it with `SetLeaderPoseComponent`. Uniform follows the job (colonist Tick, `SetRecruited`, NextRole). Authored bodies (Bram, Blueprint meshes) are never dressed. Feminine bodies stay on Quinn until a feminine kit exists. Dye: `MI_QRChar_*` from `qr_setup_characters.py`. `[QRCast]` logs |
| Loading screen + staged world build (2026-12-11, WIP, unreviewed) | `UQRLoadingScreenSubsystem` (GameInstance subsystem, core ticker, async map preload, MoviePlayer screen in standalone only) + `UQRLoadingScreenWidget` (programmatic UMG) + `AQRGameMode` world-build pipeline (`Private/QRGameModeWorldBuild.cpp`) | AQRGameMode, AQRCharacter (`SetHeldForWorldBuild`), worldgen subsystem/spawner/seed actor, resource + dressing streamers, scatter actors, main + pause menus | BeginPlay does cheap setup, then the stages Prepare → WorldGen → Landmarks → Wildlife → Colony → Flora → Paths → Light run `WorldBuildBudgetMs` (10 ms) per frame; players are frozen and undamageable until reveal; `WorldBuildWatchdogSeconds` (240) flushes the rest. Kill switch: untick `bUseWorldBuildPipeline` on the GameMode defaults = old one-shot boot. Design: `LOADING_SCREEN_DESIGN.md` |
| Build piece selector | `QRBuildPieceSelectorWidget` | Local PC | Auto on entering build mode |
| Wildlife actors | `AQRWildlifeBase` + 30 species, `AQRWildlifeAIController` | `AQRFaunaStreamer` (2026-12-22), one ring per player | `qr.FaunaStream 0`, `qr.FaunaStream.Log 1`; kills and territories saved v16 |
| Butchering | `AQRCarcassBody` (≥ 8 kg), `QRButcherRules` | dead animals | One tool stroke, one cut; hides, bone and meat by tool; spoils |
| Crash sites | `AQRCrashSiteActor` (hardcoded loot) | Spawner | `UQRWorldGenSpawner.SpawnPOIs` |
| Codex art (2026-12-18, uncompiled) | `QRCodexArt::Enabled/Mesh/IsCodexAsset` (owns `qr.CodexArt`), `QRWreckAssembly::Build` (Ring B / Bore Eight piece lists, one transform, scale 1) | Clearing, crash sites, minor POIs, harvestables, scatter tiles | Ring B: `AQRCrashSiteActor::SectionKind` 3 (replicated, `OnRep_SectionKind` → `BuildRingB`) on MinorCrash_Galley after a 5×3 flat-pad probe. Bore Eight: `AQRMinorPOIActor::AssemblySet` (replicated) on the first RazorstoneRidge (`IsBoreEightHost`, shared by the spawner and the streamer, which mirrors that ridge's cluster nodes off the bay). Harvestables: `AQRHarvestableBase::BodyVariants` (host picks by 1 m ground cell, replicated `BodyPick` initial-only; `TrunkCollision` capsule when no UCX), mineral pickups via `AQRMineralNode::GetKindBodyVariants`. Clearing: `DressCradle`, `DressCreekBanks` (`QRDressing::CreekBanks`, built on server + clients). Palettes: `qr_seed_biome_profiles.CODEX_ALTERNATES`; scatter skips `SM_QR_*` entries when the cvar is 0 |
| Caves (2026-12-23) | `AQRCave` (`QRCave.cpp`, `QRCaveRoof.cpp`, rules `QRCaveRules.h`), `AQRCaveFrame`, `AQRCaveRubble`; `AQRCaveEntrance` = the old marker, only in worlds before generation 5 | Spawner (`CaveMouthDeepVein` POIs, eight a world) | Ore by `AQRResourceStreamer`; saved in `Caves`; `qr.Cave [n or fall]` (report 35) |
| Carried light (2026-12-23) | `UQRCarriedLightComponent`, `QRCarryLightRules.h` | every player character | Torch in the hand, headlamp in the pack; burn time and charge = item durability; noticed farther in the dark (report 36) |
| Notes to find (2026-12-23) | `UQRPaperDirector`, `AQRPaper`, `QRPaperRules.h` | world subsystem on the host | 32 rows dealt to places by the seed; what was read is a `Notes` entry of the host's codex (saved) and `UQRColonyBoardComponent::Papers` (guests); words come from the table |
| Hit direction (2026-12-23) | `QRHitSide.h`, `AQRHUD::NoteHit` | own HUD | `AQRCharacter::FilterIncomingDamage` → `Client_HitFrom` |
| Remnants | `AQRRemnantSite` (places with spots, heart, wake machine and holders), rules `QRRemnantRules.h`, layout `QRRemnantLayout.h`, holders `QRRemnantHold.cpp`, the trail to the capital `QRObscuraTrail.cpp` | Spawner (deferred spawn: `Kind` + `SiteId` before BeginPlay) | Wakes from players' doings; noise through `AQRRemnantSite::Heard` (called by `ReportDisturbance`); F at a spot = search, feed, study, read, speak, claim, cut out the heart; plants, ore and herds keep out (`Covers`, `HerdsKeepOff`); saved as `FQRRemnantSaveData` |
| Faction camps | `AQRFactionCamp` + `UQRCampSimComponent` | Spawner (FactionSatellite POIs) | `AQRGameMode::Tick` advances sim |
| Raid party | `UQRRaidPartyAI` | Spawned NPCs | Faction camp `OnRaidLaunched` |
| Civilian reaction | `UQRCivilianReactionComponent` | Friendly NPCs | ~1 Hz scan for live raiders within `TriggerRadiusCm`; morale → fight (via `AQRArmoryRackActor` kit) / hide / flee |
| Depots | `AQRDepotActor` (+ `UQRInventoryComponent`) | Level | Hauler queries |
| Haulers | `UQRHaulerComponent` | NPCs | FSM ticks depot→station route |
| Missions | `UQRMissionDirector` | AQRGameMode subobject | Auto-hooks events on BeginPlay |
| Day/night | `AQRSkyManager` | Auto-spawned | Tick reads `GameMode->GetDayProgress` |
| Weather VFX | `AQRWeatherFXManager` | Auto-spawned | Subscribes to `UQRWeatherComponent` on GameState |
| Concordat raids | `AQRFactionCamp` "Camp_Concordat" (garrison) | Worldgen, beside the capital | Its `UQRCampSimComponent` raids the colony like any camp (`AQRRaidScheduler` removed 2026-12-10) |
| Raid march | `UQRCampSimComponent` `MarchingRaids` | Camp sim | `OnRaidLaunched` = HUD warning; `OnRaidArrived` → `AQRFactionCamp` spawns the party ~300 m from `AQRGameMode::GetColonyAnchor` |
| Colony infrastructure | `AQRDepotActor`, `AQRFarmPlotActor`, `AQRArmoryRackActor` as build pieces | `AQRGameMode::SpawnColonyInfrastructure` (fresh boot / pre-v6 load) + Build mode | State (depot contents, crop) saves via `CapturePieceState` (v6) |
| Colony leader + food | `AQRGameState::ColonyLeader` | GameState | GameMode: game-hour clock, food blocker, daily rations; director: `BindColonyLeader` |
| HUD toasts | `AQRHUD::PushNotification` / `DrawHUD` | `AQRGameMode::HUDClass` | Canvas-drawn; `BroadcastColonyAlert`, `AQRCharacter::NotifyHUD` |
| Procedural scatter | `AQRProceduralScatterActor` | Designer-placed | Optional `bUseWorldGenSubsystem` queries cell grid. Skips harvestable species (`SM_TRE_` / `SM_PLT_` meshes, `AQRHarvestableBase` classes) by default |
| Gatherables | `AQRResourceStreamer`, `AQRHarvestableBase` (17 flora), `AQRMineralNode` (13 `EQRNodeKind`s) | Spawned by `AQRGameMode::EnsureWorldBootstrapped` | 250 m tiles around the player, per-biome rosters, starter cluster at `GetStartAnchor()`, minor-POI clusters as extra slots. Stable ids `RN_<x>_<y>_<slot>`; harvest state saves in `FQRChunkDelta.HarvestNodes` (GameMode capture/apply). Regrowth in game hours. F on a node: `QRCharacter::DoInteract` (bare hands only since 2026-12-18); tool yields come from LMB swings (see Tool swing row); focus prompt via `AQRHUD::ShowInteractionPrompt` |
| Minor POIs | `AQRMinorPOIActor` | `AQRWorldGenSpawner` (deferred, archetype stamped) | Landmark mesh + name only |
| Biome system | `UQRBiomeProfile` | Data assets | Scatter actor + AQRBiomeZone + character poll |
| Item numbers (2026-12-22) | `DT_ItemStats.csv` → `FQRItemCatalog` | Startup | Text file, wins over item assets; edit and restart |
| Item descriptions (2026-12-23) | `DT_ItemText.csv` → `FQRItemCatalog` | Startup | Same: text file, wins over item assets. `test_item_stats.py` checks that each item has one |
| Spare magazines (2026-12-23) | `QRMagazineRules.h`, `UQRWeaponComponent` (`QRWeaponMagazines.cpp`), `UQRItemInstance::RoundsInside/SetRounds` | Reload, item menu | Count in `LoadedRounds`, kind in `FittedParts`, as in a gun |
| Fuel (2026-12-22) | `QRFuelRules.h` + `UQRCraftingComponent::FuelSeconds` | Cookfire, kilns, forge | F or the Add fuel button; draws from depots; jobs pause when cold; saved v16 |
| Electric power (2026-12-22) | `AQRPowerPiece`, `QRPowerRules.h` | Build pieces `PL_*` | Pieces link within 12 m (relay 30 m); benches read `PowerState`; F fuels or switches |
| Colony studies (2026-12-22) | `QRMicroResearchRules.h`, `UQRResearchComponent` | Research Bench, Studies tab | `QRMicro::Scale*` at the point of use (harvest, spoil, medicine, guards, benches) |
| Colony board + relay (2026-12-22) | `UQRColonyBoardComponent` (replicated, read), `UQRColonyRelayComponent` (server orders) | GameState / each player pawn | Settlement, depot, missions, recruit and leader panels use the same path for host and guest |
| Colony actor index (2026-12-22) | `UQRColonyActorIndex` | UWorld subsystem | Lists of colonists, depots, benches without walking every actor |
| Leader directives (2026-12-22) | `QRLeaderDirectives.cpp`, `QRDirectiveRules.h` | Mission director | Offered daily by department leaders; saved v16 |
| Main story (2026-12-22) | `UQRStoryDirector`, `QRStoryRules.h`, `QRStoryText.h` | GameMode, 1 Hz | Reads the world into numbers; publishes `FQRStoryBoard`; tracker + journal Story section |
| Mounts (2026-12-22) | `UQRMountHusbandryComponent`, Courser, Dray, Tetherback | Wildlife | Feed, tame, ride with F; the Tetherback is led and loaded instead of ridden; animal and load saved v16 |
| Hauling (2026-12-22) | `AQRDragSled` (travois, drag sled), `QRSledRules.h`, `UQRSledDrops` | A dropped `EQP_TRAVOIS` / `EQP_DRAG_SLED` turns into one | F opens it in the settlement panel, crouch + F takes the rope; pulling slows you and is loud; saved v16 (`Sleds`) |
| Noise (2026-12-22) | `QRNoise`, `QRNoiseRules.h` | HUD bar, animals, raiders | One number for how far somebody is heard: stance, ground, load, weather. `QRNoise::Struck` for a shot or a blow |
| Map (2026-12-22) | `UQRMapDirector`, `UQRMapWidget`, `AQRCartographyBoard`, `QRMapRules.h` | GameMode / GameState / build piece | M opens your own sheet; the board pools everybody's; scouts walk trips and bring report cards; saved v16 |
| The pod, MQ_000 (2026-12-23) | `AQRSurfaceWake`, `QRSurfaceWakeRules.h`, `AQRWakeKitBag`, `AQRSignalFlare` | New survival world, host; a resumed one while MQ_000 is open | Wake inside cradle 614, pull the lid, climb out, kit, wound, daylight, title, three flares; `F_OnSurface` of the story waits for it; without the art packs the normal start (report 34) |
| Camps that talk (2026-12-22) | `UQRNeighbourDirector`, `UQRParleyWidget`, `AQRCapitalOutpost` | GameMode; an envoy stands at each camp's gate | F on the envoy: barter by value, trust in words; refugees and visitors come by themselves (report 17) |
| Escape craft, beacon (2026-12-22) | `AQREscapeCraft`, `QREscapeRules.h`, `AQRPowerPiece` (beacon) | Build pieces | Ship parts and the beacon draw raids (`DrawsRaids`, `BeaconOnAir`) |
| Side quests, contracts (2026-12-23) | `UQRMissionQuests`, `QRMissionQuestRules.h`, `QRContractRules.h`, `UQRMissionSheetWidget` | Mission director | 25 quests, 12 repeatable kinds, 24 contracts of other camps (report 27) |
| Defence (2026-12-22) | `UQRDefenceDirector`, `AQRDefencePiece`, `QRDefenceRules.h`, `QRRaidRules.h` | GameMode / build pieces | Posts, safe rooms, rally points, gates; what raiders come for and carry off; a report per raid (report 23) |
| Working day (2026-12-22) | `QRWorkRules.h`, `QRWorkdayRules.h`, `QRMoraleRules.h`, `QRHeadRules.h` | Colonist brain, heads | Tiredness, slips, refusals, leaving; heads move idle hands (report 21) |
| Food safety (2026-12-22) | `QRFoodLore.h`, `UQRExposureComponent`, `QRFoodStore.h` | Player, depots | Poison differs per world; doses, sicknesses, cures; stores that keep food (report 20) |
| Locked rooms (2026-12-22) | `QRWreckRooms.h`, `AQRWreckHatch`, `QRHazardRules.h` | Crash sites | Pry, cut, power or climb; bad air, contamination, cold, radiation (report 22) |
| Weather that matters (2026-12-22) | `UQRWeatherComponent`, `QRWeatherRules.h`, `QRSky`, `QRStormShelter` | GameState; `QRSky` is what everybody asks | Harm in the open, sight, guns, beds, grid; people go under a roof (reports 24, 33) |
| Finding the way (2026-12-23) | `QRWayfinder`, `QRDetourRules.h`, `FQRNPCMovement` | Every colonist and raider step | Local search round walls and rocks, through doors and gates; needs no NavMesh (report 33) |
| Hunters, elites, herds (2026-12-22) | `UQRPredatorDirector`, `QRPressureRules.h`, `QREliteRules.h`, `QRHerdRules.h` | GameMode | Noise, light and carcasses draw hunters; herds walk a round (report 25) |
| Pens and livestock (2026-12-23) | `UQRPenDirector`, `AQRPenPiece`, `QRPenRules.h` | GameMode / build pieces | Catch, tame, breed, milk; H whistles (report 25) |
| Dog that defends (2026-12-23) | `AQRWildlife_ColonyDog`, `QRDogFollow.h` | Camp | Guards a person or a spot, is knocked down instead of killed |
| World's edge (2026-12-23) | `QRWorldEdge`, `QREdgeRules.h` | `AQRCharacter::TickEdge`, every machine | Dust, wind, thin air, a wall; the map loses you in it; nobody falls out of the world (report 32) |
| Sleeping together (2026-12-23) | `UQRNightDirector`, `QRNightRules.h` | GameMode | Hours pass when everybody lies down or agrees (report 29) |
| The last night (2026-12-23) | `QRLastNight.cpp`, `QRLastNightRules.h` | `UQRStoryDirector` | Storm and raid on the night after the council's choice; nobody sleeps through it (report 12) |
| Guests' orders (2026-12-23) | `QRRequestRules.h`: `UQRInventoryComponent::Ask` / `Accept` | Every Server RPC that moves items | A number per request, done once (report 29) |
| Endings that end it (2026-12-23) | `UQRLegacyDirector`, `QRRootCause.cpp`, `QRRootCauseRules.h` | GameMode / story | Groups that leave, a colony nobody lives in, Root Cause (reports 28, 31) |
| Your own looks (2026-12-23) | `UQRCreatorWidget`, `FQRPlayerIdentity`, `QRLookRules.h`, `AQRWashStand` | Main menu, each guest, build piece | Creator before a new game; saved per player (report 30) |
| Map Eyepiece (2026-12-23) | `UQREyepieceComponent`, `UQRMapCornerWidget`, `QREyepieceRules.h` | Worn item | A small map in the corner that needs a charge (report 30) |
| Camp life (2026-12-23) | `UQRCampLife` (`QRCampLife.cpp`, `QRCampWater.cpp`, `QRCampHomes.cpp`, `QRCampHeads.cpp`, `QRCampFinds.cpp`), `AQRCampPiece`, `QRWellRules.h`, `QRHomeRules.h`, `QRFeverRules.h` | World subsystem, host | Water a day, four grades of a home, camp fever, sickbed, latrine, memorial. Saved as `CampLife` (reports 39, 40) |
| What people are and think (2026-12-23) | `QRTraitRules.h`, `QRStrainRules.h`, `QRCreedRules.h`, `QRCampCreed.cpp` | Colonists, heads | 25 traits, former trades, nine bad states of the heads, eight axes the camp is known for; who comes, who leaves and why (report 40) |
| Other camps' people (2026-12-23) | `UQRCampPeople`, `AQRCampPerson`, `QRCampHomeRules.h` | Each camp; people exist while a player is near | Guards, walkers, a leader, alarm, reserves, a camp driven out; Director Imrie at the garrison (report 41) |
| Prisoners (2026-12-23) | `UQRCaptiveDirector`, `QRCaptiveRules.h` | GameMode | Giving up, holding, asking, winning over, Imrie's terms. Saved as `Captives` (report 41) |
| Posts and camps that move (2026-12-23) | `UQRCampMoves`, `QRCampMoveRules.h`, `QROutpostRules.h`, `AQRCapitalOutpost::Man` | GameMode, every six game hours | Empty posts are manned, lost ones come back unless burned out; camps join, flee, split. Saved as `CampMoves` (report 41) |
| The Director's guard (2026-12-23) | `QRImrieRules.h`, `UQRNeighbourDirector` | GameMode | Anger from posts, sites and studies; two warnings, then a guard that doesn't turn back (report 44) |
| Up, down, better walls (2026-12-23) | `QRFramePiece.cpp`, `QRStairs`, `QRBuildModeComponent` | Build pieces | Stairs for everybody, a ladder for players; a better wall in place of the old one (report 42) |
| Wear of machines (2026-12-23) | `QRUpkeepRules.h`, `UQRMissionDirector` beat, engineers | Benches, power pieces, turrets | Each machine wears by itself, slows, stops; Fastener Sets and Fuse Link Packs repair it (report 42) |
| Supply runs (2026-12-23) | `UQRRouteDirector`, `QRRouteRules.h`, orders 33 to 35 of `QRSettlement` | GameMode, depot panel | A porter between two depots with sled, animal or cart; robbers. Saved as `Routes` (report 43) |
| Crops, trial beds (2026-12-23) | `AQRFarmPlotActor`, `QRCropRules.h`, `UQRFoodLore::Prove` | Beds, depot panel | Eight foods grow; an unknown one is a trial that tells what it does to people (report 43) |
| Plants that hurt (2026-12-23) | `QRPlantTouch`, `QRPlantRules.h`, `Flora/QRFlora_FarPlants` | Harvestables, `AQRCharacter` | Thorns, blades, spores, timed pods; Work Gloves in the pack (report 43) |
| New places (2026-12-23) | `UQRWorldGenSubsystem::PlacePOIs` part 7, `UQRMapDirector::Survey`, `AQRMinorPOIActor::BuildOldCamp` | World generator version 6 | Rover Bay, Fallen Comms Relay, Pod Bank, Abandoned Camps; the relay opens 2 km of map (report 43) |
| Difficulty (2026-12-23) | `QRDifficultyRules.h`, `AQRGameState::DifficultyOf` | GameState, saved | Blows, raids, hunters, loot (report 44) |
| Down and out (2026-12-23) | `QRFallenMark`, `QRDownedRules.h`, `QRDaysPass` | GameMode, one mark per fallen player | Getting a friend up; days that pass when nobody is left standing (report 44) |
| Keys and controller (2026-12-23) | `QRKeyRules.h`, `QRKeys`, `UQRPadSubsystem`, `QRPadInput.cpp` | QRUI, local player | Every key can be changed; `QRKeys::Say` puts the player's key into every sentence (report 44) |
| Dangerous country (2026-12-23) | `UQRLandDangers`, `QRLandRules.h` | World subsystem | Steam, cold, bad air, iron ground (report 44) |
| Wrecks picked clean (2026-12-23) | `QRScavengedRules.h`, `UQRLootedRegistry` | Crash sites | What lies open goes with the days; locked rooms and story parts stay (report 44) |
| Spare magazines (2026-12-23) | `QRMagazineRules.h`, `QRWeaponMagazines.cpp` | Weapon component, item menu | Fill, swap, keep the rounds (report 44) |
| The ship's people and stations (2026-12-23) | `AQRPrologueNPC`, `AQRAssessmentStation`, `AQRAssessmentTarget`, `AQRStrikePad`, `AQRIssueLocker`, `QRAssessmentRules.h` | `L_Prologue_Ship`, built by script | Beats `PRO_Say_<Node>`, `ReportStation`; prompts from `DT_PrologueAssessment` (report 45) |
| The cradle and the fall (2026-12-23) | `AQRCryoPodActor`, `AQRPrologueCinematic`, `AQRSpaceBackdrop`, `AQRScreenFX`, `QRPrologueSceneRules.h`, shapes in `QRSceneShapes` / `QRShipShapes`, `FQRWreckage` | `L_Prologue_Ship`; the director spawns what the map lacks | `AQRPrologueDirector` keeps the clock and passes each row of `DT_PrologueBeats` on; shots, keys and debris from their tables; view, body and HUD go back in `Release` (report 46) |
| Seed Vault (2026-12-23) | `AQRFoodStore` (`EKind::Vault`, `PL_SEED_VAULT_T1`), `QRFoodStoreRules.h` | Out of `UQRColonyActorIndex`, so no crew, cook, raider or animal finds it; read by `Crops:Vaulted` | [47](Audits/2026-12-22/47_requests_and_review_fixes.md) |
| Dropped items (2026-12-22) | `AQRWorldItem` | World | Lies on the ground, keeps instance state (wear, water, parts), refusal text on F |

---

## D. Input map (final)

| Key | Action | Handler |
|---|---|---|
| WASD | Move | `AQRCharacter::Move` |
| Mouse | Look | `AQRCharacter::Look` |
| Space | Jump / Vault | `AQRCharacter::HandleJumpPressed` |
| Shift | Sprint | `AQRCharacter::StartSprint` |
| Ctrl / C | Crouch | engine `ToggleCrouch` |
| Q / E | Lean L/R | `AQRCharacter::LeanLeftPressed` etc |
| F | Interact | `AQRCharacter::TryInteract` |
| B | Craft by hand | `AQRCharacter::OnCraftPressed` |
| G | Drop / build / wildlife place | `AQRCharacter::TryDropHeld` (category dispatch) |
| LMB | Fire weapon | `UQRWeaponComponent::TryFireFromTrace` |
| RMB | Use held / ADS | `QRCharacterUse.cpp` |
| 1–9 | Hotbar (animated swap; in the inventory grid: bind the hovered item) | `AQRCharacter::OnHotbarSlotInput`, `UQRInventoryGridWidget::NativeOnKeyDown` |
| Scroll | Hotbar prev/next, skipping empty slots; ignored while any menu is open | `OnHotbarPrev` / `OnHotbarNext` |
| LMB with a tool | Swing (hold to repeat) | `AQRCharacter::OnFirePressed` → `TryToolSwing` |
| I | Inventory grid | `OnInventoryPressed` |
| K | Codex | `OnCodexPressed` |
| Esc | Pause menu | `OnPausePressed` |
| Tab | Creative browser | `OnCreativeBrowserPressed` |
| R | Reload / clear a jam | `UQRWeaponComponent` |
| T | Next arrow type | `AmmoTypeAction` |
| V | Study what you aim at (hold) | `FieldStudyAction` |
| M | Your map | `OnMapPressed` |
| L | Torch in the hand out / lit, else the headlamp on / off | `AQRCharacter::OnLightPressed` |
| H | Whistle for your mount; on a tame animal: name it | `AQRCharacter::OnWhistlePressed` |
| Z | Lie down / get up | `QRCharacterMotion.cpp` |

These are the default keys. Each can be changed in the settings; the list is `QRKeyRules.h`, with the
controller's buttons beside it.

---

## E. Known gaps (deferred, not bugs)

| Gap | Impact | Path to fix |
|---|---|---|
| NavMesh | Dynamic nav around players and working villagers; needs a check in play at herd scale | PIE |
| Behavior trees | Combat/idle behaviors are tick-based FSMs, not true BTs | Substantial — author BT assets per AI archetype |
| Bench deliveries | QRHaulerComponent rechecks GetCurrentDemandItem before unloading | Test changed queues and full storage during a trip |
| Faction-faction alliances | Multi-camp coordination (gang up / split targets) | Camp sim already considers other camps as targets; alliance + shared planning is the next layer |
| Camps without a leader | Killing one lasts, as a reward; only raiders who move away find a new leader (report 41) | Promote somebody after some weeks, if wanted |
| Master material authoring | All meshes use Fab MIs assigned by Python script | Designer authors project-specific master mats later |
| AnimBP state machines | `ABP_QRPlayer` clean shell (ControlRig skeleton); NOT used by BP_QRCharacter — the third-person body runs C++ single-node idle/walk/run (`qr_repair_player_anims.py`, 2026-12-10) | Designer builds a state machine reading `UQRPlayerAnimInstance` publics, then `qr_create_player_blueprint.run(with_anim_bp=True)` |
| DataTable row content | Python seeded 4 DataTables with row keys; field contents need designer fill | UE5.7 Python limit — designer edits in table editor |
| L_MainMenu visuals | Map functional; backdrop / skybox / mood lighting plain | Editor decoration pass |
| First-person arms | Held items float in the air | Art, after the code (`wip_fp_hands`) |
| Models | Seven power pieces and crops use stand-ins or nothing | Blender pass |
| Co-op | Never tested with two machines; no online sessions | PIE with two players |

---

## F. Manual editor steps (in order)

1. **Compile C++** — `Ctrl+B` in IDE. If errors, paste them to me.
2. **Enable plugins** — Python Editor Script + Editor Scripting Utilities + Niagara. Restart editor.
3. **Run the Python scripts** in this order (`Tools/EditorScripts/`):

```python
exec(open(r'<P>/Tools/EditorScripts/qr_seed_items.py').read())
exec(open(r'<P>/Tools/EditorScripts/qr_assign_fab_materials.py').read())
exec(open(r'<P>/Tools/EditorScripts/qr_seed_data_tables.py').read())
exec(open(r'<P>/Tools/EditorScripts/qr_seed_biome_profiles.py').read())
exec(open(r'<P>/Tools/EditorScripts/qr_create_test_maps.py').read())
exec(open(r'<P>/Tools/EditorScripts/qr_create_anim_blueprint.py').read())
exec(open(r'<P>/Tools/EditorScripts/qr_create_proc_world_map.py').read())   # optional
exec(open(r'<P>/Tools/EditorScripts/qr_generate_heightmap.py').read())      # optional
exec(open(r'<P>/Tools/EditorScripts/qr_retarget_anims_to_mannequin.py').read()) # optional
exec(open(r'<P>/Tools/EditorScripts/qr_catalog_fab_levels.py').read())      # optional
exec(open(r'<P>/Tools/EditorScripts/qr_catalog_mannequin_anims.py').read()) # optional
```

4. **In `L_DevTest`** — drop one `AQRWorldGenSeedActor` → Generate. Drop one `AQRWorldGenSpawner` → SpawnAll. Drop one `AQRProceduralScatterActor` with `bUseWorldGenSubsystem` checked + `BiomeProfileMap` populated.
5. **Press Play.**

---

## G. Smoke-test punch list

After loading L_DevTest:

- [ ] Hotbar visible bottom-center.
- [ ] Vitals (HP/STA/FOOD/H2O/OX) bottom-left.
- [ ] WASD moves, footsteps audible (per-surface if `PhysicalSurface` set).
- [ ] Shift sprints — FOV widens.
- [ ] RMB on a weapon → ADS, FOV crunches; sniper/DMR → scope overlay appears + 20° FOV.
- [ ] LMB fires — muzzle flash + tracer + impact FX + gunshot sound (Free_Sounds_Pack).
- [ ] G drops the held item / building piece enters build mode / wildlife spawns live actor.
- [ ] F interacts — bench opens crafting widget, NPC opens dialogue widget.
- [ ] I toggles inventory grid; click-pickup, R-rotate, click-place.
- [ ] K toggles Codex; pick up an item → entry appears as `Item / SAMPLED`.
- [ ] Esc pauses; menu Save persists; Continue from menu reloads.
- [ ] Take damage (`QRDamage 50` console) — hit sound, HP drops; full damage → death screen + 3.5s respawn.
- [ ] Wait ~1 game-day in editor — sun rotates, biome ambient swaps if walking across biome boundaries.
- [ ] Approach a faction camp — its sim ticks population/military. Wait for raid (faster with `QRAdvanceTime 12` cheat — skips 12 game hours).
- [ ] Kill a wildlife actor — meat + hide drop on ground.

---

## H. Module health

```
QRCore         (types, math, gameplay tags)
QRItems        (UQRItemDefinition, UQRItemInstance, UQRInventoryComponent, AQRWorldItem)
QRSurvival     (UQRSurvivalComponent, UQRWeatherComponent)
QRLogistics    (route + station scaffolding)
QRCraftingResearch (UQRCraftingComponent, UQRResearchComponent, UQRMicroResearch)
QRColonyAI     (UQRNPCRoleComponent, UQRLeaderComponent, AQRVanguardColony)
QRCombatThreat (UQRWeaponComponent + Niagara FX + UQRReloadFinishNotify)
QRSaveNet      (UQRSaveGameSystem + FQRGameSaveData)
QRUI           (placeholder — actual widgets live in main module)
QuietRiftEnigma (the everything-else module)
```

**Cross-module dependencies are clean.** Game module pulls from all
others; others don't depend on the game module (good — keeps
recompile times reasonable).

---

## I. What I genuinely can't compile-check

I write code statically without compiling. The above brace + Python
checks catch syntax errors, but I can't verify:
- UFUNCTION reflection signatures match delegate types at link time
- `LoadObject<T>` paths actually resolve at runtime
- `FindFProperty` reflective lookups find their target property
- Niagara user-parameter names exist in the actual systems

If you hit a build error on `Ctrl+B`, paste it — almost all of them
will be missing-include / signature mismatch issues I can fix in one
edit each.
