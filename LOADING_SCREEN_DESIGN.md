# Loading screen + staged world build — design (2026-12-11)

User ask: "Like a real video game ... a loading screen and procedurally generate a world rather than
dumping it all? with a bar and everything?" Builds on e0866a80 (time-sliced fauna, sleeping nav
invokers, long map paths, `[QRBoot]` logs, `PawnClientRestart` input reset). Nothing there is undone.

## 1. Shape

```
 UQRLoadingScreenSubsystem (UGameInstanceSubsystem, T1)   survives map travel
   - owns UQRLoadingScreenWidget (programmatic UMG, T1), on the GAME VIEWPORT via
     GameViewportClient->AddViewportWidgetContent(Widget->TakeWidget(), 10000); removed explicitly
   - TravelToMap(): async package preload -> OpenLevel (+ MoviePlayer screen in standalone only)
   - weighted, forward-only progress; stage line; percent; rotating tips; fade-out reveal
   - ticks on FTSTicker (core ticker): works while the world is paused and across travel
 AQRGameMode world-build pipeline (T2)                    server / standalone only
   - BeginPlay does only cheap setup, then BeginLoading() + a staged pipeline that runs
     WorldBuildBudgetMs (default 10 ms) of work per frame on a re-armed next-tick timer
   - holds every AQRCharacter until reveal, then releases it and calls RequestReveal()
```
Contract (frozen, §6): `Public/QRLoadingScreenSubsystem.h` (public section) + `Public/QRLoadingScreenTypes.h`.
T2 only ever talks to the subsystem; T1 never includes game-mode / world-build headers.

## 2. Entry paths

```
NEW SURVIVAL / NEW CREATIVE (menu)
 confirm overwrite -> Sub->TravelToMap(L_DevTest, "Mode=Survival|Creative?QRStart=New", NewX)
   leave QuickSave intact during travel and world build. The first save replaces the old slot.
   screen up, stage "Travel" "Charting the moon...", bar 0..15% from GetAsyncLoadPercentage
   LoadPackageAsync done (or 60 s timeout) -> MoviePlayer setup (standalone only) -> OpenLevel
   [synchronous LoadMap: PIE shows the frozen last frame; standalone shows the MoviePlayer screen]
   PostLoadMapWithWorld -> drop the preloaded UPackage ref, re-assert the viewport widget
   AQRGameMode::BeginPlay -> BeginLoading (claim, keeps reason) -> SetStagePlan (maps into 15..100%)
   pipeline stages (§3) -> release hold -> RequestReveal -> 100%, fade 0.75 s -> OnRevealed
CONTINUE (menu): travel with QRStart=Continue, no Mode option. GameMode starts
   the async LoadGame in BeginPlay; stage Prepare waits for it (§4), then builds the SAVED world.
QUIT TO MENU (pause): QuickSaveBlocking() (unchanged) -> TravelToMap(L_MainMenu, "", ReturnToMenu)
   world stays paused during the preload (ticker-driven travel needs no world timers)
   AQRMainMenuGameMode::BeginPlay builds the menu, then Sub->RequestReveal().
DIRECT PLAY (PIE / standalone straight into L_DevTest): no travel; GameMode BeginPlay calls
   BeginLoading(DirectPlay) -> screen on the first rendered frame -> same pipeline, bar 0..100%.
PIE ON L_MainMenu: menu BeginPlay calls RequestReveal() -> no-op when nothing is loading.
RESPAWN: HandlePlayerDied -> Revive in place. The pipeline runs once per GameMode BeginPlay
   (bWorldBuildStarted guard); death/respawn/QR_Load never start it.
QUIT TO DESKTOP: unchanged, no screen.
```

## 3. Stages (one plan for fresh AND resume; weights sum 100)

Each stage logs `QRBoot::Mark("stage <Id> begin")` and `"stage <Id> done: N ms over F frames"`;
single-shot heavy calls inside keep their `FQRBootScope` (every e0866a80 scope moves into a stage).
"Budget" = loop work units until `FPlatformTime::Seconds() >= Deadline`, at least one unit per frame.

