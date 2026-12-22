#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
struct FActorPartitionIdentifier;
class APartitionActor : public AActor
{
	UE_STUB_CLASS(APartitionActor, AActor)
	APartitionActor(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
#if WITH_EDITOR
	uint32 GridSize; virtual uint32 GetDefaultGridSize(UWorld* InWorld) const PURE_VIRTUAL(APartitionActor, return 0;); virtual FGuid GetGridGuid() const; uint32 GetGridSize() const; virtual bool IsPartitionActorNameAffectedByDataLayers() const; void SetGridSize(uint32 InGridSize); virtual bool ShouldIncludeGridSizeInLabel() const;
	virtual bool ShouldIncludeGridSizeInName(UWorld* InWorld, const FActorPartitionIdentifier& InIdentifier) const;
#endif
};
