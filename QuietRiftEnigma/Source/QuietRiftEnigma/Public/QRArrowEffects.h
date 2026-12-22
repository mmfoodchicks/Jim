#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/HitResult.h"
#include "QRArrowEffects.generated.h"

class UQRWeaponComponent;
class AQRWorldItem;
class AQRCharacter;
class AQRFramePiece;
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
 *   Smoke                    a cloud nobody sees through (AQRSmokeCloud).
 *   EMP                      power pieces, benches that need power and cabin
 *                            lamps close by go dark for a while. An Ironstag
 *                            stands locked for a moment.
 *   Cryo                     whoever is hit is slow and cold for a while; a
 *                            fire close by goes out. Cold and fire on the
 *                            same body cancel each other.
 *   Any arrow                may be left to pick up again, at the point it
 *                            struck (never in creative).
 *
 * Numbers: QRArmoryRules::ArrowFor and QRArrowFieldRules.h.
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

	// Server: this lamp is out because of an EMP arrow and comes on again by
	// itself. A save writes it down as lit.
	static bool WillRelight(const AQRFramePiece* Lamp);

private:
	void HandleArrowLanded(UQRWeaponComponent* Weapon, AActor* HitActor, const FHitResult& Hit, FName AmmoId);
	void Smoke(AQRCharacter* Shooter, const FVector& At);
	void Pulse(UQRWeaponComponent& Weapon, AQRCharacter* Shooter, AActor* HitActor, const FVector& At);
	void Freeze(UQRWeaponComponent& Weapon, AQRCharacter* Shooter, AActor* HitActor, bool bAlive, const FVector& At);
	void Sleep(ACharacter* Animal, float Seconds);
	bool PutOutFlames(const AActor* Target);
	bool Thaw(const AActor* Target);
	void StepEffects();
	void EnsureTimer();

	struct FDot
	{
		TWeakObjectPtr<AActor> Target;
		TWeakObjectPtr<AActor> Causer;
		float PerSecond = 0.0f;
		int32 SecondsLeft = 0;
		bool  bFire = false;
	};
	struct FSleeper
	{
		TWeakObjectPtr<ACharacter> Animal;
		double WakeTime = 0.0;
	};
	// Cold on a body, or the shock of an Ironstag. Kept until it takes again.
	struct FSpell
	{
		TWeakObjectPtr<AActor> Target;
		double Ends = 0.0;
		double Again = 0.0;
		bool   bShock = false;
		bool   bOver = false;
	};
	struct FDarkLamp
	{
		TWeakObjectPtr<AQRFramePiece> Lamp;
		double Ends = 0.0;
	};
	FSpell* Begin(AActor* Target, bool bShock, float Seconds, float Rest);
	void EndCold(FSpell& Cold);

	TArray<FDot> Dots;
	TArray<FSleeper> Sleepers;
	TArray<FSpell> Spells;
	TArray<FDarkLamp> DarkLamps;
	FTimerHandle StepHandle;
	FDelegateHandle LandedHandle;
};
