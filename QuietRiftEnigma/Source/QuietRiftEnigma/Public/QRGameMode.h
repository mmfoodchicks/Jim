#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "QRTypes.h"
#include "QRSaveTypes.h"
#include "QRBootLog.h"
#include "QRSessionSave.h"
#include "QRAutosaveRules.h"
#include "QRGuestRoster.h"
#include "QRGameMode.generated.h"

class UQRColonyStateComponent;
class UQRResearchComponent;
class UQRSaveGameSystem;
class UQRWeatherComponent;
class UQRLeaderComponent;
class AQRVanguardColony;
class AQRCharacter;
class UQRDeathScreenWidget;
class UQRMissionDirector;
class AQRWorldGenSpawner;
class AQRResourceStreamer;
class AQRDressingStreamer;
class AQRCrashClearing;
class AQRProceduralScatterActor;

// Loading-screen world build stages (LOADING_SCREEN_DESIGN.md §3). Ids on
// the screen are the QRLoadStage:: names; this is the GameMode's cursor.
enum class EQRWorldBuildStage : uint8
{
	None,
	Prepare,
	WorldGen,
	Landmarks,
	Wildlife,
	Colony,
	Flora,
	Paths,
	Light,
	Done
};

// Main game mode — controls session start, tutorial unlock flow, and ending resolution
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AQRGameMode();

	// ── World Time ────────────────────────────
	// A double: one frame is lost in a float once this passes day 109.
	UPROPERTY(BlueprintReadOnly, Category = "World")
	double WorldTimeSeconds = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "World")
	int32 DayNumber = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	float DayLengthRealSeconds = 1200.0f;  // 20 real-minutes per game-day

	// Game hours since the world clock started, at dawn of day 1.
	// Monotonic: use it for cooldowns that must survive day rollover.
	UFUNCTION(BlueprintPure, Category = "QR|Time")
	double GetTotalGameHours() const
	{
		return DayLengthRealSeconds > 0.0f ? WorldTimeSeconds / DayLengthRealSeconds * 24.0 : 0.0;
	}

	// The surface start when computed, else the level's PlayerStart, else
	// the origin. Village, fauna burst, colony dog, respawn and the
	// resource streamer's starter cluster use this.
	FVector GetStartAnchor() const;
	AQRCrashClearing* GetCrashClearing() const;
	bool HasCrashClearing() const { return CrashClearing.IsValid(); }

	// Pilot for the native starter guard on fitted v4 terrain.
	UPROPERTY(EditDefaultsOnly, Category = "World|Colony")
	bool bUseBramAppearance = true;

	UPROPERTY(BlueprintReadOnly, Category = "World")
	bool bIsNight = false;

	// ── Mission Tracking ─────────────────────
	UPROPERTY(BlueprintReadOnly, Category = "Missions")
	TArray<FName> CompletedMissionIds;

	UPROPERTY(BlueprintReadOnly, Category = "Missions")
	TArray<FName> ActiveMissionIds;
	FQRWorkOrders WorkOrders;
	static FName TimberOrder() { return TEXT("LD_WOODCUT_001"); }
	static FName QuarryOrder() { return TEXT("LD_MINER_001"); }
	void RecordWall(const FGuid& Id);
	void CheckWorkOrder(class AQRNPCColonist* Head,const FVector& Office,float Hours,bool bOnDuty);
	FString WorkOrderSummary(bool bTimber) const;


	// ── Components on GameState ───────────────
	UPROPERTY(BlueprintReadOnly, Category = "Colony")
	TObjectPtr<UQRColonyStateComponent> ColonyState;

	UPROPERTY(BlueprintReadOnly, Category = "Research")
	TObjectPtr<UQRResearchComponent> Research;

	// Weather component — lives on the GameState. GameMode drives its time advance each tick.
	UPROPERTY(BlueprintReadOnly, Category = "World")
	TObjectPtr<UQRWeatherComponent> Weather;

	// The player colony's leader (on the GameState, S4-G2). The GameMode
	// drives its game-hour clock and feeds it the colony's one blocker
	// (food stock); the mission director listens for its directive quests.
	UPROPERTY(BlueprintReadOnly, Category = "Colony")
	TObjectPtr<UQRLeaderComponent> ColonyLeader;

	// The Vanguard Concordat actor. Worldgen spawns it, so it's looked up
	// after the world bootstrap (the old BeginPlay lookup ran before
	// worldgen and always came back null). GameMode drives its game-hours
	// clock each tick. Its raids come from the garrison camp worldgen
	// places on it.
	UPROPERTY(BlueprintReadOnly, Category = "Concordat")
	TObjectPtr<AQRVanguardColony> VanguardConcordat;

	// ── Colony food loop (S4-G2) ─────────────
	// Food units each living colonist eats per game day, taken from the
	// depots (Food-category items) at each day rollover. A shortfall hurts
	// colony morale.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Colony",
		meta = (ClampMin = "0", ClampMax = "10"))
	float FoodRationPerColonistPerDay = 0.5f;

	// Below this many days of food in the depots, the colony leader's
	// blocker is live and escalates toward a directive (FetchItem) quest.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Colony",
		meta = (ClampMin = "0", ClampMax = "30"))
	float FoodBlockerDays = 2.0f;

	// Days of food the depots hold at the current ration (0 with no
	// colonists or no ration).
	UFUNCTION(BlueprintPure, Category = "Colony")
	float GetColonyFoodDays() const;

	// Where raids aim (S4-P4): the storage depot nearest the colonists,
	// else the colonist centroid, else where most build pieces stand, else the
	// start anchor. False only with no world. Settled: there is a camp at all.
	bool GetColonyAnchor(FVector& OutLocation, bool* bOutSettled = nullptr) const;
	mutable double YardGoodUntil = 0.0;               // world seconds
	mutable FVector YardAt = FVector::ZeroVector;     // where the players built, before anybody joined them
	mutable bool bYard = false;

	// One-line HUD message to every local player (also logged).
	void BroadcastColonyAlert(const FText& Message) const;

	// ── Save System ───────────────────────────
	UPROPERTY(BlueprintReadOnly, Category = "Save")
	TObjectPtr<UQRSaveGameSystem> SaveSystem;

	// Mission director — owns the active mission list, rolls templates,
	// listens to inventory / wildlife / codex events for auto-progress.
	UPROPERTY(BlueprintReadOnly, Category = "Missions")
	TObjectPtr<UQRMissionDirector> MissionDirector;

	// Optional class overrides for the world's atmosphere managers.
	// Auto-spawned on BeginPlay if no instance already exists in the
	// level. Set bAutoSpawnAtmosphere = false to skip.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "World|Atmosphere")
	TSubclassOf<class AQRSkyManager> SkyManagerClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "World|Atmosphere")
	TSubclassOf<class AQRWeatherFXManager> WeatherFXManagerClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "World|Atmosphere")
	bool bAutoSpawnAtmosphere = true;

	UPROPERTY(BlueprintReadOnly, Category = "World|Atmosphere")
	TObjectPtr<class AQRSkyManager> SkyManager;

	UPROPERTY(BlueprintReadOnly, Category = "World|Atmosphere")
	TObjectPtr<class AQRWeatherFXManager> WeatherFXManager;

	// If true, BeginPlay auto-runs the worldgen pipeline + populates
	// the world if nothing is pre-placed in the level. Lets the game
	// boot from "New Game" without designer setup. Turn off for hand-
	// authored levels.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "World|Worldgen")
	bool bAutoBootstrapWorld = true;

	// Survival (false) or creative (true): free ammo + the item browser.
	// New Game sets it from the ?Mode=Survival / ?Mode=Creative travel
	// option (InitGame); Continue takes the saved flag; PIE straight into
	// a map with no option is creative so the dev workflow keeps working.
	// Mirrored to AQRGameState::bCreativeMode -- gameplay code reads the
	// game state at use time (AQRGameState::IsCreativeMode), never this.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "QR|Mode")
	bool bCreativeMode = true;

	// Travel options Start=CrashPod (wake beside the pod) and Prologue=1 (the
	// ship was played first). AQRSurfaceWake.
	bool bCrashPodStart = false;
	bool bProloguePlayed = false;

	UFUNCTION(BlueprintCallable, Category = "QR|Mode")
	void SetCreativeMode(bool bCreative);

	// QRDifficulty::ELevel, kept on AQRGameState. ?Difficulty= at a new game,
	// then the save, then whatever the host picks in the pause menu.
	void SetDifficulty(int32 Level);

	// Seed used when auto-bootstrapping. With bRollWorldSeedOnNewGame
	// (default) every New Game replaces it with a fresh random seed
	// (logged, and saved, so the world resumes); turn that off to get
	// this same world every New Game (designer test scenes).
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "World|Worldgen")
	int32 BootstrapWorldSeed = 1337;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "World|Worldgen")
	bool bRollWorldSeedOnNewGame = true;

	// Requested size for auto-bootstrap. Fresh v3 dev runs fit the
	// 8 km floor. Other maps retain the normal 16..256 km range.
	// Only sizes a seed
	// actor the GameMode spawns itself: a level-placed AQRWorldGenSeedActor
	// (qr_world_dressing saves one, default 64 km) keeps its own size.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "World|Worldgen",
		meta = (ClampMin = "16", ClampMax = "128"))
	float BootstrapMapSizeKm = 16.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "World|Worldgen",
		meta = (ClampMin = "32", ClampMax = "1024"))
	float BootstrapCellSizeMeters = 128.0f;

	// Fauna budget for the auto-bootstrap path. Lower than the
	// AQRWorldGenSpawner default so first-play isn't a 25k-actor
	// scatter that stalls the editor.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "World|Worldgen",
		meta = (ClampMin = "0", ClampMax = "100"))
	float BootstrapFaunaPerKm2 = 6.0f;   // was 2 — playtest read as "no animals"

	// Spawn AQRResourceStreamer with the world: gatherable plants and ore
	// nodes stream around the player everywhere on the map.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|World")
	bool bStreamResources = true;

	// ── Loading-screen world build (2026-12-11) ─────────────────────
	// The world is built behind the loading screen in weighted stages,
	// a slice of work per frame (LOADING_SCREEN_DESIGN.md), and revealed
	// when it is ready. Off = the old one-shot boot inside BeginPlay
	// (emergency fallback).
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "World|Loading")
	bool bUseWorldBuildPipeline = true;

	// Milliseconds of world-build work per frame (at least one unit of
	// work runs every frame whatever this says).
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "World|Loading",
		meta = (ClampMin = "1", ClampMax = "200"))
	float WorldBuildBudgetMs = 10.0f;

	// Total cap: past this the build finishes its remaining work in one
	// go, skips every wait and reveals.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "World|Loading",
		meta = (ClampMin = "10", ClampMax = "1800"))
	float WorldBuildWatchdogSeconds = 240.0f;

	// True from InitGame until the loading screen reveals the world.
	// Streamers, scatter actors, the worldgen seed actor and spawner and
	// player pawns all defer to the build while it is.
	UFUNCTION(BlueprintPure, Category = "World|Loading")
	bool IsWorldBuildActive() const { return bWorldBuildActive; }

	// The host's pawn (first local player controller), else the first PC's.
	AQRCharacter* GetHostCharacter() const;

	// The name a guest's record is kept under (QRGuestRoster.h); empty for
	// a guest nobody can tell apart from the next one.
	FString GuestKeyFor(const APlayerController* PC) const;

	// ── Session Setup ─────────────────────────
	// Maximum players this session was created for (set by lobby before travel).
	// Drives starting NPC count: solo=3, 2p=2, 3p=1, 4p+=0.
	// Blueprint subclass reads this to spawn the correct number of starting survivors.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Session")
	int32 MaxPlayers = 1;

	// Returns how many NPC survivors should be pre-spawned at session start.
	// Scales inversely with player count so the total effective workforce stays balanced.
	UFUNCTION(BlueprintPure, Category = "Session")
	int32 GetStartingNPCCount() const;

	// ── Interface ────────────────────────────
	UFUNCTION(BlueprintCallable, Category = "World")
	float GetDayProgress() const;

	// Co-op: push the worldgen parameters and the "world is built" flag to
	// AQRGameState (1 Hz from Tick; replicates only on change).
	void PublishSessionToClients();

	// Skip the world clock forward by GameHours. Applied on the next Tick
	// as one large step, so weather, camp sims, husbandry, farm plots,
	// the sky and the day counter all see the jump. Used by the
	// QRAdvanceTime cheat.
	UFUNCTION(BlueprintCallable, Category = "World")
	void AdvanceWorldTime(float GameHours);

	UFUNCTION(BlueprintCallable, Category = "World")
	bool IsCurrentlyNight() const { return bIsNight; }

	UFUNCTION(BlueprintCallable, Category = "Missions")
	void CompleteMission(FName MissionId);

	UFUNCTION(BlueprintCallable, Category = "Missions")
	void ActivateMission(FName MissionId);

	UFUNCTION(BlueprintPure, Category = "Missions")
	bool IsMissionComplete(FName MissionId) const;
	bool HasStarterObjectives() const
	{
		return !bCreativeMode && (!IsMissionComplete(TEXT("FIELD_STONE_PICK")) ||
			!IsMissionComplete(TEXT("FIELD_FIRST_LOG")) || !IsMissionComplete(TEXT("FIELD_FIRST_NIGHT")));
	}

	// Starts an async save. False when the save was refused up front (no
	// save system, load still in flight, player dead). True only means
	// "queued": the result arrives on SaveSystem->OnSaveComplete (UI-10).
	UFUNCTION(BlueprintCallable, Category = "Save")
	bool QuickSave();

	// Synchronous save for shutdown paths (Quit to Desktop, EndPlay,
	// Logout). The async QuickSave can still be writing on a worker when
	// the process exits; this one returns after the file is on disk.
	// Collapses repeat calls within one second (Quit -> EndPlay).
	UFUNCTION(BlueprintCallable, Category = "Save")
	void QuickSaveBlocking();

	UFUNCTION(BlueprintCallable, Category = "Save")
	void QuickLoad();

	bool IsSaveProtected() const { return SessionSave.IsProtected(); }

	// Autosave interval in real seconds (QRAutosaveRules.h says when it may
	// happen). 0 disables the periodic timer (manual + lifecycle saves still
	// work).
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Save",
		meta = (ClampMin = "0", ClampMax = "3600"))
	float AutosaveIntervalSeconds = float(QRAutosave::IntervalSeconds);

	// The quick save's file. The eight autosaves are named after it, and a load
	// takes the newest of them all (UQRSaveGameSystem).
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Save")
	FString AutosaveSlotName = TEXT("QuickSave");

	// Console-callable wrappers so the in-editor "QR.Save" / "QR.Load"
	// commands fire on whichever AQRGameMode is currently authoritative.
	UFUNCTION(Exec, Category = "Save")
	void QR_Save();

	UFUNCTION(Exec, Category = "Save")
	void QR_Load();

	// Apply the most recently loaded save data to a newly-spawned
	// player pawn. Called by AQRCharacter::BeginPlay so vitals and
	// inventory line up after the async load completes.
	UFUNCTION(BlueprintCallable, Category = "Save")
	void ApplyLoadedDataToPlayer(AQRCharacter* Player);

	// W2: a survival New Game hands the player a canteen with 500 mL of
	// safe water, once. Queued by BeginFreshWorld; AQRCharacter::BeginPlay
	// calls this (and BeginFreshWorld does too when the pawn already
	// exists), so either order of BeginPlays works.
	void GrantPendingStarterKit(AQRCharacter* Player);

	// The kit itself (survival only). Every new co-op guest gets one too.
	void GiveStarterKit(AQRCharacter* Player);

	// ── Co-op guests ────────────────────────────
	// A guest is placed beside the host and given their saved character
	// (or a starter kit) once per visit. The host's save holds one record
	// per guest (FQRGameSaveData::GuestPlayers, v16).
	void WelcomeGuest(APlayerController* PC);
	void WelcomeConnectedGuests();

	// Where a revived or stranded player goes.
	FVector GetRespawnLocation() const;

	// ── Death / Respawn ─────────────────────────
	// Called by AQRCharacter::OnDied. Mounts a death screen on the local
	// PC, sets a timer for RespawnDelaySeconds, then revives the same pawn
	// at the start (AQRCharacter::Revive): inventory and HUD survive.
	UFUNCTION(BlueprintCallable, Category = "Player")
	void HandlePlayerDied(AQRCharacter* DeadPawn);

	// Nobody is left standing (in solo: the player died). Everybody wakes at the
	// start; the days in between are lost and the camp got by alone (QRDownedRules.h).
	void EverybodyFell();
	// A fallen player nobody helped in time, or who gave up: wakes at the start.
	void GiveUpFallen(AQRCharacter* Body);

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Player",
		meta = (ClampMin = "0.5", ClampMax = "30"))
	float RespawnDelaySeconds = 3.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Player")
	TSubclassOf<UQRDeathScreenWidget> DeathScreenClass;

	UFUNCTION(BlueprintNativeEvent, Category = "World")
	void OnDayStarted(int32 NewDay);
	virtual void OnDayStarted_Implementation(int32 NewDay) {}

	UFUNCTION(BlueprintNativeEvent, Category = "World")
	void OnNightStarted();
	virtual void OnNightStarted_Implementation() {}

	UFUNCTION(BlueprintNativeEvent, Category = "Missions")
	void OnMissionCompleted(FName MissionId);
	virtual void OnMissionCompleted_Implementation(FName MissionId) {}

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void WakeAtStart(AQRCharacter* Body);
	void AfterWipe();
	bool bWipeRunning = false;
	float RationShare = 1.0f;   // of the plates that comes out of the stores until the next sunrise

	// Real seconds queued by AdvanceWorldTime, folded into the next Tick.
	float PendingTimeSkipSeconds = 0.0f;

	// Cached save snapshot from the most recent successful load.
	// AQRCharacter peeks at this on its own BeginPlay via
	// ApplyLoadedDataToPlayer so vitals + inventory restore correctly
	// after the async LoadFromSlot completes.
	FQRGameSaveData PendingLoadedData;
	FQRSessionSave SessionSave;
	FQRSessionSave::EStart SessionStart = FQRSessionSave::EStart::Auto;
	FString SaveToLoad;   // empty: the newest that can be read

	UFUNCTION()
	void HandleSessionWrite(bool bSuccess);
	void WarnSaveProtected();

	// Saved build pieces the last load couldn't respawn (missing catalog
	// row / mesh). QuickSave appends these so they survive until the
	// catalog can resolve them again.
	TArray<FQRBuildableSaveData> UnrestoredBuildables;

	// Make sure the procedural world actually EXISTS: generation (find-
	// or-spawn the seed actor, Generate with the given seed) and
	// population (a spawner has run SpawnAll). Granular — a level-saved
	// seed actor no longer blocks population. (The dressing script saves
	// a seed actor into the map, which used to make every PIE session
	// skip the whole bootstrap: no POIs, no fauna.)
	// MapSizeKm / CellM > 0 override the Bootstrap* sizes (a resumed save
	// regenerates at the size it was made with). Version < 0 = the
	// current worldgen version; a resumed save passes its saved one.
	// A world already generated (level seed actor) with a different
	// seed, size or version is REGENERATED while nothing is populated
	// yet; once populated it can only warn.
	void EnsureWorldBootstrapped(int32 Seed, float MapSizeKm = 0.0f, float CellM = 0.0f,
		int32 Version = -1);

	// New Game: replace BootstrapWorldSeed with a fresh non-zero seed
	// (when bRollWorldSeedOnNewGame). 0 is reserved: a save with seed 0
	// is treated as a pre-seed-capture legacy save.
	void RollNewGameSeed();

	// Fresh-boot placement: depth bands run OUTER = Surface → CENTER =
	// Remnant, so New Game starts on the outer Surface ring (seeded
	// azimuth, ~78% of playable radius) — not at the origin, which is
	// the DEEPEST zone and used to surround spawn with endgame flora.
	void PlacePlayerAtSurfaceStart();

	// Computes the seeded Surface-ring start into SurfaceStartLocation
	// without moving anything. The APlayerStart is never moved: it's a
	// level actor, and moving it at runtime is lost on the next load.
	void ComputeSurfaceStart(bool bNeedDevFloor = false);
	void PrepareCrashClearing();
	TWeakObjectPtr<AQRCrashClearing> CrashClearing;

	// Assign one companion on a fresh start or after restoring the host. It
	// can be knocked down, never killed.
	void EnsureColonyDog();

	FVector SurfaceStartLocation = FVector::ZeroVector;
	bool    bHasSurfaceStart     = false;

	// Builds the full snapshot. False = refused (load in flight, player
	// dead); the caller must not write anything.
	bool BuildSaveData(FQRGameSaveData& Out);

	// Ground items (AQRWorldItem, not wildlife) -- the save-snapshot
	// library can't see game-module actors, same exception as the hotbar.
	void CaptureWorldItems(UWorld* W, TArray<FQRWorldItemSaveData>& Out) const;
	void RestoreWorldItems(UWorld* W, const TArray<FQRWorldItemSaveData>& Items);

	// Hotbar rebind after an inventory restore (save v3+).
	void RestoreHotbar(AQRCharacter* Player);
	void RestoreHotbarFrom(AQRCharacter* Player, const TArray<FName>& Ids,
		const TArray<FGuid>& Guids, int32 WantActive);

	void CaptureGuest(AQRCharacter* Guest, const FString& GuestKey);
	void CaptureConnectedGuests();
	void PlaceBesideHost(AQRCharacter* Guest, int32 JoinIndex);
	// A dead player is saved as the pending revive would leave them.
	void CaptureDeadAsRevived(const AQRCharacter* Player, FQRSurvivorSaveData& Out) const;

	UFUNCTION()
	void HandleGuestPawnEndPlay(AActor* Actor, EEndPlayReason::Type Reason);

	// Session copy of every guest record, by key; written into each save.
	TMap<FString, FQRGuestSaveData> GuestRecords;
	// Live guest pawns and the key each was welcomed under.
	TMap<TWeakObjectPtr<AQRCharacter>, FString> GuestPawnKeys;
	QRGuestRoster::FApplied GuestVisits;
	int32 GuestJoinCount = 0;

	// Set by QuickLoad (QR_Load), cleared when its snapshot is applied.
	bool bQuickLoadInFlight = false;

	// Faction camp sims (save v5). Game-module struct, so the GameMode
	// copies it -- same documented exception as the hotbar.
	void CaptureCamps(UWorld* W, TArray<FQRCampSaveData>& Out) const;
	void RestoreCamps(UWorld* W, const TArray<FQRCampSaveData>& Camps);

	// FPlatformTime::Seconds() of the last blocking save; collapses the
	// Quit-to-Desktop save and the EndPlay save into one write.
	double LastBlockingSaveTime = -1.0;

	// The colony's starter infrastructure (S4-G1), placed as build pieces
	// so it saves and restores like anything the player builds: one
	// storage depot (pre-stocked with a few days of food), a 2x3 farm-plot
	// bed and an emergency weapon rack, around the start anchor. Runs
	// before the colonists spawn so farmers claim the plots.
	void SpawnColonyInfrastructure();

	// Slice 6: the Camp Workbench every colony starts with (crafting is
	// station-gated). Part of SpawnColonyInfrastructure; also run once for
	// a pre-v8 save. Skips when a Camp Workbench is already near the start.
	bool SpawnStarterWorkbench();

	// Slice 6: REF_SURVIVAL_MANUAL, REF_TOOLMAKING_JIG and 2 Fastener Sets
	// into the colony depot (new colonies, and once for a pre-v8 save).
	void StockStarterResearchKit(class AQRDepotActor* Depot);

	// After an older (pre-v6) village gets its infrastructure on load:
	// colonists re-resolve their work posts so farmers walk to the plots.
	void RefreshColonistWorkPosts();

	// Leader clock + food blocker (1 Hz from Tick).
	void TickColonyLeader(float GameHoursElapsed);

	// Day rollover: each colonist eats from the depots.
	void ConsumeDailyRations(int32 Days);

	// Total Food-category units across every depot.
	int32 CountDepotFood() const;

	// Find the Concordat once worldgen has spawned it.
	void RefreshConcordat();

	// Fractional ration left over between days (3 colonists x 0.5 = 1.5).
	float RationCarry = 0.0f;

	// The low-food alert fires once per shortage, not every second.
	bool bFoodAlertSent = false;

	// 1 Hz accumulator for the camp sims + colony leader (Tick).
	float SlowSimHours   = 0.0f;
	float SlowSimSeconds = 0.0f;

	// Runtime starter village around the ACTUAL start. The editor
	// script version placed colonists at the editor PlayerStart (the
	// origin) — 25 km from where the player now begins. Skips itself if
	// colonists already live within 3 km.
	void SpawnStarterVillageAtStart();

	// New Game world: roll the seed, generate, place the player, spawn
	// the starter village + fauna, queue the starter kit. One body for
	// BeginPlay's fresh boot and the corrupt / legacy-save fallbacks.
	void BeginFreshWorld();
	bool bStarterKitPending = false;

	// A dozen animals within a few hundred metres of the start so the
	// world reads alive immediately (worldgen fauna is spread across
	// the full 64 km).
	void SpawnStarterFaunaBurst();

	void HandleLoadComplete(bool bSuccess, const FQRGameSaveData& Data);

	// Looks once a second whether an autosave is due and nobody is in a fight
	// or in the middle of moving goods. Set in BeginPlay, cleared in EndPlay.
	FTimerHandle AutosaveTimerHandle;
	QRAutosave::FKeeper AutosaveKeeper;
	void HandleAutosaveTick();
	QRAutosave::FQuiet HowQuiet() const;
	bool SaveNow(bool bAuto);   // the next autosave file, or the quick save

	// Periodic procedural-mission roll (BeginPlay, 120s cadence).
	FTimerHandle MissionRollTimerHandle;

	// ── [QRBoot] boot-phase log (QRBootLog.h, 2026-12-11) ──────────
	// Every big boot step logs "begin" + "took N ms", flushed to disk, so
	// a force-closed editor still shows where boot stopped.
	double BootStartSeconds        = 0.0;   // InitGame
	double BootBeginPlayEndSeconds = 0.0;
	bool   bBootFirstFrameLogged   = false;
	bool   bBootFirstSaveLogged    = false;
	int32  BootFirstFrameChecks    = 0;
	FTimerHandle BootFrameTimerHandle;

	// Next-tick check after BeginPlay: logs "[QRBoot] first playable frame"
	// once a local pawn is possessed (capped re-arm).
	void CheckFirstPlayableFrame();
	void StartDevPlaytestReport();

	// Mission roll + autosave timers. BeginPlay starts them on the one-shot
	// boot; the world build starts them at reveal.
	void StartSessionTimers();

	// World state from a save that needs no pawn (remnant cooldowns,
	// legacy looted ids, ground items, camps, clock / missions / morale /
	// leader, harvested nodes), in HandleLoadComplete's order. Runs after
	// the world is regenerated and populated.
	void RestoreSavedWorldState(const FQRGameSaveData& Data);

	// Starter village pieces (SpawnStarterVillageAtStart and the build's
	// Colony stage share them).
	static constexpr int32 StarterColonistCount = 8;
	bool HasStarterVillageNear(const FVector& Center) const;
	void SpawnFieldVeterans(const FVector& Center);
	bool SpawnStarterColonist(int32 Index, const FVector& Center);

	// Spawn the AQRResourceStreamer if bStreamResources and none exists.
	void EnsureResourceStreamer();

	// ── World-build pipeline (Private/QRGameModeWorldBuild.cpp) ──────
	bool bWorldBuildActive = false;

	void StartWorldBuild(bool bResumeFromSave);
	void TickWorldBuild();
	void EnterWorldBuildStage(EQRWorldBuildStage Stage);
	bool StepWorldBuildStage(double DeadlineSeconds);
	bool StepWBPrepare(double DeadlineSeconds);
	bool StepWBWorldGen(double DeadlineSeconds);
	bool StepWBLandmarks(double DeadlineSeconds);
	bool StepWBWildlife(double DeadlineSeconds);
	bool StepWBColony(double DeadlineSeconds);
	bool StepWBFlora(double DeadlineSeconds);
	bool StepWBPaths(double DeadlineSeconds);
	bool StepWBLight(double DeadlineSeconds);
	void FinishWorldBuild();

	// Freeze / release every AQRCharacter (AQRCharacter::SetHeldForWorldBuild).
	void HoldPlayersForWorldBuild(bool bHold);

	// Moves the held host pawn to the play spot: the saved location on a
	// resume, else the surface start.
	void PlaceHostAtPlaySpot();

	// Progress / detail for the current stage on the loading screen.
	void ReportWorldBuildProgress(float Fraction01, const FText& Detail = FText::GetEmpty());
	// A wait's bar value: max(work fraction, half the elapsed/timeout share).
	float WorldBuildWaitProgress(float WorkFraction01, double TimeoutSeconds) const;
	double WBStepElapsed() const;
	double WBStageElapsed() const;
	// Moves to the next sub-step of the current stage (resets its timer).
	void WBNextStep();

	EQRWorldBuildStage WBStage = EQRWorldBuildStage::None;
	int32  WBStep               = 0;
	double WBStartSeconds       = 0.0;
	double WBStageStartSeconds  = 0.0;
	double WBStepStartSeconds   = 0.0;
	double WBWorkSeconds        = 0.0;
	int32  WBFrames             = 0;
	bool   bWBResume            = false;   // resuming a save (else a fresh world)
	bool   bWBFlush             = false;   // watchdog fired: no waits, no budget
	int32  WBSeed               = 0;
	float  WBMapKm              = 0.0f;
	float  WBCellM              = 0.0f;
	int32  WBVersion            = -1;
	bool   bWBSkipVillage       = false;
	int32  WBColonistsPlaced    = 0;
	FVector WBVillageCenter     = FVector::ZeroVector;
	int32  WBPlannedFauna       = 0;
	float  WBPeakRemaining      = 0.0f;
	double WBNextNavProbe = 0.0;
	bool bWBLocalNavReady = false;
	FVector WBPlaySpot          = FVector::ZeroVector;
	int32  WBScatterCursor      = 0;
	FTimerHandle WorldBuildTimerHandle;
	FQRBootStage WBBootStage;

	TWeakObjectPtr<AQRWorldGenSpawner>  WBSpawner;
	TWeakObjectPtr<AQRResourceStreamer> WBResourceStreamer;
	TArray<TWeakObjectPtr<AQRDressingStreamer>>       WBDressingStreamers;
	TArray<TWeakObjectPtr<AQRProceduralScatterActor>> WBScatterActors;
};
