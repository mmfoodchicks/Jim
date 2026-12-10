#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRMineralNode.h"
#include "QRMinorPOIActor.generated.h"

class UStaticMeshComponent;
class AQRHarvestableBase;

// One themed node / plant a minor POI gathers around it.
struct FQRMinorPOIClusterEntry
{
	EQRNodeKind Kind = EQRNodeKind::Stone;
	UClass*     FloraClass = nullptr;   // set = a plant instead of a node
};

/**
 * Minor POI landmark (Razorstone Ridge, Thermal Vent Field, Flooded
 * Sinkhole, Ice Tunnel, Meteor Impact Field): a mesh and a name, placed
 * by the worldgen spawner. Its gatherable cluster is not spawned here:
 * AQRResourceStreamer adds it as extra slots of the tile the POI sits in,
 * so the cluster streams and remembers depletion like any other node.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRMinorPOIActor : public AActor
{
	GENERATED_BODY()

public:
	AQRMinorPOIActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "POI")
	TObjectPtr<UStaticMeshComponent> LandmarkMesh;

	// Must be set before BeginPlay (the spawner uses a deferred spawn).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "POI")
	FName ArchetypeId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "POI")
	FText DisplayName;

	// Largest mesh extent after normalising (cm, half-size).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "POI")
	float TargetHalfExtentCm = 700.0f;

	UFUNCTION(BlueprintCallable, Category = "POI")
	void ApplyArchetypeVisual();

	static bool IsMinorArchetype(FName Archetype);
	static FText ArchetypeDisplayName(FName Archetype);
	static void GetClusterSpec(FName Archetype, TArray<FQRMinorPOIClusterEntry>& Out);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
};
