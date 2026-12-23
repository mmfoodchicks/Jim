#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRAssessmentTarget.generated.h"

class UBoxComponent;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

/** A plate on the ship's range: goes over when it is hit and comes up again after two seconds. */
UCLASS()
class QUIETRIFTENIGMA_API AQRAssessmentTarget : public AActor
{
	GENERATED_BODY()

public:
	AQRAssessmentTarget();
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	// One hit; nothing while it lies down.
	void NotifyHit();

	DECLARE_MULTICAST_DELEGATE_OneParam(FTargetHit, AQRAssessmentTarget*);
	FTargetHit OnTargetHit;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Hinge;
	UPROPERTY() TObjectPtr<UBoxComponent> Plate;
	float SinceHit = -1.f;
};

/** The panel beside a jammed pressure door. Three good blows and the door would open. */
UCLASS()
class QUIETRIFTENIGMA_API AQRStrikePad : public AActor
{
	GENERATED_BODY()

public:
	AQRStrikePad();
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	// One blow. A tool's swing calls this itself: it does no damage to things.
	void NotifyHit();

	DECLARE_MULTICAST_DELEGATE_OneParam(FPadStruck, AQRStrikePad*);
	FPadStruck OnStruck;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UBoxComponent> Panel;
	UPROPERTY() TObjectPtr<UPointLightComponent> Flash;
	float SinceBlow = 10.f;
};
