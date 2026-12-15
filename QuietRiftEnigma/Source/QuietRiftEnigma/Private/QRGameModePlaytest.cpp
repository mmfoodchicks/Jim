#include "QRGameMode.h"

#if !UE_BUILD_SHIPPING
#include "QRCharacter.h"
#include "QRCrashSiteActor.h"
#include "QRCrashClearing.h"
#include "QRWaterSource.h"
#include "QRInventoryComponent.h"
#include "QRNPCColonist.h"
#include "QRRaidPartyAI.h"
#include "QRSurvivalComponent.h"
#include "QRWorldGenSubsystem.h"
#include "QRWorldItem.h"
#include "Wildlife/QRWildlife_ColonyDog.h"
#include "CollisionQueryParams.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

namespace QRDevReport
{
	static bool HasFloor(AActor* Actor)
	{
		const FVector P = Actor->GetActorLocation();
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(QRCheckFloor), false, Actor);
		FHitResult Hit;
		return Actor->GetWorld()->LineTraceSingleByObjectType(Hit, P + FVector(0,0,60),
			P - FVector(0,0,120), FCollisionObjectQueryParams(ECC_WorldStatic), Params)
			&& Hit.GetComponent() && Hit.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block
			&& Hit.ImpactNormal.Z >= 0.7;
	}

	static void Snapshot(AQRGameMode* GM)
	{
		UWorld* W = GM->GetWorld();
		const AQRCharacter* Host = GM->GetHostCharacter();
		const UQRWorldGenSubsystem* WG = W ? W->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
		if (!WG || !Host) return;
		const FVector Player = Host->GetActorLocation();
		UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(W);
		FNavLocation Tile;
		const bool bNav = Nav && Nav->ProjectPointToNavigation(Player, Tile, FVector(150,150,250));
		int32 Major = 0, Minor = 0, Grounded = 0, Gated = 0;
		for (TActorIterator<AQRCrashSiteActor> It(W); It; ++It)
		{
			const FString Id = It->ArchetypeId.ToString();
			const bool bMajor = Id.StartsWith(TEXT("MajorCrash_"));
			if (!bMajor && !Id.StartsWith(TEXT("MinorCrash_"))) continue;
			if (bMajor) ++Major;
			else ++Minor;
			if (!It->RequiredToolItemId.IsNone()) ++Gated;
			const bool bFloor = HasFloor(*It);
			if (bFloor) ++Grounded;
			if (bMajor || !bFloor)
			{
				UE_LOG(LogTemp, Log, TEXT("[QRCheck] %s floor=%d mesh=%d section=%d scattered=%d distance=%.0f m"),
					*Id, bFloor ? 1 : 0, It->WreckMesh && It->WreckMesh->GetStaticMesh() ? 1 : 0,
					It->HasMajorSection() ? 1 : 0, It->bUnlocked ? 1 : 0, FVector::Dist2D(Player, It->GetActorLocation()) / 100.0);
			}
		}

		const FName Key(TEXT("TOL_MED_KEY"));
		int32 WorldKeys = 0, VisibleOnFloor = 0;
		for (TActorIterator<AQRWorldItem> It(W); It; ++It)
		{
			if (It->ItemId != Key) continue;
			WorldKeys += It->Quantity;
			if (It->Mesh && It->Mesh->GetStaticMesh() && !It->IsHidden() && It->Mesh->IsVisible() && HasFloor(*It))
				VisibleOnFloor += It->Quantity;
		}
		const int32 Carried = Host->Inventory ? Host->Inventory->CountItem(Key) : 0;
		UE_LOG(LogTemp, Log, TEXT("[QRCheck] seed=%d v%d %.1f km clearing=%d navAtHost=%d major=%d minor=%d grounded=%d gated=%d key(world/mesh+floor/host)=%d/%d/%d"),
			WG->WorldSeed, WG->WorldGenVersion, WG->WorldMapSizeKm, GM->HasCrashClearing() ? 1 : 0,
			bNav ? 1 : 0, Major, Minor, Grounded, Gated, WorldKeys, VisibleOnFloor, Carried);

		if (const AQRCrashClearing* Site = GM->GetCrashClearing())
		{
			if (Site->HasWildlands())
			{
				int32 Creeks = 0;
				for (TActorIterator<AQRWaterSource_Runoff> It(W); It; ++It) ++Creeks;
				UE_LOG(LogTemp, Log, TEXT("[QRCheck] terrain=%.0f%% creeks=%d forestBatches=%d/58 streamedInstances=%d"),
					Site->SectorProgress()*100.0, Creeks, Site->ForestTileCount(), Site->ForestInstanceCount());
			}
		}

		int32 Nearby = 0, Awake = 0, Grazers = 0, Companions = 0;
		int32 Rigged=0, Feeding=0, Drinking=0, Pursuing=0;
		int32 Young=0, Moving=0, Resting=0, Sleeping=0, Scavenging=0;
		double DogMeters = -1;
		for (TActorIterator<AQRWildlifeBase> It(W); It; ++It)
		{
			if (It->IsDead()) continue;
			const double Meters = FVector::Dist(Player, It->GetActorLocation()) / 100.0;
			if (const AQRWildlife_ColonyDog* Dog = Cast<AQRWildlife_ColonyDog>(*It))
			{
				if (Dog->bFollowHost) { ++Companions; DogMeters = Meters; }
				continue;
			}
			if (Meters > 100) continue;
			++Nearby;
			if (It->HasMotionSet()) ++Rigged;
			if (It->bJuvenile) ++Young;
			if (It->GetVelocity().Size2D() > 15.) ++Moving;
			if (It->AIState == EQRWildlifeAIState::Resting) ++Resting;
			if (It->AIState == EQRWildlifeAIState::Sleeping) ++Sleeping;
			if (It->AIState == EQRWildlifeAIState::Scavenging) ++Scavenging;
			if (It->AIState == EQRWildlifeAIState::Grazing) ++Feeding;
			if (It->AIState == EQRWildlifeAIState::Drinking) ++Drinking;
			if (It->AIState == EQRWildlifeAIState::Charging || It->AIState == EQRWildlifeAIState::Stalking) ++Pursuing;
			if (!It->IsDormant()) ++Awake;
			if (It->SpeciesId == TEXT("ANM_RidgebackGrazer")) ++Grazers;
		}
		UE_LOG(LogTemp, Log, TEXT("[QRCheck] wildlifeWithin100m=%d awake=%d ridgebacks=%d companions=%d dogDistance=%.1f m"),
			Nearby, Awake, Grazers, Companions, DogMeters);
		UE_LOG(LogTemp, Log, TEXT("[QRCheck] within100m motionSets=%d grazing=%d drinking=%d pursuing=%d"),
			Rigged,Feeding,Drinking,Pursuing);
		UE_LOG(LogTemp, Log, TEXT("[QRCheck] within100m young=%d moving=%d resting=%d sleeping=%d scavenging=%d"),
			Young,Moving,Resting,Sleeping,Scavenging);
	}
}
#endif

