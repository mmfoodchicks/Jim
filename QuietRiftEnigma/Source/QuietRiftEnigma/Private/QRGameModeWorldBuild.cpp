// Loading-screen world build (LOADING_SCREEN_DESIGN.md §3-§7, 2026-12-11).
//
// AQRGameMode builds the world behind the loading screen in weighted
// stages instead of one giant BeginPlay: each frame it works on the current
// stage until WorldBuildBudgetMs is spent (at least one unit of work per
// frame), reports the stage's progress to UQRLoadingScreenSubsystem, and
// reveals the world when the last stage is done.
//
//   Prepare   seed roll / wait for the Continue save load, fauna class preload
//   WorldGen  biome grid, a few rows per frame, then the POI plan
//   Landmarks level scatter, POIs (one per unit), fauna plan, caves, play spot,
//             the save's world state
//   Wildlife  the planned animals, then the starter fauna burst
//   Colony    infrastructure, colonists (one per frame), dog, kit / save apply
//   Flora     resource + dressing streamer rings around the play spot
//   Paths     navmesh around the held player
//   Light     world rendering back on: compiles, texture streaming, exposure
//
// Every stage and wait has a timeout (Warning + [QRBoot] line, then a
// fallback), and a watchdog (WorldBuildWatchdogSeconds) flushes the rest.
// Each stage logs "[QRBoot] begin stage X" / "[QRBoot] stage X took ...".

#include "QRGameMode.h"
#include "QRCave.h"
#include "QRCrashClearing.h"
#include "QRCharacter.h"
#include "QRLoadingScreenSubsystem.h"
#include "QRLoadingScreenTypes.h"
#include "QRWorldGenSubsystem.h"
#include "QRWorldFootprint.h"
#include "QRWorldGenSeedActor.h"
#include "QRWorldGenSpawner.h"
#include "QRResourceStreamer.h"
#include "QRDressingStreamer.h"
#include "QRProceduralScatterActor.h"
#include "QRLootedRegistry.h"
#include "QRBootLog.h"
#include "Prologue/QRSurfaceWake.h"
#include "NavigationSystem.h"
#include "QRNavCoverage.h"
#include "QRWayCheck.h"
#include "ContentStreaming.h"
#include "Misc/App.h"
#include "HAL/PlatformTime.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif

#define LOCTEXT_NAMESPACE "QRWorldBuild"

namespace QRWB
{
	// Timeouts (seconds) -- LOADING_SCREEN_DESIGN.md §3 / §4.
	constexpr double SaveLoadTimeout     = 60.0;
	constexpr double WorldGenTimeout     = 90.0;
	constexpr double LandmarksTimeout    = 90.0;
	constexpr double FaunaPreloadTimeout = 20.0;
	constexpr double WildlifeTimeout     = 90.0;
	constexpr double ColonyTimeout       = 30.0;
	constexpr double FloraTimeout        = 60.0;
	constexpr double NavTimeout          = 20.0;
	// Nav invokers / dirty areas register on the next ticks after the pawn
	// moved, so "nothing to build" right away isn't trusted.
	constexpr double NavMinSeconds       = 1.0;
	constexpr double CompileTimeout      = 45.0;
	constexpr double TextureTimeout      = 8.0;
	// Bounded auto-exposure adapts behind the opaque screen.
	constexpr double ExposureSeconds     = 1.0;
	// Dressing streamers: only the inner 3x3 tiles are filled behind the
	// screen; the rest of the ring streams in after the reveal.
	constexpr int32  DressingPrimeRadius = 1;

	static const TCHAR* StageId(EQRWorldBuildStage S)
	{
		switch (S)
		{
		case EQRWorldBuildStage::Prepare:   return QRLoadStage::Prepare;
		case EQRWorldBuildStage::WorldGen:  return QRLoadStage::WorldGen;
		case EQRWorldBuildStage::Landmarks: return QRLoadStage::Landmarks;
		case EQRWorldBuildStage::Wildlife:  return QRLoadStage::Wildlife;
		case EQRWorldBuildStage::Colony:    return QRLoadStage::Colony;
		case EQRWorldBuildStage::Flora:     return QRLoadStage::Flora;
		case EQRWorldBuildStage::Paths:     return QRLoadStage::Paths;
		case EQRWorldBuildStage::Light:     return QRLoadStage::Light;
		default:                            return TEXT("None");
		}
	}

	// One plan for fresh AND resume; the weights sum to 100.
	static TArray<FQRLoadStageDesc> StagePlan()
	{
		TArray<FQRLoadStageDesc> Plan;
		Plan.Emplace(FName(QRLoadStage::Prepare),   LOCTEXT("StagePrepare",   "Charting the moon..."),     4.0f);
		Plan.Emplace(FName(QRLoadStage::WorldGen),  LOCTEXT("StageWorldGen",  "Seeding biomes..."),       14.0f);
		Plan.Emplace(FName(QRLoadStage::Landmarks), LOCTEXT("StageLandmarks", "Placing landmarks..."),    10.0f);
		Plan.Emplace(FName(QRLoadStage::Wildlife),  LOCTEXT("StageWildlife",  "Waking the wildlife..."),  22.0f);
		Plan.Emplace(FName(QRLoadStage::Colony),    LOCTEXT("StageColony",    "Raising the colony..."),   10.0f);
		Plan.Emplace(FName(QRLoadStage::Flora),     LOCTEXT("StageFlora",     "Growing flora and ore..."), 18.0f);
		Plan.Emplace(FName(QRLoadStage::Paths),     LOCTEXT("StagePaths",     "Building paths..."),       10.0f);
		Plan.Emplace(FName(QRLoadStage::Light),     LOCTEXT("StageLight",     "Settling the light..."),   12.0f);
		return Plan;
	}

	static double Now() { return FPlatformTime::Seconds(); }
}


// ─── Pipeline driver ────────────────────────────────────────────────────

