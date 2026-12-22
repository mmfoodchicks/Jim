#include "QRDepotActor.h"
#include "QRColonyActorIndex.h"
#include "QRInventoryComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "QRBuildSupplyRules.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AQRDepotActor::AQRDepotActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	InteractSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractSphere"));
	SetRootComponent(InteractSphere);
	InteractSphere->InitSphereRadius(150.0f);
	InteractSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	DepotMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DepotMesh"));
	DepotMesh->SetupAttachment(InteractSphere);
	DepotMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	// Visible default — depots had no mesh asset on any code path. The
	// project's own depot station mesh (authored at scale, so no rescale);
	// the tuber crate scaled to ~2.4 m if it's missing.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DepotAsset(
		TEXT("/Game/Meshes/stations/SM_ST_DEPOT"));
	if (DepotAsset.Succeeded())
	{
		DepotMesh->SetStaticMesh(DepotAsset.Object);
	}
	else
	{
		static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultCrate(
			TEXT("/Game/Meshes/Food/SM_FOD_TUBER_CRATE"));
		if (DefaultCrate.Succeeded())
		{
			DepotMesh->SetStaticMesh(DefaultCrate.Object);
			const float MaxExtent = DefaultCrate.Object->GetBounds().BoxExtent.GetMax();
			if (MaxExtent > 1.0f)
			{
				DepotMesh->SetRelativeScale3D(FVector(120.0f / MaxExtent)); // ~2.4 m crate
			}
		}
	}

	// Depot inventory is generous by default — a stockpile, not a
	// player pocket. Designer can tune the grid + carry capacity.
	Storage = CreateDefaultSubobject<UQRInventoryComponent>(TEXT("Storage"));

	// A fixed stockpile must not inherit a player's four pocket slots.
	Storage->MaxSlots=Storage->BaseSlots=96;
	Storage->InventoryGridW=12;
	Storage->InventoryGridH=8;
	Storage->MaxCarryWeightKg=Storage->BaseCarryWeightKg=650.f;
	Storage->MaxVolumeLiters=Storage->BaseVolumeLiters=900.f;
	DisplayName = FText::FromString(TEXT("Storage Depot"));
}

void AQRDepotActor::BeginPlay()
{
	Super::BeginPlay();
	UQRColonyActorIndex::Enter(this);
}

void AQRDepotActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UQRColonyActorIndex::Leave(this);
	Super::EndPlay(EndPlayReason);
}

void AQRDepotActor::StoragesServing(const UWorld* World, const FVector& Site,
	TArray<UQRInventoryComponent*>& Out)
{
	Out.Reset();
	if (!World) return;
	struct FNear { UQRInventoryComponent* Store; double Dist; };
	TArray<FNear> Near;
	for (AQRDepotActor* It : UQRColonyActorIndex::Depots(World))
	{
		if (!It->Storage) continue;
		const double Dist=FVector::Dist(It->GetActorLocation(),Site);
		if (QRBuildSupply::DepotServes(Dist,It->PullRadiusCm)) Near.Add({It->Storage.Get(),Dist});
	}
	Near.Sort([](const FNear& A, const FNear& B) { return A.Dist<B.Dist; });
	for (const FNear& Entry : Near) Out.Add(Entry.Store);
}
