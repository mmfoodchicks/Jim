#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRCrashClearing.generated.h"

class UProceduralMeshComponent;

// A single runtime patch on the dev plate. Only the layout seed and
// actor transform travel over the network. Never saved into the map.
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

private:
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Ground;

	TArray<float> Heights;
	int32 NextLayer = 0;

	void BuildWreck();
	void BuildForest(bool bUnderstory);
	double GroundCm(double X, double Y) const;
};