| # | Id | Label | W | Work (fresh / resume) | Slicing | Stage timeout policy |
|---|----|-------|---|------------------------|---------|----------------------|
| 0 | Travel (T1) | Charting the moon... | band | async map preload | async | 60 s -> OpenLevel anyway |
| 1 | Prepare | Charting the moon... | 4 | fresh: RollNewGameSeed. resume: wait async save load (§4), then SetCreativeMode + looted-registry import (when bWorldItemsCaptured) exactly as HandleLoadComplete does. Kick an async preload of every fauna species class (FR_<Biome> rules) | wait | 60 s, see §7 |
| 2 | WorldGen | Seeding biomes... | 14 | `UQRWorldGenSubsystem::BeginGenerate` -> `StepGenerate` rows -> `FinishGenerate` (PlacePOIs, bGenerated, OnWorldGenComplete). Seed actor find/spawn + size/seed stamping as EnsureWorldBootstrapped. bAutoBootstrapWorld=false: run a level seed actor's own auto-generate here instead (or skip) | rows / budget | 90 s -> finish synchronously (everything depends on it) |
| 3 | Landmarks | Placing landmarks... | 10 | spawner staged: POIs (one placement per unit, same order -> same Camp_NNN ids) + Concordat garrison -> fauna PLAN -> caves (cell cursor) -> RefreshRemnantWake; spawn AQRResourceStreamer (paused); RefreshConcordat; ComputeSurfaceStart; move held pawn(s) to the play spot (fresh: surface start; resume: saved WorldLocation, else start). Resume tail: RestoreWorldState (remnant cooldowns, legacy looted import, world items, camps, clock/day/missions/morale/leader, chunk deltas) in HandleLoadComplete's order | budget | 90 s -> finish POIs synchronously; caves remaining skipped (Warning) |
| 4 | Wildlife | Waking the wildlife... | 22 | wait fauna class preload (20 s cap), drain the planned fauna queue under budget (pipeline-driven, not the 24/frame timer); fresh only: SpawnStarterFaunaBurst | budget | 90 s -> hand the rest to the spawner's own next-tick timer (still incremental), Warning |
| 5 | Colony | Raising the colony... | 10 | fresh: SpawnColonyInfrastructure, 8 colonists (1 per unit), EnsureColonyDog, starter kit for every authority pawn. resume: ApplyLoadedDataToPlayer for the host pawn (build pieces, NPCs, dog, hotbar, location) | 1 unit / frame | 30 s -> finish synchronously |
| 6 | Flora | Growing flora and ore... | 18 | ResourceStreamer: PrimeAround(play spot) then GenerateNextPendingTile under budget until the full ring is live. DressingStreamer (if in level): PrimeAround, drain only the inner 3x3 (rest streams after reveal). Deferred level scatter actors: Generate one per frame | budget (dressing: 1 tile/frame) | 60 s -> leave pending tiles to the runtime streamers, Warning |
| 7 | Paths | Building paths... | 10 | nav tiles around the held player (§4) | wait | 20 s |
| 8 | Light | Settling the light... | 12 | SetWorldRenderingSuppressed(false); asset compile idle (editor); texture streaming; >= 1.0 s so bounded auto-exposure adapts behind the screen | wait | 45 s / 8 s (§4) |

Then: release holds (§5), start the autosave + mission-roll timers (moved from BeginPlay), arm
CheckFirstPlayableFrame (its `[QRBoot] first playable frame` line now means "revealed"), RequestReveal.
`[QRBoot] world build total: N ms, F frames` before reveal. The old one-shot functions
(EnsureWorldBootstrapped, BeginFreshWorld, synchronous HandleLoadComplete) stay for mid-session
QR_Load / QuickLoad and for `bUseWorldBuildPipeline = false` (emergency fallback, default true).

**Identical results.** `Generate()` = `BeginGenerate + StepGenerate(no deadline) + FinishGenerate`.
Rows are independent (noise offsets drawn in BeginGenerate; POIRng only used in FinishGenerate), so
any row split gives the same cells. Spawner order (POIs -> fauna plan -> caves) and every RNG stream
are unchanged; `SpawnAll()` = the staged steps run back to back. Saves stay v9, no migration.

## 4. Wait conditions (all: Warning + `[QRBoot]` line on timeout, then move on)

