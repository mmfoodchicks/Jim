#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "QRPickedPlants.generated.h"

class UHierarchicalInstancedStaticMeshComponent;

/**
 * What has been picked, on a guest's own screen.
 *
 * Ferns, boulders, branches and fungi of the woods are instances in a batch.
 * Every machine builds its own batches from the same seed; the host puts a
 * harvestable (AQRHarvestableBase, no body of its own) on those near a player
 * and shrinks the instance once it is empty (QRResourceForest.cpp). A guest has
 * the harvestable but its own copy of the plant never changed. This looks at
 * the harvestables near the player and shrinks or restores the matching
 * instance. Guests only; the host has nothing to do here.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRPickedPlants : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

private:
	struct FShrunk
	{
		TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent> Batch;
		FTransform Original;
		int32 Index = INDEX_NONE;
	};
	TMap<FIntVector, FShrunk> Shrunk;   // by the harvestable's place in cm
	FTimerHandle Timer;

	void Look();
	bool Find(const FVector& At, FShrunk& Out) const;
};
