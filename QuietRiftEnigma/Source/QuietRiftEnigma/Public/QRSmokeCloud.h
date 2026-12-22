#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRSmokeCloud.generated.h"

class UParticleSystemComponent;

/**
 * The smoke of an arrow. Fills out in two seconds, stands for sixteen, thins
 * and goes. The server's cloud is what animals, raiders and guards cannot see
 * through (UQRFieldEffects); on every machine it is only the look of it.
 */
UCLASS(NotBlueprintable)
class QUIETRIFTENIGMA_API AQRSmokeCloud : public AActor
{
	GENERATED_BODY()

public:
	AQRSmokeCloud();

	// Server: an arrow came down at At.
	static AQRSmokeCloud* Raise(UWorld* World, const FVector& At);

	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	void Thin();

	// 1 in still air. Storms and rain tear it.
	UPROPERTY(Replicated)
	float Life = 1.0f;

	UPROPERTY() TArray<TObjectPtr<UParticleSystemComponent>> Puffs;
	float Age = 0.0f;
	bool bThinning = false;
};
