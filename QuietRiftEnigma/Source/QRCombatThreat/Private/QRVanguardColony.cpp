#include "QRVanguardColony.h"
#include "QRSatelliteOutpost.h"
#include "QRFactionComponent.h"
#include "QRGameplayTags.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"

AQRVanguardColony::AQRVanguardColony()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Tower(TEXT("/Game/Meshes/Vanguard/SM_VAN_OUT_Concordat.SM_VAN_OUT_Concordat"));
	if (Tower.Succeeded())
	{
		Body->SetStaticMesh(Tower.Object);
		// The model is 12 m tall; the seat of the moon's strongest camp is 36.
		const double Half = Tower.Object->GetBounds().BoxExtent.GetMax();
		if (Half > 1.0) Body->SetRelativeScale3D(FVector(1800.0 / Half));
	}

	FactionComp = CreateDefaultSubobject<UQRFactionComponent>(TEXT("FactionComp"));
}

void AQRVanguardColony::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRVanguardColony, ActiveOutpostCount);
	DOREPLIFETIME(AQRVanguardColony, TotalOutpostCount);
	DOREPLIFETIME(AQRVanguardColony, HostilityScore);
	DOREPLIFETIME(AQRVanguardColony, HoursSinceLastDirectRaid);
}

void AQRVanguardColony::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority()) return;

	FactionComp->FactionTag        = QRGameplayTags::Faction_Vanguard;
	FactionComp->FactionDisplayName = ColonyName;
	FactionComp->InitRelation(QRGameplayTags::Faction_Player, EQRFactionStance::AtWar, -100.0f);
}

void AQRVanguardColony::RegisterOutpost(AQRSatelliteOutpost* Outpost)
{
	if (!Outpost || RegisteredOutposts.Contains(Outpost)) return;
	RegisteredOutposts.Add(Outpost);
	++TotalOutpostCount;
	++ActiveOutpostCount;
	OnRaidCapacityChanged.Broadcast();
}

void AQRVanguardColony::OnOutpostLost(AQRSatelliteOutpost* Outpost, bool bRestored)
{
	ActiveOutpostCount = FMath::Max(0, ActiveOutpostCount - 1);
	// Losing an outpost angers Voss — he interprets it as a declaration of open war
	if (!bRestored) RaiseHostility(15.0f);
	OnRaidCapacityChanged.Broadcast();
}

void AQRVanguardColony::RaiseHostility(float Amount)
{
	HostilityScore = FMath::Clamp(HostilityScore + Amount, 0.0f, 100.0f);
}

int32 AQRVanguardColony::GetTotalRaidCapacity() const
{
	return ConcordatBaseRaidSlots + ActiveOutpostCount;
}

float AQRVanguardColony::GetOutpostIntegrityRatio() const
{
	if (TotalOutpostCount <= 0) return 1.0f;
	return (float)ActiveOutpostCount / (float)TotalOutpostCount;
}

void AQRVanguardColony::GetRaidToll(float& OutGap, float& OutSize) const
{
	int32 Calls = 0, CallsLost = 0, Ranks = 0, RanksLost = 0;
	for (const TObjectPtr<AQRSatelliteOutpost>& Post : RegisteredOutposts)
	{
		if (!IsValid(Post)) continue;
		const bool bCalls = QROutpost::Of(static_cast<int32>(Post->HardpointTier)).bCalls;
		++(bCalls ? Calls : Ranks);
		if (Post->bIsDestroyed) ++(bCalls ? CallsLost : RanksLost);
	}
	const QROutpost::Toll Toll = QROutpost::Cost(CallsLost, Calls, RanksLost, Ranks);
	OutGap  = Toll.Gap;
	OutSize = Toll.Size;
}

void AQRVanguardColony::OnOutpostHeld()
{
	ActiveOutpostCount = FMath::Min(TotalOutpostCount, ActiveOutpostCount + 1);
	OnRaidCapacityChanged.Broadcast();
}

void AQRVanguardColony::ForgetOutpost(AQRSatelliteOutpost* Outpost)
{
	if (!Outpost || RegisteredOutposts.Remove(Outpost) == 0) return;
	TotalOutpostCount = FMath::Max(0, TotalOutpostCount - 1);
	if (!Outpost->bIsDestroyed) ActiveOutpostCount = FMath::Max(0, ActiveOutpostCount - 1);
	OnRaidCapacityChanged.Broadcast();
}

void AQRVanguardColony::AdvanceTime(float GameHoursElapsed)
{
	HoursSinceLastDirectRaid += GameHoursElapsed;

	// Hostility above 75 decays slowly once the direct-raid cooldown has
	// lapsed, so sustained pressure doesn't lock it at the top. (Raids
	// themselves come from the garrison camp sim -- see the header.)
	if (HostilityScore >= 75.0f && HoursSinceLastDirectRaid >= DirectRaidCooldownHours)
	{
		HostilityScore = FMath::Max(0.0f, HostilityScore - 2.0f * GameHoursElapsed);
	}
}