void AQRGameMode::StartWorldBuild(bool bResumeFromSave)
{
	// SessionSave already tracks the read, which may have answered inline.
	bWBResume         = bResumeFromSave;
	bWBFlush          = false;
	WBStage           = EQRWorldBuildStage::None;
	WBStep            = 0;
	WBStartSeconds    = QRWB::Now();
	WBStageStartSeconds = WBStartSeconds;
	WBStepStartSeconds  = WBStartSeconds;
	WBWorkSeconds     = 0.0;
	WBFrames          = 0;
	WBSpawner.Reset();
	WBResourceStreamer.Reset();
	WBDressingStreamers.Reset();
	WBScatterActors.Reset();

	QRBoot::Mark(FString::Printf(TEXT("world build start: %s, %.1f ms of work per frame"),
		bWBResume ? TEXT("resume the save") : TEXT("fresh world"), WorldBuildBudgetMs));

	// Claim the loading screen now so the unbuilt world never shows: the
	// menu's TravelToMap already raised it (BeginLoading then only claims);
	// a direct Play raises it here.
	if (UQRLoadingScreenSubsystem* LS = UQRLoadingScreenSubsystem::Get(this))
	{
		const EQRLoadReason Reason = LS->IsLoading() ? LS->GetLoadReason() : EQRLoadReason::DirectPlay;
		LS->BeginLoading(Reason);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldBuild] no loading-screen subsystem -- building without a screen"));
	}

	// Pawns spawned at PostLogin (the host's) freeze until the reveal.
	HoldPlayersForWorldBuild(true);

	// Work starts next frame, after the map load has finished.
	WorldBuildTimerHandle = GetWorldTimerManager().SetTimerForNextTick(
		FTimerDelegate::CreateUObject(this, &AQRGameMode::TickWorldBuild));
}

void AQRGameMode::TickWorldBuild()
{
	WorldBuildTimerHandle.Invalidate();
	if (!bWorldBuildActive || !GetWorld()) return;

	const double FrameStart = QRWB::Now();
	++WBFrames;

	// First frame: declare the weighted stages, enter Prepare.
	if (WBStage == EQRWorldBuildStage::None)
	{
		if (UQRLoadingScreenSubsystem* LS = UQRLoadingScreenSubsystem::Get(this))
		{
			LS->SetStagePlan(QRWB::StagePlan());
		}
		EnterWorldBuildStage(EQRWorldBuildStage::Prepare);
	}

	// Watchdog: finish everything that matters now, skip every wait.
	if (!bWBFlush && FrameStart - WBStartSeconds >= WorldBuildWatchdogSeconds)
	{
		bWBFlush = true;
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldBuild] watchdog: still building after %.0f s (stage %s) -- "
			"finishing the remaining work now and revealing"),
			WorldBuildWatchdogSeconds, QRWB::StageId(WBStage));
		QRBoot::Mark(FString::Printf(TEXT("world build watchdog fired in stage %s"), QRWB::StageId(WBStage)));
	}
	const double Deadline = bWBFlush
		? TNumericLimits<double>::Max()
		: FrameStart + FMath::Max(WorldBuildBudgetMs, 1.0f) / 1000.0;

	// Work on the current stage; a finished stage hands the rest of the
	// frame's budget to the next one.
	double ChunkStart = FrameStart;
	while (WBStage != EQRWorldBuildStage::Done)
	{
		if (!StepWorldBuildStage(Deadline)) break;

		const double T = QRWB::Now();
		WBBootStage.AddFrame(T - ChunkStart);
		ChunkStart = T;
		EnterWorldBuildStage(static_cast<EQRWorldBuildStage>(static_cast<uint8>(WBStage) + 1));
		if (T >= Deadline) break;
	}

	const double FrameEnd = QRWB::Now();
	WBWorkSeconds += FrameEnd - FrameStart;
	if (WBStage == EQRWorldBuildStage::Done)
	{
		FinishWorldBuild();
		return;
	}
	WBBootStage.AddFrame(FrameEnd - ChunkStart);
	WorldBuildTimerHandle = GetWorldTimerManager().SetTimerForNextTick(
		FTimerDelegate::CreateUObject(this, &AQRGameMode::TickWorldBuild));
}

void AQRGameMode::EnterWorldBuildStage(EQRWorldBuildStage Stage)
{
	WBBootStage.End();
	WBStage             = Stage;
	WBStep              = 0;
	WBStageStartSeconds = QRWB::Now();
	WBStepStartSeconds  = WBStageStartSeconds;
	WBPeakRemaining     = 0.0f;
	WBNextNavProbe      = QRWB::NavMinSeconds;
	bWBLocalNavReady    = false;
	if (Stage == EQRWorldBuildStage::Done) return;

	const TCHAR* Id = QRWB::StageId(Stage);
	WBBootStage.Begin(Id);
	if (UQRLoadingScreenSubsystem* LS = UQRLoadingScreenSubsystem::Get(this))
	{
		LS->SetStage(FName(Id));
		LS->SetStageDetail(FText::GetEmpty());
	}
}

bool AQRGameMode::StepWorldBuildStage(double DeadlineSeconds)
{
	switch (WBStage)
	{
	case EQRWorldBuildStage::Prepare:   return StepWBPrepare(DeadlineSeconds);
	case EQRWorldBuildStage::WorldGen:  return StepWBWorldGen(DeadlineSeconds);
	case EQRWorldBuildStage::Landmarks: return StepWBLandmarks(DeadlineSeconds);
	case EQRWorldBuildStage::Wildlife:  return StepWBWildlife(DeadlineSeconds);
	case EQRWorldBuildStage::Colony:    return StepWBColony(DeadlineSeconds);
	case EQRWorldBuildStage::Flora:     return StepWBFlora(DeadlineSeconds);
	case EQRWorldBuildStage::Paths:     return StepWBPaths(DeadlineSeconds);
	case EQRWorldBuildStage::Light:     return StepWBLight(DeadlineSeconds);
	default:                            return true;
	}
}

double AQRGameMode::WBStepElapsed() const  { return QRWB::Now() - WBStepStartSeconds; }
double AQRGameMode::WBStageElapsed() const { return QRWB::Now() - WBStageStartSeconds; }

void AQRGameMode::WBNextStep()
{
	++WBStep;
	WBStepStartSeconds = QRWB::Now();
	WBPeakRemaining    = 0.0f;
}

void AQRGameMode::ReportWorldBuildProgress(float Fraction01, const FText& Detail)
{
	if (UQRLoadingScreenSubsystem* LS = UQRLoadingScreenSubsystem::Get(this))
	{
		LS->SetStageProgress(FMath::Clamp(Fraction01, 0.0f, 1.0f));
		if (!Detail.IsEmpty())
		{
			LS->SetStageDetail(Detail);
		}
	}
}

float AQRGameMode::WorldBuildWaitProgress(float WorkFraction01, double TimeoutSeconds) const
{
	const float TimeShare = TimeoutSeconds > 0.0
		? 0.5f * static_cast<float>(FMath::Clamp(WBStepElapsed() / TimeoutSeconds, 0.0, 1.0))
		: 0.0f;
	return FMath::Clamp(FMath::Max(WorkFraction01, TimeShare), 0.0f, 1.0f);
}


// ─── Players ────────────────────────────────────────────────────────────

void AQRGameMode::HoldPlayersForWorldBuild(bool bHold)
{
	UWorld* W = GetWorld();
	if (!W) return;
	for (TActorIterator<AQRCharacter> It(W); It; ++It)
	{
		It->SetHeldForWorldBuild(bHold);
	}
}

