#include "QRGameMode.h"
#include "QRDownedRules.h"
#include "QRFallenMark.h"
#include "QRFoodLore.h"
#include "QRFoodStore.h"
#include "QRCrashClearing.h"
#include "QRClearingLayout.h"
#include "QRWildlands.h"
#include "QRWaterSource.h"
#include "Engine/StaticMeshActor.h"
#include "QRGameState.h"
#include "GameFramework/PlayerState.h"
#include "QRCheatManager.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Blueprint/UserWidget.h"
#include "QRColonyStateComponent.h"
#include "QRResearchComponent.h"
#include "QRPenDirector.h"
#include "QRCampLife.h"
#include "QRFindRules.h"
#include "QRPeople.h"
#include "QRHomeRules.h"
#include "QRPlayerLook.h"
#include "QRPowerPiece.h"
#include "QRPredatorDirector.h"
#include "QRWeatherComponent.h"
#include "QRSaveGameSystem.h"
#include "QRVanguardColony.h"
#include "QRCharacter.h"
#include "QRDeathScreenWidget.h"
#include "QRSurvivalComponent.h"
#include "QRSurvivalRules.h"
#include "QRWorldClock.h"
#include "QRInventoryComponent.h"
#include "QRLegacyDirector.h"
#include "QRMissionDirector.h"
#include "QRMissionQuests.h"
#include "QRMissionStranger.h"
#include "QRFactionCamp.h"
#include "QRCampEnvoy.h"
#include "QRCampPerson.h"
#include "QRCaptive.h"
#include "QRCaptiveDirector.h"
#include "QRCampMoves.h"
#include "QRRouteDirector.h"
#include "QRRefugee.h"
#include "QRCampSimComponent.h"
#include "QRSkyManager.h"
#include "QRWeatherFXManager.h"
#include "QRWorldGenSubsystem.h"
#include "QRWorldFootprint.h"
#include "QRNavCoverage.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "Components/SceneComponent.h"
#include "QRWorldGenSeedActor.h"
#include "QRWorldGenSpawner.h"
#include "QRRemnantSite.h"
#include "QRCave.h"
#include "QRItemInstance.h"
#include "QRCampFood.h"
#include "QRWorkdayRules.h"
#include "QRItemDefinition.h"
#include "QRSaveTypes.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRBuildPieceTag.h"
#include "QRBuildModeComponent.h"
#include "QRLootedRegistry.h"
#include "QRCodexSubsystem.h"
#include "QRMountHusbandryComponent.h"
#include "QRDragSled.h"
#include "QRCarcassSite.h"
#include "QRFaunaStreamer.h"
#include "QRMapDirector.h"
#include "Prologue/QRSurfaceWake.h"
#include "QRFarmPlotActor.h"
#include "QRNPCActor.h"
#include "QRNPCColonist.h"
#include "QRNPCBrainComponent.h"
#include "QRRaidPartyAI.h"
#include "QRHotbarComponent.h"
#include "QRWildlifeBase.h"
#include "Wildlife/QRWildlife_ColonyDog.h"
#include "Components/PrimitiveComponent.h"
#include "QRWorldItem.h"
#include "QRCrashSiteActor.h"
#include "QRLeaderComponent.h"
#include "QRDefenceDirector.h"
#include "QRDifficultyRules.h"
#include "QRStoryDirector.h"
#include "QRDepotActor.h"
#include "QRArmoryRackActor.h"
#include "QRCraftingBench.h"
#include "QRHUD.h"
#include "QRResourceStreamer.h"
#include "QRLoadingScreenSubsystem.h"
#include "QRBootLog.h"
#include "UObject/UObjectHash.h"
#include "UObject/UObjectIterator.h"
#include "HAL/PlatformTime.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

AQRGameMode::AQRGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.0f;

	// Prefer the editor-side Blueprint child (BP_QRCharacter) when it's
	// present — that's where the SkeletalMesh + AnimBP get wired by
	// qr_create_player_blueprint.py. Fall back to the bare C++ class
	// (invisible body) when the BP hasn't been created yet.
	static ConstructorHelpers::FClassFinder<APawn> BPCharacter(
		TEXT("/Game/QuietRift/Characters/BP_QRCharacter"));
	if (BPCharacter.Class)
	{
		DefaultPawnClass = BPCharacter.Class;
	}
	else
	{
		DefaultPawnClass = AQRCharacter::StaticClass();
	}

	// Carries ColonyState / Research / Weather — without it those three
	// components never existed anywhere and every FindComponentByClass
	// lookup (here, crafting, camp sim) returned null forever.
	GameStateClass = AQRGameState::StaticClass();

	SaveSystem      = CreateDefaultSubobject<UQRSaveGameSystem>(TEXT("SaveSystem"));
	MissionDirector = CreateDefaultSubobject<UQRMissionDirector>(TEXT("MissionDirector"));

	// Mission template table — NOTHING assigned this before, so every
	// director entry point early-returned and no procedural mission
	// could ever exist. The table is imported by qr_import_datatables.py
	// from DT_MissionTemplates.csv; absence just leaves missions off.
	static ConstructorHelpers::FObjectFinder<UDataTable> MissionTable(
		TEXT("/Game/QuietRift/Data/DT_MissionTemplates"));
	if (MissionTable.Succeeded() && MissionDirector)
	{
		MissionDirector->MissionTemplateTable = MissionTable.Object;
	}

	// Default death-screen widget class — C++ placeholder, swap via BP.
	DeathScreenClass = UQRDeathScreenWidget::StaticClass();

	// AQRHUD draws the one-line toasts (raid warnings, NotifyHUD). Nothing
	// set it before, so the engine's bare AHUD ran and every toast in the
	// game went to the log only.
	HUDClass = AQRHUD::StaticClass();

	// Atmosphere defaults.
	SkyManagerClass       = AQRSkyManager::StaticClass();
	WeatherFXManagerClass = AQRWeatherFXManager::StaticClass();
}

void AQRGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	// [QRBoot] boot-phase timing, flushed to disk per step so a force-close
	// still shows the last step that started (2026-12-11 New Survival hang).
	BootStartSeconds = FPlatformTime::Seconds();
	QRBoot::Mark(FString::Printf(TEXT("InitGame map='%s' options='%s'"), *MapName, *Options));
	FQRBootScope Boot(TEXT("InitGame"));

	Super::InitGame(MapName, Options, ErrorMessage);

	// Loading-screen world build: on from here until the reveal, so every
	// level actor's BeginPlay (seed actor, spawner, scatter, streamers,
	// player pawns) already sees it and defers to the build.
	bWorldBuildActive = bUseWorldBuildPipeline;
	QRBoot::Mark(FString::Printf(TEXT("world build pipeline %s (budget %.1f ms/frame)"),
		bWorldBuildActive ? TEXT("ON") : TEXT("OFF -- one-shot boot in BeginPlay"), WorldBuildBudgetMs));

	const FString Start = UGameplayStatics::ParseOption(Options, TEXT("QRStart"));
	if (Start == TEXT("New")) SessionStart = FQRSessionSave::EStart::NewGame;
	else if (Start == TEXT("Continue")) SessionStart = FQRSessionSave::EStart::Continue;
	SaveToLoad = UGameplayStatics::ParseOption(Options, TEXT("Save"));   // picked in the menu's list of saves

	// New Game passes ?Mode=Survival or ?Mode=Creative (main menu). No
	// option = PIE straight into a map, or Continue (the save's flag is
	// applied in HandleLoadComplete): creative until a save says otherwise.
	const FString Mode = UGameplayStatics::ParseOption(Options, TEXT("Mode"));
	if (Mode.Equals(TEXT("Survival"), ESearchCase::IgnoreCase))
	{
		bCreativeMode = false;
	}
	else if (Mode.Equals(TEXT("Creative"), ESearchCase::IgnoreCase))
	{
		bCreativeMode = true;
	}
	else
	{
		bCreativeMode = true;
		UE_LOG(LogTemp, Log, TEXT("[QR] No ?Mode= travel option: creative mode "
			"(free ammo, item browser) unless a loaded save says otherwise."));
	}
	bCrashPodStart  = UGameplayStatics::ParseOption(Options, TEXT("Start")).Equals(TEXT("CrashPod"), ESearchCase::IgnoreCase);
	bProloguePlayed = UGameplayStatics::ParseOption(Options, TEXT("Prologue")) == TEXT("1");
}

void AQRGameMode::InitGameState()
{
	FQRBootScope Boot(TEXT("InitGameState"));
	Super::InitGameState();
	SetCreativeMode(bCreativeMode);   // push the parsed flag to the replicated copy
	SetDifficulty(QRDifficulty::FromName(TCHAR_TO_ANSI(*UGameplayStatics::ParseOption(OptionsString, TEXT("Difficulty")))));
}

void AQRGameMode::SetCreativeMode(bool bCreative)
{
	bCreativeMode = bCreative;
	if (AQRGameState* QGS = GetGameState<AQRGameState>())
	{
		QGS->bCreativeMode = bCreative;
	}
}

void AQRGameMode::SetDifficulty(int32 Level)
{
	if (AQRGameState* QGS = GetGameState<AQRGameState>()) QGS->Difficulty = static_cast<uint8>(QRDifficulty::Clean(Level));
}

void AQRGameMode::BeginPlay()
{
	FQRBootScope BootAll(TEXT("GameMode BeginPlay (all)"));
	Super::BeginPlay();

	TUniquePtr<FQRBootScope> BootComponents = MakeUnique<FQRBootScope>(TEXT("BeginPlay: GameState components + tech tree + leader"));

	// Colony state, research, and weather components live on the GameState
	// actor (AQRGameState carries all three by default). If a BP override
	// swapped in a different GameState class, create whatever is missing
	// so these systems can never silently go inert again.
	if (AGameStateBase* GS = GetGameState<AGameStateBase>())
	{
		ColonyState = GS->FindComponentByClass<UQRColonyStateComponent>();
		Research    = GS->FindComponentByClass<UQRResearchComponent>();
		Weather     = GS->FindComponentByClass<UQRWeatherComponent>();

		if (!ColonyState)
		{
			ColonyState = NewObject<UQRColonyStateComponent>(GS, TEXT("ColonyState_RT"));
			ColonyState->RegisterComponent();
		}
		if (!Research)
		{
			Research = NewObject<UQRResearchComponent>(GS, TEXT("Research_RT"));
			Research->RegisterComponent();
		}
		if (!Weather)
		{
			Weather = NewObject<UQRWeatherComponent>(GS, TEXT("Weather_RT"));
			Weather->RegisterComponent();
		}
	}

	// Slice 6: the tech tree comes from DT_ResearchGraph. Built here, before
	// worldgen (SpawnAll reads research) and before the save is applied
	// (ApplyResearch merges saved states into this tree by id).
	if (Research && Research->TechNodeStates.Num() == 0)
	{
		Research->BuildTechTreeFromTable();
	}

	// The colony leader (S4-G2) lives on the GameState too. A BP GameState
	// without one gets a runtime component, like the three above. The
	// mission director turns its escalated blockers into directive quests.
	if (AGameStateBase* GS = GetGameState<AGameStateBase>())
	{
		if (AQRGameState* QGS = Cast<AQRGameState>(GS)) ColonyLeader = QGS->ColonyLeader;
		if (!ColonyLeader) ColonyLeader = GS->FindComponentByClass<UQRLeaderComponent>();
		if (!ColonyLeader)
		{
			ColonyLeader = NewObject<UQRLeaderComponent>(GS, TEXT("ColonyLeader_RT"));
			ColonyLeader->LeaderType = EQRLeaderType::Logistics;
			ColonyLeader->RegisterComponent();
		}
	}
	if (MissionDirector) MissionDirector->BindColonyLeader(ColonyLeader);

	UQRInventoryComponent::SpoilScaleFor = [](const UObject* WorldContext)
	{
		return UQRResearchComponent::ColonyBonus(WorldContext, FName(TEXT("FoodSpoilRateReduction")));
	};

	// A designer-placed Concordat is found here; one spawned by worldgen
	// is found again after the world bootstrap (RefreshConcordat).
	RefreshConcordat();

	// Activate tutorial mission
	ActivateMission(FName("MQ_000"));
	BootComponents.Reset();

	// Auto-spawn atmosphere managers if the level didn't pre-place them.
	// Designer-placed instances win (TActorIterator finds them first).
	if (bAutoSpawnAtmosphere && GetWorld())
	{
		FQRBootScope Boot(TEXT("BeginPlay: atmosphere managers"));
		if (SkyManagerClass && !SkyManager)
		{
			for (TActorIterator<AQRSkyManager> It(GetWorld()); It; ++It) { SkyManager = *It; break; }
			if (!SkyManager)
			{
				SkyManager = GetWorld()->SpawnActor<AQRSkyManager>(SkyManagerClass,
					FVector::ZeroVector, FRotator::ZeroRotator);
			}
		}
		if (WeatherFXManagerClass && !WeatherFXManager)
		{
			for (TActorIterator<AQRWeatherFXManager> It(GetWorld()); It; ++It) { WeatherFXManager = *It; break; }
			if (!WeatherFXManager)
			{
				WeatherFXManager = GetWorld()->SpawnActor<AQRWeatherFXManager>(WeatherFXManagerClass,
					FVector::ZeroVector, FRotator::ZeroRotator);
			}
		}
	}

	// Auto-bootstrap the procedural world. Fresh boot only — a save
	// defers to HandleLoadComplete so generation can use the SAVED seed.
	const bool bSaveInSlot = SaveSystem && UQRSaveGameSystem::HasAnySave(AutosaveSlotName);
	const bool bResume = SessionSave.Begin(SessionStart, bSaveInSlot);
	QRBoot::Mark(FString::Printf(TEXT("save slot '%s' %s -> %s (%s mode)"), *AutosaveSlotName,
		bSaveInSlot ? TEXT("exists") : TEXT("is empty"),
		bResume ? TEXT("resume after async load") : TEXT("fresh world"),
		bCreativeMode ? TEXT("creative") : TEXT("survival")));

	if (SaveSystem)
	{
		SaveSystem->OnLoadComplete.AddUObject(this, &AQRGameMode::HandleLoadComplete);
		SaveSystem->OnSaveComplete.AddUniqueDynamic(this, &AQRGameMode::HandleSessionWrite);
	}
	// LoadGame can answer synchronously for a missing slot. Set the
	// session state first, shared by both boot paths.
	if (bResume)
	{
		FQRBootScope Boot(TEXT("BeginPlay: request async save load"));
		if (SaveSystem && !SaveToLoad.IsEmpty()) SaveSystem->LoadGame(SaveToLoad);
		else if (SaveSystem) SaveSystem->LoadNewest(AutosaveSlotName);
		else HandleLoadComplete(false, FQRGameSaveData());
	}

	// Loading-screen world build (2026-12-11): the world is built in
	// weighted stages behind the loading screen, a slice per frame
	// (Private/QRGameModeWorldBuild.cpp). A requested load is already in flight or complete, and
	// stage Prepare waits for it. Session timers start at the reveal.
	if (bWorldBuildActive)
	{
		StartWorldBuild(bResume);
		BootBeginPlayEndSeconds = FPlatformTime::Seconds();
		return;
	}

	if (!bResume && bAutoBootstrapWorld && GetWorld())
	{
		FQRBootScope Boot(TEXT("BeginPlay: BeginFreshWorld"));
		BeginFreshWorld();
		AQRSurfaceWake::Begin(GetHostCharacter(), bCrashPodStart, bProloguePlayed, bCreativeMode, false);
	}

	StartSessionTimers();

	// One-shot boot: a loading screen the menu raised has nothing left to
	// wait for. Next tick, once the map load has finished.
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (UQRLoadingScreenSubsystem* LS = UQRLoadingScreenSubsystem::Get(this))
		{
			if (LS->IsLoading()) LS->RequestReveal();
		}
	}));

	// "[QRBoot] first playable frame" once the local pawn is possessed and
	// the world ticks again after this BeginPlay.
	BootBeginPlayEndSeconds = FPlatformTime::Seconds();
	BootFirstFrameChecks    = 0;
	bBootFirstFrameLogged   = false;
	BootFrameTimerHandle = GetWorldTimerManager().SetTimerForNextTick(
		FTimerDelegate::CreateUObject(this, &AQRGameMode::CheckFirstPlayableFrame));
}

void AQRGameMode::StartSessionTimers()
{
	// Survival: UQRMissionQuests::SeekTask decides what comes next, hunts
	// included. Creative mode has no camp that asks for anything, only hunts.
	GetWorldTimerManager().SetTimer(MissionRollTimerHandle,
		FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			// Keep the opening focused on usable tools. Saved missions stay intact.
			if (MissionDirector && bCreativeMode && !HasStarterObjectives()) MissionDirector->RollNewMission();
		}), 120.0f, /*bLoop*/ true, /*FirstDelay*/ 30.0f);

	// Periodic background autosave. Disabled if AutosaveIntervalSeconds
	// is 0 — manual + lifecycle saves still work.
	if (AutosaveIntervalSeconds > 0.0f)
	{
		AutosaveKeeper.Start(GetWorld()->GetTimeSeconds(), AutosaveIntervalSeconds);
		GetWorldTimerManager().SetTimer(AutosaveTimerHandle, this, &AQRGameMode::HandleAutosaveTick, 1.0f, /*bLoop*/ true);
	}
}

void AQRGameMode::CheckFirstPlayableFrame()
{
	BootFrameTimerHandle.Invalidate();
	if (bBootFirstFrameLogged) return;
	UWorld* W = GetWorld();
	if (!W) return;

	APlayerController* LocalPC = nullptr;
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && PC->IsLocalController()) { LocalPC = PC; break; }
	}
	if (LocalPC && LocalPC->GetPawn())
	{
		bBootFirstFrameLogged = true;
		if (SessionSave.IsProtected()) WarnSaveProtected();
		const double Now = FPlatformTime::Seconds();
		QRBoot::Mark(FString::Printf(TEXT("first playable frame: pawn %s possessed by %s -- "
			"%.1f s after InitGame, %.1f s after GameMode BeginPlay ended"),
			*LocalPC->GetPawn()->GetName(), *LocalPC->GetName(),
			Now - BootStartSeconds, Now - BootBeginPlayEndSeconds));
		StartDevPlaytestReport();
		return;
	}

	// Dedicated server / spectator start: no local pawn ever comes. Hard
	// cap so this never re-arms forever.
	constexpr int32 MaxFirstFrameChecks = 600;
	if (++BootFirstFrameChecks >= MaxFirstFrameChecks)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRBoot] no possessed local pawn after %d frames -- "
			"stopped waiting for the first playable frame"), BootFirstFrameChecks);
		QRBoot::Flush();
		return;
	}
	BootFrameTimerHandle = GetWorldTimerManager().SetTimerForNextTick(
		FTimerDelegate::CreateUObject(this, &AQRGameMode::CheckFirstPlayableFrame));
}

void AQRGameMode::BeginFreshWorld()
{
	RollNewGameSeed();
	{
		FQRBootScope Boot(FString::Printf(TEXT("EnsureWorldBootstrapped (fresh, seed %d)"), BootstrapWorldSeed));
		EnsureWorldBootstrapped(BootstrapWorldSeed);
	}
	{
		FQRBootScope Boot(TEXT("PlacePlayerAtSurfaceStart"));
		PlacePlayerAtSurfaceStart();
	}
	{
		FQRBootScope Boot(TEXT("SpawnStarterVillageAtStart (infrastructure + colonists + dog)"));
		SpawnStarterVillageAtStart();
	}
	{
		FQRBootScope Boot(TEXT("SpawnStarterFaunaBurst"));
		SpawnStarterFaunaBurst();
	}

	bStarterKitPending = true;
	if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		FQRBootScope Boot(TEXT("GrantPendingStarterKit"));
		GrantPendingStarterKit(Cast<AQRCharacter>(PC->GetPawn()));
	}
}

