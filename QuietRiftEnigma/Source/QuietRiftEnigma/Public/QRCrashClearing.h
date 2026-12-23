#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRCrashClearing.generated.h"

class UProceduralMeshComponent;
class UQRWorldGenSubsystem;
class UPrimitiveComponent;
class UStaticMesh;
class UMaterialInterface;
class UStaticMeshComponent;
class UAudioComponent;
class UPointLightComponent;
class USoundBase;
class UHierarchicalInstancedStaticMeshComponent;

// Procedural dev terrain. Clients receive the seed, a coarse biome field
// and landmark reservations. Geometry is built locally and never saved.
UCLASS(NotPlaceable)
class QUIETRIFTENIGMA_API AQRCrashClearing : public AActor
{
	GENERATED_BODY()

public:
	AQRCrashClearing();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated)
	int32 LayoutSeed = 0;

	// One layer per call while the game mode is staging Flora.
	bool DressNextLayer();

	// Legacy bootstrap can populate the map before this actor receives BeginPlay.
	void BuildGround();

	void ConfigureWildlands(const UQRWorldGenSubsystem* WorldGen);
	bool HasWildlands() const { return !GroveMap.IsEmpty(); }
	bool BuildNextSector();
	float SectorProgress() const;
	bool IsTerrain(const UPrimitiveComponent* Component) const;

	// World coordinates in metres. Pad Z encodes a radius, not elevation.
	double PadDistance(double X, double Y) const;
	double GroveDensity(double X, double Y) const;

	// One batch per step. Boot fills the nearest cells, then Tick follows
	// the local camera independently on each machine.
	// Guests: where the other players stand (host only). The host needs the
	// trees they bump into and the plants they pick, nothing that is only seen.
	bool StepForest(const FVector& Viewer, bool bPrime, const TArray<FVector>& Guests = TArray<FVector>());
	int32 ForestTileCount() const { return ForestTiles.Num(); }
	int32 ForestInstanceCount() const;

private:
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Ground;

	UPROPERTY(Replicated)
	TArray<FVector> Pads;

	UPROPERTY(Replicated)
	TArray<uint8> GroveMap;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> ForestMeshes;

	using FForestBatch = TArray<TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent>>;
	TMap<FIntVector, FForestBatch> ForestTiles;
	TArray<FIntVector> ForestQueue;
	FIntPoint ForestCenter = FIntPoint(1000000,1000000);
	TArray<FIntPoint> ForestGuests;
	void RefreshForest(const FIntPoint& Center);
	void BuildForestTile(const FIntVector& Tile);

	int32 SectorCursor = 0;
	TArray<float> Heights;
	int32 NextLayer = 0;

	FLinearColor Surface(double X, double Y, double NormalZ) const;
	void BuildWreck();
	void DressCamp();
	void DressShore();
	void DressImpact(UMaterialInterface* Fallback);
	void DressCradle();
	// Codex Shelf04 CreekBar / DryCutbank along the creek. Server and clients
	// build the same set: their hulls block pawns.
	void DressCreekBanks();
	TWeakObjectPtr<UPointLightComponent> PodBeacon;
	void UpdateAmbience(const APawn* Viewer, float Seconds);
	TArray<TWeakObjectPtr<UStaticMeshComponent>> Reeds;
	TArray<TWeakObjectPtr<UAudioComponent>> SoundLayers;
	UPROPERTY(Transient)
	TObjectPtr<USoundBase> DistantCall;
	float NextCall = 18.f;
	int32 CallIndex = 0;
	void BuildForest(bool bUnderstory);
	double GroundCm(double X, double Y) const;
};
