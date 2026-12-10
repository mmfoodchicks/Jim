#include "QRArmoryRackActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"


AQRArmoryRackActor::AQRArmoryRackActor()
{
	PrimaryActorTick.bCanEverTick = false;

	RackMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RackMesh"));
	SetRootComponent(RackMesh);
	RackMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	// The project's armory-bench station mesh reads as a weapon rack.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RackAsset(
		TEXT("/Game/Meshes/stations/SM_ST_ARMORY_BENCH"));
	if (RackAsset.Succeeded())
	{
		RackMesh->SetStaticMesh(RackAsset.Object);
	}
}


bool AQRArmoryRackActor::CheckOutKit()
{
	if (GetKitsAvailable() <= 0) return false;
	++KitsCheckedOut;
	return true;
}


void AQRArmoryRackActor::ReturnKit()
{
	KitsCheckedOut = FMath::Max(0, KitsCheckedOut - 1);
}


AQRArmoryRackActor* AQRArmoryRackActor::FindNearestWithKit(UWorld* World, const FVector& From, float MaxRangeCm)
{
	if (!World) return nullptr;
	AQRArmoryRackActor* Best = nullptr;
	float BestD2 = MaxRangeCm * MaxRangeCm;
	for (TActorIterator<AQRArmoryRackActor> It(World); It; ++It)
	{
		AQRArmoryRackActor* Rack = *It;
		if (!Rack || Rack->GetKitsAvailable() <= 0) continue;
		const float D2 = FVector::DistSquared2D(From, Rack->GetActorLocation());
		if (D2 < BestD2)
		{
			BestD2 = D2;
			Best   = Rack;
		}
	}
	return Best;
}