void AQRGameMode::GrantPendingStarterKit(AQRCharacter* Player)
{
	if (!bStarterKitPending || !Player || !Player->HasAuthority() || !Player->Inventory) return;
	bStarterKitPending = false;
	GiveStarterKit(Player);
	// Who was made in the main menu, or last time.
	if (Player->LookComp) Player->LookComp->SettleFromMemory();
}

void AQRGameMode::GiveStarterKit(AQRCharacter* Player)
{
	if (!Player || !Player->HasAuthority() || !Player->Inventory) return;
	if (bCreativeMode) return;   // creative has the item browser

	// The crash-survivor kit: one canteen, half full of safe water.
	const UQRItemDefinition* Def = FQRSaveSnapshot::ResolveItemDefinition(FName(TEXT("EQP_CANTEEN")));
	if (!Def)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRGameMode] starter canteen EQP_CANTEEN has no definition -- run qr_seed_items"));
		return;
	}
	UQRItemInstance* Canteen = Player->Inventory->ForceAddByDefinition(Def, 1);
	if (!Canteen) return;
	Canteen->LiquidML    = FMath::Min(500, FMath::Max(Def->LiquidCapacityML, 0));
	Canteen->bLiquidSafe = Canteen->LiquidML > 0;
	Player->Inventory->OnInventoryChanged.Broadcast();   // labels show the water

	// First empty hotbar slot, so it's in reach from the first minute.
	if (UQRHotbarComponent* Bar = Player->Hotbar)
	{
		for (int32 i = 0; i < UQRHotbarComponent::NumSlots; ++i)
		{
			if (Bar->Slots.IsValidIndex(i) && !Bar->Slots[i])
			{
				Bar->AssignSlot(i, Canteen);
				break;
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[QRGameMode] survival starter kit: canteen with %d mL"), Canteen->LiquidML);
}

QRAutosave::FQuiet AQRGameMode::HowQuiet() const
{
	QRAutosave::FQuiet Quiet;
	const UWorld* W = GetWorld();
	const UQRDefenceDirector* Watch = UQRDefenceDirector::Get(this);
	if (Watch && Watch->UnderAttack()) Quiet.Fight = 0.0;
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const AQRCharacter* Who = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		if (!Who) continue;
		Quiet.Fight = FMath::Min(Quiet.Fight, Who->SecondsSinceFight());
		Quiet.Blow = FMath::Min(Quiet.Blow, Who->SecondsSinceHurt());
		if (!Who->Inventory) continue;
		Quiet.Goods = FMath::Min(Quiet.Goods, Who->Inventory->SecondsSinceRequest());
		if (Who->Inventory->GetReachItem()) Quiet.bMidMove = true;
	}
	return Quiet;
}

void AQRGameMode::HandleAutosaveTick()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (!AutosaveKeeper.IsDue(Now)) return;
	const bool bSaid = AutosaveKeeper.WasSaid();
	const QRAutosave::EStep Step = AutosaveKeeper.Step(Now, HowQuiet());
	const auto TellAll = [this](const FText& Line) { if (MissionDirector) MissionDirector->TellAll(Line); };
	if (Step == QRAutosave::EStep::SayItWaits)
	{
		TellAll(NSLOCTEXT("QR", "AutosaveWaits", "The game will save itself when things are calm."));
		return;
	}
	if (Step == QRAutosave::EStep::Nothing) return;
	const bool bInDanger = Step == QRAutosave::EStep::SaveInDanger;
	UE_LOG(LogTemp, Log, TEXT("[QR] Autosave%s"), bInDanger ? TEXT(" (waited long enough)") : TEXT(""));
	if (!SaveNow(/*bAuto*/ true)) AutosaveKeeper.TryAgain(Now, 10.0);
	else if (bSaid) TellAll(NSLOCTEXT("QR", "AutosaveDone", "Saved."));
}

void AQRGameMode::Logout(AController* Exiting)
{
	// Save when a player leaves. A guest's pawn is already destroyed by
	// now; HandleGuestPawnEndPlay took their record a moment ago, and this
	// write puts it on disk in case the host quits next.
	if (APlayerController* Leaving = Cast<APlayerController>(Exiting))
	{
		if (Leaving->IsLocalController() || IsEngineExitRequested())
		{
			// Blocking: this also fires during shutdown, where an async
			// write could still be on a worker when the process exits.
			QuickSaveBlocking();
		}
		else
		{
			// A guest dropping must not freeze the host for a disk write.
			QuickSave();
		}
	}
	Super::Logout(Exiting);
}

void AQRGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	// Cancel the autosave loop so the destroyed game mode doesn't keep
	// pulling on a freed timer manager.
	GetWorldTimerManager().ClearTimer(AutosaveTimerHandle);
	GetWorldTimerManager().ClearTimer(MissionRollTimerHandle);

	// Ended mid world build (PIE stop, quit): stop the pipeline. The save
	// below refuses while bWorldBuildActive (no half-built world on disk).
	// A loading screen we own goes away now, unless a travel raised it.
	GetWorldTimerManager().ClearTimer(WorldBuildTimerHandle);
	if (bWorldBuildActive)
	{
		WBBootStage.End(TEXT("aborted by EndPlay"));
		QRBoot::Mark(FString::Printf(TEXT("world build aborted by EndPlay after %.1f s"),
			FPlatformTime::Seconds() - WBStartSeconds));
		if (UQRLoadingScreenSubsystem* LS = UQRLoadingScreenSubsystem::Get(this))
		{
			if (LS->IsLoading() && !LS->IsTravelInProgress())
			{
				LS->CancelLoading();
			}
		}
	}

	// Autosave on graceful shutdown. Quit / level-travel / PIE-stop
	// all route through EndPlay, so this gives us a single hook that
	// covers every "session is ending" path.
	// Synchronous: the process (or PIE world) can be gone before an async
	// write lands. Quit-to-Desktop / Quit-to-Menu already saved; the 1 s
	// collapse in QuickSaveBlocking turns this into a wait, not a 2nd write.
	GetWorldTimerManager().ClearTimer(BootFrameTimerHandle);
	{
		FQRBootScope Boot(TEXT("GameMode EndPlay save (blocking)"));
		if (Reason != EEndPlayReason::Destroyed)
		{
			QuickSaveBlocking();
		}
		// Finish the write before the menu can inspect the slot.
		if (SaveSystem) SaveSystem->WaitForPendingWrite();
	}
	Super::EndPlay(Reason);
}

void AQRGameMode::HandleSessionWrite(bool bSuccess)
{
	SessionSave.OnWriteComplete(bSuccess);
}

void AQRGameMode::WarnSaveProtected()
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (AQRHUD* HUD = PC ? Cast<AQRHUD>(PC->GetHUD()) : nullptr)
	{
		HUD->PushNotification(FText::FromString(TEXT("Load failed. Saving is disabled to protect your previous game. Return to the menu to retry.")), 15.0f, true);
	}
}

void AQRGameMode::HandleLoadComplete(bool bSuccess, const FQRGameSaveData& Data)
{
	if (!SessionSave.IsReading())
	{
		QRBoot::Mark(TEXT("ignoring late or unsolicited save load result"));
		return;
	}
	const bool bStartup = SessionSave.IsStartupRead();
	const bool bUsable = bSuccess && Data.WorldSeed != 0
		&& Data.SaveVersion <= QRCurrentSaveVersion
		&& Data.WorldGenVersion >= 0 && Data.WorldGenVersion <= UQRWorldGenSubsystem::CurrentWorldGenVersion;
	SessionSave.FinishRead(bUsable);
	if (!bUsable)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QR] Slot '%s' unusable (read=%d seed=%d save=v%d world=v%d). Saving disabled for this session."),
			*AutosaveSlotName, bSuccess ? 1 : 0, Data.WorldSeed, Data.SaveVersion, Data.WorldGenVersion);
		if (bBootFirstFrameLogged) WarnSaveProtected();
		// Only startup skipped its bootstrap. A failed mid-game QuickLoad
		// must never spawn a second village or roll a different seed.
		if (bStartup && !bWorldBuildActive && bAutoBootstrapWorld && GetWorld()) BeginFreshWorld();
		return;
	}

	if (bWorldBuildActive)
	{
		PendingLoadedData = Data;
		QRBoot::Mark(TEXT("save load OK -- handed to the world build"));
		return;
	}

	FQRBootScope Boot(TEXT("HandleLoadComplete (resume)"));
	PendingLoadedData = Data;

	// v9: Continue keeps the game's mode (pre-v9 saves migrate to creative).
	SetCreativeMode(Data.bCreativeMode);
	SetDifficulty(Data.Difficulty);

	// Resuming skipped the BeginPlay world bootstrap on purpose — we
	// needed the SAVED seed first. Regenerate/populate the deterministic
	// world now (granular: a level-saved seed actor no longer blocks the
	// POI/fauna population pass), at the size the save was made with.
	//
	// The looted registry goes in FIRST: regeneration re-runs every
	// wreck's PopulateLoot, which skips wrecks the registry already
	// holds. Imported after (the old order), every load re-scattered
	// every wreck's loot on top of what the player had left lying there.
	// v3 saves never recorded ground items, so they keep the old order
	// one last time: the wrecks re-scatter rather than the player losing
	// loot they hadn't picked up. Their next save is v4.
	UWorld* W = GetWorld();
	UQRLootedRegistry* Looted = W ? W->GetSubsystem<UQRLootedRegistry>() : nullptr;
	if (Looted && Data.bWorldItemsCaptured)
	{
		Looted->ImportLootedIds(Data.LootedContainerIds);
	}
	if (bAutoBootstrapWorld && W)
	{
		// v7: rebuild with the worldgen version the save was made with
		// (0 for v6-and-older saves = the legacy world they were played on).
		FQRBootScope BootWorld(FString::Printf(TEXT("EnsureWorldBootstrapped (resume, seed %d)"), Data.WorldSeed));
		EnsureWorldBootstrapped(Data.WorldSeed, Data.WorldMapSizeKm, Data.WorldCellSizeMeters,
			Data.WorldGenVersion);
		ComputeSurfaceStart();   // respawn / dog anchor; the pawn goes to its saved spot
	}
	RestoreSavedWorldState(Data);

	// Otherwise AQRCharacter::BeginPlay consumes the pending snapshot.
	if (AQRCharacter* Player = GetHostCharacter()) ApplyLoadedDataToPlayer(Player);
}