AQRCharacter* AQRGameMode::GetHostCharacter() const
{
	UWorld* W = GetWorld();
	if (!W) return nullptr;
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && PC->IsLocalController())
		{
			return Cast<AQRCharacter>(PC->GetPawn());
		}
	}
	APlayerController* First = W->GetFirstPlayerController();
	return First ? Cast<AQRCharacter>(First->GetPawn()) : nullptr;
}

void AQRGameMode::PlaceHostAtPlaySpot()
{
	AQRCharacter* P = GetHostCharacter();
	if (!P) return;

	// Resume: the saved spot (ApplyLoadedDataToPlayer moves it there again
	// in stage Colony). Fresh: the Surface-ring start (as
	// PlacePlayerAtSurfaceStart). Either way the streamers and the nav
	// wait then work around where the player will actually stand.
	const FVector& Saved = PendingLoadedData.PlayerData.WorldLocation;
	if (bWBResume && SessionSave.HasSnapshot() && !Saved.IsNearlyZero())
	{
		AQRCave::MakeSure(GetWorld(), Saved);             // somebody who left the game in a cave
		P->SetActorLocation(Saved);
	}
	else if (bHasSurfaceStart)
	{
		P->SetActorLocation(SurfaceStartLocation);
	}
	else
	{
		return;
	}
	QRBoot::Mark(FString::Printf(TEXT("held pawn %s placed at the play spot (%.0f, %.0f, %.0f)"),
		*P->GetName(), P->GetActorLocation().X, P->GetActorLocation().Y, P->GetActorLocation().Z));
}


// ─── Stage: Prepare ─────────────────────────────────────────────────────

bool AQRGameMode::StepWBPrepare(double DeadlineSeconds)
{
	UWorld* W = GetWorld();

	// Step 0: what world are we building? Continue waits for the save.
	if (WBStep == 0)
	{
		if (bWBResume && SessionSave.IsReading())
		{
			if (!bWBFlush && WBStepElapsed() < QRWB::SaveLoadTimeout)
			{
				ReportWorldBuildProgress(0.8f * WorldBuildWaitProgress(0.0f, QRWB::SaveLoadTimeout),
					LOCTEXT("DetailReadingSave", "Reading your save..."));
				return false;
			}
			// FinishRead makes this terminal. Even a late successful callback
			// cannot unlock the slot or apply a save to the fallback world.
			SessionSave.FinishRead(false);
			UE_LOG(LogTemp, Warning, TEXT("[QRWorldBuild] Save read timed out. Protecting slot '%s'."), *AutosaveSlotName);
			QRBoot::Mark(TEXT("stage Prepare: save load timed out -> fresh world, saving disabled"));
		}
		bWBResume = bWBResume && SessionSave.HasSnapshot();

		if (bWBResume)
		{
			// v9: Continue keeps the game's mode (pre-v9 saves migrate to creative).
			SetCreativeMode(PendingLoadedData.bCreativeMode);
			SetDifficulty(PendingLoadedData.Difficulty);

			// The looted registry goes in BEFORE the world is rebuilt:
			// PopulateLoot skips the wrecks it already holds (see
			// HandleLoadComplete; v3 saves keep the old order).
			if (PendingLoadedData.bWorldItemsCaptured)
			{
				if (UQRLootedRegistry* Looted = W ? W->GetSubsystem<UQRLootedRegistry>() : nullptr)
				{
					Looted->ImportLootedIds(PendingLoadedData.LootedContainerIds);
				}
			}
			WBSeed    = PendingLoadedData.WorldSeed;
			WBMapKm   = PendingLoadedData.WorldMapSizeKm;
			WBCellM   = PendingLoadedData.WorldCellSizeMeters;
			WBVersion = PendingLoadedData.WorldGenVersion;
			QRBoot::Mark(FString::Printf(TEXT("stage Prepare: resuming the save (seed %d, worldgen v%d, %.0f km)"),
				WBSeed, WBVersion, WBMapKm));
		}
		else
		{
			if (bAutoBootstrapWorld) RollNewGameSeed();
			WBSeed    = BootstrapWorldSeed;
			WBMapKm   = 0.0f;
			WBCellM   = 0.0f;
			WBVersion = -1;
			QRBoot::Mark(FString::Printf(TEXT("stage Prepare: fresh world, seed %d (%s mode)"),
				WBSeed, bCreativeMode ? TEXT("creative") : TEXT("survival")));
		}
		WBNextStep();
	}

	// Step 1: start loading every fauna species class now; the fauna plan
	// (stage Landmarks) waits for it, so its class resolve doesn't hitch.
	if (WBStep == 1)
	{
		AQRWorldGenSpawner* Spawner = nullptr;
		if (W)
		{
			for (TActorIterator<AQRWorldGenSpawner> It(W); It; ++It) { Spawner = *It; break; }
		}
		if (!Spawner && W && bAutoBootstrapWorld && W->GetSubsystem<UQRWorldGenSubsystem>())
		{
			Spawner = W->SpawnActor<AQRWorldGenSpawner>(AQRWorldGenSpawner::StaticClass(),
				FVector::ZeroVector, FRotator::ZeroRotator);
			if (Spawner) Spawner->FaunaPerKm2Base = BootstrapFaunaPerKm2;
		}
		WBSpawner = Spawner;
		if (Spawner && (bAutoBootstrapWorld || Spawner->IsAwaitingWorldBuild()))
		{
			Spawner->BeginFaunaClassPreload();
		}
		ReportWorldBuildProgress(1.0f);
		return true;
	}
	return true;
}


// ─── Stage: WorldGen ────────────────────────────────────────────────────

