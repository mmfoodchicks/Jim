#pragma once

#include "CoreMinimal.h"
#include "QRWorldItem.h"
#include "QRWildlifeActor.generated.h"

/**
 * A place for an animal, from the time before the animals had bodies and
 * minds of their own. Maps saved back then (L_DevTest) still hold one, and
 * the world generator falls back on it where no fauna rule fits. It is gone
 * the moment the world starts: a real animal stands in its place, which
 * hunts, flees and leaves a body to butcher like all the others.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlifeActor : public AQRWorldItem
{
	GENERATED_BODY()

public:
	// The kind of animal an item id stands for, or null. The oldest items
	// carry a name in another spelling: ANM_ShardbackGrazer is
	// ANI_SHARDBACK_GRAZER.
	static UClass* AnimalOf(FName Id);

protected:
	virtual void BeginPlay() override;
};