void AQRGameMode::RestoreSavedWorldState(const FQRGameSaveData& Data)
{
	UWorld* W = GetWorld();
	UQRLootedRegistry* Looted = W ? W->GetSubsystem<UQRLootedRegistry>() : nullptr;

	// v7: per-site remnant study cooldowns (sites exist now); v16: all else
	// about them.
	if (W)
	{
		for (TActorIterator<AQRRemnantSite> It(W); It; ++It)
		{
			if (const float* H = Data.RemnantLastStudyHours.Find(It->SiteId))
			{
				It->LastStudyGameHour = *H;
			}
			for (const FQRRemnantSaveData& Row : Data.Remnants) if (Row.Id == It->SiteId) It->Restore(Row);
		}
		TArray<AQRCave*> Caves;
		AQRCave::All(W, Caves);
		for (AQRCave* Cave : Caves)
			for (const FQRCaveSaveData& Row : Data.Caves) if (Row.Id == Cave->SiteId()) Cave->Restore(Row);
	}
	if (Looted && !Data.bWorldItemsCaptured)
	{
		Looted->ImportLootedIds(Data.LootedContainerIds);
	}
	if (W && Data.bWorldItemsCaptured)
	{
		RestoreWorldItems(W, Data.WorldItems);
	}
	// Camps made by people who left this colony stand again before the camps'
	// numbers are put back: they are in the same list.
	if (UQRLegacyDirector* Legacy = UQRLegacyDirector::Get(this)) Legacy->Restore(Data.Legacy);
	if (UQRCampMoves* Moves = UQRCampMoves::Get(this)) Moves->Restore(Data.CampMoves);
	if (UQRCampLife* CampLife = UQRCampLife::Get(this)) CampLife->Restore(Data.CampLife);
	if (UQRCaptiveDirector* Captives = UQRCaptiveDirector::Get(this)) Captives->Restore(Data.Captives);
	if (UQRRouteDirector* Rounds = UQRRouteDirector::Get(this)) Rounds->Restore(Data.Routes);
	if (W && Data.FactionCamps.Num() > 0)
	{
		RestoreCamps(W, Data.FactionCamps);
	}

	// Restore world-level state that doesn't need a player pawn.
	WorldTimeSeconds      = Data.WorldTimeSeconds;
	DayNumber             = FMath::Max(1, Data.DayNumber);
	if (Weather) Weather->Restore(Data.Weather);   // v16
	if (UQRPredatorDirector* Hunters = UQRPredatorDirector::Get(this)) Hunters->Restore(Data.Predators);
	CompletedMissionIds   = Data.CompletedMissionIds;
	ActiveMissionIds      = Data.ActiveMissionIds;
	// SetColonyMorale moves the living records too; a bare field write was
	// snapped back by the next RecalculateColonyStats average.
	FQRSaveSnapshot::ApplyColony(ColonyState,Data);
	FQRSaveSnapshot::ApplyWorkOrders(WorkOrders,Data);
	if (MissionDirector) FQRSaveSnapshot::ApplyDirectives(MissionDirector->DirectiveStates,Data);
	if (MissionDirector) MissionDirector->ApplyStory(Data);
	if (UQRMissionQuests* Quests = UQRMissionQuests::Get(this)) Quests->Apply(Data.Quests);
	if (ColonyLeader)
	{
		if (const FQRLeaderSaveData* LD = Data.LeaderStates.Find(static_cast<uint8>(ColonyLeader->LeaderType)))
		{
			FQRSaveSnapshot::ApplyLeader(ColonyLeader, *LD);
		}
	}

	// Harvested / partly gathered nodes. After WorldTimeSeconds: regrowth
	// is stored as hours left and re-anchored on the restored clock. Herds
	// come back on the same clock.
	if (W)
	{
		TArray<FQRFaunaCellRecord> Hunted;
		Hunted.Reserve(Data.FaunaCells.Num());
		for (const FQRFaunaCellSave& S : Data.FaunaCells)
		{
			FQRFaunaCellRecord& R = Hunted.AddDefaulted_GetRef();
			R.X = S.X; R.Y = S.Y; R.Slot = S.Slot; R.Lost = S.Lost; R.AtHour = S.AtHour; R.Taken = S.Taken;
		}
		AQRFaunaStreamer::Restore(W, Hunted);
		AQRFaunaStreamer::RestoreMilked(W, Data.Milked);
		AQRFaunaStreamer::RestoreHerds(W, Data.Herds);
		for (TActorIterator<AQRResourceStreamer> It(W); It; ++It)
		{
			It->ApplyChunkDeltas(Data.ChunkDeltas);
			break;
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[QR] Loaded save '%s' (Day %d, %.0fs)"),
		*AutosaveSlotName, DayNumber, WorldTimeSeconds);
}

void AQRGameMode::ApplyLoadedDataToPlayer(AQRCharacter* Player)
{
	if (!SessionSave.HasSnapshot() || !Player) return;
	FQRBootScope Boot(TEXT("ApplyLoadedDataToPlayer"));

	// Survival vitals + active injuries — a fracture survives a reload
	// instead of healing for free.
	FQRSaveSnapshot::ApplySurvival(Player->Survival, PendingLoadedData.PlayerData);

	// ForceAddByDefinition broadcasts item discoveries during restore. Load
	// research first so those Field Notes survive even on pre-v10 saves.
	FQRSaveSnapshot::ApplyResearch(Research, PendingLoadedData.ResearchData);

	// A load into a running game: empty the quick bar first. The restore
	// below removes and adds items one at a time, and a bar still pointing
	// at the old ones would refill its slots and put an item in hand that
	// the save had stowed. RestoreHotbar writes the saved bar at the end.
	if (UQRHotbarComponent* Bar = Player->Hotbar)
	{
		for (TObjectPtr<UQRItemInstance>& BarSlot : Bar->Slots) BarSlot = nullptr;
		Bar->RestoreActiveSlot(-1, /*bSyncHand*/ false);
	}

	// A load into a running game (QR_Load) must not count the saved pack as
	// picked up, so today's missions go first. One still active would also
	// refuse to start again below, and ones begun after the save would
	// linger. Leader directives are not saved and stay; they count stores,
	// not pickups.
	if (MissionDirector && bQuickLoadInFlight)
	{
		MissionDirector->ActiveMissions.RemoveAll([](const FQRActiveMission& Stale) { return !Stale.bDirective; });
	}

	// Inventory — full restore: grid placement, equipped armour/containers,
	// hand + offhand, durability/spoil. The snapshot library also resolves
	// item definitions through the asset registry, so defs seeded into
	// nested buckets (Items/Weapons, Items/Containers, ...) restore too —
	// the old root-path LoadObject silently dropped all of those.
	FQRSaveSnapshot::ApplyInventory(Player->Inventory, PendingLoadedData.PlayerInventory);

	// In-flight procedural missions resume with their saved progress.
	if (MissionDirector)
	{
		for (const TPair<FName, int32>& Pair : PendingLoadedData.DirectorMissionProgress)
		{
			if (MissionDirector->StartMissionById(Pair.Key))
			{
				for (FQRActiveMission& M : MissionDirector->ActiveMissions)
				{
					if (M.MissionId == Pair.Key)
					{
						// v8: the saved target wins over the template's.
						if (const FName* T = PendingLoadedData.DirectorMissionTargets.Find(Pair.Key))
						{
							if (!T->IsNone()) M.TargetId = *T;
						}
						if (const int32* Q = PendingLoadedData.DirectorMissionQuantities.Find(Pair.Key))
						{
							if (*Q > 0) M.TargetQuantity = *Q;
						}
						M.CurrentProgress = FMath::Clamp(Pair.Value, 0, M.TargetQuantity);
						// v16: time already spent on the board. Older saves start the clock now.
						if (const float* Age = PendingLoadedData.DirectorMissionAgeHours.Find(Pair.Key))
						{
							M.AgeHours = FMath::Max(0.0f, *Age);
						}
						break;
					}
				}
			}
		}
	}

	// World-state restore: codex keeps its discovery history and the
	// placed base comes back. (The looted registry is imported in
	// HandleLoadComplete, before world regeneration -- see there.)
	if (UWorld* W = GetWorld())
	{
		if (UQRCodexSubsystem* Codex = W->GetSubsystem<UQRCodexSubsystem>())
		{
			Codex->ImportEntries(PendingLoadedData.CodexEntries);
		}
		if (UQRFoodLore* Lore = UQRFoodLore::Get(this)) Lore->Restore(PendingLoadedData.FoodKnowledge);
		{
			// Run UNCONDITIONALLY — RestoreFromSave owns the teardown of
			// existing tagged pieces, so a zero-piece save must still
			// clear the world (the old >0 gate duplicated pieces when a
			// pieceless save loaded mid-session). Unresolvable entries
			// are carried forward so the next autosave keeps them.
			UDataTable* Catalog = (Player->Build) ? Player->Build->PieceCatalog.Get() : nullptr;
			if (!Catalog) Catalog = UQRBuildModeComponent::LoadDefaultPieceCatalog();
			const int32 N = UQRBuildModeComponent::RestoreFromSave(
				W, Catalog, PendingLoadedData.ColonyBuildables, &UnrestoredBuildables);
			UE_LOG(LogTemp, Log, TEXT("[QR] Restored %d/%d build pieces (%d carried forward)"),
				N, PendingLoadedData.ColonyBuildables.Num(), UnrestoredBuildables.Num());

			// The beds exist again: give them back their contamination state.
			TArray<FQRPlotHygieneSaveData> Beds;
			FQRSaveSnapshot::ApplyPlotHygiene(Beds, PendingLoadedData);
			AQRFarmPlotActor::ApplyAll(W, Beds);

			// Kept animals (v16). Whatever is kept in the world now, by the
			// same measure the save uses, belongs to the session being replaced.
			TArray<AActor*> OldMounts;
			for (TActorIterator<AQRWildlifeBase> It(W); It; ++It)
			{
				const UQRMountHusbandryComponent* Care = It->FindComponentByClass<UQRMountHusbandryComponent>();
				if (Care && Care->IsKept()) OldMounts.Add(*It);
			}
			for (AActor* A : OldMounts) A->Destroy();
			const TArray<FQRMountSaveData>& Mounts = PendingLoadedData.TamedMounts;
			const int32 Kept = UQRMountHusbandryComponent::RestoreTamed(W, Mounts);
			if (Mounts.Num() > 0)
			{
				UE_LOG(LogTemp, Log, TEXT("[QR] Restored %d/%d kept animals"), Kept, Mounts.Num());
			}
			AQRDragSled::RestoreAll(W, PendingLoadedData.Sleds);   // hauling sleds and their loads (v16)
			AQRCarcassSite::RestoreAll(W, PendingLoadedData.Carcasses);
		}

		// Saves from before v6 never had starter infrastructure (depot,
		// farm plots, weapon rack). Give the colony its kit once; the next
		// save records bColonyInfraSeeded so it isn't placed twice.
		const bool bSeedInfraNow = !PendingLoadedData.bColonyInfraSeeded;
		if (bSeedInfraNow)
		{
			SpawnColonyInfrastructure();
		}
		else if (!PendingLoadedData.bStarterWorkbenchSeeded)
		{
			// Saves from before v8 have the depot and plots but no Camp
			// Workbench (crafting is station-gated since slice 6) and none
			// of the reference parts the first research needs.
			SpawnStarterWorkbench();
			const FVector Start = GetStartAnchor();
			AQRDepotActor* Nearest = nullptr;
			double BestD2 = TNumericLimits<double>::Max();
			for (TActorIterator<AQRDepotActor> It(W); It; ++It)
			{
				const double D2 = FVector::DistSquared2D(It->GetActorLocation(), Start);
				if (D2 < BestD2) { BestD2 = D2; Nearest = *It; }
			}
			StockStarterResearchKit(Nearest);
		}

		// Despawn any AQRNPCActor that's still in the level from the
		// fresh load, then respawn from the save. Without the wipe,
		// loading mid-session would double the village.
		TArray<AActor*> ToKill;
		for (TActorIterator<AQRNPCActor> It(W); It; ++It) ToKill.Add(*It);
		for (AActor* A : ToKill) A->Destroy();

		for (const FQRNPCSaveData& N : PendingLoadedData.NPCActors)
		{
			UClass* Cls = AQRNPCActor::StaticClass();
			if (!N.NPCClassPath.IsEmpty())
			{
				if (UClass* Loaded = LoadObject<UClass>(nullptr, *N.NPCClassPath))
				{
					Cls = Loaded;
				}
			}
			// Deferred spawn (as the starter village does): the role must be
			// set BEFORE BeginPlay, which is where a Hauler gets its hauler
			// component -- set after, a loaded hauler never hauled again.
			const FTransform Xform(N.Rotation, N.Location);
			AQRNPCActor* NPC = W->SpawnActorDeferred<AQRNPCActor>(Cls, Xform, nullptr, nullptr,
				ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
			if (!NPC) continue;
			NPC->DisplayName = N.DisplayName;
			// v14: the same face and clothes as before the save. Before
			// FinishSpawning so BeginPlay dresses the saved look.
			{
				FQRNPCAppearance Look;
				if (FQRSaveSnapshot::ApplyAppearance(Look.Preset, Look.Seed, Look.BodyType, N))
				{
					NPC->SetAppearance(Look);
				}
			}
			if (AQRNPCColonist* Col = Cast<AQRNPCColonist>(NPC))
			{
				FQRSaveSnapshot::ApplyCareer(Col->ColonistRole,Col->Career,N);
				// v10: before BeginPlay, so a stranger never gets a registry
				// record or a hauler kit.
				Col->bRecruited = N.bRecruited;
				Col->Rapport    = N.Rapport;
				Col->Need       = static_cast<EQRSurvivorNeed>(N.SurvivorNeed);
				Col->bNeedMet   = N.bNeedMet;
				Col->SavedMorale = N.Morale;   // v16; negative = colony average
				Col->CropContam    = FMath::Clamp(N.CropContam, 0.0f, 3.0f);
				Col->WashHoursLeft = FMath::Clamp(N.WashHours, 0.0f, 48.0f);
			}
			NPC->FinishSpawning(Xform);
			FQRSaveSnapshot::ApplyWounds(NPC->Survival, N);   // v16
			if (!N.WorkPack.Items.IsEmpty() && NPC->IsA<AQRNPCColonist>())
				FQRSaveSnapshot::ApplyInventory(NPC->FindComponentByClass<UQRInventoryComponent>(),N.WorkPack);
#if WITH_EDITOR
			if (!N.ActorLabel.IsEmpty()) NPC->SetActorLabel(N.ActorLabel);
#endif
			// After FinishSpawning: AQRNPCColonist::BeginPlay assigns a
			// default work post, which would overwrite the saved one.
			if (UQRNPCBrainComponent* Brain = NPC->Brain)
			{
				Brain->HomePosition     = N.HomePosition;
				Brain->AssignedWorkPost = N.AssignedWorkPost;
				Brain->AssignedBed      = N.AssignedBed;
				Brain->State            = static_cast<EQRNPCBrainState>(N.BrainState);
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[QR] Restored %d NPC actors"),
			PendingLoadedData.NPCActors.Num());

		// The restored colonists carry their saved (pre-infrastructure)
		// work posts: farmers re-aim at the new plots.
		if (bSeedInfraNow)
		{
			RefreshColonistWorkPosts();
		}

		// v16: every sheet, the map board, and the scouts who are out. After
		// the villagers: a scout who is away has to be found first.
		if (UQRMapDirector* Maps = W->GetSubsystem<UQRMapDirector>()) Maps->Apply(PendingLoadedData.Map);
	}

	// Identity (name + pronouns + voice profile) and look. A file from before
	// the look was kept takes the one chosen last on this computer.
	Player->PlayerIdentity = PendingLoadedData.PlayerIdentity;
	if (UQRLookComponent* Look = Player->LookComp)
	{
		if (PendingLoadedData.bPlayerLookChosen) Look->Settle(PendingLoadedData.PlayerAppearance, PendingLoadedData.PlayerIdentity);
		else Look->SettleFromMemory();
	}

	// Hotbar rebinding (v3) -- after the inventory restore above.
	RestoreHotbar(Player);

	// Move the pawn to the saved location if non-zero. Avoids zeroing
	// out a freshly-spawned PlayerStart when there's no saved transform.
	const FVector& SavedLoc = PendingLoadedData.PlayerData.WorldLocation;
	if (!SavedLoc.IsNearlyZero())
	{
		AQRCave::MakeSure(GetWorld(), SavedLoc);
		Player->SetActorLocation(SavedLoc);
	}
	else if (bHasSurfaceStart)
	{
		Player->SetActorLocation(SurfaceStartLocation);
	}

	// Wait for the restored player position before choosing a safe spot for
	// the dog, which may be far from the village. One that was on guard, or
	// knocked down, goes back to where it was.
	EnsureColonyDog();
	AQRWildlife_ColonyDog::Restore(GetWorld(), PendingLoadedData.Dog);

	// Co-op guests: the save's records replace the session's, and anyone
	// already connected (a load into a running game) gets theirs now.
	GuestRecords.Reset();
	for (const FQRGuestSaveData& Record : PendingLoadedData.GuestPlayers)
	{
		if (!Record.PlayerKey.IsEmpty()) GuestRecords.Add(Record.PlayerKey, Record);
	}
	GuestVisits.Reset();
	GuestPawnKeys.Reset();
	if (!bWorldBuildActive) WelcomeConnectedGuests();
	bQuickLoadInFlight = false;

	// One-shot: without clearing, every later authoritative pawn BeginPlay
	// (respawns, co-op joins) re-applied this stale snapshot.
	SessionSave.AppliedToPlayer();

	UE_LOG(LogTemp, Log, TEXT("[QR] Applied save snapshot to player pawn '%s'"), *Player->GetName());
}

void AQRGameMode::RestoreHotbar(AQRCharacter* Player)
{
	RestoreHotbarFrom(Player, PendingLoadedData.HotbarSlotItemIds,
		PendingLoadedData.HotbarSlotGuids, PendingLoadedData.HotbarActiveSlot);
}

void AQRGameMode::RestoreHotbarFrom(AQRCharacter* Player, const TArray<FName>& Ids,
	const TArray<FGuid>& Guids, int32 WantActive)
{
	UQRHotbarComponent*    HB  = Player ? Player->Hotbar.Get() : nullptr;
	UQRInventoryComponent* Inv = Player ? Player->Inventory.Get() : nullptr;
	if (!HB || !Inv || Ids.Num() == 0) return;

	auto Matches = [](const UQRItemInstance* I, FName Id)
	{
		return I && I->IsValid() && I->Definition && I->Definition->ItemId == Id;
	};

	const int32 N = FMath::Min(HB->Slots.Num(), Ids.Num());
	TArray<UQRItemInstance*> Bound;
	Bound.Init(nullptr, HB->Slots.Num());
	TSet<UQRItemInstance*> Claimed;
	UQRItemInstance* const Hand = Inv->HandSlot.Get();
	UQRItemInstance* const Off  = Inv->OffhandSlot.Get();

	// 0. v15: the exact item each slot held, by instance GUID (hand,
	//    offhand, then the grids). Slots it can't find fall through to the
	//    id match below (pre-v15 saves, or an item that is gone).
	if (Guids.Num() > 0)
	{
		TMap<FGuid, UQRItemInstance*> ByGuid;
		auto Index = [&ByGuid](UQRItemInstance* I)
		{
			if (I && I->IsValid() && I->InstanceGuid.IsValid() && !ByGuid.Contains(I->InstanceGuid))
				ByGuid.Add(I->InstanceGuid, I);
		};
		Index(Hand);
		Index(Off);
		for (UQRItemInstance* Inst : Inv->Items) Index(Inst);
		for (int32 i = 0; i < FMath::Min(N, Guids.Num()); ++i)
		{
			if (!Guids[i].IsValid()) continue;
			UQRItemInstance** Found = ByGuid.Find(Guids[i]);
			if (Found && *Found && !Claimed.Contains(*Found) && Matches(*Found, Ids[i]))
			{
				Bound[i] = *Found;
				Claimed.Add(*Found);
			}
		}
	}

	// 1. The active slot claims the HAND instance first. ApplyInventory
	//    puts the held item in HandSlot, outside Items -- matching only
	//    against Items bound the active slot to a second stack (or to
	//    nothing), and the old SelectSlot then swapped the hand to it.
	if (WantActive >= 0 && WantActive < N && !Bound[WantActive] && !Claimed.Contains(Hand)
		&& Matches(Hand, Ids[WantActive]))
	{
		Bound[WantActive] = Hand;
		Claimed.Add(Hand);
	}

	// 2. Every other slot: first unclaimed grid instance with the id (so
	//    two stacks fill two slots), then the hand / offhand if unclaimed.
	for (int32 i = 0; i < N; ++i)
	{
		if (Bound[i] || Ids[i].IsNone()) continue;
		auto TryClaim = [&](UQRItemInstance* Inst) -> bool
		{
			if (!Matches(Inst, Ids[i]) || Claimed.Contains(Inst)) return false;
			Bound[i] = Inst;
			Claimed.Add(Inst);
			return true;
		};
		bool bFound = false;
		for (UQRItemInstance* Inst : Inv->Items)
		{
			if (TryClaim(Inst)) { bFound = true; break; }
		}
		if (!bFound && !TryClaim(Hand)) TryClaim(Off);
	}

	// 3. Write the slots without AssignSlot (it re-equips when the index
	//    is the CURRENT active one, which on a mid-session reload is stale).
	for (int32 i = 0; i < HB->Slots.Num(); ++i)
	{
		HB->Slots[i] = Bound[i];
		HB->OnSlotChanged.Broadcast(i, Bound[i]);
	}

	// 4. Set the active index directly -- SelectSlot toggles, so a re-
	//    select of the restored index emptied the hands. Only sync the
	//    hand when the active slot actually bound; otherwise leave the
	//    restored hand item where ApplyInventory put it.
	const bool bActiveBound = Bound.IsValidIndex(WantActive) && Bound[WantActive] != nullptr;
	HB->RestoreActiveSlot(bActiveBound ? WantActive : -1, /*bSyncHand*/ bActiveBound);
}

void AQRGameMode::CaptureWorldItems(UWorld* W, TArray<FQRWorldItemSaveData>& Out) const
{
	Out.Reset();
	if (!W) return;
	for (TActorIterator<AQRWorldItem> It(W); It; ++It)
	{
		AQRWorldItem* WI = *It;
		if (!IsValid(WI)) continue;
		if (WI->ItemId.IsNone() || WI->Quantity <= 0) continue;

		FQRWorldItemSaveData S;
		S.Item.ItemId   = WI->ItemId;
		S.Item.Quantity = WI->Quantity;
		S.bHasInstanceState = WI->bHasInstanceState;
		if (WI->bHasInstanceState)
		{
			S.Item.Durability     = WI->Durability;
			S.Item.SpoilProgress  = WI->SpoilProgress;
			S.Item.EdibilityState = WI->EdibilityState;
			S.Item.LiquidML       = WI->LiquidML;        // v9
			S.Item.bLiquidSafe    = WI->bLiquidSafe;
			S.Item.LoadedRounds   = WI->LoadedRounds;
			S.Item.FittedParts    = WI->FittedParts;     // v16
			S.Item.bJammed        = WI->bJammed;
		}
		S.Location = WI->GetActorLocation();
		S.Rotation = WI->GetActorRotation();
		if (WI->GetClass() != AQRWorldItem::StaticClass())
		{
			S.ClassPath = WI->GetClass()->GetPathName();
		}
		S.bWreckLoot = WI->bWreckLoot;   // v16
		Out.Add(MoveTemp(S));
	}
	if (const UQRDefenceDirector* Raids = UQRDefenceDirector::Get(this)) Raids->CaptureSacks(Out);
	AQRCraftingBench::CaptureLevelBenches(W, Out);
}

void AQRGameMode::RestoreWorldItems(UWorld* W, const TArray<FQRWorldItemSaveData>& Items)
{
	if (!W) return;

	// The save is the truth for ground items: clear what regeneration or
	// the level put down, then respawn the saved set. Without the wipe a
	// mid-session QuickLoad doubled every item on the ground.
	TArray<AQRWorldItem*> ToKill;
	for (TActorIterator<AQRWorldItem> It(W); It; ++It)
		ToKill.Add(*It);
	for (AQRWorldItem* A : ToKill) A->Destroy();
	AQRCraftingBench::ClearLevelBenches(W);

	int32 Restored = 0;
	for (const FQRWorldItemSaveData& S : Items)
	{
		UQRItemDefinition* Def = FQRSaveSnapshot::ResolveItemDefinition(S.Item.ItemId);
		if (!Def)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QR] ground item '%s' has no definition -- dropped"),
				*S.Item.ItemId.ToString());
			continue;
		}
		UClass* Cls = AQRWorldItem::StaticClass();
		if (!S.ClassPath.IsEmpty())
		{
			UClass* Loaded = LoadObject<UClass>(nullptr, *S.ClassPath);
			if (Loaded && Loaded->IsChildOf(AQRWorldItem::StaticClass())) Cls = Loaded;
		}
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AQRWorldItem* WI = W->SpawnActor<AQRWorldItem>(Cls, S.Location, S.Rotation, P);
		if (!WI) continue;
		WI->InitializeFrom(Def, S.Item.Quantity);
		WI->bWreckLoot = S.bWreckLoot;
		// Exactly where it lay. A fresh item drops to the ground below it, and
		// the floor this one was on is only built later in the load.
		WI->SetActorLocationAndRotation(S.Location, S.Rotation, /*bSweep*/ false, nullptr, ETeleportType::TeleportPhysics);
		if (S.bHasInstanceState)
		{
			WI->bHasInstanceState = true;
			WI->Durability        = S.Item.Durability;
			WI->SpoilProgress     = S.Item.SpoilProgress;
			WI->EdibilityState    = S.Item.EdibilityState;
			WI->LiquidML          = S.Item.LiquidML;
			WI->bLiquidSafe       = S.Item.bLiquidSafe;
			WI->LoadedRounds      = S.Item.LoadedRounds;
			WI->FittedParts       = S.Item.FittedParts;
			WI->bJammed           = S.Item.bJammed;
		}
		++Restored;
	}
	UE_LOG(LogTemp, Log, TEXT("[QR] Restored %d/%d ground items (%d cleared)"),
		Restored, Items.Num(), ToKill.Num());

	// A tool-gated wreck breached after the save just lost its scatter
	// (registry reset + ground wiped): re-lock it so it can be breached
	// again. Wrecks breached before the save are in the registry and
	// their loot came back above.
	for (TActorIterator<AQRCrashSiteActor> It(W); It; ++It)
	{
		It->RearmIfNotLooted();
	}
}

void AQRGameMode::CaptureCamps(UWorld* W, TArray<FQRCampSaveData>& Out) const
{
	Out.Reset();
	if (!W) return;
	for (TActorIterator<AQRFactionCamp> It(W); It; ++It)
	{
		const UQRCampSimComponent* Sim = It->Sim;
		if (!Sim || Sim->CampId.IsNone()) continue;
		float PopFrac = 0.0f;
		const FQRCampState St = Sim->CaptureStateForSave(PopFrac);
		FQRCampSaveData C;
		C.CampId               = Sim->CampId;
		C.Population           = St.Population;
		C.MilitaryStrength     = St.MilitaryStrength;
		C.Resources            = St.Resources;
		C.Hostility            = St.Hostility;
		C.HoursSinceLastRaid   = St.HoursSinceLastRaid;
		C.HoursSinceLastDefeat = St.HoursSinceLastDefeat;
		C.SuccessfulRaids      = St.SuccessfulRaids;
		C.NextRaidSerial       = St.NextRaidSerial;
		C.LastCreditedSerial   = St.LastCreditedSerial;
		C.PopulationFraction   = PopFrac;
		C.bLeaderDead          = !It->IsLeaderAlive();
		It->CaptureNeighbour(C);
		Out.Add(C);
	}
}

void AQRGameMode::RestoreCamps(UWorld* W, const TArray<FQRCampSaveData>& Camps)
{
	if (!W) return;
	TMap<FName, const FQRCampSaveData*> ById;
	for (const FQRCampSaveData& C : Camps) ById.Add(C.CampId, &C);

	int32 Matched = 0;
	for (TActorIterator<AQRFactionCamp> It(W); It; ++It)
	{
		UQRCampSimComponent* Sim = It->Sim;
		if (!Sim) continue;
		const FQRCampSaveData* const* Found = ById.Find(Sim->CampId);
		if (!Found) continue;
		const FQRCampSaveData& C = **Found;
		FQRCampState St;
		St.Population           = C.Population;
		St.MilitaryStrength     = C.MilitaryStrength;
		St.Resources            = C.Resources;
		St.Hostility            = C.Hostility;
		St.HoursSinceLastRaid   = C.HoursSinceLastRaid;
		St.HoursSinceLastDefeat = C.HoursSinceLastDefeat;
		St.SuccessfulRaids      = C.SuccessfulRaids;
		St.NextRaidSerial       = C.NextRaidSerial;
		St.LastCreditedSerial   = C.LastCreditedSerial;
		Sim->RestoreSavedState(St, C.PopulationFraction);
		It->RestoreLeader(!C.bLeaderDead);
		It->RestoreNeighbour(C);
		++Matched;
	}
	UE_LOG(LogTemp, Log, TEXT("[QR] Restored %d/%d faction camps"), Matched, Camps.Num());
}

