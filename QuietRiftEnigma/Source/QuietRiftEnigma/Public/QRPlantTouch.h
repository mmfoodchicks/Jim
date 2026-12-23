#pragma once

#include "CoreMinimal.h"

class AActor;
class AQRCharacter;

// What plants do to people near them (server).
namespace QRPlantTouch
{
	// Who reaches into something sharp, stinging or hot. A pair of work gloves
	// anywhere on them takes it and wears a little; true when it did. Said: told
	// to bare hands, now and then.
	QUIETRIFTENIGMA_API bool Reach(AActor* Who, float Health, const FText& Said);

	// Spores or ash for everybody near, for so many seconds (contamination).
	QUIETRIFTENIGMA_API void Dust(const AActor* Plant, double RadiusCm, float Strength, float Seconds);

	// Living players whose feet are within RadiusCm and about on the same level.
	QUIETRIFTENIGMA_API void Near(const AActor* Plant, double RadiusCm, TArray<AQRCharacter*>& Out);
}
