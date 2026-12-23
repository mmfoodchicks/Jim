#include "QRGameState.h"
#include "QRColonyStateComponent.h"
#include "QRResearchComponent.h"
#include "QRWeatherComponent.h"
#include "QRLeaderComponent.h"
#include "QRWorldClock.h"
#include "QRSkyManager.h"
#include "EngineUtils.h"
#include "QRWorldGenSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

AQRGameState::AQRGameState()
{
	ColonyState = CreateDefaultSubobject<UQRColonyStateComponent>(TEXT("ColonyState"));
	Research    = CreateDefaultSubobject<UQRResearchComponent>(TEXT("Research"));
	Weather     = CreateDefaultSubobject<UQRWeatherComponent>(TEXT("Weather"));
	ColonyLeader = CreateDefaultSubobject<UQRLeaderComponent>(TEXT("ColonyLeader"));
	// Logistics: the colony's blocker is its stockpile, so directive
	// quests come out as FetchItem missions.
	ColonyLeader->LeaderType = EQRLeaderType::Logistics;

	// Replication note: SetIsReplicatedByDefault is protected (component-
	// internal), so per-component replication is each class's own call in
	// its constructor. Colony + research already declare replicated props;
	// weather reaches clients through its broadcast events. Single-player
	// behavior is unaffected either way.
}

void AQRGameState::BeginPlay()
{
	Super::BeginPlay();

	// The host's game mode spawns a sky manager when the level has none,
	// and that actor does not replicate. A client makes its own, driven
	// by the replicated clock.
	UWorld* W = GetWorld();
	if (W && W->GetNetMode() == NM_Client)
	{
		bool bHasSky = false;
		for (TActorIterator<AQRSkyManager> It(W); It; ++It) { bHasSky = true; break; }
		if (!bHasSky)
		{
			W->SpawnActor<AQRSkyManager>(AQRSkyManager::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
		}
	}
}

void AQRGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRGameState, bCreativeMode);
	DOREPLIFETIME(AQRGameState, Difficulty);
	DOREPLIFETIME(AQRGameState, ClockSync);
	DOREPLIFETIME(AQRGameState, WorldGenNet);
	DOREPLIFETIME(AQRGameState, bWorldReady);
}

bool AQRGameState::IsCreativeMode(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine
		? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull)
		: nullptr;
	const AQRGameState* GS = World ? World->GetGameState<AQRGameState>() : nullptr;
	return GS ? GS->bCreativeMode : true;
}

int32 AQRGameState::DifficultyOf(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AQRGameState* GS = World ? World->GetGameState<AQRGameState>() : nullptr;
	return GS ? GS->Difficulty : 1;
}

namespace QRGameStateClock
{
	// The GameMode ticks its clock once a second, so its value trails the
	// continuous prediction by up to one step.
	constexpr float ResyncToleranceSeconds = 2.5f;

	QRWorldClock::FSync ToRules(const FQRClockSync& In)
	{
		QRWorldClock::FSync Out;
		Out.BaseWorldSeconds  = In.BaseWorldSeconds;
		Out.BaseServerSeconds = In.BaseServerSeconds;
		Out.Rate              = In.Rate;
		Out.DayLengthSeconds  = In.DayLengthSeconds;
		return Out;
	}
}

double AQRGameState::GetWorldClockSeconds() const
{
	return QRWorldClock::WorldSeconds(QRGameStateClock::ToRules(ClockSync), GetServerWorldTimeSeconds());
}

float AQRGameState::GetDayProgress() const
{
	return QRWorldClock::DayProgress(GetWorldClockSeconds(), ClockSync.DayLengthSeconds);
}

int32 AQRGameState::GetDayNumber() const
{
	return QRWorldClock::DayNumber(GetWorldClockSeconds(), ClockSync.DayLengthSeconds);
}

bool AQRGameState::IsNight() const
{
	return QRWorldClock::IsNight(GetDayProgress());
}

void AQRGameState::ServerSyncClock(double ActualWorldSeconds, float DayLengthSeconds, bool bForce)
{
	if (!HasAuthority()) return;
	const double ServerNow = GetServerWorldTimeSeconds();
	if (!bForce && !QRWorldClock::NeedsResync(QRGameStateClock::ToRules(ClockSync), ActualWorldSeconds,
		ServerNow, DayLengthSeconds, QRGameStateClock::ResyncToleranceSeconds))
	{
		return;
	}
	ClockSync.BaseWorldSeconds  = ActualWorldSeconds;
	ClockSync.BaseServerSeconds = ServerNow;
	ClockSync.Rate              = 1.0f;
	ClockSync.DayLengthSeconds  = DayLengthSeconds;
	ForceNetUpdate();
}

void AQRGameState::ServerPublishWorldGen(int32 Seed, float MapSizeKm, float CellMeters, int32 Version)
{
	if (!HasAuthority()) return;
	WorldGenNet.Seed       = Seed;
	WorldGenNet.MapSizeKm  = MapSizeKm;
	WorldGenNet.CellMeters = CellMeters;
	WorldGenNet.Version    = Version;
	WorldGenNet.bPublished = true;
	ForceNetUpdate();
}

void AQRGameState::OnRep_WorldGenNet()
{
	// Clients only (OnRep never runs on the server). Build the same biome
	// grid the server has, so locally streamed dressing matches it. The
	// grid is a pure function of these four values.
	if (!WorldGenNet.bPublished) return;
	UWorld* W = GetWorld();
	UQRWorldGenSubsystem* Grid = W ? W->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	if (!Grid) return;
	if (Grid->bGenerated && Grid->WorldSeed == WorldGenNet.Seed
		&& Grid->WorldGenVersion == WorldGenNet.Version
		&& FMath::IsNearlyEqual(Grid->WorldMapSizeKm, WorldGenNet.MapSizeKm)
		&& FMath::IsNearlyEqual(Grid->CellSizeMeters, WorldGenNet.CellMeters))
	{
		return;
	}
	Grid->Generate(WorldGenNet.Seed, WorldGenNet.MapSizeKm, WorldGenNet.CellMeters, WorldGenNet.Version);
}

void AQRGameState::ServerSetWorldReady(bool bReady)
{
	if (!HasAuthority() || bWorldReady == bReady) return;
	bWorldReady = bReady;
	ForceNetUpdate();
}