void AQRGameMode::QR_Save() { QuickSave(); }
void AQRGameMode::QR_Load() { QuickLoad(); }

void AQRGameMode::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Co-op: tell clients what they cannot see without a game mode. Runs
	// during the build too, so a guest's loading screen knows to wait.
	PublishSessionToClients();

	// Behind the loading screen the world is still being built: no clock,
	// camp sims, leader, husbandry or farms until the reveal.
	if (bWorldBuildActive) return;

	// Normal frames age inventory on its own tick. Apply only the skipped
	// hours here, including loaded storage and held food, once per skip.
	if (PendingTimeSkipSeconds>0.f)
	{
		const float SkippedHours=PendingTimeSkipSeconds*24.f/FMath::Max(DayLengthRealSeconds,1.f);
		// First the power: how cold a store stays decides how its food ages.
		if (UQRPowerGridSubsystem* Grid=UQRPowerGridSubsystem::Get(this)) Grid->PassHours(GetTotalGameHours(),SkippedHours);
		for (TObjectIterator<UQRInventoryComponent> It; It; ++It)
			if (IsValid(*It) && It->IsRegistered() && It->GetWorld()==GetWorld())
				It->AdvanceFoodByHours(SkippedHours);
	}
	const float SimDelta = DeltaTime + PendingTimeSkipSeconds;
	PendingTimeSkipSeconds = 0.0f;

	WorldTimeSeconds += SimDelta;
	if (AQRGameState* ClockState = GetGameState<AQRGameState>())
	{
		// A start point, not the time: replicates only after a skip or load.
		ClockState->ServerSyncClock(WorldTimeSeconds, FMath::Max(DayLengthRealSeconds, 1.0f), /*bForce*/ false);
	}

	// Guard the divisor — a 0 typed into the editor (or a cheat) would be a
	// division-by-zero crash on the very next tick.
	DayLengthRealSeconds = FMath::Max(DayLengthRealSeconds, 1.0f);

	// Convert real-seconds elapsed into game-hours for time-driven subsystems
	const float GameHoursElapsed = SimDelta * 24.0f / DayLengthRealSeconds;
	if (Weather)           Weather->AdvanceByHours(GameHoursElapsed);
	if (VanguardConcordat) VanguardConcordat->AdvanceTime(GameHoursElapsed);

	// Each AI camp ticks its own sim — grand-strategy style. Camps
	// grow population, train military, accumulate hostility, and
	// launch raids independently. The Concordat above is the mega-
	// faction special-case; these are the regular satellite camps.
	// Camp sims and the colony leader run at 1 Hz on the accumulated
	// game hours: their raid checks, depot walks and colonist scans were
	// running every frame. A time-skip flushes immediately.
	SlowSimHours   += GameHoursElapsed;
	SlowSimSeconds += SimDelta;
	if (SlowSimSeconds >= 1.0f)
	{
		const float SlowHours = SlowSimHours;
		AQRNPCColonist::AdvanceTeams(GetWorld(),SlowHours,SlowSimSeconds);
		SlowSimHours   = 0.0f;
		SlowSimSeconds = 0.0f;

		for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
		{
			if (AQRFactionCamp* Camp = *It)
			{
				if (Camp->Sim) Camp->Sim->AdvanceGameHours(SlowHours);
			}
		}

		// Colony leader clock + food blocker (S4-G2).
		TickColonyLeader(SlowHours);
	}

	if (UQRPenDirector* Pens = UQRPenDirector::Get(this)) Pens->PassHours(GameHoursElapsed);
	if (UQRCampLife* CampLife = UQRCampLife::Get(this)) CampLife->PassHours(GameHoursElapsed);
	// Drive mount husbandry on every tameable animal — taming days
	// advance, stress decays, panic fires. Iterates the components
	// themselves (class-hash lookup) instead of every actor in the world
	// with a FindComponentByClass each. TObjectIterator spans all worlds
	// (the editor world too, in PIE), hence the world + template filter.
	UWorld* const ThisWorld = GetWorld();
	for (TObjectIterator<UQRMountHusbandryComponent> It; It; ++It)
	{
		UQRMountHusbandryComponent* H = *It;
		if (!IsValid(H) || H->IsTemplate() || H->GetWorld() != ThisWorld) continue;
		H->TickGameHours(GameHoursElapsed);
	}

	// Advance every farm plot's grow cycle + run the cross-contam
	// mutation roll.
	for (TActorIterator<AQRFarmPlotActor> It(GetWorld()); It; ++It)
	{
		if (AQRFarmPlotActor* Plot = *It)
		{
			Plot->TickGameHours(GameHoursElapsed);
		}
	}

	const bool bWasNight = bIsNight;
	bIsNight = QRWorldClock::IsNight(GetDayProgress());

	// Day rollover
	const int32 NewDay = QRWorldClock::DayNumber(WorldTimeSeconds, DayLengthRealSeconds);
	if (NewDay != DayNumber)
	{
		// A time skip can cross several days; a stale save pair can't
		// eat a week of food at once.
		const int32 DaysPassed = FMath::Clamp(NewDay - DayNumber, 0, 7);
		DayNumber = NewDay;
		if (DaysPassed > 0) ConsumeDailyRations(DaysPassed);
		RationShare = 1.0f;
		if (UQRCampLife* CampLife = UQRCampLife::Get(this)) CampLife->DayPassed(DaysPassed);
		OnDayStarted(DayNumber);
	}

	// Night transition
	if (bIsNight != bWasNight)
	{
		if (bIsNight) OnNightStarted();
	}
}

int32 AQRGameMode::GetStartingNPCCount() const
{
	// QRFindRules.h; UQRCampLife brings the starter village to it after the first day.
	return QRFind::Starters(const_cast<AQRGameMode*>(this)->GetNumPlayers());   // the engine's is not const
}

void AQRGameMode::PublishSessionToClients()
{
	AQRGameState* State = GetGameState<AQRGameState>();
	if (!State) return;
	State->ServerSetWorldReady(!bWorldBuildActive);
	// Tick does this once the clock runs. Behind the loading screen the
	// clock stands still, and the sky must not drift off it meanwhile.
	if (bWorldBuildActive)
	{
		State->ServerSyncClock(WorldTimeSeconds, FMath::Max(DayLengthRealSeconds, 1.0f), /*bForce*/ false);
	}

	// The session seed is rolled or loaded here; clients rebuild the same
	// biome grid from it (AQRGameState::OnRep_WorldGenNet).
	const UQRWorldGenSubsystem* Grid = GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	if (!Grid || !Grid->bGenerated) return;
	const FQRWorldGenNet& Sent = State->GetWorldGenNet();
	if (!Sent.bPublished || Sent.Seed != Grid->WorldSeed || Sent.Version != Grid->WorldGenVersion
		|| Sent.MapSizeKm != Grid->WorldMapSizeKm || Sent.CellMeters != Grid->CellSizeMeters)
	{
		State->ServerPublishWorldGen(Grid->WorldSeed, Grid->WorldMapSizeKm, Grid->CellSizeMeters, Grid->WorldGenVersion);
	}
}

float AQRGameMode::GetDayProgress() const
{
	return QRWorldClock::DayProgress(WorldTimeSeconds, DayLengthRealSeconds);
}

void AQRGameMode::AdvanceWorldTime(float GameHours)
{
	if (GameHours <= 0.0f) return;
	PendingTimeSkipSeconds += GameHours * FMath::Max(DayLengthRealSeconds, 1.0f) / 24.0f;
}

void AQRGameMode::CompleteMission(FName MissionId)
{
	if (CompletedMissionIds.Contains(MissionId)) return;

	ActiveMissionIds.Remove(MissionId);
	CompletedMissionIds.Add(MissionId);
	OnMissionCompleted(MissionId);

	// Auto-unlock next mission in sequence (handled in Blueprint subclass for flexibility)
}

void AQRGameMode::ActivateMission(FName MissionId)
{
	if (ActiveMissionIds.Contains(MissionId) || CompletedMissionIds.Contains(MissionId)) return;
	ActiveMissionIds.Add(MissionId);
}

bool AQRGameMode::IsMissionComplete(FName MissionId) const
{
	return CompletedMissionIds.Contains(MissionId);
}

bool AQRGameMode::QuickSave()
{
	return SaveNow(false);
}

bool AQRGameMode::SaveNow(bool bAuto)
{
	if (!SaveSystem) return false;
	TUniquePtr<FQRBootScope> Boot;
	if (!bBootFirstSaveLogged)
	{
		bBootFirstSaveLogged = true;
		Boot = MakeUnique<FQRBootScope>(TEXT("first QuickSave (build snapshot + queue write)"));
	}
	FQRGameSaveData Data;
	if (!BuildSaveData(Data)) return false;
	if (bAuto) SaveSystem->Autosave(Data, AutosaveSlotName);
	else SaveSystem->SaveGame(Data, AutosaveSlotName);
	AutosaveKeeper.Saved(GetWorld()->GetTimeSeconds());
	UE_LOG(LogTemp, Log, TEXT("[QR] %s -> '%s' (Day %d)"), bAuto ? TEXT("Autosave") : TEXT("QuickSave"), *AutosaveSlotName, DayNumber);
	return true;
}

void AQRGameMode::QuickSaveBlocking()
{
	if (!SaveSystem) return;

	// Quit-to-Desktop saves, then EndPlay (and Logout) fire in the same
	// shutdown: collapse those into one write. Still wait, in case an
	// autosave slipped in between.
	const double Now = FPlatformTime::Seconds();
	if (LastBlockingSaveTime >= 0.0 && Now - LastBlockingSaveTime < 1.0)
	{
		SaveSystem->WaitForPendingWrite();
		return;
	}

	FQRGameSaveData Data;
	if (!BuildSaveData(Data))
	{
		SaveSystem->WaitForPendingWrite();
		return;
	}
	if (SaveSystem->SaveGameBlocking(Data, AutosaveSlotName, 0))
	{
		LastBlockingSaveTime = Now;
		UE_LOG(LogTemp, Log, TEXT("[QR] QuickSaveBlocking -> '%s' (Day %d)"), *AutosaveSlotName, DayNumber);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[QR] Failed to write slot '%s'"), *AutosaveSlotName);
	}
}

bool AQRGameMode::BuildSaveData(FQRGameSaveData& Data)
{
	// Shared by manual, timer, Logout and EndPlay saves. Even after the
	// async read completes, the pawn may not have its snapshot yet.
	if (!SessionSave.CanSave(bWorldBuildActive))
	{
		UE_LOG(LogTemp, Log, TEXT("[QR] Save skipped (building, restoring or protected slot)"));
		return false;
	}
	AQRCharacter* Player = GetHostCharacter();
	// A dead host still saves (as the revive would leave them): quitting
	// on the death screen used to drop everything since the last autosave.
	if (!IsValid(Player) || !Player->Inventory || !Player->Survival)
	{
		UE_LOG(LogTemp, Log, TEXT("[QR] Save skipped (no live host character)"));
		return false;
	}

	Data.SaveSlotName        = AutosaveSlotName;
	Data.SaveTimestamp       = FDateTime::Now();

	// Real seed from the worldgen subsystem so resume can regenerate the
	// same world. Was hardcoded 0 ("Blueprint fills") — nothing ever did.
	Data.WorldSeed = BootstrapWorldSeed;
	if (UQRWorldGenSubsystem* WG = GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr)
	{
		if (WG->bGenerated)
		{
			Data.WorldSeed = WG->WorldSeed;
			// v4: the size too -- regenerating a saved seed at a different
			// BootstrapMapSizeKm (designer changed it) is a different world.
			Data.WorldMapSizeKm      = WG->WorldMapSizeKm;
			Data.WorldCellSizeMeters = WG->CellSizeMeters;
		}
	}
	// v7: the worldgen version, so a resume rebuilds with the same rules.
	{
		const UQRWorldGenSubsystem* WGv = GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
		Data.WorldGenVersion = (WGv && WGv->bGenerated)
			? WGv->WorldGenVersion : UQRWorldGenSubsystem::CurrentWorldGenVersion;
	}
	// v7: remnant study cooldowns; v16: their state and what was taken.
	Data.RemnantLastStudyHours.Reset();
	Data.Remnants.Reset();
	if (UWorld* SW = GetWorld())
	{
		for (TActorIterator<AQRRemnantSite> It(SW); It; ++It)
		{
			if (!It->SiteId.IsNone() && It->LastStudyGameHour >= 0.0f)
			{
				Data.RemnantLastStudyHours.Add(It->SiteId, It->LastStudyGameHour);
			}
			if (!It->SiteId.IsNone()) It->Capture(Data.Remnants.AddDefaulted_GetRef());
		}
		TArray<AQRCave*> Caves;
		AQRCave::All(SW, Caves);
		Data.Caves.Reset();
		for (const AQRCave* Cave : Caves) Cave->Capture(Data.Caves.AddDefaulted_GetRef());
	}
	// Harvested nodes (resource streamer), per 250 m tile.
	Data.ChunkDeltas.Reset();
	if (UWorld* RW = GetWorld())
	{
		for (TActorIterator<AQRResourceStreamer> It(RW); It; ++It)
		{
			It->CaptureChunkDeltas(Data.ChunkDeltas);
			break;
		}
	}
	Data.WorldTimeSeconds    = WorldTimeSeconds;
	Data.DayNumber           = DayNumber;
	Data.HourOfDay           = QRWorldClock::HourOfDay(GetDayProgress());
	Data.Place               = UQRMapDirector::CountryNameAt(this, Player->GetActorLocation());
	if (Weather) Weather->Capture(Data.Weather);
	if (const UQRCampLife* CampLife = UQRCampLife::Get(this)) CampLife->Capture(Data.CampLife);
	if (const UQRCaptiveDirector* Captives = UQRCaptiveDirector::Get(this)) Captives->Capture(Data.Captives);
	if (const UQRRouteDirector* Rounds = UQRRouteDirector::Get(this)) Rounds->Capture(Data.Routes);
	if (const UQRCampMoves* Moves = UQRCampMoves::Get(this)) Moves->Capture(Data.CampMoves);
	if (const UQRPredatorDirector* Hunters = UQRPredatorDirector::Get(this)) Hunters->Capture(Data.Predators);
	Data.CompletedMissionIds = CompletedMissionIds;
	Data.ActiveMissionIds    = ActiveMissionIds;
	FQRSaveSnapshot::CaptureColony(ColonyState,Data);
	FQRSaveSnapshot::CaptureWorkOrders(WorkOrders,Data);
	if (MissionDirector) FQRSaveSnapshot::CaptureDirectives(MissionDirector->DirectiveStates,Data);
	if (MissionDirector) MissionDirector->CaptureStory(Data);
	if (const UQRMissionQuests* Quests = UQRMissionQuests::Get(this)) Quests->Capture(Data.Quests);
	if (MissionDirector)
	{
		for (const FQRActiveMission& M : MissionDirector->ActiveMissions)
		{
			// A directive is re-issued from the leader's own saved state.
			if (M.bDirective) continue;
			Data.DirectorMissionProgress.Add(M.MissionId, M.CurrentProgress);
			Data.DirectorMissionTargets.Add(M.MissionId, M.TargetId);
			Data.DirectorMissionQuantities.Add(M.MissionId, M.TargetQuantity);
			Data.DirectorMissionAgeHours.Add(M.MissionId, M.AgeHours);
		}
	}

	// Capture the same host checked above.
	Data.PlayerData.SurvivorId    = Player->SurvivorId;
	Data.PlayerData.WorldLocation = Player->GetActorLocation();
	Data.PlayerData.bIsAlive      = true;
	Data.PlayerIdentity           = Player->PlayerIdentity;
	if (Player->LookComp)
	{
		Data.PlayerAppearance     = Player->LookComp->Look();
		Data.bPlayerLookChosen    = Player->LookComp->WasChosen();
	}

	// Snapshot library captures vitals + injuries, the full spatial
	// inventory (placement, equipped slots, durability), so a system
	// is saved iff it has a Capture/Apply pair — fields can't fall
	// out of the save by someone forgetting to extend this function.
	FQRSaveSnapshot::CaptureSurvival(Player->Survival, Data.PlayerData);
	CaptureDeadAsRevived(Player, Data.PlayerData);
	FQRSaveSnapshot::CaptureInventory(Player->Inventory, Data.PlayerInventory);

	// Hotbar bindings (v3). Lives here, not in FQRSaveSnapshot:
	// UQRHotbarComponent is game-module, unreachable from QRSaveNet.
	if (Player->Hotbar)
	{
		Data.HotbarSlotItemIds.Reset();
		Data.HotbarSlotGuids.Reset();
		for (UQRItemInstance* Slot : Player->Hotbar->Slots)
		{
			const bool bLive = Slot && Slot->IsValid() && Slot->Definition;
			Data.HotbarSlotItemIds.Add(bLive ? Slot->Definition->ItemId : NAME_None);
			Data.HotbarSlotGuids.Add(bLive ? Slot->InstanceGuid : FGuid());
		}
		Data.HotbarActiveSlot = Player->Hotbar->ActiveSlotIndex;
	}

	// Research / tech tree / codex — the ResearchData field existed since
	// v1 but nothing ever filled it, so research was lost on every reload.
	FQRSaveSnapshot::CaptureResearch(Research, Data.ResearchData);

	// World-state persistence (save v2): placed build pieces, looted-
	// container registry, the full codex (SeenCount / FirstSeen), and
	// every brain-carrying NPC actor so colonies survive reload.
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			if (UQRBuildPieceTag* Tag = It->FindComponentByClass<UQRBuildPieceTag>())
			{
				FQRBuildableSaveData B;
				B.BuildableGuid = Tag->PieceGuid;
				B.PieceId       = Tag->PieceId;
				B.Location      = It->GetActorLocation();
				B.Rotation      = It->GetActorRotation();
				// Depot contents, farm plot crop (v6).
				UQRBuildModeComponent::CapturePieceState(*It, B);
				Data.ColonyBuildables.Add(MoveTemp(B));
			}

			if (AQRNPCActor* NPC = Cast<AQRNPCActor>(*It))
			{
				// Transient actors don't persist: corpses, and raid-party
				// members mid-raid — restoring raiders as brain-driven
				// villagers turned an autosave-during-a-raid into a squad
				// of permanent hostile "residents".
				if (NPC->Survival && NPC->Survival->bIsDead) continue;
				if (NPC->FindComponentByClass<UQRRaidPartyAI>()) continue;
				// Their camp sends somebody again, and people asking to stay
				// come back from their own record (UQRNeighbourDirector).
				if (NPC->IsA<AQRCampEnvoy>() || NPC->IsA<AQRRefugee>() || NPC->IsA<AQRMissionStranger>()) continue;
				if (NPC->IsA<AQRCampPerson>()) continue;   // the camp counts them (UQRCampPeople)
				if (NPC->IsA<AQRCaptive>()) continue;      // UQRCaptiveDirector keeps the list

				FQRNPCSaveData N;
#if WITH_EDITOR
				// Actor labels are editor-only; packaged builds key off
				// DisplayName instead.
				N.ActorLabel    = NPC->GetActorLabel();
#endif
				N.NPCClassPath  = NPC->GetClass()->GetPathName();
				N.DisplayName   = NPC->DisplayName;
				N.Location      = NPC->GetActorLocation();
				N.Rotation      = NPC->GetActorRotation();
				FQRSaveSnapshot::CaptureWounds(NPC->Survival, N);
				FQRSaveSnapshot::CaptureAppearance(NPC->Appearance.Preset,
					NPC->Appearance.Seed, NPC->Appearance.BodyType, N);
				if (UQRNPCBrainComponent* Brain = NPC->Brain)
				{
					N.HomePosition     = Brain->HomePosition;
					N.AssignedWorkPost = Brain->AssignedWorkPost;
					N.AssignedBed      = Brain->AssignedBed;
					N.BrainState       = static_cast<uint8>(Brain->State);
				}
				if (const AQRNPCColonist* Col = Cast<AQRNPCColonist>(NPC))
				{
					FQRSaveSnapshot::CaptureCareer(Col->ColonistRole,Col->Career,N);
					if (const auto* Pack=Col->FindComponentByClass<UQRInventoryComponent>())
						FQRSaveSnapshot::CaptureInventory(Pack,N.WorkPack);
					N.bRecruited   = Col->bRecruited;
					N.Rapport      = Col->Rapport;
					N.SurvivorNeed = static_cast<uint8>(Col->Need);
					N.bNeedMet     = Col->bNeedMet;
					N.Morale       = Col->GetRegistryMorale();
					N.CropContam   = Col->CropContam;
					N.WashHours    = Col->WashHoursLeft;
				}
				Data.NPCActors.Add(MoveTemp(N));
			}
		}

		// Pieces that failed to respawn on the last load (missing catalog
		// row / mesh) ride along so they aren't erased from the save.
		Data.ColonyBuildables.Append(UnrestoredBuildables);

		// Farm bed contamination rides beside the crop state (v16).
		TArray<FQRPlotHygieneSaveData> Beds;
		AQRFarmPlotActor::CaptureAll(W, Beds);
		FQRSaveSnapshot::CapturePlotHygiene(Beds, Data);

		// Hunted ground and kept animals (v16).
		TArray<FQRFaunaCellRecord> Hunted;
		AQRFaunaStreamer::Capture(W, Hunted);
		Data.FaunaCells.Reset(Hunted.Num());
		for (const FQRFaunaCellRecord& R : Hunted)
		{
			FQRFaunaCellSave& S = Data.FaunaCells.AddDefaulted_GetRef();
			S.X = R.X; S.Y = R.Y; S.Slot = R.Slot; S.Lost = R.Lost; S.AtHour = R.AtHour; S.Taken = R.Taken;
		}
		AQRFaunaStreamer::CaptureMilked(W, Data.Milked);
		AQRFaunaStreamer::CaptureHerds(W, Data.Herds);
		AQRWildlife_ColonyDog::Capture(W, Data.Dog);
		UQRMountHusbandryComponent::CaptureTamed(W, Data.TamedMounts);
		AQRDragSled::CaptureAll(W, Data.Sleds);
		AQRCarcassSite::CaptureAll(W, Data.Carcasses);

		if (UQRLootedRegistry* Looted = W->GetSubsystem<UQRLootedRegistry>())
		{
			Data.LootedContainerIds = Looted->ExportLootedIds();
		}
		if (UQRCodexSubsystem* Codex = W->GetSubsystem<UQRCodexSubsystem>())
		{
			Codex->ExportEntries(Data.CodexEntries);
		}
		if (const UQRFoodLore* Lore = UQRFoodLore::Get(this)) Lore->Capture(Data.FoodKnowledge);

		// v4: ground items (drops, wreck loot not picked up, overflow).
		CaptureWorldItems(W, Data.WorldItems);
		Data.bWorldItemsCaptured = true;

		// v5: faction camp sims.
		CaptureCamps(W, Data.FactionCamps);

		// v16: the maps and the scouts' trips.
		if (const UQRMapDirector* Maps = W->GetSubsystem<UQRMapDirector>()) Maps->Capture(Data.Map);

		// v6: the starter infrastructure has been placed in this world
		// (fresh boot or a migrated load), so a load must not add it again.
		Data.bColonyInfraSeeded = true;
		// v8: the starter Camp Workbench too.
		Data.bStarterWorkbenchSeeded = true;
	}

	// v9: survival or creative.
	Data.bCreativeMode = bCreativeMode;
	Data.Difficulty    = static_cast<uint8>(AQRGameState::DifficultyOf(this));

	// v6: the colony leader, keyed by its type.
	if (ColonyLeader)
	{
		FQRLeaderSaveData LD;
		FQRSaveSnapshot::CaptureLeader(ColonyLeader, LD);
		Data.LeaderStates.Add(static_cast<uint8>(ColonyLeader->LeaderType), MoveTemp(LD));
	}

	// v16: one record per co-op guest. Connected guests are captured now;
	// guests who left keep the record taken when their pawn went away.
	CaptureConnectedGuests();
	TArray<FString> GuestKeys;
	GuestRecords.GetKeys(GuestKeys);
	GuestKeys.Sort();   // stable file order, whatever the map's order
	Data.GuestPlayers.Reset();
	for (const FString& GuestKey : GuestKeys) Data.GuestPlayers.Add(GuestRecords[GuestKey]);
	return true;
}

