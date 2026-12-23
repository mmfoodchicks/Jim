#include "QRSatelliteOutpost.h"
#include "QRVanguardColony.h"
#include "QRFactionComponent.h"
#include "QRGameplayTags.h"
#include "Components/SceneComponent.h"
#include "Net/UnrealNetwork.h"

AQRSatelliteOutpost::AQRSatelliteOutpost()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	// Without a root an actor has no place: every distance came out as zero.
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	FactionComp = CreateDefaultSubobject<UQRFactionComponent>(TEXT("FactionComp"));
}

void AQRSatelliteOutpost::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRSatelliteOutpost, HardpointTier);
	DOREPLIFETIME(AQRSatelliteOutpost, bIsDestroyed);
	DOREPLIFETIME(AQRSatelliteOutpost, bEmpty);
	DOREPLIFETIME(AQRSatelliteOutpost, ControlState);
}

void AQRSatelliteOutpost::BeginPlay()
{
	Super::BeginPlay();

	if (FactionComp)
	{
		FactionComp->FactionTag = QRGameplayTags::Faction_Vanguard_Satellite;
		FactionComp->InitRelation(QRGameplayTags::Faction_Player, EQRFactionStance::AtWar, -100.0f);
	}

	// Register with parent colony and compute distance-based tier
	if (HasAuthority() && ParentColony)
	{
		DistanceToConcordatM = FVector::Dist(GetActorLocation(), ParentColony->GetActorLocation()) / 100.0f;
		ParentColony->RegisterOutpost(this);

		if (!bOverrideTierManually)
		{
			HardpointTier = ComputeTierFromDistance(DistanceToConcordatM);
		}
	}
}

EQRVanguardHardpointTier AQRSatelliteOutpost::ComputeTierFromDistance(float DistanceM) const
{
	// The fields are named MaxDistM but were read as minimums, which put
	// every outpost one tier too hard (5-8 km came out ForwardPost, and
	// ListeningPost only existed past 8 km) -- S4-P15. The Concordat tier
	// is the capital itself (DistanceM ~0), never a ring outpost.
	if (DistanceM <= 1.0f)                 return EQRVanguardHardpointTier::Concordat;
	if (DistanceM <= InnerSanctumMaxDistM) return EQRVanguardHardpointTier::InnerSanctum;
	if (DistanceM <= HardpointMaxDistM)    return EQRVanguardHardpointTier::Hardpoint;
	if (DistanceM <= ForwardPostMaxDistM)  return EQRVanguardHardpointTier::ForwardPost;
	return EQRVanguardHardpointTier::ListeningPost;
}

EQRRaidExperienceTier AQRSatelliteOutpost::GetRaidTier() const
{
	switch (HardpointTier)
	{
	case EQRVanguardHardpointTier::ListeningPost:  return EQRRaidExperienceTier::Inexperienced;
	case EQRVanguardHardpointTier::ForwardPost:    return EQRRaidExperienceTier::Competent;
	case EQRVanguardHardpointTier::Hardpoint:      return EQRRaidExperienceTier::Veteran;
	case EQRVanguardHardpointTier::InnerSanctum:
	case EQRVanguardHardpointTier::Concordat:      return EQRRaidExperienceTier::Fanatic;
	default:                                       return EQRRaidExperienceTier::Inexperienced;
	}
}

void AQRSatelliteOutpost::SetHeld()
{
	if (!bIsDestroyed) return;
	bIsDestroyed = false;
	ControlState = EQRControlState::FactionControlled;
	if (ParentColony) ParentColony->OnOutpostHeld();
}

void AQRSatelliteOutpost::SetDestroyed(bool bRestored)
{
	if (bIsDestroyed) return;
	bIsDestroyed = true;
	ControlState = EQRControlState::PlayerControlled;

	if (ParentColony)
		ParentColony->OnOutpostLost(this, bRestored);

	OnOutpostDestroyed.Broadcast(this);
}