void AQRGameMode::StartDevPlaytestReport()
{
#if !UE_BUILD_SHIPPING
	if (!bAutoBootstrapWorld || UGameplayStatics::GetCurrentLevelName(this, true) != TEXT("L_DevTest")) return;
	// Sample actual spawned actors after reveal. A floor probe or assigned
	// mesh is a diagnostic only. Neither proves visibility or path access.
	FTimerHandle Snapshot, Start;
	GetWorldTimerManager().SetTimer(Snapshot, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		QRDevReport::Snapshot(this);
	}), 2.0f, false);

	// The reported villager stall began at the one-minute schedule change.
	// Compare the same living actors after that point, excluding raiders.
	GetWorldTimerManager().SetTimer(Start, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		TMap<TWeakObjectPtr<AQRNPCColonist>, FVector> Locations;
		for (TActorIterator<AQRNPCColonist> It(GetWorld()); It; ++It)
		{
			if ((It->Survival && It->Survival->bIsDead) || It->FindComponentByClass<UQRRaidPartyAI>()) continue;
			Locations.Add(TWeakObjectPtr<AQRNPCColonist>(*It), It->GetActorLocation());
		}
		FTimerHandle End;
		GetWorldTimerManager().SetTimer(End, FTimerDelegate::CreateWeakLambda(this, [this, Locations]()
		{
			int32 Moved = 0, Total = 0;
			for (const auto& Entry : Locations)
			{
				const AQRNPCColonist* NPC = Entry.Key.Get();
				if (!NPC || (NPC->Survival && NPC->Survival->bIsDead)) continue;
				++Total;
				if (FVector::DistSquared2D(Entry.Value, NPC->GetActorLocation()) > 10000.0) ++Moved;
			}
			UE_LOG(LogTemp, Log, TEXT("[QRCheck] villagers displaced over 1 m from 65 to 80 s: %d/%d"), Moved, Total);
			QRDevReport::Snapshot(this);
		}), 15.0f, false);
	}), 65.0f, false);
#endif
}