bool AQRGameMode::StepWBWorldGen(double DeadlineSeconds)
{
	UWorld* W = GetWorld();
	UQRWorldGenSubsystem* WG = W ? W->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	if (!WG)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldBuild] no worldgen subsystem -- stage WorldGen skipped"));
		return true;
	}

	// Step 0: start generation (EnsureWorldBootstrapped's generation half).
	if (WBStep == 0)
	{
		WBNextStep();
		if (bAutoBootstrapWorld)
		{
			const float WantKm      = (WBMapKm > 0.0f) ? WBMapKm : BootstrapMapSizeKm;
			const float WantCell    = (WBCellM > 0.0f) ? WBCellM : BootstrapCellSizeMeters;
			const int32 WantVersion = (WBVersion < 0) ? UQRWorldGenSubsystem::CurrentWorldGenVersion : WBVersion;

			// Already generated with another seed / size / version (nothing
			// should have, the build defers the level seed actor): rebuild
			// while nothing is populated, else warn, as EnsureWorldBootstrapped.
			if (WG->bGenerated)
			{
				const bool bSeedDiff = WG->WorldSeed != WBSeed;
				const bool bSizeDiff = WBMapKm > 0.0f
					&& !FMath::IsNearlyEqual(WG->WorldMapSizeKm, QRWorldFootprint::SizeKm(WBMapKm, WantVersion, false));
				const bool bCellDiff = WBCellM > 0.0f
					&& !FMath::IsNearlyEqual(WG->CellSizeMeters, FMath::Clamp(WBCellM, 32.0f, 1024.0f));
				const bool bVerDiff  = WG->WorldGenVersion != WantVersion;
				if (bSeedDiff || bSizeDiff || bCellDiff || bVerDiff)
				{
					bool bPopulated = false;
					for (TActorIterator<AQRWorldGenSpawner> It(W); It; ++It)
					{
						if (It->HasPopulated()) { bPopulated = true; break; }
					}
					if (bPopulated)
					{
						UE_LOG(LogTemp, Warning,
							TEXT("[QRGameMode] world already generated AND populated (seed %d v%d %.1f km), wanted "
							     "seed %d v%d -- cannot rebuild; positions may not match the terrain/POIs"),
							WG->WorldSeed, WG->WorldGenVersion, WG->WorldMapSizeKm, WBSeed, WantVersion);
					}
					else
					{
						UE_LOG(LogTemp, Log,
							TEXT("[QRGameMode] regenerating world: seed %d -> %d, version %d -> %d, %.1f km"),
							WG->WorldSeed, WBSeed, WG->WorldGenVersion, WantVersion, WG->WorldMapSizeKm);
						WG->bGenerated = false;
					}
				}
			}

			if (!WG->bGenerated && !WG->IsGenerating())
			{
				// A seed actor saved into the level only carries CONFIG; the
				// cell grid is per-session memory.
				AQRWorldGenSeedActor* SeedActor = nullptr;
				for (TActorIterator<AQRWorldGenSeedActor> It(W); It; ++It) { SeedActor = *It; break; }
				if (!SeedActor)
				{
					SeedActor = W->SpawnActor<AQRWorldGenSeedActor>(AQRWorldGenSeedActor::StaticClass(),
						FVector::ZeroVector, FRotator::ZeroRotator);
					if (SeedActor)
					{
						SeedActor->WorldMapSizeKm = WantKm;
						SeedActor->CellSizeMeters = WantCell;
					}
				}
				float GenKm   = WantKm;
				float GenCell = WantCell;
				if (SeedActor)
				{
					// A resumed save regenerates at the size it was made with,
					// even on a level-saved seed actor configured differently.
					if (WBMapKm > 0.0f) SeedActor->WorldMapSizeKm = WBMapKm;
					if (WBCellM > 0.0f) SeedActor->CellSizeMeters = WBCellM;
					SeedActor->WorldSeed = WBSeed;
					SeedActor->ClearAwaitingWorldBuild();
					GenKm   = SeedActor->WorldMapSizeKm;
					GenCell = SeedActor->CellSizeMeters;
				}
				QRBoot::Mark(FString::Printf(TEXT("worldgen BeginGenerate: seed %d, %.0f km, %.0f m cells, v%d"),
					WBSeed, GenKm, GenCell, WantVersion));
				WG->BeginGenerate(WBSeed, GenKm, GenCell, WBVersion);
			}
		}
		else
		{
			// Hand-authored level: a level seed actor's own BeginPlay auto-
			// generate (deferred to the build) runs here instead.
			for (TActorIterator<AQRWorldGenSeedActor> It(W); It; ++It)
			{
				if (!It->IsAwaitingWorldBuild()) continue;
				It->ClearAwaitingWorldBuild();
				if (!WG->bGenerated && !WG->IsGenerating())
				{
					QRBoot::Mark(FString::Printf(TEXT("worldgen BeginGenerate (level seed actor %s): seed %d, %.0f km"),
						*It->GetName(), It->WorldSeed, It->WorldMapSizeKm));
					WG->BeginGenerate(It->WorldSeed, It->WorldMapSizeKm, It->CellSizeMeters);
				}
				break;
			}
		}
	}

	if (WG->IsGenerating())
	{
		const bool bTimedOut = !bWBFlush && WBStageElapsed() >= QRWB::WorldGenTimeout;
		if (bTimedOut)
		{
			// Everything after depends on the grid: finish it in one go.
			UE_LOG(LogTemp, Warning, TEXT("[QRWorldBuild] worldgen still running after %.0f s (%d / %d rows) -- "
				"finishing synchronously"), QRWB::WorldGenTimeout, WG->GetGeneratedRowCount(), WG->GridH);
			QRBoot::Mark(TEXT("stage WorldGen timed out -> finishing the grid synchronously"));
		}
		else if (!WG->StepGenerate(DeadlineSeconds))
		{
			ReportWorldBuildProgress(0.9f * WG->GetGenerateFraction(),
				FText::Format(LOCTEXT("DetailRows", "Biome rows {0} / {1}"),
					FText::AsNumber(WG->GetGeneratedRowCount()), FText::AsNumber(WG->GridH)));
			return false;
		}
		FQRBootScope Boot(TEXT("worldgen FinishGenerate (remaining rows + POI plan)"));
		WG->FinishGenerate();
	}
	ReportWorldBuildProgress(1.0f);
	return true;
}


// ─── Stage: Landmarks ───────────────────────────────────────────────────
// Steps: 0 collect deferred level scatter, 1 generate them (one per
// frame), 2 spawner setup, 3 POIs, 4 fauna class preload wait + plan
// start, 5 fauna plan, 6 caves, 7 finish (streamer, Concordat, play spot,
// the save's world state).

