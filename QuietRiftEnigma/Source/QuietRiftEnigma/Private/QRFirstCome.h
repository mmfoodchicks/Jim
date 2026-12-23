#pragma once

#include "CoreMinimal.h"

class AActor;

// Two people reach for the same thing (co-op). The host gives it to whoever's
// request came first; the other one reads why nothing happened.
namespace QRFirstCome
{
	// Host. Who took something from What just now.
	void Took(const AActor* What, const AActor* Who);

	// Host. Who found What empty: did somebody else empty it a moment ago?
	// What null = the thing itself is gone; true unless Who has just taken it.
	bool Beaten(const AActor* What, const AActor* Who);

	FText Line();   // "Somebody else was first."
}
