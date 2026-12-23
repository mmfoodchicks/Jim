#include "QRPickedPlants.h"
#include "QRCrashClearing.h"
#include "QRHarvestableBase.h"
#include "QRProceduralScatterActor.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace QRPicked
{
	static constexpr double SeenCm  = 6000.0;   // a stump farther off is not worth the search
	static constexpr double SameCm  = 12.0;     // the plant whose middle the harvestable stands in
	static constexpr double Stump   = 0.12;     // as on the host (FForestNode::Reduce)
}

bool UQRPickedPlants::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UQRPickedPlants::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() != NM_Client) return;
	InWorld.GetTimerManager().SetTimer(Timer, this, &UQRPickedPlants::Look, 0.4f, /*bLoop*/ true);
}

void UQRPickedPlants::Look()
{
	UWorld* W = GetWorld();
	const APawn* Me = W ? UGameplayStatics::GetPlayerPawn(W, 0) : nullptr;
	if (!Me) return;
	// Batches come and go with the tiles; what stood in a gone one is forgotten.
	for (auto It = Shrunk.CreateIterator(); It; ++It)
		if (!It->Value.Batch.IsValid()) It.RemoveCurrent();

	for (TActorIterator<AQRHarvestableBase> It(W); It; ++It)
	{
		if (It->SceneRadiusCm <= 0.0f) continue;   // has a body of its own
		const FVector At = It->GetActorLocation();
		if (FVector::DistSquared(At, Me->GetActorLocation()) > FMath::Square(QRPicked::SeenCm)) continue;
		const FIntVector Key(FMath::RoundToInt32(At.X), FMath::RoundToInt32(At.Y), FMath::RoundToInt32(At.Z));
		if (FShrunk* Known = Shrunk.Find(Key))
		{
			if (It->bIsDepleted) continue;
			Known->Batch->UpdateInstanceTransform(Known->Index, Known->Original, true, true, true);
			Shrunk.Remove(Key);
			continue;
		}
		FShrunk Plant;
		if (!It->bIsDepleted || !Find(At, Plant)) continue;
		FTransform Small = Plant.Original;
		Small.SetScale3D(Small.GetScale3D() * QRPicked::Stump);
		if (Plant.Batch->UpdateInstanceTransform(Plant.Index, Small, true, true, true)) Shrunk.Add(Key, Plant);
	}
}

bool UQRPickedPlants::Find(const FVector& At, FShrunk& Out) const
{
	double Best = FMath::Square(QRPicked::SameCm);
	const auto Search = [&At, &Best, &Out](const AActor& Field)
	{
		TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent*> Batches;
		Field.GetComponents(Batches);
		for (UHierarchicalInstancedStaticMeshComponent* H : Batches)
		{
			const UStaticMesh* Body = IsValid(H) && H->IsRegistered() ? H->GetStaticMesh() : nullptr;
			if (!Body || H->Bounds.GetBox().ComputeSquaredDistanceToPoint(At) > FMath::Square(100.0)) continue;
			for (const int32 Index : H->GetInstancesOverlappingSphere(At, 60.0f, true))
			{
				FTransform Pose;
				if (!H->GetInstanceTransform(Index, Pose, true)) continue;
				const double Off = FVector::DistSquared(Body->GetBoundingBox().TransformBy(Pose).GetCenter(), At);
				if (Off >= Best) continue;
				Best = Off;
				Out.Batch = H;
				Out.Index = Index;
				Out.Original = Pose;
			}
		}
	};
	for (TActorIterator<AQRCrashClearing> It(GetWorld()); It; ++It) Search(**It);
	for (TActorIterator<AQRProceduralScatterActor> It(GetWorld()); It; ++It) Search(**It);
	return Out.Batch.IsValid();
}