bool AQRGameMode::StepWBLandmarks(double DeadlineSeconds)
{
	UWorld* W = GetWorld();
	if (!W) return true;
	UQRWorldGenSubsystem* WG = W->GetSubsystem<UQRWorldGenSubsystem>();
	const bool bTimedOut = !bWBFlush && WBStageElapsed() >= QRWB::LandmarksTimeout;
	const bool bSync     = bWBFlush || bTimedOut;
	const double Deadline = bSync ? TNumericLimits<double>::Max() : DeadlineSeconds;

	// Level scatter actors deferred by their BeginPlay. Generated right
	// after worldgen, before POIs / animals / colony exist: they trace the
	// WorldStatic channel (pawns and POI meshes block it), the same world
	// they used to see in the level's BeginPlay pass -- now with the real
	// biomes instead of a grid the GameMode was about to replace.
	if (WBStep == 0)
	{
		PrepareCrashClearing();
		if (AQRCrashClearing* Site = CrashClearing.Get())
		{
			// Each sector owns its collision. Finish before any POI, fauna,
			// player or resource trace can see a partially generated world.
			while (!Site->BuildNextSector())
			{
				if (!bSync && QRWB::Now() >= Deadline)
				{
					ReportWorldBuildProgress(.08f * Site->SectorProgress(), LOCTEXT("Relief","Raising the ridgelines..."));
					return false;
				}
			}
		}
		WBScatterActors.Reset();
		for (TActorIterator<AQRProceduralScatterActor> It(W); It; ++It)
		{
			if (It->IsAwaitingWorldBuild()) WBScatterActors.Add(*It);
		}
		WBScatterCursor = 0;
		WBNextStep();
		if (HasCrashClearing() && !bSync && QRWB::Now() >= Deadline) return false;
	}
	if (WBStep == 1)
	{
		// One per frame (each is a whole Generate), all at once on timeout:
		// nothing else would ever generate them.
		do
		{
			if (WBScatterCursor >= WBScatterActors.Num()) break;
			if (AQRProceduralScatterActor* Scatter = WBScatterActors[WBScatterCursor].Get())
			{
				Scatter->GenerateAfterWorldBuild();
			}
			++WBScatterCursor;
		}
		while (bSync);
		if (WBScatterCursor < WBScatterActors.Num())
		{
			ReportWorldBuildProgress(.08f + .07f * WBScatterCursor / WBScatterActors.Num(),
				FText::Format(LOCTEXT("DetailScatter", "Level dressing {0} / {1}"),
					FText::AsNumber(WBScatterCursor), FText::AsNumber(WBScatterActors.Num())));
			return false;
		}
		WBScatterActors.Reset();
		WBNextStep();
	}

	// Step 2: which spawner gets staged (EnsureWorldBootstrapped's
	// population half; a hand-authored level only stages a level spawner
	// that deferred its own SpawnAll).
	if (WBStep == 2)
	{
		AQRWorldGenSpawner* Spawner = WBSpawner.Get();
		if (!Spawner)
		{
			for (TActorIterator<AQRWorldGenSpawner> It(W); It; ++It) { Spawner = *It; break; }
		}
		const bool bGenerated = WG && WG->bGenerated;
		if (!Spawner && bGenerated && bAutoBootstrapWorld)
		{
			Spawner = W->SpawnActor<AQRWorldGenSpawner>(AQRWorldGenSpawner::StaticClass(),
				FVector::ZeroVector, FRotator::ZeroRotator);
			if (Spawner) Spawner->FaunaPerKm2Base = BootstrapFaunaPerKm2;
		}
		bool bStage = false;
		if (Spawner && bGenerated)
		{
			// A level-saved spawner has an empty SpawnedActors every session:
			// merely EXISTING is not populated.
			bStage = bAutoBootstrapWorld ? !Spawner->HasPopulated() : Spawner->IsAwaitingWorldBuild();
		}
		if (bStage)
		{
			Spawner->BeginStagedSpawn();
			WBSpawner = Spawner;
			WBNextStep();          // -> 3
		}
		else
		{
			WBSpawner.Reset();
			WBStep = 6;
			WBNextStep();          // -> 7
		}
	}

	AQRWorldGenSpawner* Spawner = WBSpawner.Get();
	if (WBStep >= 3 && WBStep <= 6 && !Spawner)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldBuild] worldgen spawner vanished mid-stage -- landmarks cut short"));
		WBStep = 6;
		WBNextStep();
	}

	// Step 3: POIs, one placement per unit (same order -> same Camp_NNN /
	// Remnant_NN ids), then the Concordat garrison.
	if (WBStep == 3)
	{
		if (bTimedOut)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRWorldBuild] landmarks still placing after %.0f s -- finishing POIs synchronously"),
				QRWB::LandmarksTimeout);
		}
		if (!Spawner->StepPOIs(Deadline))
		{
			ReportWorldBuildProgress(0.15f + 0.35f * Spawner->GetPOIFraction(),
				LOCTEXT("DetailPOIs", "Wrecks, camps and remnant sites..."));
			return false;
		}
		WBNextStep();
	}

	// Step 4: the fauna plan resolves every species class -- give the
	// async preload (started in Prepare) a moment first.
	if (WBStep == 4)
	{
		if (!bSync && !Spawner->IsFaunaClassPreloadDone() && WBStepElapsed() < QRWB::FaunaPreloadTimeout)
		{
			ReportWorldBuildProgress(0.5f + 0.05f * Spawner->GetFaunaClassPreloadProgress(),
				LOCTEXT("DetailFaunaClasses", "Loading wildlife species..."));
			return false;
		}
		if (!Spawner->IsFaunaClassPreloadDone())
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRWorldBuild] fauna class preload not done after %.0f s -- "
				"planning anyway (classes load synchronously)"), WBStepElapsed());
			QRBoot::Mark(TEXT("fauna class preload timed out"));
		}
		Spawner->BeginFaunaPlan();
		WBNextStep();
	}

	// Step 5: fauna plan (ground probe + placements). Finished
	// synchronously on timeout: stage Wildlife needs it.
	if (WBStep == 5)
	{
		if (!Spawner->StepFaunaPlan(Deadline))
		{
			ReportWorldBuildProgress(0.55f + 0.2f * Spawner->GetFaunaPlanFraction(),
				LOCTEXT("DetailFaunaPlan", "Mapping herds and hunting grounds..."));
			return false;
		}
		Spawner->BeginCaves();
		WBNextStep();
	}

	// Step 6: caves (cell cursor). Skipped on timeout (FinishStagedSpawn
	// warns); the watchdog flush still finishes them.
	if (WBStep == 6)
	{
		if (bTimedOut)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRWorldBuild] landmarks over %.0f s -- remaining caves skipped"),
				QRWB::LandmarksTimeout);
		}
		else if (!Spawner->StepCaves(Deadline))
		{
			ReportWorldBuildProgress(0.75f + 0.2f * Spawner->GetCaveFraction(),
				LOCTEXT("DetailCaves", "Cave mouths..."));
			return false;
		}
		WBNextStep();
	}

	// Step 7: wrap up.
	if (WBStep == 7)
	{
		if (Spawner)
		{
			Spawner->FinishStagedSpawn();
		}
		if (bAutoBootstrapWorld && WG && WG->bGenerated)
		{
			const AQRWorldGenSpawner* Counted = Spawner;
			if (!Counted)
			{
				for (TActorIterator<AQRWorldGenSpawner> It(W); It; ++It) { Counted = *It; break; }
			}
			UE_LOG(LogTemp, Log,
				TEXT("[QRGameMode] world bootstrapped (seed %d, %.0fkm, %d POI actors live)"),
				WG->WorldSeed, WG->WorldMapSizeKm, Counted ? Counted->GetSpawnedActorCount() : -1);
			// Gatherables stream around the player (idle until stage Flora).
			EnsureResourceStreamer();
		}

		// Worldgen spawns the Concordat; find it now that it exists.
		RefreshConcordat();

		// The play spot: the Surface-ring start (respawn / dog / village
		// anchor too), the held pawn moved there or to its saved spot.
		if (bAutoBootstrapWorld)
		{
			FQRBootScope Boot(TEXT("ComputeSurfaceStart"));
			ComputeSurfaceStart();
		}
		PlaceHostAtPlaySpot();

		// Resume: the save's pawn-free world state, in HandleLoadComplete's
		// order (after the world is regenerated and populated).
		if (bWBResume && SessionSave.HasSnapshot())
		{
			FQRBootScope Boot(TEXT("RestoreSavedWorldState (resume)"));
			RestoreSavedWorldState(PendingLoadedData);
		}
		ReportWorldBuildProgress(1.0f);
		return true;
	}
	return true;
}


