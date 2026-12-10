#include "QRGameState.h"
#include "QRColonyStateComponent.h"
#include "QRResearchComponent.h"
#include "QRWeatherComponent.h"
#include "QRLeaderComponent.h"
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

void AQRGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRGameState, bCreativeMode);
}

bool AQRGameState::IsCreativeMode(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine
		? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull)
		: nullptr;
	const AQRGameState* GS = World ? World->GetGameState<AQRGameState>() : nullptr;
	return GS ? GS->bCreativeMode : true;
}
