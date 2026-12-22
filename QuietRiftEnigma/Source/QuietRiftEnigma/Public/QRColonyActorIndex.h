#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "QRColonyActorIndex.generated.h"

class AQRNPCColonist;
class AQRDepotActor;

/**
 * One list per world of the actors colony code keeps asking for:
 * villagers, depots and benches. An actor enters in BeginPlay and
 * leaves in EndPlay, so a lookup walks a few dozen entries instead of
 * every actor in a 64 km level. Exists on guests too (it lists what
 * has replicated to them).
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRColonyActorIndex : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// Call from the actor's own BeginPlay and EndPlay. Villagers and
	// depots are sorted by class; anything else is listed as a bench.
	static void Enter(AActor* Actor);
	static void Leave(AActor* Actor);

	// Live entries, oldest first. Safe to change the world while walking the copy.
	static TArray<AQRNPCColonist*> Colonists(const UObject* WorldContext);
	static TArray<AQRDepotActor*> Depots(const UObject* WorldContext);
	static TArray<AActor*> Benches(const UObject* WorldContext);

private:
	static UQRColonyActorIndex* Of(const UObject* WorldContext);

	TArray<TWeakObjectPtr<AQRNPCColonist>> People;
	TArray<TWeakObjectPtr<AQRDepotActor>> Stores;
	TArray<TWeakObjectPtr<AActor>> Tables;
};