// ─── Stage: Wildlife ────────────────────────────────────────────────────

bool AQRGameMode::StepWBWildlife(double DeadlineSeconds)
{
	AQRWorldGenSpawner* Spawner = WBSpawner.Get();

	if (WBStep == 0)
	{
		WBPlannedFauna = Spawner ? Spawner->GetPlannedFaunaCount() : 0;
		WBNextStep();
	}

	// Step 1: the planned animals, as many per frame as the budget allows
	// (the spawner's own 24-per-frame timer is not used during the build).
	if (WBStep == 1)
	{
		if (Spawner && Spawner->IsFaunaSpawnPending())
		{
			const bool bTimedOut = WBStageElapsed() >= QRWB::WildlifeTimeout;
			if (bTimedOut || bWBFlush)
			{
				// Still incremental: the rest spawns a batch per frame after
				// the reveal.
				UE_LOG(LogTemp, Warning, TEXT("[QRWorldBuild] wildlife %s with %d / %d animals placed -- "
					"the rest spawn after the reveal"),
					bWBFlush ? TEXT("cut short by the watchdog") : TEXT("over its time limit"),
					Spawner->GetSpawnedFaunaCursor(), WBPlannedFauna);
				Spawner->HandOffFaunaToTimer();
			}
			else if (!Spawner->StepFaunaSpawn(DeadlineSeconds))
			{
				ReportWorldBuildProgress(0.9f * Spawner->GetFaunaSpawnFraction(),
					FText::Format(LOCTEXT("DetailAnimals", "Animals {0} / {1}"),
						FText::AsNumber(Spawner->GetSpawnedFaunaCursor()), FText::AsNumber(WBPlannedFauna)));
				return false;
			}
		}
		WBNextStep();
	}

	// Step 2: a dozen animals near the start so the world reads alive at
	// once (fresh worlds only, as BeginFreshWorld).
	if (WBStep == 2)
	{
		if (!bWBResume && bAutoBootstrapWorld)
		{
			FQRBootScope Boot(TEXT("SpawnStarterFaunaBurst"));
			SpawnStarterFaunaBurst();
		}
		ReportWorldBuildProgress(1.0f);
		return true;
	}
	return true;
}


// ─── Stage: Colony ──────────────────────────────────────────────────────
// Fresh: 0 infrastructure, 1..8 colonists (one per frame), 9 dog, 10 kit.
// Resume: the save goes onto the host pawn (build pieces, NPCs, dog,
// hotbar, location).

bool AQRGameMode::StepWBColony(double DeadlineSeconds)
{
	if (bWBResume)
	{
		if (AQRCharacter* Host = GetHostCharacter())
		{
			ApplyLoadedDataToPlayer(Host);   // its own [QRBoot] scope
		}
		else
		{
			QRBoot::Mark(TEXT("stage Colony: no host pawn yet -- the save applies to the first pawn at the reveal"));
		}
		ReportWorldBuildProgress(1.0f);
		return true;
	}
	if (!bAutoBootstrapWorld) return true;

	const bool bSync = bWBFlush || WBStageElapsed() >= QRWB::ColonyTimeout;
	if (bSync && !bWBFlush && WBStep > 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldBuild] colony over %.0f s -- finishing synchronously"), QRWB::ColonyTimeout);
	}
	const int32 DogUnit  = StarterColonistCount + 1;
	const int32 KitUnit  = StarterColonistCount + 2;
	do
	{
		if (WBStep == 0)
		{
			// Depot, farm plots and weapon rack first, so the colonists'
			// BeginPlay work-post resolution finds the plots.
			{
				FQRBootScope Boot(TEXT("SpawnColonyInfrastructure"));
				SpawnColonyInfrastructure();
			}
			WBVillageCenter   = GetStartAnchor();
			WBColonistsPlaced = 0;
			// An existing village near the start (editor-authored) is kept,
			// and its closest available dog can follow the host.
			bWBSkipVillage = HasStarterVillageNear(WBVillageCenter);
		}
		else if (WBStep <= StarterColonistCount)
		{
			if (!bWBSkipVillage && SpawnStarterColonist(WBStep - 1, WBVillageCenter))
			{
				++WBColonistsPlaced;
			}
		}
		else if (WBStep == DogUnit)
		{
			{
				FQRBootScope Boot(TEXT("EnsureColonyDog"));
				EnsureColonyDog();
			}
			if (!bWBSkipVillage)
			{
				SpawnFieldVeterans(WBVillageCenter);
				UE_LOG(LogTemp, Log, TEXT("[QRGameMode] runtime starter village: %d colonists at (%.0f, %.0f)"),
					WBColonistsPlaced, WBVillageCenter.X, WBVillageCenter.Y);
			}
		}
		else if (WBStep == KitUnit)
		{
			// The crash-survivor kit, once, to the host (else the first
			// pawn at the reveal).
			bStarterKitPending = true;
			if (AQRCharacter* Host = GetHostCharacter())
			{
				FQRBootScope Boot(TEXT("GrantPendingStarterKit"));
				GrantPendingStarterKit(Host);
			}
		}
		++WBStep;
		// Skipped colonist units cost nothing: run on through them.
	}
	while (WBStep <= KitUnit && (bSync || (bWBSkipVillage && WBStep <= StarterColonistCount)));

	if (WBStep > KitUnit)
	{
		ReportWorldBuildProgress(1.0f);
		return true;
	}
	ReportWorldBuildProgress(static_cast<float>(WBStep) / (KitUnit + 1),
		FText::Format(LOCTEXT("DetailColonists", "Colonists {0} / {1}"),
			FText::AsNumber(FMath::Clamp(WBStep - 1, 0, StarterColonistCount)),
			FText::AsNumber(StarterColonistCount)));
	return false;
}


