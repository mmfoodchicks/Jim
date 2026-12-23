#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/TimerHandle.h"
#include "QRMineralNode.h"
#include "QRMinorPOIActor.generated.h"

class UStaticMeshComponent;
class AQRHarvestableBase;
struct FQRPOIPlacement;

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

	// Set by the worldgen spawner (server, before BeginPlay) on the first
	// Razorstone Ridge: it hosts Codex's Bore Eight engineering bay
	// (GDD POI_ENGINEERING_BORE) on its flat pad when imported.
	bool bBoreEightHost = false;

	static bool IsMinorArchetype(FName Archetype);
	static FText ArchetypeDisplayName(FName Archetype);
	// Bore Eight came down here.
	bool HoldsBore() const { return AssemblySet != 0; }
	static void GetClusterSpec(FName Archetype, TArray<FQRMinorPOIClusterEntry>& Out);

	// Bore Eight's host: the first RazorstoneRidge in the POI plan (fixed
	// per seed). The spawner and the resource streamer share this test.
	static bool IsBoreEightHost(const TArray<FQRPOIPlacement>& Plan, const FQRPOIPlacement& P);

	// The seed-derived yaw (degrees) the spawner gives a POI placed at
	// WorldLocation -- the same on every load.
	static float PlacementYaw(int32 WorldSeed, const FVector& WorldLocation);

	// A cluster node's world angle (radians) around the Bore Eight host:
	// angles on the bay's side (-Y in the ridge's frame) are mirrored to
	// +Y, so cluster nodes never stand under the bay floor.
	static float AngleClearOfBoreEight(float Angle, float HostYawDeg);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	// QRWreckAssembly::ESet built beside the landmark (0 = none).
	UPROPERTY(ReplicatedUsing = OnRep_AssemblySet)
	uint8 AssemblySet = 0;

	UFUNCTION()
	void OnRep_AssemblySet();

	void TryPlaceBoreEight();
	bool bAssemblyBuilt = false;

	// Bore Eight's locked rooms, on the walls inside the bay. Server.
	void FurnishBore();
	// What the landing party left: a few pieces of a hut and a locker.
	void BuildOldCamp();
	TArray<TWeakObjectPtr<class AQRWreckHatch>> Rooms;
	FTimerHandle RoomTimer;
	int32 RoomTries = 0;
};