void AQRGameMode::QuickLoad()
{
	if (!SaveSystem || !SessionSave.CanSave(bWorldBuildActive)) return;
	SaveSystem->WaitForPendingWrite();
	if (!UQRSaveGameSystem::HasAnySave(AutosaveSlotName) || !SessionSave.BeginQuickLoad()) return;
	bQuickLoadInFlight = true;
	SaveSystem->LoadNewest(AutosaveSlotName);
}

void AQRGameMode::PostLogin(APlayerController* NewPlayer)
{
	{
		// Super spawns + possesses the pawn (HandleStartingNewPlayer).
		FQRBootScope Boot(FString::Printf(TEXT("PostLogin %s (login + pawn spawn)"),
			NewPlayer ? *NewPlayer->GetName() : TEXT("<null>")));
		Super::PostLogin(NewPlayer);
	}

	// Behind the loading screen: freeze the new pawn (host, or a co-op
	// joiner mid-build; a joiner is held server-side only). The reveal
	// releases every pawn.
	if (bWorldBuildActive && NewPlayer)
	{
		if (AQRCharacter* Joined = Cast<AQRCharacter>(NewPlayer->GetPawn()))
		{
			Joined->SetHeldForWorldBuild(true);
		}
	}

	// Register the QR cheat manager. The class existed but nothing ever
	// assigned it to a PlayerController, so every qr.* console command
	// was unreachable. PIE builds the default UCheatManager before
	// PostLogin, so force-recreate with ours.
	if (NewPlayer)
	{
		NewPlayer->CheatClass = UQRCheatManager::StaticClass();
		if (!NewPlayer->CheatManager ||
			!NewPlayer->CheatManager->IsA(UQRCheatManager::StaticClass()))
		{
			NewPlayer->CheatManager = nullptr;
			NewPlayer->AddCheats(/*bForce*/ true);
		}
	}

	// A co-op guest: beside the host, with their saved character or a
	// fresh kit. Mid-build joiners wait for FinishWorldBuild.
	if (!bWorldBuildActive) WelcomeGuest(NewPlayer);
}

void AQRGameMode::HandlePlayerDied(AQRCharacter* DeadPawn)
{
	if (!DeadPawn || !Cast<APlayerController>(DeadPawn->GetController())) return;
	if (!AQRFallenMark::AnyoneUp(GetWorld()))
	{
		EverybodyFell();
		return;
	}
	// Somebody can still help: they lie there for a while.
	const float Seconds = float(QRDowned::Bleed(QRDifficulty::Clean(AQRGameState::DifficultyOf(this))));
	// The death screen is built on the machine that owns the pawn: a
	// widget made here would only ever show on the host's screen.
	DeadPawn->Client_ShowDeathScreen(DeathScreenClass, Seconds, /*bFallen*/ true);
	if (!AQRFallenMark::Put(*DeadPawn, Seconds)) GiveUpFallen(DeadPawn);
}

void AQRGameMode::EverybodyFell()
{
	if (bWipeRunning) return;
	bWipeRunning = true;
	for (TActorIterator<AQRFallenMark> It(GetWorld()); It; ++It) It->Destroy();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AQRCharacter* Body = It->Get() ? Cast<AQRCharacter>(It->Get()->GetPawn()) : nullptr;
		if (Body && Body->Survival && Body->Survival->bIsDead) Body->Client_ShowDeathScreen(DeathScreenClass, RespawnDelaySeconds, false);
	}
	// Later, so the death screen can play its fade.
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, this, &AQRGameMode::AfterWipe, RespawnDelaySeconds, /*bLoop*/ false);
}

static int32 QRForEachLivingColonist(UWorld* W, TFunctionRef<void(AQRNPCColonist*)> Fn);

void AQRGameMode::AfterWipe()
{
	bWipeRunning = false;
	const int32 Level = QRDifficulty::Clean(AQRGameState::DifficultyOf(this));
	const int32 Crew = QRForEachLivingColonist(GetWorld(), [](AQRNPCColonist*) {});
	// No days are lost where nothing is at stake, nor on the night the story ends on.
	const bool bCosts = !bCreativeMode && !UQRStoryDirector::NobodySleeps(this);
	const double Hours = bCosts ? QRDowned::WipeHours(Level, Crew > 0) : 0.0;

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AQRCharacter* Body = It->Get() ? Cast<AQRCharacter>(It->Get()->GetPawn()) : nullptr;
		if (Body && Body->Survival && Body->Survival->bIsDead) WakeAtStart(Body);
	}
	if (Hours <= 0.0) return;

	if (UQRDefenceDirector* Defence = UQRDefenceDirector::Get(this)) Defence->CallOffAll();
	if (Crew > 0)
	{
		RationShare = float(QRDowned::FromStores);
		if (ColonyState) ColonyState->ApplyColonyMoraleEvent(-float(QRDowned::SpiritsLost(Hours)));
	}
	AdvanceWorldTime(float(Hours));
	if (MissionDirector)
	{
		MissionDirector->TellAll(FText::FromString(Crew <= 0 ? FString(TEXT("Half a day is gone before you can stand again."))
			: FString::Printf(TEXT("%s before you can stand again. The camp got by without you, badly."),
				Hours <= 24.0 ? TEXT("A day is gone") : Hours < 48.0 ? TEXT("A day and a half is gone") : TEXT("Two days are gone"))));
	}
}

void AQRGameMode::GiveUpFallen(AQRCharacter* Body)
{
	if (!Body || !Body->Survival || !Body->Survival->bIsDead || bWipeRunning) return;
	if (AQRFallenMark* Mark = AQRFallenMark::Of(*Body)) Mark->Destroy();
	WakeAtStart(Body);
}

// Revives the SAME pawn rather than spawning a fresh one via RestartPlayer.
// That would have wiped the player's inventory and left the dead pawn's HUD
// widgets stranded in the viewport (stale 0-HP bar + old hotbar that wouldn't
// cycle). Reusing the pawn keeps inventory, HUDs, and input bindings intact:
// Revive refills vitals, un-ragdolls, takes the death screen down on the
// owner and teleports to the start.
void AQRGameMode::WakeAtStart(AQRCharacter* Body)
{
	FVector  SpawnLoc = Body->GetActorLocation();
	FRotator SpawnRot = Body->GetActorRotation();
	if (AActor* Start = FindPlayerStart(Body->GetController()))
	{
		SpawnLoc = Start->GetActorLocation();
		SpawnRot = Start->GetActorRotation();
	}
	// The Surface-ring start lives in a member now (the PlayerStart
	// stays where the level put it -- the origin, the DEEPEST zone).
	if (bHasSurfaceStart) SpawnLoc = SurfaceStartLocation;
	Body->Revive(SpawnLoc, SpawnRot);
}

// ─── Co-op guests ───────────────────────────────────────────
// No online service is wired: sessions are direct IP (listen server +
// "open <address>"). Steam / EOS would add what this cannot do: a
// session to advertise and search, invites, NAT traversal or relays, and
// real account ids. GuestKeyFor already prefers such an id when present.

FVector AQRGameMode::GetRespawnLocation() const
{
	return bHasSurfaceStart ? SurfaceStartLocation : GetStartAnchor();
}

void AQRGameMode::CaptureDeadAsRevived(const AQRCharacter* Player, FQRSurvivorSaveData& Out) const
{
	const UQRSurvivalComponent* Vitals = Player ? Player->Survival.Get() : nullptr;
	if (!Vitals || !Vitals->bIsDead) return;
	// What UQRSurvivalComponent::Revive and HandlePlayerDied would produce.
	Out.bIsAlive        = true;
	Out.Health          = Vitals->MaxHealth;
	Out.Hunger          = QRSurvivalRules::ReviveNeed(Vitals->Hunger, Vitals->MaxHunger);
	Out.Thirst          = QRSurvivalRules::ReviveNeed(Vitals->Thirst, Vitals->MaxThirst);
	Out.Fatigue         = Vitals->MaxFatigue;
	Out.Oxygen          = Vitals->MaxOxygen;
	Out.CoreTemperature = 37.0f;
	Out.ActiveInjuries.Reset();
	Out.Meals.Reset();
	Out.PoisonInBody.Reset();
	Out.WorldLocation   = GetRespawnLocation();
}

FString AQRGameMode::GuestKeyFor(const APlayerController* PC) const
{
	const APlayerState* Who = PC ? PC->PlayerState.Get() : nullptr;
	if (!Who) return FString();
	const FUniqueNetIdRepl& NetId = Who->GetUniqueId();
	// The null online subsystem hands out ids that change between runs.
	const bool bStable = NetId.IsValid() && NetId.GetType() != FName(TEXT("NULL"));
	const std::string Key = QRGuestRoster::Key(
		NetId.IsValid() ? std::string(TCHAR_TO_UTF8(*NetId.ToString())) : std::string(),
		bStable, std::string(TCHAR_TO_UTF8(*Who->GetPlayerName())));
	return FString(UTF8_TO_TCHAR(Key.c_str()));
}

void AQRGameMode::CaptureGuest(AQRCharacter* Guest, const FString& GuestKey)
{
	if (!IsValid(Guest) || GuestKey.IsEmpty() || !Guest->Inventory || !Guest->Survival) return;
	FQRGuestSaveData& Record = GuestRecords.FindOrAdd(GuestKey);
	Record = FQRGuestSaveData();
	Record.PlayerKey                = GuestKey;
	Record.PlayerData.SurvivorId    = Guest->SurvivorId;
	Record.PlayerData.WorldLocation = Guest->GetActorLocation();
	Record.Identity                 = Guest->PlayerIdentity;
	if (Guest->LookComp)
	{
		Record.Look                 = Guest->LookComp->Look();
		Record.bLookChosen          = Guest->LookComp->WasChosen();
	}
	FQRSaveSnapshot::CaptureSurvival(Guest->Survival, Record.PlayerData);
	CaptureDeadAsRevived(Guest, Record.PlayerData);
	FQRSaveSnapshot::CaptureInventory(Guest->Inventory, Record.Inventory);
	if (UQRHotbarComponent* Bar = Guest->Hotbar)
	{
		for (UQRItemInstance* Bound : Bar->Slots)
		{
			const bool bLive = Bound && Bound->IsValid() && Bound->Definition;
			Record.HotbarSlotItemIds.Add(bLive ? Bound->Definition->ItemId : NAME_None);
			Record.HotbarSlotGuids.Add(bLive ? Bound->InstanceGuid : FGuid());
		}
		Record.HotbarActiveSlot = Bar->ActiveSlotIndex;
	}
}

void AQRGameMode::CaptureConnectedGuests()
{
	for (auto It = GuestPawnKeys.CreateIterator(); It; ++It)
	{
		AQRCharacter* Guest = It->Key.Get();
		if (!IsValid(Guest))
		{
			It.RemoveCurrent();
			continue;
		}
		CaptureGuest(Guest, It->Value);
	}
}

void AQRGameMode::PlaceBesideHost(AQRCharacter* Guest, int32 JoinIndex)
{
	UWorld* W = GetWorld();
	if (!W || !Guest) return;
	const AQRCharacter* Host = GetHostCharacter();
	const bool bHostUsable = IsValid(Host) && Host != Guest && !(Host->Survival && Host->Survival->bIsDead);
	if (!bHostUsable && !bHasSurfaceStart) return;   // the level's PlayerStart is all we have
	FVector Spot = bHostUsable ? Host->GetActorLocation() : GetRespawnLocation();
	float OffX = 0.0f, OffY = 0.0f;
	QRGuestRoster::RingOffsetCm(JoinIndex, OffX, OffY);
	Spot.X += OffX;
	Spot.Y += OffY;

	// Stand on the ground at that spot, not at the host's height inside a slope.
	FHitResult Ground;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRGuestGround), /*bTraceComplex*/ false);
	if (W->LineTraceSingleByObjectType(Ground, Spot + FVector(0, 0, 3000.0f), Spot - FVector(0, 0, 6000.0f),
		FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		Spot.Z = Ground.ImpactPoint.Z + Guest->GetSimpleCollisionHalfHeight() + 5.0f;
	}
	Guest->SetActorLocation(Spot, /*bSweep*/ false, nullptr, ETeleportType::TeleportPhysics);
}

void AQRGameMode::WelcomeGuest(APlayerController* PC)
{
	if (!PC || PC->IsLocalController()) return;   // the host has its own path
	AQRCharacter* Guest = Cast<AQRCharacter>(PC->GetPawn());
	if (!Guest || GuestPawnKeys.Contains(Guest)) return;

	const FString GuestKey = GuestKeyFor(PC);
	GuestPawnKeys.Add(Guest, GuestKey);
	Guest->OnEndPlay.AddUniqueDynamic(this, &AQRGameMode::HandleGuestPawnEndPlay);
	PlaceBesideHost(Guest, GuestJoinCount++);

	// Exactly once per visit (QRGuestRoster.h). An unkeyed guest is new every time.
	const bool bFirstPawnThisVisit = GuestKey.IsEmpty()
		|| GuestVisits.BeginVisit(std::string(TCHAR_TO_UTF8(*GuestKey)));
	if (!bFirstPawnThisVisit) return;

	const FQRGuestSaveData* Record = GuestKey.IsEmpty() ? nullptr : GuestRecords.Find(GuestKey);
	if (UQRLookComponent* Look = Guest->LookComp)
	{
		if (Record && Record->bLookChosen) Look->Settle(Record->Look, Record->Identity);
		else if (!Look->WasChosen()) Look->Client_WhoAreYou();
	}
	if (!Record)
	{
		// A load into a running game: they were here already and keep what they carry.
		if (!Guest->Inventory || Guest->Inventory->Items.IsEmpty()) GiveStarterKit(Guest);
		UE_LOG(LogTemp, Log, TEXT("[QR] Guest '%s' joined with no saved character"), *GuestKey);
		return;
	}

	FQRSaveSnapshot::ApplySurvival(Guest->Survival, Record->PlayerData);
	if (UQRHotbarComponent* Bar = Guest->Hotbar)
	{
		// As for the host: an old binding must not refill during the restore.
		for (TObjectPtr<UQRItemInstance>& BarSlot : Bar->Slots) BarSlot = nullptr;
		Bar->RestoreActiveSlot(-1, /*bSyncHand*/ false);
	}
	FQRSaveSnapshot::ApplyInventory(Guest->Inventory, Record->Inventory);
	RestoreHotbarFrom(Guest, Record->HotbarSlotItemIds, Record->HotbarSlotGuids, Record->HotbarActiveSlot);
	if (!Record->PlayerData.WorldLocation.IsNearlyZero())
	{
		AQRCave::MakeSure(GetWorld(), Record->PlayerData.WorldLocation);
		Guest->SetActorLocation(Record->PlayerData.WorldLocation, /*bSweep*/ false, nullptr,
			ETeleportType::TeleportPhysics);
	}
	UE_LOG(LogTemp, Log, TEXT("[QR] Guest '%s' rejoined: saved character applied"), *GuestKey);
}

