#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/HitResult.h"
#include "QRArrowEffects.generated.h"

class UQRWeaponComponent;
class AQRWorldItem;
class ACharacter;

/**
 * The arrow and bolt effects that need game types (server only). The
 * weapon component deals the hit, armour piercing and the blast itself;
 * it then reports the landing here (UQRWeaponComponent::OnArrowLanded):
 *
 *   Broadhead, poison, fire  damage each second for a while. People bleed
 *                            through their own vitals instead of this.
 *   Tranquilliser            an animal stands asleep for a time that
 *                            shrinks with its size, and a mount calms
 *                            (helps taming). No effect on people.
 *   Any arrow                may be left to pick up again, at the point it
 *                            struck (never in creative).
 *
 * Numbers: QRArmoryRules::ArrowFor.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRArrowEffects : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Server: one loose item on the ground at Location (dropped to the
	// surface below it). Null when the id is unknown.
	static AQRWorldItem* DropOnGround(UWorld* World, FName ItemId, int32 Quantity, const FVector& Location,
		const AActor* IgnoreActor = nullptr);

private:
	void HandleArrowLanded(UQRWeaponComponent* Weapon, AActor* HitActor, const FHitResult& Hit, FName AmmoId);
	void StepEffects();
	void EnsureTimer();

	struct FDot
	{
		TWeakObjectPtr<AActor> Target;
		TWeakObjectPtr<AActor> Causer;
		float PerSecond = 0.0f;
		int32 SecondsLeft = 0;
	};
	struct FSleeper
	{
		TWeakObjectPtr<ACharacter> Animal;
		double WakeTime = 0.0;
	};
	TArray<FDot> Dots;
	TArray<FSleeper> Sleepers;
	FTimerHandle StepHandle;
	FDelegateHandle LandedHandle;
};
