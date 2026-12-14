#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRCrashClearing.generated.h"

class UProceduralMeshComponent;
class UQRWorldGenSubsystem;
class UPrimitiveComponent;

// Procedural dev terrain. Clients receive the seed, a coarse biome field
// and landmark reservations. Geometry is built locally and never saved.
UCLASS(NotPlaceable)
class QUIETRIFTENIGMA_API AQRCrashClearing : public AActor
{
	GENERATED_BODY()

public:
	AQRCrashClearing();
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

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

private:
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Ground;

	UPROPERTY(Replicated)
	TArray<FVector> Pads;

	UPROPERTY(Replicated)
	TArray<uint8> GroveMap;

	int32 SectorCursor = 0;
	TArray<float> Heights;
	int32 NextLayer = 0;

	void BuildWreck();
	void BuildForest(bool bUnderstory);
	double GroundCm(double X, double Y) const;
};
