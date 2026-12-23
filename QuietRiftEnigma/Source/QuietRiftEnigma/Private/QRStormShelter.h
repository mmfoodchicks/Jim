#pragma once

#include "CoreMinimal.h"
#include "Containers/ArrayView.h"

class AActor;
class AQRNPCColonist;
class UWorld;

// Dust, acid and ash drive people in (QRWeather::DrivesIn). Whoever works or
// sleeps under the open sky goes under the nearest roof and waits; who has one
// over their head already carries on. The brain does the walking
// (UQRNPCBrainComponent::ThinkStorm).
namespace QRStormShelter
{
	bool IsOn(const UObject* Context);
	bool Roofed(const UWorld* World, const FVector& At, const AActor* Ignore);

	// They have what they need where they are: guards on their round, a medic
	// with a patient, somebody whose work or bed is under a roof.
	bool MayStay(const AQRNPCColonist& Who, bool bToBed);

	// The nearest free place under a roof. Not: tried already.
	bool Find(const AQRNPCColonist& Who, TConstArrayView<FVector> Not, FVector& Out);

	// Nowhere to go: it wears on them, and the players hear of it once.
	void NoRoof(AQRNPCColonist& Who);

	// "Waiting out the dust storm under a roof"
	FString Words(const UObject* Context, bool bThere);
}