// ─── Stage: Flora ───────────────────────────────────────────────────────

bool AQRGameMode::StepWBFlora(double DeadlineSeconds)
{
	UWorld* W = GetWorld();
	if (!W) return true;

	if (WBStep == 0)
	{
		if (AQRCrashClearing* Site = CrashClearing.Get())
		{
			while (!Site->DressNextLayer())
			{
				if (!bWBFlush)
				{
					ReportWorldBuildProgress(0.f, LOCTEXT("DetailClearing", "Growing the crash forest..."));
					return false;
				}
			}
		}
		// Where the player will actually stand (stage Colony may have moved
		// the pawn to its saved spot).
		const AQRCharacter* P = GetHostCharacter();
		WBPlaySpot = P ? P->GetActorLocation() : GetStartAnchor();
		if (AQRCrashClearing* Site = CrashClearing.Get())
		{
			while (!Site->StepForest(WBPlaySpot,true))
			{
				if (!bWBFlush && QRWB::Now() >= DeadlineSeconds)
				{
					ReportWorldBuildProgress(0.f, LOCTEXT("DetailWoodland","Filling the forest floor..."));
					return false;
				}
			}
		}

		WBResourceStreamer.Reset();
		for (TActorIterator<AQRResourceStreamer> It(W); It; ++It)
		{
			WBResourceStreamer = *It;
			It->PrimeAround(WBPlaySpot);
			break;
		}
		WBDressingStreamers.Reset();
		for (TActorIterator<AQRDressingStreamer> It(W); It; ++It)
		{
			WBDressingStreamers.Add(*It);
			It->PrimeAround(WBPlaySpot);
		}
		WBNextStep();
	}

	auto Remaining = [this]() -> int32
	{
		int32 N = 0;
		if (const AQRResourceStreamer* RS = WBResourceStreamer.Get()) N += RS->GetPendingTileCount();
		for (const TWeakObjectPtr<AQRDressingStreamer>& Weak : WBDressingStreamers)
		{
			if (const AQRDressingStreamer* D = Weak.Get()) N += D->GetPendingTileCountWithin(QRWB::DressingPrimeRadius);
		}
		return N;
	};

	if (WBStep == 1)
	{
		WBPeakRemaining = FMath::Max(WBPeakRemaining, static_cast<float>(Remaining()));
		if (bWBFlush)
		{
			QRBoot::Mark(FString::Printf(TEXT("stage Flora: watchdog flush -- %d tile(s) left to the runtime streamers"),
				Remaining()));
			return true;
		}
		if (WBStageElapsed() >= QRWB::FloraTimeout)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRWorldBuild] flora over %.0f s -- %d tile(s) left to the runtime streamers"),
				QRWB::FloraTimeout, Remaining());
			return true;
		}

		// Dressing: one inner tile per frame (a tile is a whole scatter
		// Generate). The pending list is nearest-first, so the next pending
		// tile is an inner one while any inner one is left.
		bool bDidDressing = false;
		for (const TWeakObjectPtr<AQRDressingStreamer>& Weak : WBDressingStreamers)
		{
			AQRDressingStreamer* D = Weak.Get();
			if (D && D->GetPendingTileCountWithin(QRWB::DressingPrimeRadius) > 0)
			{
				D->GenerateNextPendingTile(WBPlaySpot);
				bDidDressing = true;
				break;
			}
		}

		// Gatherables: as many tiles as the budget allows.
		AQRResourceStreamer* RS = WBResourceStreamer.Get();
		if (RS && RS->GetPendingTileCount() > 0 && (!bDidDressing || QRWB::Now() < DeadlineSeconds))
		{
			do
			{
				RS->GenerateNextPendingTile();
			}
			while (RS->GetPendingTileCount() > 0 && QRWB::Now() < DeadlineSeconds);
		}

		const int32 Left = Remaining();
		if (Left == 0)
		{
			ReportWorldBuildProgress(1.0f);
			return true;
		}
		const float Peak = FMath::Max(WBPeakRemaining, 1.0f);
		ReportWorldBuildProgress(1.0f - Left / Peak,
			FText::Format(LOCTEXT("DetailTiles", "Ground tiles {0} / {1}"),
				FText::AsNumber(FMath::RoundToInt(Peak) - Left), FText::AsNumber(FMath::RoundToInt(Peak))));
		return false;
	}
	return true;
}


// ─── Stage: Paths ───────────────────────────────────────────────────────

bool AQRGameMode::StepWBPaths(double DeadlineSeconds)
{
	if (bWBFlush) return true;
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!Nav)
	{
		ReportWorldBuildProgress(1.0f);
		return true;
	}

	const int32 Left      = Nav->GetNumRemainingBuildTasks();
	const bool  bBuilding = Nav->IsNavigationBuildInProgress();
	WBPeakRemaining = FMath::Max(WBPeakRemaining, static_cast<float>(Left));
	const double Elapsed = WBStageElapsed();

	// Dynamic invokers can be building distant tiles indefinitely. Test
	// the actual play spot (including Continue) no more than four times/s.
	const bool bIdle = Left == 0 && !bBuilding;
	if (Elapsed >= WBNextNavProbe || (bIdle && Elapsed >= QRWB::NavMinSeconds))
	{
		WBNextNavProbe = Elapsed + 0.25;
		auto HasTile = [&](double X, double Y)
		{
			FNavLocation Projected;
			const FVector Sample = WBPlaySpot + FVector(X, Y, 0);
			return Nav->ProjectPointToNavigation(Sample, Projected, FVector(150,150,250))
				&& FVector::DistSquared2D(Projected.Location, Sample) <= 150.0 * 150.0
				&& FMath::Abs(Projected.Location.Z - Sample.Z) <= 250.0;
		};
		const bool bCenter = HasTile(0,0);
		const int32 Spokes = HasTile(1000,0) + HasTile(-1000,0) + HasTile(0,1000) + HasTile(0,-1000);
		const bool bStable = QRNavCoverage::Sample(bCenter, Spokes, bWBLocalNavReady);
		if (bStable || bIdle)
		{
			QRBoot::Mark(FString::Printf(TEXT("stage Paths: center=%d spokes=%d/4 global tasks=%d idle=%d"),
				bCenter ? 1 : 0, Spokes, Left, bIdle ? 1 : 0));
			if (!bCenter)
			{
				UE_LOG(LogTemp, Warning, TEXT("[QRNav] Idle without a tile at %s. Check nav bounds and invokers."), *WBPlaySpot.ToString());
			}
			ReportWorldBuildProgress(1.0f);
			return true;
		}
	}
	if (Elapsed >= QRWB::NavTimeout)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldBuild] navigation still building after %.0f s (%d task(s) left) -- "
			"revealing; it finishes in the background"), QRWB::NavTimeout, Left);
		QRBoot::Mark(FString::Printf(TEXT("stage Paths: nav wait timed out with %d task(s) left"), Left));
		return true;
	}
	const float Work = WBPeakRemaining > 0.0f ? 1.0f - Left / WBPeakRemaining : 0.0f;
	ReportWorldBuildProgress(WorldBuildWaitProgress(Work, QRWB::NavTimeout),
		Left > 0 ? FText::Format(LOCTEXT("DetailNav", "Path tiles left: {0}"), FText::AsNumber(Left))
		         : LOCTEXT("DetailNavSettle", "Checking the paths..."));
	return false;
}