| Wait | Done when | Progress | Timeout |
|------|-----------|----------|---------|
| Save load (Continue) | HandleLoadComplete fired (pipeline mode stashes bSuccess + Data, applies nothing) | elapsed/timeout | 60 s |
| Fauna class preload | FStreamableHandle complete | handle progress | 20 s |
| Nav | >= 0.5 s since the pawn was placed AND `FNavigationSystem::GetCurrent<UNavigationSystemV1>(W)` is null OR (`GetNumRemainingBuildTasks() == 0` && `!IsNavigationBuildInProgress()`) | 1 - remaining/peak | 20 s |
| Asset compile (`#if WITH_EDITOR`) | `FAssetCompilingManager::Get().GetNumRemainingAssets() == 0` and, if `GShaderCompilingManager`, `GetNumRemainingJobs() == 0` | 1 - remaining/peak | 45 s |
| Texture streaming | `IStreamingManager::Get().GetNumWantingResources() == 0` (ContentStreaming.h) | 1 - wanting/peak | 8 s |
| Exposure settle | >= 1.0 s of world rendering in stage Light | time | - |

Wait progress = max(work fraction, 0.5 x elapsed/timeout) so the bar never looks stuck.
Pipeline watchdog (GameMode): 240 s total -> finish WorldGen synchronously if needed, skip to reveal.

## 5. Holding the player (T2, QRCharacter + GameMode)

`AQRCharacter::SetHeldForWorldBuild(bool)` (authority): held = `CharacterMovement->DisableMovement()`
(MOVE_None: no gravity, no falling into an unbuilt world), `Survival->SetComponentTickEnabled(false)`
(no vitals drain), `SetCanBeDamaged(false)`; on the local controller `SetIgnoreMoveInput(true)`,
`SetIgnoreLookInput(true)`, `DisableInput(PC)` (pause/inventory/fire keys are pawn bindings).
Release = `SetMovementMode(MOVE_Falling)` (lands from +150 cm), survival tick on, damage on,
`PC->ResetIgnoreInputFlags()`, `EnableInput(PC)`, `QRUIInput::ReturnToGame(PC)` (the e0866a80 reset).
- Component tick re-enables at BeginPlay (bStartWithTickEnabled), so AQRCharacter::BeginPlay re-applies
  the hold when `GM->IsWorldBuildActive()` (true from GameMode construction-time config until reveal;
  covers pawns that BeginPlay before or after the GameMode, and co-op joiners mid-build).
- `PawnClientRestart` keeps the ignore flags while the local pawn is held.
- GameMode BeginPlay holds pawns already spawned at PostLogin; reveal releases every AQRCharacter.
- `ApplyLoadedDataToPlayer` / `GrantPendingStarterKit` no-op from AQRCharacter::BeginPlay while the
  build is active; the Colony stage calls them itself (internal variants).
- Camera: world rendering is suppressed (§6) until stage Light; the pawn already sits at the play spot.

## 6. Contract (FROZEN; T1 implements, T2 calls)

`QRLoadingScreenTypes.h`: `EQRLoadReason {None, NewSurvival, NewCreative, Continue, ReturnToMenu,
DirectPlay, Other}`, `FQRLoadStageDesc {FName Id; FText Label; float Weight}`, `QRLoadStage::` id
constants (Travel, Prepare, WorldGen, Landmarks, Wildlife, Colony, Flora, Paths, Light).

`UQRLoadingScreenSubsystem` public API (semantics are part of the contract):
- `static Get(WorldContextObject)` -> world -> game instance -> subsystem (null-safe).
- `TravelToMap(LongPackageName, Options, Reason, OnFailure = {})` (2026-12-13). A single
  weak callback restores the originating menu if travel fails or is cancelled. Clear it on
  successful arrival and shutdown. BeginLoading(Reason), stage Travel, async preload,
  then OpenLevel via the game instance's world (absolute travel). Re-entrant calls are ignored.
- `BeginLoading(Reason)`: shows the screen (adds to viewport now, or on the next tick if no viewport yet),
  suppresses world rendering, marks the screen CLAIMED. Already loading: only claims; reason kept.
- `SetStagePlan(Stages)`: starts a new phase that maps the weighted stages into [end of the previous
  phase (0 if none; a finished travel ends at TravelProgressShare), 100%]. Travel's phase is
  [0, TravelProgressShare]. First stage becomes current.
- `SetStage(Id, Label = empty, Weight = -1)`: Id in plan -> current (earlier stages count done; going
  backwards ignored + logged). Unknown Id -> appended with Weight (>= 0, default 1) and made current.
  Non-empty Label overrides the stage line.
