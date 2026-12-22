#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include <vector>
#include "QRArrowFieldRules.h"
#include "QRFieldEffects.generated.h"

/**
 * Smoke in the world and places an EMP arrow has put out. Server only: on a
 * guest nothing is ever listed and every question is answered with no.
 *
 * Anything that looks for somebody asks SmokeBetween after its own test for
 * walls. Hearing is not asked: noise goes through smoke. Anything that runs on
 * power asks IsDark for the spot it stands on. Numbers: QRArrowFieldRules.h.
 */
UCLASS()
class QRCOMBATTHREAT_API UQRFieldEffects : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UQRFieldEffects* Get(const UObject* Context);

	// Smoke hides To from somebody at From.
	static bool SmokeBetween(const UObject* Context, const FVector& From, const FVector& To);

	// For whoever is already after somebody: true once smoke has been between
	// the two for a couple of seconds. Ask every step while the chase lasts.
	static bool LostInSmoke(const AActor* Seeker, const AActor* Target);

	// How much of the usual distance somebody is seen from: less than 1 in a
	// Wisp Cloak that still holds. Works on every machine.
	static float ShownShare(const AActor* Who);

	// An EMP arrow has put out what runs on power at this spot.
	static bool IsDark(const UObject* Context, const FVector& At);

	// The cloud hides people around its own place for as long as it stands.
	// Life below 1 is a cloud that the weather tears. The oldest goes when
	// there are too many.
	void AddSmoke(AActor* Cloud, float Life);

	// An EMP arrow came down here.
	void AddSurge(const FVector& At);

private:
	struct FCloud
	{
		TWeakObjectPtr<AActor> Actor;
		double Start = 0.0;
		float  Life  = 1.0f;
	};
	struct FSearch
	{
		TWeakObjectPtr<const AActor> Target;
		double Since = 0.0;
		double Asked = 0.0;
	};
	double Now() const;
	bool Hides(const FVector& From, const FVector& To) const;

	TArray<FCloud> Clouds;
	TMap<TWeakObjectPtr<const AActor>, FSearch> Searches;
	std::vector<QRField::FSurge> Surges;
};