// ─── Stage: Light ───────────────────────────────────────────────────────
// 0 world rendering back on (behind the opaque screen), 1 asset / shader
// compiles (editor), 2 texture streaming, 3 exposure settle.

bool AQRGameMode::StepWBLight(double DeadlineSeconds)
{
	const bool bCanRender = FApp::CanEverRender();

	if (WBStep == 0)
	{
		if (UQRLoadingScreenSubsystem* LS = UQRLoadingScreenSubsystem::Get(this))
		{
			LS->SetWorldRenderingSuppressed(false);
		}
		WBNextStep();
	}

	if (WBStep == 1)
	{
		int32 Compiling = 0;
#if WITH_EDITOR
		Compiling = FAssetCompilingManager::Get().GetNumRemainingAssets();
		if (GShaderCompilingManager)
		{
			Compiling += GShaderCompilingManager->GetNumRemainingJobs();
		}
#endif
		WBPeakRemaining = FMath::Max(WBPeakRemaining, static_cast<float>(Compiling));
		if (Compiling > 0 && !bWBFlush && WBStepElapsed() < QRWB::CompileTimeout)
		{
			const float Work = WBPeakRemaining > 0.0f ? 1.0f - Compiling / WBPeakRemaining : 0.0f;
			ReportWorldBuildProgress(0.6f * WorldBuildWaitProgress(Work, QRWB::CompileTimeout),
				FText::Format(LOCTEXT("DetailCompile", "Compiling shaders and assets: {0} left"),
					FText::AsNumber(Compiling)));
			return false;
		}
		if (Compiling > 0 && !bWBFlush)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRWorldBuild] %d asset / shader compile(s) still running after %.0f s -- "
				"revealing anyway"), Compiling, QRWB::CompileTimeout);
			QRBoot::Mark(TEXT("stage Light: compile wait timed out"));
		}
		WBNextStep();
	}

	if (WBStep == 2)
	{
		const int32 Wanting = bCanRender ? IStreamingManager::Get().GetNumWantingResources() : 0;
		WBPeakRemaining = FMath::Max(WBPeakRemaining, static_cast<float>(Wanting));
		if (Wanting > 0 && !bWBFlush && WBStepElapsed() < QRWB::TextureTimeout)
		{
			const float Work = WBPeakRemaining > 0.0f ? 1.0f - Wanting / WBPeakRemaining : 0.0f;
			ReportWorldBuildProgress(0.6f + 0.3f * WorldBuildWaitProgress(Work, QRWB::TextureTimeout),
				LOCTEXT("DetailTextures", "Streaming textures..."));
			return false;
		}
		if (Wanting > 0 && !bWBFlush)
		{
			QRBoot::Mark(FString::Printf(TEXT("stage Light: %d texture(s) still streaming after %.0f s -- revealing anyway"),
				Wanting, QRWB::TextureTimeout));
		}
		WBNextStep();
	}

	if (WBStep == 3)
	{
		const double SinceRenderOn = WBStageElapsed();
		if (bCanRender && !bWBFlush && SinceRenderOn < QRWB::ExposureSeconds)
		{
			ReportWorldBuildProgress(0.9f + 0.1f * static_cast<float>(SinceRenderOn / QRWB::ExposureSeconds),
				LOCTEXT("DetailExposure", "Letting your eyes adjust..."));
			return false;
		}
		ReportWorldBuildProgress(1.0f);
		return true;
	}
	return true;
}


// ─── Reveal ─────────────────────────────────────────────────────────────

void AQRGameMode::FinishWorldBuild()
{
	WBBootStage.End();
	GetWorldTimerManager().ClearTimer(WorldBuildTimerHandle);
	bWorldBuildActive = false;

	// The save / starter kit go to the host now if stage Colony had no
	// pawn to give them to (both no-op once consumed).
	if (AQRCharacter* Target = GetHostCharacter())
	{
		ApplyLoadedDataToPlayer(Target);
		GrantPendingStarterKit(Target);
	}

	// Everyone can move, look, take damage and get hungry again.
	HoldPlayersForWorldBuild(false);

	// A new survival world opens beside the crash pod. Before the guests, so
	// they land next to the host who has just been moved there.
	AQRSurfaceWake::Begin(GetHostCharacter(), bCrashPodStart, bProloguePlayed, bCreativeMode, bWBResume);

	// Guests who joined behind the loading screen: beside the host, with
	// their saved character.
	WelcomeConnectedGuests();

	// Animals a timeout / the watchdog left queued keep spawning a batch
	// per frame.
	if (AQRWorldGenSpawner* Spawner = WBSpawner.Get())
	{
		Spawner->HandOffFaunaToTimer();
	}

	// Still behind the loading screen. The ground is all there now.
	if (!bWBResume)
	{
		const FQRBootScope Boot(TEXT("ways on foot"));
		QRWayCheck::Run(GetWorld(), 0.25);
	}

	// Mission rolls + autosave start with play, not with the build.
	StartSessionTimers();

	const double Now = QRWB::Now();
	QRBoot::Mark(FString::Printf(TEXT("world build total: %.1f ms of work over %d frame(s), %.1f s wall%s"),
		WBWorkSeconds * 1000.0, WBFrames, Now - WBStartSeconds,
		bWBFlush ? TEXT(" (watchdog flush)") : TEXT("")));

	// "[QRBoot] first playable frame" now means "revealed".
	BootFirstFrameChecks  = 0;
	bBootFirstFrameLogged = false;
	BootFrameTimerHandle = GetWorldTimerManager().SetTimerForNextTick(
		FTimerDelegate::CreateUObject(this, &AQRGameMode::CheckFirstPlayableFrame));

	if (UQRLoadingScreenSubsystem* LS = UQRLoadingScreenSubsystem::Get(this))
	{
		LS->RequestReveal();
	}

	WBStage = EQRWorldBuildStage::Done;
	WBScatterActors.Reset();
	WBDressingStreamers.Reset();
	WBResourceStreamer.Reset();
}

#undef LOCTEXT_NAMESPACE