- `SetStageProgress(0..1)` (clamped, forward-only), `SetStageDetail(Text)` (small sub-line, may be
  empty), `AdvanceStage()` (current -> done, next planned stage current).
- `SetWorldRenderingSuppressed(bool)`: GameViewportClient->bDisableWorldRendering. Restored to false
  at reveal START, CancelLoading, Deinitialize and the watchdog. Never leaves the world black.
- `RequestReveal()`: target 100%, world rendering on, OnRevealStarted, hold RevealHoldSeconds, fade
  FadeOutSeconds (widget HitTestInvisible while fading), remove from viewport, OnRevealed.
  No-op when not loading.
- `CancelLoading()`: immediate removal, no fade, no OnRevealed (travel failure, teardown).
- `IsLoading()` (BeginLoading .. widget removed), `IsRevealing()`, `IsTravelInProgress()`,
  `GetLoadReason()`, `GetDisplayedProgress()` (0..1, forward-only), `GetCurrentStageId()`.
- Delegates `OnRevealStarted`, `OnRevealed` (dynamic multicast, BlueprintAssignable).
- Config tunables ([/Script/QuietRiftEnigma.QRLoadingScreenSubsystem] in DefaultGame.ini).

T1 internals required by this design (private section is T1's): `UPROPERTY` strong ref to the widget
(outer = GameInstance, `CreateWidget(GetGameInstance(), Class)`), `TSharedPtr<SWidget>` for the viewport
content, `UPROPERTY` ref to the preloaded `UPackage` released in PostLoadMapWithWorld (holding the world
package past travel = "World Memory Leaks" fatal on the next travel), FTSTicker handle,
`PreLoadMapWithContext` / `PostLoadMapWithWorld` bindings filtered to THIS game instance.
No strong refs to world objects anywhere in the subsystem (TWeakObjectPtr only).

T2 internals (not shared; listed so reviewers can check): `UQRWorldGenSubsystem::{BeginGenerate,
StepGenerate(Deadline)->bool, FinishGenerate, GetGenerateFraction, IsGenerating}`; spawner
`{BeginStagedSpawn, StepPOIs, PlanFauna, StepCaves, StepFaunaSpawn, GetFaunaSpawnFraction,
FinishStagedSpawn}` with `SpawnAll()` kept; both streamers `{PrimeAround(Center), GenerateNextPendingTile,
GetPendingTileCount}` + Tick early-out while `GM->IsWorldBuildActive()` (dressing: only when an
authority AQRGameMode exists, so clients keep streaming); ResourceStreamer::PrimeAround latches the
start anchor first (else the starter cluster is missing); scatter `IsAwaitingWorldBuild()`;
GameMode `{IsWorldBuildActive, WorldBuildBudgetMs, bUseWorldBuildPipeline}`; recommended file
`Private/QRGameModeWorldBuild.cpp` (AQRGameMode members, no friend classes needed).

## 7. World-build rules (T2)

- No double worldgen: `AQRWorldGenSeedActor::BeginPlay` skips auto-generate when the auth GameMode is
  an AQRGameMode with `IsWorldBuildActive()`; stage WorldGen honours its config instead.
- Level scatter actors (`bAutoGenerateOnBeginPlay`) defer the same way (`bAwaitingWorldBuild`) and
  are generated in stage Flora, AFTER worldgen, so worldgen-mode ones read the real biomes (they used
  to read the level seed's biomes, then the GameMode regenerated). Streamer tiles are unaffected.
- Streamers stay paused during the build; stage Flora primes them around the play spot.
- Saves refused while the build is active (BuildSaveData and FQRSessionSave): stopping PIE or Logout
  mid-load must never write a half-built world (e.g. no colonists). QR_Load refused while active.
- GameMode Tick: no world clock / camp sims / leader / farms while active (Super::Tick only).
- EndPlay mid-build: clear the pipeline timer, CancelPendingFauna (exists), no save; the subsystem's
  Deinitialize / CancelLoading path removes the screen.
- Continue load timeout (60 s): Warning, ignore any late load result, build a fresh world, and keep
  saving disabled for the session. Failed reads, unsupported versions and seed 0 get the same protection.
  A failed manual QuickLoad keeps the live world. The HUD warns when the slot is protected.

## 8. Map preload + MoviePlayer (T1)

- `LoadPackageAsync(LongName, FLoadPackageAsyncDelegate::CreateUObject(...))`; progress
  `GetAsyncLoadPercentage(FName(LongName))` (0..100, -1 when untracked). Keep the loaded UPackage in a
  UPROPERTY until PostLoadMapWithWorld for that map, then null it. Then OpenLevel on the next ticker
  tick. In PIE the umap itself is still instanced/duplicated during OpenLevel, but every dependency is
  resident, so the remaining hitch is small; `bAsyncPreloadInEditor` (config) turns the preload off
  if PIE travel misbehaves.
- MoviePlayer only when `!GIsEditor && !IsRunningDedicatedServer() && IsMoviePlayerEnabled() &&
  GetMoviePlayer()`: right before OpenLevel, `FLoadingScreenAttributes` (bAutoCompleteWhenLoadingCompletes,
  MinimumLoadingScreenDisplayTime 0, WidgetLoadingScreen = a PURE SLATE widget matching the look:
  background, title, SThrobber, one tip; no UObjects, it runs on the movie thread) ->
  `GetMoviePlayer()->SetupLoadingScreen(...)`. Never in PIE/editor. "MoviePlayer" goes in Build.cs
  PrivateDependencyModuleNames (T1).
- PostLoadMapWithWorld: if loading, Remove + re-Add the viewport content (defensive: survives any
  viewport reset during LoadMap). If nothing claimed the screen by then, reveal after
  UnclaimedRevealSeconds (3 s) with a Warning (e.g. a map without either game mode).

## 9. Co-op (listen server) — chosen behaviour

The pipeline is authority-only. The host's own viewport shows the screen; remote clients never get
the build screen. Clients joining mid-build are held server-side like the host (released at reveal;
they may see the world fill in and a little movement correction: documented edge case). A client
world (NM_Client) that has the screen up (it used TravelToMap) auto-reveals once its local
PlayerController has a pawn, or after ClientRevealTimeoutSeconds (20 s). So no client can be stuck.
Dedicated server: subsystem exists but creates no widget (`!FApp::CanEverRender()`); calls no-op.

## 10. Failure behaviour (the bar always reaches 100% and reveals)

- Every stage and wait has a timeout (tables above): Warning `[QRWorldBuild] ...` + `[QRBoot]` line,
  then the stated fallback and the next stage. A null subsystem/actor = stage skipped with a Warning.
- GameMode watchdog 240 s; subsystem watchdog MaxLoadingSeconds (300 s) without RequestReveal ->
  Warning + forced reveal (covers a destroyed GameMode or a pipeline bug).
- Travel preload timeout -> OpenLevel anyway. Travel failure (`UEngine::OnTravelFailure` /
  NetworkFailure) or Deinitialize -> CancelLoading (world rendering restored).
- Progress is forward-only in the subsystem: no caller can move the bar back.

## 11. Visual spec (T1; programmatic UMG, no WBP, no new assets)

Full screen, ZOrder 10000, opaque. Sky: 10-12 stacked UBorder strips, deep slate blue at the top
(~#0B1626) to a dim blue haze at the horizon (~#2C4058): Earth-like Rayleigh blue but ~1/27 sunlight,
so dim. Jupiter: a small disc low over the horizon, about 7% of screen height (4 deg in a ~60 deg
view), cream-tan (#D9C7A4) with 5-7 thin horizontal pill bands (#B89F78 / #E8DCC2 / #A88C66),
FSlateBrush DrawAs RoundedBox + RoundingType HalfHeightRadius (a square = circle). Ground: basalt-dark
strip, bottom ~24% (#0A0C10). (M_QR_Jupiter is a 3D surface material, not MD_UI: do not use it.)
Title "QUIET RIFT: ENIGMA" (letter-spaced, pale #D8E2EC); stage line; thin bar (track #1C2633, fill
pale cream #E8DCC2); percent right of the bar; optional detail sub-line; tip at the bottom, cross-fade
every TipIntervalSeconds (7 s). No input focus; Visible while loading, HitTestInvisible while fading.
Tips (canon: CLAUDE.md world canon, GAME_OVERVIEW.md, PLANET_MATERIALS_SCIENCE.md; nothing else):
1. Jupiter hangs about four degrees wide in this sky, eight times the Moon you grew up under.
2. The air is breathable nitrogen and oxygen. Your O2 meter only shows in caves, underwater and hazard zones.
3. Sunlight out here is about a twenty-seventh of Earth's. The sky is still blue, just dimmer.
4. On clear nights Jupiter lights the ground about five hundred times brighter than a full Moon on Earth.
5. Leaves here are prismatic cellulose with crystal light-pipe veins: stained glass that works like a leaf.
6. Life on this moon builds its hard parts from silica. Silicon is the second most common element in rock.
7. Rustcap Fungus looks the same safe or toxic. Study it before you eat it.
8. A miner with no depot still mines. The ore just ends up in a pile on the ground. Build the depot.
9. Colonists eat from the depots every day. Let the food run low and the colony leader will send you for more.
10. When raiders come, colonists with high morale grab a weapon. Hungry, frightened ones hide or run.
11. Remnant structures are not ruins. They have power, they run cycles, and they respond to being approached.
12. Every leader swap costs stability. The best leaders are found, not made.
13. Boil wild water or drop a purification pellet in your canteen before you drink it.
14. Night raises the threat. Wildlife is more aggressive after dark, and the colony needs you close.
15. Each satellite outpost you take cuts the raids the Concordat can send against you.
16. Seventeen probes came before the Meridian's Threshold. None came back.
Travel labels: gameplay map "Charting the moon...", ReturnToMenu "Returning to the menu...".

## 12. File ownership (two parallel implementers; no file in both lists)

**T1 — loading UI + subsystem + travel**
- `Public/QRLoadingScreenSubsystem.h` (public section FROZEN; private section T1), `Public/QRLoadingScreenTypes.h` (FROZEN)
- NEW `Private/QRLoadingScreenSubsystem.cpp`, `Public/QRLoadingScreenWidget.h`, `Private/QRLoadingScreenWidget.cpp`,
  optional NEW pure-Slate `Private/SQRMoviePlayerLoadingScreen.h/.cpp`
- `QRMainMenuWidget.h/.cpp` (QueueTravel -> TravelToMap; keep its QRBoot::Mark, Loading... label, button disable),
  `QRMainMenuGameMode.h/.cpp` (RequestReveal after the menu is built), `QRPauseMenuWidget.h/.cpp`
  (Quit to Menu: QuickSaveBlocking, then TravelToMap ReturnToMenu), `QuietRiftEnigma.Build.cs` (+MoviePlayer)

**T2 — staged world build**
- `QRGameMode.h/.cpp`, NEW `Private/QRGameModeWorldBuild.cpp` (or `QRWorldBuildPipeline.h/.cpp`),
  `QRWorldGenSubsystem.h/.cpp`, `QRWorldGenSpawner.h/.cpp`, `QRWorldGenSeedActor.h/.cpp`,
  `QRCharacter.h/.cpp` (hold only), `QRBootLog.h` (may add a non-RAII stage timer helper)
- SHARED with a concurrent workflow (uncommitted edits present; re-read immediately before each edit,
  small surgical hunks, never reformat): `QRResourceStreamer.h/.cpp`, `QRDressingStreamer.h/.cpp`,
  `QRProceduralScatterActor.h/.cpp`

Nobody touches: Tools/*, Content/*, Flora/QRFlora_*.cpp, QRMineralNode.cpp, QRHarvestableBase.*,
PROLOGUE_DESIGN.md, GDD_Dictionaries/*, .gitignore/.gitattributes. No commits. No model names in files.
Module rule holds: everything is in the game module; no other module gains a dependency.
Docs (CLAUDE.md boot section, SYSTEM_COHESION_AUDIT.md) are updated after both tracks land.

## 13. Acceptance (static review + user PIE test)

- New Survival / New Creative / Continue / Quit to Menu / Direct Play: screen within one frame of the
  click (or first frame), bar forward-only to 100%, fade, input works, no editor freeze > ~0.5 s
  outside the synchronous LoadMap.
- Log: `[QRBoot]` stage begin/done lines in order, `world build total`, `first playable frame`.
- Continue resumes the same seed/size/version world, pawn at its saved spot, colonists/build pieces/
  harvest state restored; a save written right after reveal round-trips.
- Death -> respawn: no screen, no rebuild. PIE stop mid-load: no save written, no leaked widget,
  world rendering not left disabled. Listen client never stuck behind a screen.
- During play: ResourceStreamer (1 tile / 0.2 s) and DressingStreamer (1 tile / 0.25 s) still stream
  incrementally; the fauna remainder (if handed off) drains on its next-tick timer.