void AQRGameMode::WelcomeConnectedGuests()
{
	UWorld* W = GetWorld();
	if (!W) return;
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		WelcomeGuest(It->Get());
	}
}

void AQRGameMode::HandleGuestPawnEndPlay(AActor* Actor, EEndPlayReason::Type Reason)
{
	AQRCharacter* Guest = Cast<AQRCharacter>(Actor);
	FString GuestKey;
	if (!Guest || !GuestPawnKeys.RemoveAndCopyValue(Guest, GuestKey)) return;
	// Destroyed = the guest left (their controller is tearing the pawn
	// down). A map change or shutdown was already covered by the last save.
	if (Reason != EEndPlayReason::Destroyed) return;
	if (!bWorldBuildActive) CaptureGuest(Guest, GuestKey);
	if (!GuestKey.IsEmpty()) GuestVisits.EndVisit(std::string(TCHAR_TO_UTF8(*GuestKey)));
}

void AQRGameMode::RollNewGameSeed()
{
	if (!bRollWorldSeedOnNewGame) return;
	FRandomStream Rng(static_cast<int32>(FDateTime::Now().GetTicks() & 0x7FFFFFFF)
		^ static_cast<int32>(FPlatformTime::Cycles()));
	int32 NewSeed = 0;
	while (NewSeed == 0)   // 0 marks a legacy save (see HandleLoadComplete)
	{
		NewSeed = Rng.RandRange(1, MAX_int32 - 1);
	}
	BootstrapWorldSeed = NewSeed;
	UE_LOG(LogTemp, Log, TEXT("[QRGameMode] New Game world seed: %d"), NewSeed);
}

void AQRGameMode::EnsureWorldBootstrapped(int32 Seed, float MapSizeKm, float CellM, int32 Version)
{
	UWorld* W = GetWorld();
	if (!W) return;
	UQRWorldGenSubsystem* WG = W->GetSubsystem<UQRWorldGenSubsystem>();
	if (!WG) return;

	const float WantKm   = (MapSizeKm > 0.0f) ? MapSizeKm : BootstrapMapSizeKm;
	const float WantCell = (CellM > 0.0f)     ? CellM     : BootstrapCellSizeMeters;
	const int32 WantVersion = (Version < 0) ? UQRWorldGenSubsystem::CurrentWorldGenVersion : Version;

	// Something already generated this session -- usually a level-saved
	// seed actor with auto-generate on (qr_world_dressing.enable_streaming
	// sets it). With another seed, size or worldgen version, a resumed
	// save's positions (or a rolled New Game seed) belong to a different
	// world: regenerate. Cheap while nothing is populated yet; once the
	// spawner has populated, a rebuild would strand every POI, so warn.
	if (WG->bGenerated)
	{
		const bool bSeedDiff = WG->WorldSeed != Seed;
		const bool bSizeDiff = MapSizeKm > 0.0f
			&& !FMath::IsNearlyEqual(WG->WorldMapSizeKm, QRWorldFootprint::SizeKm(MapSizeKm, WantVersion, false));
		const bool bCellDiff = CellM > 0.0f
			&& !FMath::IsNearlyEqual(WG->CellSizeMeters, FMath::Clamp(CellM, 32.0f, 1024.0f));
		const bool bVerDiff  = WG->WorldGenVersion != WantVersion;
		if (bSeedDiff || bSizeDiff || bCellDiff || bVerDiff)
		{
			AQRWorldGenSpawner* Populated = nullptr;
			for (TActorIterator<AQRWorldGenSpawner> It(W); It; ++It)
			{
				if (It->HasPopulated()) { Populated = *It; break; }
			}
			if (Populated)
			{
				UE_LOG(LogTemp, Warning,
					TEXT("[QRGameMode] world already generated AND populated (seed %d v%d %.1f km), wanted "
					     "seed %d v%d -- cannot rebuild; positions may not match the terrain/POIs"),
					WG->WorldSeed, WG->WorldGenVersion, WG->WorldMapSizeKm, Seed, WantVersion);
			}
			else
			{
				UE_LOG(LogTemp, Log,
					TEXT("[QRGameMode] regenerating world: seed %d -> %d, version %d -> %d, %.1f km"),
					WG->WorldSeed, Seed, WG->WorldGenVersion, WantVersion, WG->WorldMapSizeKm);
				WG->bGenerated = false;   // falls into step 1
			}
		}
	}

	// 1. Generation — find-or-spawn the seed actor and Generate. A seed
	//    actor saved into the level (the dressing script does this) only
	//    carries CONFIG; the subsystem's cell grid is per-session memory.
	if (!WG->bGenerated)
	{
		AQRWorldGenSeedActor* SeedActor = nullptr;
		for (TActorIterator<AQRWorldGenSeedActor> It(W); It; ++It) { SeedActor = *It; break; }
		if (!SeedActor)
		{
			SeedActor = W->SpawnActor<AQRWorldGenSeedActor>(
				AQRWorldGenSeedActor::StaticClass(),
				FVector::ZeroVector, FRotator::ZeroRotator);
			if (SeedActor)
			{
				SeedActor->WorldMapSizeKm = WantKm;
				SeedActor->CellSizeMeters = WantCell;
			}
		}
		if (SeedActor)
		{
			FQRBootScope Boot(TEXT("worldgen Generate (seed actor's size)"));
			// A resumed save regenerates at the size it was made with,
			// even on a level-saved seed actor configured differently.
			if (MapSizeKm > 0.0f) SeedActor->WorldMapSizeKm = MapSizeKm;
			if (CellM > 0.0f)     SeedActor->CellSizeMeters = CellM;
			SeedActor->WorldSeed = Seed;
			// Straight to the subsystem: the seed actor's Generate()
			// always uses the current worldgen version.
			WG->Generate(Seed, SeedActor->WorldMapSizeKm, SeedActor->CellSizeMeters, Version);
		}
		else
		{
			FQRBootScope Boot(TEXT("worldgen Generate"));
			WG->Generate(Seed, WantKm, WantCell, Version);
		}
	}

	PrepareCrashClearing();

	// 2. Population — POIs + fauna. A level-saved seed actor used to
	//    make the old all-or-nothing bootstrap skip this entirely: every
	//    PIE session ran with zero POIs and zero fauna.
	if (WG->bGenerated)
	{
		AQRWorldGenSpawner* WSpawner = nullptr;
		for (TActorIterator<AQRWorldGenSpawner> It(W); It; ++It) { WSpawner = *It; break; }
		if (!WSpawner)
		{
			WSpawner = W->SpawnActor<AQRWorldGenSpawner>(
				AQRWorldGenSpawner::StaticClass(),
				FVector::ZeroVector, FRotator::ZeroRotator);
			if (WSpawner) WSpawner->FaunaPerKm2Base = BootstrapFaunaPerKm2;
		}
		// A level-saved spawner has bSpawnOnBeginPlay=false and an empty
		// SpawnedActors every session — merely EXISTING is not populated.
		// This is why PIE kept running with zero POIs and zero fauna.
		if (WSpawner && !WSpawner->HasPopulated())
		{
			FQRBootScope Boot(TEXT("WorldGenSpawner SpawnAll (POIs + fauna plan + caves)"));
			WSpawner->SpawnAll();
		}
		UE_LOG(LogTemp, Log,
			TEXT("[QRGameMode] world bootstrapped (seed %d, %.0fkm, %d POI actors live)"),
			Seed, WG->WorldMapSizeKm, WSpawner ? WSpawner->GetSpawnedActorCount() : -1);

		// 3. Gatherables: plants and ore nodes around the player. Nothing
		//    in the world could be gathered before (no harvestable was
		//    ever spawned).
		EnsureResourceStreamer();
	}

	// Worldgen spawns the Concordat; find it now that it exists.
	RefreshConcordat();
}

void AQRGameMode::EnsureResourceStreamer()
{
	UWorld* W = GetWorld();
	if (!W || !bStreamResources) return;
	TActorIterator<AQRResourceStreamer> Existing(W);
	if (Existing) return;
	FQRBootScope Boot(TEXT("spawn ResourceStreamer"));
	W->SpawnActor<AQRResourceStreamer>(AQRResourceStreamer::StaticClass(),
		FVector::ZeroVector, FRotator::ZeroRotator);
}

// Ground under XY: the WorldStatic surface (landscape, floor, rock)
// within +-2 km. Pawns, props and the player standing there don't count.
static bool QRTraceStaticGround(UWorld* W, const FVector& XY, FHitResult& OutHit)
{
	FCollisionQueryParams QP(SCENE_QUERY_STAT(QRStartGround), false);
	return W->LineTraceSingleByObjectType(OutHit,
		FVector(XY.X, XY.Y,  200000.0f), FVector(XY.X, XY.Y, -200000.0f),
		FCollisionObjectQueryParams(ECC_WorldStatic), QP);
}

// A start site needs walkable ground at the centre AND solid ground out
// to 60 m, so the colony pieces, the colonist ring (40 m) and the dog
// don't spawn over an edge into the void.
static bool QRIsGoodStartSite(UWorld* W, const FVector& XY, float& OutZ)
{
	FHitResult Hit;
	if (!QRTraceStaticGround(W, XY, Hit) || Hit.ImpactNormal.Z < 0.7f) return false;
	for (int32 k = 0; k < 8; ++k)
	{
		const float A = k * (PI / 4.0f);
		const FVector P = XY + FVector(FMath::Cos(A), FMath::Sin(A), 0.0f) * 6000.0f;
		FHitResult Ring;
		if (!QRTraceStaticGround(W, P, Ring)) return false;
		if (FMath::Abs(Ring.ImpactPoint.Z - Hit.ImpactPoint.Z) > 3000.0f) return false;
	}
	OutZ = Hit.ImpactPoint.Z;
	return true;
}

// Old qr_dev_test_dressup used 250x250x25 on a 200 cm brush. Only
// correct that exact setup in the game world. Never edit the source map.
static void QRFitDevNavigation(UWorld* World)
{
	if (!World->IsGameWorld()) return;
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(World);
	if (!Nav) return;
	bool bFound = false;
	for (TActorIterator<ANavMeshBoundsVolume> It(World); It; ++It)
	{
		ANavMeshBoundsVolume* Volume = *It;
		bFound = true;
		const FVector Old = Volume->GetActorScale3D();
		if (!Old.Equals(FVector(250,250,25), 0.01) ||
			!Volume->GetActorLocation().Equals(FVector(0,0,1000), 1.0) ||
			!Volume->GetActorRotation().IsNearlyZero()) continue;
		USceneComponent* Root = Volume->GetRootComponent();
		const FBox Box = Volume->GetComponentsBoundingBox(true);
		if (!Root || !Box.IsValid || !Box.GetCenter().Equals(Volume->GetActorLocation(), 1.0)) continue;
		const FVector Ext = Box.GetExtent();
		if (Ext.GetMin() < 1.0) continue;
		const double Half = QRWorldFootprint::DevKm * 50000.0 + 1000.0;
		const FVector Factor(QRNavCoverage::ScaleFactor(Ext.X, Half),
			QRNavCoverage::ScaleFactor(Ext.Y, Half), QRNavCoverage::ScaleFactor(Ext.Z, 9000.0));
		if (Factor.Equals(FVector::OneVector)) return;

		const EComponentMobility::Type Mobility = Root->Mobility;
		if (Mobility != EComponentMobility::Movable) Root->SetMobility(EComponentMobility::Movable);
		Volume->SetActorScale3D(Old * Factor);
		if (Mobility != EComponentMobility::Movable) Root->SetMobility(Mobility);
		Nav->OnNavigationBoundsUpdated(Volume);
		const FVector Updated = Volume->GetComponentsBoundingBox(true).GetExtent();
		UE_LOG(LogTemp, Log, TEXT("[QRNav] Dev brush half extents (cm) %s -> %s"),
			*Ext.ToString(), *Updated.ToString());
		if (Updated.X < Half - 1 || Updated.Y < Half - 1 || Updated.Z < 8999)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRNav] Check QR_NavBounds coverage on the dev map."));
		}
		return;
	}
	if (!bFound)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRNav] L_DevTest has no navigation bounds volume. Check the level before testing AI."));
	}
}

AQRCrashClearing* AQRGameMode::GetCrashClearing() const
{
	return CrashClearing.Get();
}

void AQRGameMode::PrepareCrashClearing()
{
	UWorld* W = GetWorld();
	if (!W || !bAutoBootstrapWorld || HasCrashClearing() ||
		UGameplayStatics::GetCurrentLevelName(W, true) != TEXT("L_DevTest")) return;
	const UQRWorldGenSubsystem* WG = W->GetSubsystem<UQRWorldGenSubsystem>();
	if (!WG || !WG->bGenerated || WG->WorldGenVersion < 2) return;

	if (WG->WorldGenVersion >= 3 && WG->WorldMapSizeKm == QRWorldFootprint::DevKm)
	{
		QRFitDevNavigation(W);
	}

	// Resolve the real start on the original floor before any system
	// traces the raised ground. Never use the pawn's saved location here.
	ComputeSurfaceStart(true);
	if (!bHasSurfaceStart)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRClearing] No suitable dev plate. Keeping the original map."));
		return;
	}
	const FVector Origin = SurfaceStartLocation - FVector(0,0,150);
	const FTransform Xf(FRotator::ZeroRotator, Origin);
	AQRCrashClearing* Site = W->SpawnActorDeferred<AQRCrashClearing>(
		AQRCrashClearing::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Site) return;
	Site->LayoutSeed = WG->WorldSeed;
	if (WG->WorldGenVersion >= QRWildlands::FirstVersion && WG->WorldMapSizeKm == QRWorldFootprint::DevKm)
	{
		Site->ConfigureWildlands(WG);
	}
	Site->FinishSpawning(Xf);
	Site->BuildGround();
	FHitResult Check;
	if (!QRTraceStaticGround(W, Origin, Check) || Check.GetActor() != Site)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRClearing] Terrain collision check failed. Keeping the original floor."));
		Site->Destroy();
		return;
	}
	CrashClearing = Site;
	if (Site->HasWildlands())
	{
		if (AQRWaterSource_Runoff* Creek = W->SpawnActorDeferred<AQRWaterSource_Runoff>(
			AQRWaterSource_Runoff::StaticClass(), Xf, Site, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Creek->LayoutSeed = WG->WorldSeed;
			Creek->FinishSpawning(Xf);
		}
	}
	if (!IsWorldBuildActive()) while (!Site->BuildNextSector()) {}
	UE_LOG(LogTemp, Log, TEXT("[QRClearing] Ground collision verified at start, Z=%.1f"), Check.ImpactPoint.Z);
	SurfaceStartLocation.Z = Check.ImpactPoint.Z + 150.0;
}

void AQRGameMode::ComputeSurfaceStart(bool bNeedDevFloor)
{
	if (HasCrashClearing()) return; // locked before scatter and POIs
	UWorld* W = GetWorld();
	if (!W) return;
	UQRWorldGenSubsystem* WG = W->GetSubsystem<UQRWorldGenSubsystem>();
	if (!WG || !WG->bGenerated) return;

	// Seeded azimuth on the outer Surface ring (band Frac > 0.70). The
	// subsystem owns the formula so worldgen can keep wrecks clear of it.
	const FVector Seeded = WG->GetSurfaceStartXY();
	const float RingCm = Seeded.Size2D();
	const float Az0    = FMath::Atan2(Seeded.Y, Seeded.X);

	// The seeded point only has ground when the level's terrain reaches
	// the ring. A smaller level (L_DevTest's 8 km floor under a 16 km
	// worldgen map) used to put the player, the village and the fauna
	// burst in the void: they fell for minutes and the pawn died at
	// KillZ, leaving an empty blue sky. Search outward-first: the seeded
	// azimuth, then the rest of the ring, then smaller rings.
	bHasSurfaceStart = false;
	static const float RadiusFrac[] = { 1.0f, 0.85f, 0.7f, 0.55f, 0.4f, 0.25f, 0.1f, 0.0f };
	const int32 NumAz = 16;
	for (const float Frac : RadiusFrac)
	{
		for (int32 a = 0; a < NumAz; ++a)
		{
			// 0, +1, -1, +2, -2 ... steps around the ring from the seed.
			const int32 Step = ((a + 1) / 2) * ((a % 2) ? 1 : -1);
			const float Az = Az0 + Step * (2.0f * PI / NumAz);
			const FVector XY(FMath::Cos(Az) * RingCm * Frac, FMath::Sin(Az) * RingCm * Frac, 0.0f);
			float GroundZ = 0.0f;
			if (!QRIsGoodStartSite(W, XY, GroundZ)) continue;

			if (bNeedDevFloor)
			{
				FHitResult Base;
				if (!QRTraceStaticGround(W, XY, Base) || !Cast<AStaticMeshActor>(Base.GetActor())) continue;
				const FBox Plate = Base.GetActor()->GetComponentsBoundingBox();
				const double Margin = QRClearing::Extent * 100.0;
				if (Plate.Max.Z - Plate.Min.Z > 300 || XY.X - Margin < Plate.Min.X ||
					XY.Y - Margin < Plate.Min.Y || XY.X + Margin > Plate.Max.X ||
					XY.Y + Margin > Plate.Max.Y) continue;
			}
			SurfaceStartLocation = FVector(XY.X, XY.Y, GroundZ + 150.0f);
			bHasSurfaceStart     = true;
			if (Frac < 1.0f || a > 0)
			{
				UE_LOG(LogTemp, Warning, TEXT("[QRGameMode] no ground at the seeded Surface start (%.1f km out) -- "
					"the level's terrain is smaller than the %.0f km worldgen map. Using (%.0f, %.0f), %.1f km from center."),
					RingCm / 100000.0f, WG->WorldMapSizeKm, XY.X, XY.Y, XY.Size2D() / 100000.0f);
			}
			else
			{
				UE_LOG(LogTemp, Log, TEXT("[QRGameMode] surface start at (%.0f, %.0f) -- %.1f km from center"),
					XY.X, XY.Y, XY.Size2D() / 100000.0f);
			}
			return;
		}
	}

	// No ground anywhere on the pattern. Leave bHasSurfaceStart false:
	// the player, village and respawn all use the level's PlayerStart.
	UE_LOG(LogTemp, Warning, TEXT("[QRGameMode] no walkable ground found for a Surface start -- "
		"using the level's PlayerStart. Does this level have a floor or landscape?"));
}

void AQRGameMode::PlacePlayerAtSurfaceStart()
{
	ComputeSurfaceStart();
	if (!bHasSurfaceStart) return;

	// Move the already-spawned pawn only. The APlayerStart is NOT moved:
	// it's a level actor (Static mobility warns), and the move was never
	// saved, so a resumed game respawned at the origin -- the deepest
	// zone. Respawn reads SurfaceStartLocation instead.
	if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		if (APawn* P = PC->GetPawn())
		{
			P->SetActorLocation(SurfaceStartLocation);
		}
	}
}

FVector AQRGameMode::GetStartAnchor() const
{
	if (bHasSurfaceStart) return SurfaceStartLocation;
	if (UWorld* W = GetWorld())
	{
		TActorIterator<APlayerStart> It(W);
		if (It) return It->GetActorLocation();
	}
	return FVector::ZeroVector;
}

