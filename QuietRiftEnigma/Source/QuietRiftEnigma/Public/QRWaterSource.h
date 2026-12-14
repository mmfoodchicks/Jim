#pragma once

#include "CoreMinimal.h"
#include "QRHarvestableBase.h"
#include "QRWaterSource.generated.h"

class UStaticMeshComponent;

/**
 * W1 (2026-12-10): a pool the player drinks from or fills a canteen at.
 *
 * Reuses the harvestable plumbing (the walk-through interact sphere on the
 * QRInteract channel, the resource streamer's slots, deferred spawn) but
 * has no yields and never depletes: AQRCharacter::DoInteract handles it
 * before the harvest branch, so Harvest() is never called, CanBeHarvested
 * stays true and the streamer keeps no memory for it.
 *
 * The body is a ScifiJungle water plane sized by width (TargetWidthCm),
 * lifted a few cm off the ground. Fresh pools float a waterlily or two.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWaterSource : public AQRHarvestableBase
{
	GENERATED_BODY()

public:
	AQRWaterSource();

	// Brine: half hydration per drink, and it can't be carried in a
	// canteen without a filter (F10-8).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water")
	bool bBrine = false;

	// mL per F press when drinking straight from the pool.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water", meta = (ClampMin = "1"))
	float DrinkML = 250.0f;

	UPROPERTY(VisibleAnywhere, Category = "Water")
	TObjectPtr<UStaticMeshComponent> LilyA;

	UPROPERTY(VisibleAnywhere, Category = "Water")
	TObjectPtr<UStaticMeshComponent> LilyB;

	virtual FText GetInteractVerb() const override;
	virtual void BeginPlay() override;

	// The pool and lily meshes, for the streamer's preload.
	static void GetMeshPaths(TArray<FSoftObjectPath>& Out);

private:
	void PlaceLilies();
};

// Salt pool in the thermal cracks.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWaterSource_Brine : public AQRWaterSource
{
	GENERATED_BODY()

public:
	AQRWaterSource_Brine();
};

// A single continuous water surface. Use the same water gameplay as a
// fresh pool, with a traceable triangle mesh in place of the tiny sphere.
UCLASS(NotPlaceable)
class QUIETRIFTENIGMA_API AQRWaterSource_Runoff : public AQRWaterSource
{
	GENERATED_BODY()
public:
	AQRWaterSource_Runoff();
	UPROPERTY(Replicated)
	int32 LayoutSeed = 0;

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	bool WithinReach(const FVector& Viewer, double Range) const;
};
