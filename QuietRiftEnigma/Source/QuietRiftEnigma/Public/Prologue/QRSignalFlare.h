#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRSignalFlare.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

/**
 * A red signal flare: up in a few seconds, then down slowly under its
 * parachute, burning for half a minute. Height and glow over time are in
 * QRSurfaceWakeRules.h. Every machine draws it by itself from the moment it
 * appears there; nothing in the world reacts to it.
 */
UCLASS(NotPlaceable)
class QUIETRIFTENIGMA_API AQRSignalFlare : public AActor
{
	GENERATED_BODY()

public:
	AQRSignalFlare();

	// Server: one goes up from this place on the ground.
	static AQRSignalFlare* Launch(UWorld* World, const FVector& Ground);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Burner;
	UPROPERTY() TObjectPtr<UPointLightComponent> Glow;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
	float Age = 0.f;
};