void AQRGameMode::EnsureColonyDog()
{
	UWorld* W = GetWorld();
	if (!W || !HasAuthority()) return;
	const AQRCharacter* Host = GetHostCharacter();
	const FVector Center = Host ? Host->GetActorLocation() : GetStartAnchor();
	const double Yaw = Host ? Host->GetActorRotation().Yaw : 0.0;
	AQRWildlife_ColonyDog* Dog = nullptr;
	for (TActorIterator<AQRWildlife_ColonyDog> It(W); It; ++It)
	{
		if (It->IsDead() || It->BehaviorTree) continue;
		if (It->bFollowHost) return;
		if (!Dog || FVector::DistSquared(It->GetActorLocation(), Center) <
			FVector::DistSquared(Dog->GetActorLocation(), Center)) Dog = *It;
	}

	if (!Dog)
	{
		FVector Spot;
		if (AQRWildlife_ColonyDog::FindCompanionSpot(W, Center, Yaw, nullptr, Spot))
		{
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
			Dog = W->SpawnActor<AQRWildlife_ColonyDog>(AQRWildlife_ColonyDog::StaticClass(),
				Spot, FRotator(0, Yaw, 0), SP);
		}
	}
	if (Dog)
	{
		Dog->bFollowHost = true;
		Dog->SetDormant(false);
		Dog->SetNavInvokerActive(true);
		UE_LOG(LogTemp, Log, TEXT("[QRDog] Companion %s at %s"), *Dog->GetName(), *Dog->GetActorLocation().ToString());
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRDog] No clear spawn near %s"), *Center.ToString());
	}
}

void AQRGameMode::SpawnStarterVillageAtStart()
{
	UWorld* W = GetWorld();
	if (!W) return;

	// Anchor on the Surface-ring start (or the PlayerStart before one
	// has been computed).
	const FVector Center = GetStartAnchor();

	// Depot, farm plots and weapon rack first, so the colonists' BeginPlay
	// work-post resolution finds the plots. Self-guards against doubling,
	// and runs even when an editor village already exists.
	{
		FQRBootScope Boot(TEXT("SpawnColonyInfrastructure"));
		SpawnColonyInfrastructure();
	}

	// Don't double a village that already exists near the start (editor-
	// authored, or an earlier call).
	if (HasStarterVillageNear(Center))
	{
		EnsureColonyDog();
		return;
	}

	int32 Placed = 0;
	for (int32 i = 0; i < StarterColonistCount; ++i)
	{
		if (SpawnStarterColonist(i, Center)) ++Placed;
	}

	SpawnFieldVeterans(Center);
	// One colony dog, per tradition (skipped if one already lives).
	{
		FQRBootScope Boot(TEXT("EnsureColonyDog"));
		EnsureColonyDog();
	}

	UE_LOG(LogTemp, Log, TEXT("[QRGameMode] runtime starter village: %d colonists at (%.0f, %.0f)"),
		Placed, Center.X, Center.Y);
}

bool AQRGameMode::HasStarterVillageNear(const FVector& Center) const
{
	UWorld* W = GetWorld();
	if (!W) return false;
	for (TActorIterator<AQRNPCColonist> It(W); It; ++It)
	{
		if (FVector::DistSquared2D(It->GetActorLocation(), Center) < FMath::Square(300000.0f))
		{
			return true;
		}
	}
	return false;
}

bool AQRGameMode::SpawnStarterColonist(int32 Index, const FVector& Center)
{
	UWorld* W = GetWorld();
	if (!W) return false;

	// Set the name before FinishSpawning just as the save path does.
	// The native appearance pilot uses that identity even after a job change.

	static const EQRNPCRole Roles[] = {
		EQRNPCRole::Farmer, EQRNPCRole::Guard, EQRNPCRole::Medic,
		EQRNPCRole::Farmer, EQRNPCRole::Builder, EQRNPCRole::Cook,
		EQRNPCRole::Guard, EQRNPCRole::Hauler,
	};
	static const TCHAR* Names[] = {
		// The user's list: qr_spawn_starter_village.py, first eight of twenty.
		TEXT("Agnieszka Wrona"), TEXT("Craig Stubbs"), TEXT("Wanjiru Kamau"), TEXT("Bogdan Lupu"),
		TEXT("Siobhan Keane"), TEXT("Hyun-woo Seo"), TEXT("Rhiannon Pugh"), TEXT("Edson Pacheco"),
	};

	const int32 i = Index;
	const float Angle = (i / static_cast<float>(StarterColonistCount)) * 2.0f * PI;
	FVector Loc = Center + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * 4000.0f;
	// WorldStatic ground only (not a pawn), and no ground = no
	// colonist: one spawned over the void falls until KillZ.
	FHitResult Hit;
	if (!QRTraceStaticGround(W, Loc, Hit)) return false;
	Loc.Z = Hit.ImpactPoint.Z + 95.0f;

	FTransform Xform(FRotator(0, FMath::FRandRange(0.0f, 360.0f), 0), Loc);
	AQRNPCColonist* NPC = W->SpawnActorDeferred<AQRNPCColonist>(
		AQRNPCColonist::StaticClass(), Xform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!NPC) return false;
	NPC->ColonistRole = Roles[i % UE_ARRAY_COUNT(Roles)];
	NPC->DisplayName  = FText::FromString(Names[i % UE_ARRAY_COUNT(Names)]);
	// A village bigger than the name list repeats names; give the
	// repeats their own colours rather than identical twins.
	if (i >= static_cast<int32>(UE_ARRAY_COUNT(Names)))
	{
		const FString Name = Names[i % UE_ARRAY_COUNT(Names)];
		FQRNPCAppearance Look;
		Look.Preset   = QRAppearance::SurvivorPreset();
		Look.BodyType = QRAppearance::BodyTypeForName(Name);
		Look.Seed     = QRAppearance::SeedForName(FString::Printf(TEXT("%s#%d"), *Name, i));
		NPC->SetAppearance(Look);
	}
	// Survival: fellow crash survivors, not a colony yet -- the player
	// talks them round and invites them in (GDD MQ_002, talk menu).
	// Starting trust 15..35 by name, so a few come round quickly.
	// Creative keeps the ready-made colony.
	if (!bCreativeMode)
	{
		NPC->bRecruited = false;
		NPC->Rapport    = 15.0f + static_cast<float>(GetTypeHash(NPC->DisplayName.ToString()) % 21u);
	}
	NPC->FinishSpawning(Xform);
	return true;
}

void AQRGameMode::SpawnFieldVeterans(const FVector& Center)
{
	UWorld* W=GetWorld();
	if (!W) return;
	for (TActorIterator<AQRNPCColonist> It(W); It; ++It)
		if (It->Career.bVeteran) return;
	const EQRNPCRole Crafts[]={EQRNPCRole::Medic,EQRNPCRole::Engineer,EQRNPCRole::Guard};
	// Same list, from its far end: a village laid out in the editor starts at the front.
	const TCHAR* Names[]={TEXT("Khadija Ouazzani"),TEXT("Gintaras Petkus"),TEXT("Desmond Tull")};
	for (int32 I=0; I<3; ++I)
	for (int32 Attempt=0; Attempt<12; ++Attempt)
	{
		const double Angle=I*2.094+.24+Attempt*.12;
		FVector At=Center+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*(14500+I*4500);
		FHitResult Hit;
		if (!QRTraceStaticGround(W,At,Hit) || Hit.ImpactNormal.Z<.94) continue;
		if (auto* Site=Cast<AQRCrashClearing>(Hit.GetActor()))
		{
			const FVector Local=(Hit.ImpactPoint-Site->GetActorLocation())*.01;
			if (!Site->IsTerrain(Hit.GetComponent()) ||
				(Site->HasWildlands() && QRWildlands::Bank(Site->LayoutSeed,Local.X,Local.Y)<.5)) continue;
		}
		At.Z=Hit.ImpactPoint.Z+95;
		if (W->OverlapBlockingTestByChannel(At,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(45,90))) continue;
		const FTransform Pose(FRotator(0,180,0),At);
		auto* Person=W->SpawnActorDeferred<AQRNPCColonist>(AQRNPCColonist::StaticClass(),Pose,nullptr,nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Person) break;
		Person->DisplayName=FText::FromString(Names[I]);
		Person->bRecruited=false;
		Person->ColonistRole=Crafts[I];
		Person->Career.bVeteran=true;
		Person->FinishSpawning(Pose);
		break;
	}
}

void AQRGameMode::SpawnStarterFaunaBurst()
{
	UWorld* W = GetWorld();
	if (!W) return;
	const FVector Center = GetStartAnchor();

	// Starter ecology: mostly grazers, one predator to make it honest.
	static const TCHAR* StarterSpecies[] = {
		TEXT("AshbackBoar"), TEXT("GlasshornRunner"), TEXT("RidgebackGrazer"),
		TEXT("ShardbackGrazer"), TEXT("ThornhideDray"), TEXT("HookjawStalker"),
	};
	static const int32 CountPer[] = { 3, 3, 3, 2, 1, 1 };

	TArray<UClass*> Derived;
	GetDerivedClasses(AQRWildlifeBase::StaticClass(), Derived, true);

	// Place two adults and their calf together. The 60 m start-site check covers
	// this area, outside the 40 m village and the grazer's 20 m flee radius.
	const APlayerController* Host = W->GetFirstPlayerController();
	const FRotator Heading(0.0, Host ? Host->GetControlRotation().Yaw : 0.0, 0.0);
	FRandomStream Rng(0xFA0A);
	int32 CloseGrazers = 0;
	int32 Spawned = 0;
	for (int32 s = 0; s < UE_ARRAY_COUNT(StarterSpecies); ++s)
	{
		UClass* Cls = nullptr;
		for (UClass* C : Derived)
		{
			if (!C->HasAnyClassFlags(CLASS_Abstract) && C->GetName().Contains(StarterSpecies[s]))
			{
				Cls = C;
				break;
			}
		}
		if (!Cls) continue;
		const AQRWildlifeBase* CDO = Cls->GetDefaultObject<AQRWildlifeBase>();
		const float HoistCm = FMath::Max(CDO ? CDO->BodyHeightMeters : 1.0f, 0.5f) * 100.0f;
		const bool bGrazers = CDO && CDO->SpeciesId == TEXT("ANM_RidgebackGrazer");
		const int32 HerdId = 9000 + s;
		FVector Anchor = FVector::ZeroVector;
		int32 Members = 0;
		// Give the extra calf its own stream to preserve later species' draws.
		FRandomStream CalfStream(0xCA1F);
		for (int32 i = 0; i < CountPer[s]; ++i)
		{
			FRandomStream& Draw = bGrazers && i == 2 ? CalfStream : Rng;
			const float Ang  = Draw.FRandRange(0.0f, 2.0f * PI);
			const float Dist = Draw.FRandRange(15000.0f, 50000.0f);   // 150–500 m
			FVector Loc = Center + FVector(FMath::Cos(Ang) * Dist, FMath::Sin(Ang) * Dist, 0.0f);
			FHitResult Hit;
			bool bClose = false;
			if (Members)
			{
				Loc = Anchor + Heading.RotateVector(FVector(400. * Members, 450. * Members, 0.));
			}
			if (bGrazers && !Members)
			{
				// Try both sides of the initial view before the normal distant
				// fallback. Do not move the predator or add animals on load.
				for (const double Side : {1.0, -1.0})
				{
					const FVector Offset(5100.0, Side * 700.0, 0.0);
					const FVector Candidate = Center + Heading.RotateVector(Offset);
					if (!QRTraceStaticGround(W, Candidate, Hit) || Hit.ImpactNormal.Z < 0.7 ||
						!Hit.GetComponent() || Hit.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block)
						continue;
					if (W->LineTraceTestByChannel(Center, Hit.ImpactPoint + FVector(0, 0, 100),
						ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(QRGrazerView), false,
							Host ? Host->GetPawn() : nullptr))) continue;
					bClose = true;
					break;
				}
			}
			if (!bClose && (!QRTraceStaticGround(W, Loc, Hit) || Hit.ImpactNormal.Z < 0.7f ||
				!Hit.GetComponent() || Hit.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block)) continue;
			Loc = Hit.ImpactPoint;
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride =
				ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			if (AQRWildlifeBase* A = W->SpawnActor<AQRWildlifeBase>(
				Cls, Loc + FVector(0, 0, HoistCm), FRotator(0, Draw.FRandRange(0.0f, 360.0f), 0), SP))
			{
				if (!Members) Anchor = Loc;
				A->JoinHerd(CountPer[s] > 1 ? HerdId : 0, Members++);
				if (bGrazers && FVector::DistSquared2D(Loc,Center) <= 6000.*6000.) ++CloseGrazers;
				++Spawned;
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[QRGameMode] starter fauna burst: %d animals near spawn, %d close grazers"),
		Spawned, CloseGrazers);
}

// ── Colony: anchor, alerts, food loop, leader, infrastructure ───────────

// Living, non-raider colony MEMBERS. Raiders are plain AQRNPCActors today,
// but the raid-AI check keeps a future raider colonist subclass out of the
// mouths-to-feed and the anchor centroid. Unrecruited survivors (talk menu)
// aren't colony yet: they don't eat from the depots or anchor raids.
static int32 QRForEachLivingColonist(UWorld* W, TFunctionRef<void(AQRNPCColonist*)> Fn)
{
	int32 N = 0;
	if (!W) return 0;
	for (TActorIterator<AQRNPCColonist> It(W); It; ++It)
	{
		AQRNPCColonist* C = *It;
		if (!C || C->IsActorBeingDestroyed()) continue;
		if (C->Survival && C->Survival->bIsDead) continue;
		if (!C->bRecruited) continue;
		if (C->FindComponentByClass<UQRRaidPartyAI>()) continue;
		Fn(C);
		++N;
	}
	return N;
}

bool AQRGameMode::GetColonyAnchor(FVector& OutLocation, bool* bOutSettled) const
{
	if (bOutSettled) *bOutSettled = false;
	UWorld* W = GetWorld();
	if (!W) return false;

	// Reference point: the colonists' centroid, else the start anchor.
	FVector Sum = FVector::ZeroVector;
	const int32 N = QRForEachLivingColonist(W, [&Sum](AQRNPCColonist* C) { Sum += C->GetActorLocation(); });
	const FVector Start = GetStartAnchor();
	const FVector Ref = (N > 0) ? Sum / static_cast<float>(N) : Start;

	// 1. The storage depot nearest the colony.
	const AQRDepotActor* BestDepot = nullptr;
	float BestD2 = TNumericLimits<float>::Max();
	for (TActorIterator<AQRDepotActor> It(W); It; ++It)
	{
		const float D2 = FVector::DistSquared2D(It->GetActorLocation(), Ref);
		if (D2 < BestD2) { BestD2 = D2; BestDepot = *It; }
	}
	if (BestDepot)
	{
		OutLocation = BestDepot->GetActorLocation();
		if (bOutSettled) *bOutSettled = true;
		return true;
	}

	// 2. The colonists themselves.
	if (N > 0)
	{
		OutLocation = Ref;
		if (bOutSettled) *bOutSettled = true;
		return true;
	}

	// 3. The player's base: where most of what they built stands together. It
	// was the piece nearest the start, so one wall put up on the first evening
	// was "the camp" for good. It takes a walk over every actor and some ask
	// twice a second, so the answer keeps for a while.
	const double Clock = W->GetTimeSeconds();
	if (Clock < YardGoodUntil)
	{
		OutLocation = bYard ? YardAt : Start;
		if (bOutSettled) *bOutSettled = bYard;
		return true;
	}
	YardGoodUntil = Clock + 15.0;
	bYard = false;
	constexpr double YardCm = 6400.0;
	TArray<FVector> Pieces;
	TMap<FIntPoint, int32> Yards;
	const auto YardOf = [](const FVector& At)
	{
		return FIntPoint(FMath::FloorToInt32(At.X / 6400.0), FMath::FloorToInt32(At.Y / 6400.0));
	};
	for (TActorIterator<AActor> It(W); It; ++It)
	{
		if (!It->FindComponentByClass<UQRBuildPieceTag>()) continue;
		Pieces.Add(It->GetActorLocation());
		++Yards.FindOrAdd(YardOf(Pieces.Last()));
	}
	FIntPoint Home = FIntPoint::ZeroValue;
	int32 Most = 0;
	double Far2 = 0.0;
	for (const TPair<FIntPoint, int32>& Yard : Yards)
	{
		const FVector Middle((Yard.Key.X + 0.5) * YardCm, (Yard.Key.Y + 0.5) * YardCm, Start.Z);
		const double Away2 = FVector::DistSquared2D(Middle, Start);
		if (Yard.Value < Most || (Yard.Value == Most && Away2 >= Far2)) continue;
		Home = Yard.Key;
		Most = Yard.Value;
		Far2 = Away2;
	}
	OutLocation = Start;
	if (Most > 0)
	{
		FVector Whole = FVector::ZeroVector;
		for (const FVector& At : Pieces) if (YardOf(At) == Home) Whole += At / double(Most);
		double Near2 = TNumericLimits<double>::Max();
		for (const FVector& At : Pieces)
		{
			const double Away2 = FVector::DistSquared2D(At, Whole);
			if (YardOf(At) != Home || Away2 >= Near2) continue;
			Near2 = Away2;
			OutLocation = At;
		}
		bYard = true;
		YardAt = OutLocation;
		if (bOutSettled) *bOutSettled = true;
	}
	return true;
}

void AQRGameMode::BroadcastColonyAlert(const FText& Message) const
{
	UE_LOG(LogTemp, Log, TEXT("[QR Colony] %s"), *Message.ToString());
	UWorld* W = GetWorld();
	if (!W) return;
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC) continue;
		if (!PC->IsLocalController())
		{
			// A guest's screen is on their own machine.
			if (AQRCharacter* Guest = Cast<AQRCharacter>(PC->GetPawn())) Guest->NotifyHUD(Message);
		}
		else if (AQRHUD* HUD = Cast<AQRHUD>(PC->GetHUD()))
		{
			HUD->PushNotification(Message, 8.0f, /*bIsWarning*/ true);
		}
	}
}

// Food in a depot that can be handed out now. Spoiled stock is not a ration:
// the same line the cookfire and the trial payment draw (QRCampFood::Usable).
// Nor is what still hangs on a drying rack, or the seed in a vault.
static bool QRIsStoreFood(const AQRDepotActor* Depot, const UQRItemInstance* I)
{
	if (!I || !I->Definition || I->Definition->Category != EQRItemCategory::Food || I->Quantity <= 0
		|| !QRCampFood::Usable(I->SpoilProgress)) return false;
	const AQRFoodStore* Rack = Cast<AQRFoodStore>(Depot);
	return !Rack || (!Rack->IsVault() && !Rack->IsHanging(I));
}

int32 AQRGameMode::CountDepotFood() const
{
	UWorld* W = GetWorld();
	if (!W) return 0;
	const UQRFoodLore* Lore = UQRFoodLore::Get(this);
	bool bCookAtWork = false;
	QRForEachLivingColonist(W, [&bCookAtWork](AQRNPCColonist* C) { bCookAtWork |= C->ColonistRole == EQRNPCRole::Cook && !C->IsOnTrip(); });
	int32 Total = 0;
	for (TActorIterator<AQRDepotActor> It(W); It; ++It)
	{
		const UQRInventoryComponent* Inv = It->Storage;
		if (!Inv) continue;
		for (const UQRItemInstance* I : Inv->Items)
		{
			// Known poison feeds nobody, unless there is a cook whose fire takes it out.
			if (QRIsStoreFood(*It, I) && (!Lore || Lore->Feeds(I, bCookAtWork)))
			{
				// In rations: raw food is one, a cooked dish two or more.
				const FQRFoodStats& Food = I->Definition->FoodStats;
				Total += FMath::Max(0, I->Quantity) * QRWorkday::Rations(Food.CaloriesRaw, Food.CaloriesCooked);
			}
		}
	}
	return Total;
}

float AQRGameMode::GetColonyFoodDays() const
{
	float Plates = 0.0f;      // some eat more than others (QRTraitRules.h)
	QRForEachLivingColonist(GetWorld(), [&Plates](AQRNPCColonist* C) { Plates += QRPeople::Of(*C).Eats; });
	Plates += UQRCaptiveDirector::HeldBy(this);   // prisoners eat too
	const float PerDay = Plates * FoodRationPerColonistPerDay;
	if (PerDay <= 0.0f) return 0.0f;
	return CountDepotFood() / PerDay;
}

void AQRGameMode::ConsumeDailyRations(int32 Days)
{
	UWorld* W = GetWorld();
	if (!W || Days <= 0 || FoodRationPerColonistPerDay <= 0.0f) return;
	float Plates = 0.0f;
	const int32 Mouths = QRForEachLivingColonist(W, [&Plates](AQRNPCColonist* C) { Plates += QRPeople::Of(*C).Eats; });
	if (Mouths <= 0) return;
	Plates += UQRCaptiveDirector::HeldBy(this);

	const float Need = Plates * FoodRationPerColonistPerDay * Days * RationShare + RationCarry;
	const bool bWaited = RationCarry >= 1.0f;   // yesterday they waited for a taster's word
	// Below zero = yesterday's dish still feeds them.
	const int32 Wanted = FMath::Max(0, FMath::FloorToInt(Need));
	RationCarry = Need - Wanted;
	int32 ToEat = Wanted;
	int32 FromDishes = 0;

	// What people know to be safe first, cooked meals before raw food, then
	// what nobody has eaten yet, and never what is known to make ill
	// (UQRFoodLore::ServingOf). The oldest goes first. By stack, not by id, so
	// a rotten stack of the same food is neither eaten nor counted.
	UQRFoodLore* Lore = UQRFoodLore::Get(this);
	struct FServing { UQRInventoryComponent* Store; UQRItemInstance* Food; int32 Worth; int32 Rank; };
	TArray<FServing> Table;
	int32 Harmful = 0;
	for (TActorIterator<AQRDepotActor> It(W); It; ++It)
	{
		UQRInventoryComponent* Inv = It->Storage;
		if (!Inv) continue;
		for (UQRItemInstance* I : Inv->Items)
		{
			if (!QRIsStoreFood(*It, I)) continue;
			const QRSick::EServe Known = Lore ? Lore->ServingOf(I) : QRSick::EServe::Safe;
			if (Known == QRSick::EServe::Never) { Harmful += I->Quantity; continue; }
			const FQRFoodStats& Food = I->Definition->FoodStats;
			const int32 Worth = QRWorkday::Rations(Food.CaloriesRaw, Food.CaloriesCooked);
			Table.Add({Inv, I, Worth, (Known == QRSick::EServe::Safe ? 0 : 2) + (Worth >= 2 ? 0 : 1)});
		}
	}
	Table.Sort([](const FServing& A, const FServing& B)
	{
		return A.Rank != B.Rank ? A.Rank < B.Rank : A.Food->SpoilProgress > B.Food->SpoilProgress;
	});
	TArray<AQRNPCColonist*> Eaters;
	QRForEachLivingColonist(W, [&Eaters](AQRNPCColonist* C) { Eaters.Add(C); });
	int32 Plate = FMath::RandRange(0, FMath::Max(Eaters.Num() - 1, 0));
	int32 Unknown = 0;
	int32 Held = 0;
	FText NewFood;
	TSet<FName> Tried;
	for (const FServing& Row : Table)
	{
		if (ToEat <= 0) break;
		// A food that may be poisonous for all anybody knows goes to one person
		// first. In half an hour the whole camp knows.
		int32 Most = Row.Food->Quantity;
		if (Row.Rank >= 2 && Lore && Lore->NeedsTaster(Row.Food))
		{
			bool bSecond = false;
			Tried.Add(Row.Food->Definition->ItemId, &bSecond);
			Held += (Most - (bSecond ? 0 : 1)) * Row.Worth;
			Most = bSecond ? 0 : 1;
			if (NewFood.IsEmpty()) NewFood = Row.Food->Definition->DisplayName;
		}
		// A dish feeds more than one (QRWorkday::Rations); what is left of the
		// last one counts tomorrow.
		const int32 Take = FMath::Min(FMath::DivideAndRoundUp(ToEat, Row.Worth), Most);
		if (Take <= 0) continue;
		const bool bTrial = Row.Rank >= 2 && Lore && !Eaters.IsEmpty();
		const TArray<FQRMeal> Meals = bTrial ? Lore->MealsIn(Row.Food) : TArray<FQRMeal>();
		if (!Row.Store->ConsumeInstance(Row.Food, Take)) continue;
		ToEat -= Take * Row.Worth;
		if (Row.Worth >= 2) FromDishes += Take * Row.Worth;
		if (!bTrial) continue;
		// Nobody knows this food: each serving is somebody's risk, turn by turn.
		Unknown += Take;
		for (int32 Serving = 0; Serving < Take; ++Serving, ++Plate)
			if (UQRSurvivalComponent* Body = Eaters[Plate % Eaters.Num()]->Survival) Lore->Serve(*Body, Meals);
	}
	if (ToEat < 0)
	{
		RationCarry += float(ToEat);
		ToEat = 0;
	}
	// The others eat it tomorrow, on top of tomorrow's own. One day of that is
	// no hunger yet; a second one in a row is.
	const int32 Later = bWaited ? 0 : FMath::Min(ToEat, Held);
	if (Later > 0)
	{
		ToEat -= Later;
		RationCarry += float(Later);
		BroadcastColonyAlert(FText::Format(
			NSLOCTEXT("QR", "ColonyTaster", "{0}: nobody in camp has eaten that before. One of them tries it first, the others wait until tomorrow."), NewFood));
	}
	// A cook at work: a day fed mostly on hot dishes lifts everybody a little.
	if (ColonyState && ToEat == 0 && FromDishes * 2 >= Wanted && Wanted > 0)
	{
		// Around a table, when there is a seat for everybody (QRHomeRules.h).
		const UQRCampLife* Life = UQRCampLife::Get(this);
		ColonyState->ApplyColonyMoraleEvent(QRWorkday::HotMealMorale + (Life && Life->Seats() >= Mouths ? QRHome::TableMorale : 0.0f));
	}

	UE_LOG(LogTemp, Log, TEXT("[QR Colony] %d colonist(s) ate %d of %d ration(s) over %d day(s), %d from dishes, %d serving(s) nobody knew, %d waiting for a taster, %d left alone as harmful"),
		Mouths, Wanted - ToEat - Later, Wanted, Days, FromDishes, Unknown, Later, Harmful);

	if (ToEat > 0 && Wanted > 0)
	{
		// A day with nothing to eat costs 10 colony morale, scaled by the
		// share that went missing (capped at three days' worth).
		const float Missing = static_cast<float>(ToEat) / Wanted;
		if (ColonyState) ColonyState->ApplyColonyMoraleEvent(-10.0f * Missing * FMath::Min(Days, 3));
		BroadcastColonyAlert(FText::Format(Harmful > 0
			? NSLOCTEXT("QR", "ColonyHungryPoison", "The colony went hungry: {0} of {1} rations missing. What is left in the stores makes people ill as it is: cook it or bring something else.")
			: NSLOCTEXT("QR", "ColonyHungry", "The colony went hungry: {0} of {1} rations missing. Stock the depot with food."),
			FText::AsNumber(ToEat), FText::AsNumber(Wanted)));
	}
}

void AQRGameMode::TickColonyLeader(float GameHoursElapsed)
{
	if (GameHoursElapsed <= 0.0f) return;
	if (ColonyState) ColonyState->AdvanceGameHours(GameHoursElapsed);

	// Missions age on the same game-hour clock; stale procedural ones lapse.
	if (MissionDirector) MissionDirector->AdvanceGameHours(GameHoursElapsed);

	UQRLeaderComponent* L = ColonyLeader;
	if (!L) return;
	L->AdvanceGameHours(GameHoursElapsed);

	// The colony's one blocker (S4-G2): food. Below FoodBlockerDays the
	// leader escalates toward a FetchItem directive for the staple crop;
	// it clears a day of food above the line so it doesn't flicker.
	static const FName FoodStat(TEXT("FOD_LATTICE_TUBER"));
	const int32 Mouths = QRForEachLivingColonist(GetWorld(), [](AQRNPCColonist*) {});
	static const FName FoodDirective(TEXT("LD_COLONY_FOOD"));
	if (Mouths <= 0 || FoodRationPerColonistPerDay <= 0.0f)
	{
		// Nobody left to feed: the request goes with them.
		if (MissionDirector) MissionDirector->EndDirective(FoodDirective, /*bCompleted*/ false);
		return;
	}
	const float FoodDays = GetColonyFoodDays();
	if (FoodDays < FoodBlockerDays)
	{
		L->CurrentBlockerStat = FoodStat;
		const float Short = 1.0f - FoodDays / FMath::Max(FoodBlockerDays, 0.01f);
		L->AdvanceIssueEscalation(FMath::Lerp(4.0f, 8.0f, FMath::Clamp(Short, 0.0f, 1.0f)), GameHoursElapsed);
		if (!bFoodAlertSent)
		{
			bFoodAlertSent = true;
			BroadcastColonyAlert(FText::Format(
				NSLOCTEXT("QR", "ColonyFoodLow", "Colony food is low: {0} day(s) left in the depot."),
				FText::AsNumber(FMath::FloorToInt(FoodDays))));
		}
	}
	else if (L->CurrentBlockerStat == FoodStat && FoodDays >= FoodBlockerDays + 1.0f)
	{
		if (L->IssueState != EQRLeaderIssueState::None && L->IssueState != EQRLeaderIssueState::Resolved)
		{
			L->ResolveCurrentIssue();
		}
		L->CurrentBlockerStat = NAME_None;
		bFoodAlertSent = false;
	}

	// The directive follows the leader's state rather than the one-shot
	// OnQuestIssued event, so a save, a full mission board or a late bind
	// can't lose it. It is measured from usable depot food, the same count
	// that clears the blocker -- food in the player's pack does not count.
	if (!MissionDirector) return;
	const bool bAsking = L->CurrentBlockerStat == FoodStat && L->IssueState == EQRLeaderIssueState::QuestIssued;
	const bool bOnBoard = MissionDirector->IsMissionActive(FoodDirective);
	if (bAsking)
	{
		const int32 Wanted = FMath::Max(1, FMath::CeilToInt(
			Mouths * FoodRationPerColonistPerDay * (FoodBlockerDays + 1.0f)));
		if (!bOnBoard)
		{
			MissionDirector->IssueColonyDirective(FoodDirective, FoodStat, Wanted,
				NSLOCTEXT("QR", "FoodDirectiveTitle", "Stock the depot with food"),
				NSLOCTEXT("QR", "FoodDirectiveDetail", "unspoiled food in the depot"));
			BroadcastColonyAlert(NSLOCTEXT("QR", "FoodDirectiveIssued",
				"The colony leader asks for food. Put it in the depot; food in your pack does not count."));
		}
		MissionDirector->SetDirectiveProgress(FoodDirective, CountDepotFood(), Wanted);
	}
	else if (bOnBoard)
	{
		// Over the line = done. Otherwise the leader stopped waiting (the
		// QuestIssued timeout already cost leader morale) and will ask again.
		const bool bFed = L->CurrentBlockerStat != FoodStat;
		MissionDirector->EndDirective(FoodDirective, bFed);
		if (bFed)
		{
			if (ColonyState) ColonyState->ApplyColonyMoraleEvent(5.0f);
			BroadcastColonyAlert(NSLOCTEXT("QR", "FoodDirectiveDone", "The depot is stocked. The colony breathes easier."));
		}
	}
}

void AQRGameMode::SpawnColonyInfrastructure()
{
	UWorld* W = GetWorld();
	if (!W) return;
	const FVector Center = GetStartAnchor();
	const float Near2 = FMath::Square(300000.0f);   // same 3 km as the village guard

	// Per kind, so an editor-placed depot doesn't block the plots.
	auto HasNear = [W, &Center, Near2](UClass* Cls) -> bool
	{
		for (TActorIterator<AActor> It(W, Cls); It; ++It)
		{
			if (FVector::DistSquared2D(It->GetActorLocation(), Center) < Near2) return true;
		}
		return false;
	};

	// WorldStatic only: the pawn standing on the start must not be "ground".
	auto Ground = [W](FVector P) -> FVector
	{
		FHitResult Hit;
		FCollisionQueryParams QP(SCENE_QUERY_STAT(QRColonyInfraGround), false);
		if (W->LineTraceSingleByObjectType(Hit, P + FVector(0, 0, 100000.0f),
			P - FVector(0, 0, 100000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), QP))
		{
			P.Z = Hit.ImpactPoint.Z;
		}
		return P;
	};

	UDataTable* Catalog = UQRBuildModeComponent::LoadDefaultPieceCatalog();
	auto Place = [W, Catalog, &Ground](FName PieceId, const FVector& At, float Yaw) -> AActor*
	{
		const FQRBuildPieceRow* Row = Catalog
			? Catalog->FindRow<FQRBuildPieceRow>(PieceId, TEXT("QRColonyInfra"), false) : nullptr;
		UClass* Cls = UQRBuildModeComponent::ResolvePieceClass(Row, PieceId);
		if (!Cls) return nullptr;
		const FTransform Xf(FRotator(0.0f, Yaw, 0.0f), Ground(At));
		return UQRBuildModeComponent::SpawnPlacedPiece(W, nullptr, PieceId, Xf, FGuid::NewGuid(), Cls);
	};

	int32 Placed = 0;

	// Storage depot, 9 m east of the start, stocked with ~3 days of food
	// for the starter village (8 x 0.5 a day).
	if (!HasNear(AQRDepotActor::StaticClass()))
	{
		if (AQRDepotActor* Depot = Cast<AQRDepotActor>(
			Place(UQRBuildModeComponent::StorageDepotPieceId(), Center + FVector(900.0f, 0.0f, 0.0f), 180.0f)))
		{
			++Placed;
			Depot->DisplayName = NSLOCTEXT("QR", "ColonyStores", "Colony Stores");
			if (Depot->Storage)
			{
				if (const UQRItemDefinition* Food = FQRSaveSnapshot::ResolveItemDefinition(FName(TEXT("FOD_LATTICE_TUBER"))))
				{
					int32 Rem = 0;
					Depot->Storage->TryAddByDefinition(Food, 12, Rem);
				}
			}
			StockStarterResearchKit(Depot);
		}
	}

	// Emergency weapon rack beside the depot (S4-P6: high-morale
	// colonists collect a weapon here before they fight).
	if (!HasNear(AQRArmoryRackActor::StaticClass()))
	{
		if (AActor* RackPiece = Place(UQRBuildModeComponent::WeaponRackPieceId(), Center + FVector(900.0f, -500.0f, 0.0f), 90.0f))
		{
			++Placed;
			// Two spears to start with; the militia makes the rest.
			if (AQRArmoryRackActor* Rack = Cast<AQRArmoryRackActor>(RackPiece)) Rack->AddKits(2);
		}
	}

	// A 2 x 3 farm-plot bed, 14 m west, planted with the staple crop.
	if (!HasNear(AQRFarmPlotActor::StaticClass()))
	{
		for (int32 BedRow = 0; BedRow < 2; ++BedRow)
		{
			for (int32 BedCol = 0; BedCol < 3; ++BedCol)
			{
				const FVector At = Center + FVector(-1400.0f - BedRow * 350.0f, -350.0f + BedCol * 350.0f, 0.0f);
				if (AQRFarmPlotActor* Plot = Cast<AQRFarmPlotActor>(
					Place(UQRBuildModeComponent::FarmPlotPieceId(), At, 0.0f)))
				{
					++Placed;
					// One row of seed potatoes from the ship's stores beside
					// the native tuber: the Earth crop the mutation rules are
					// about (GDD §16). Tuber if the item table lacks it.
					const FName Potato = AQRFarmPlotActor::PotatoId();
					Plot->Plant(BedRow == 1 && FQRSaveSnapshot::ResolveItemDefinition(Potato)
						? Potato : FName(TEXT("FOD_LATTICE_TUBER")));
				}
			}
		}
	}

	if (SpawnStarterWorkbench()) ++Placed;

	UE_LOG(LogTemp, Log, TEXT("[QRGameMode] colony infrastructure: %d piece(s) at (%.0f, %.0f)"),
		Placed, Center.X, Center.Y);
}

void AQRGameMode::StockStarterResearchKit(AQRDepotActor* Depot)
{
	if (!Depot || !Depot->Storage) return;
	// The reference parts the first research projects need (Camp tools,
	// T0 stations) plus the Fastener Set their supply cost asks for.
	// F6D-1: a plain struct, not TPair — TTuple's forwarding constructor is
	// explicit, so brace-initialising an array of them may not compile.
	struct FQRKitEntry { const TCHAR* Id; int32 Qty; };
	static const FQRKitEntry Kit[] = {
		{ TEXT("REF_SURVIVAL_MANUAL"), 1 },
		{ TEXT("REF_TOOLMAKING_JIG"),  1 },
		{ TEXT("CMP_FASTENER_SET"),    2 },
	};
	for (const FQRKitEntry& K : Kit)
	{
		if (const UQRItemDefinition* Def = FQRSaveSnapshot::ResolveItemDefinition(FName(K.Id)))
		{
			int32 Rem = 0;
			Depot->Storage->TryAddByDefinition(Def, K.Qty, Rem);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRGameMode] starter kit item '%s' has no definition -- run qr_seed_master_items"), K.Id);
		}
	}
}

bool AQRGameMode::SpawnStarterWorkbench()
{
	UWorld* W = GetWorld();
	if (!W) return false;
	const FVector Center = GetStartAnchor();
	const float Near2 = FMath::Square(300000.0f);   // same 3 km guard as the depot

	// Any Camp Workbench near the start counts (an editor-placed bench has
	// no piece id but defaults to the Camp Workbench in its BeginPlay).
	const FName CampId = AQRCraftingBench::CampWorkbenchPieceId();
	for (TActorIterator<AQRCraftingBench> It(W); It; ++It)
	{
		if ((It->StationPieceId.IsNone() || It->StationPieceId == CampId) &&
			FVector::DistSquared2D(It->GetActorLocation(), Center) < Near2)
		{
			return false;
		}
	}

	// 7 m north-east of the start, across from the weapon rack.
	FVector At = Center + FVector(700.0f, 600.0f, 0.0f);
	FHitResult Hit;
	FCollisionQueryParams QP(SCENE_QUERY_STAT(QRStarterBenchGround), false);
	if (W->LineTraceSingleByObjectType(Hit, At + FVector(0, 0, 100000.0f),
		At - FVector(0, 0, 100000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), QP))
	{
		At.Z = Hit.ImpactPoint.Z;
	}

	UDataTable* Catalog = UQRBuildModeComponent::LoadDefaultPieceCatalog();
	const FQRBuildPieceRow* Row = Catalog
		? Catalog->FindRow<FQRBuildPieceRow>(CampId, TEXT("QRStarterBench"), false) : nullptr;
	UClass* Cls = UQRBuildModeComponent::ResolvePieceClass(Row, CampId);
	if (!Cls) return false;
	const FTransform Xf(FRotator(0.0f, -135.0f, 0.0f), At);
	return UQRBuildModeComponent::SpawnPlacedPiece(W, nullptr, CampId, Xf, FGuid::NewGuid(), Cls) != nullptr;
}

void AQRGameMode::RefreshColonistWorkPosts()
{
	QRForEachLivingColonist(GetWorld(), [](AQRNPCColonist* C) { C->RefreshWorkPost(); });
}

void AQRGameMode::RefreshConcordat()
{
	if (IsValid(VanguardConcordat)) return;
	VanguardConcordat = nullptr;
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<AQRVanguardColony> It(W); It; ++It) { VanguardConcordat = *It; break; }
	}
}
