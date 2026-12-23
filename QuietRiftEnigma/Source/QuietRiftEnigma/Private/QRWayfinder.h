#pragma once

#include "CoreMinimal.h"

class AActor;

// A way round walls, rocks and wrecks for everybody on two legs. They walk
// straight until a wall of the camp is near or they get nowhere for a moment;
// then a search looks about within 24 m, and if that is no good within 96 m
// (QRDetourRules.h), a little of it in every frame, about one millisecond for
// all of them together. Colonists count shut doors and gates as open: those open
// for them. Used by FQRNPCMovement::StepToward.
namespace QRWayfinder
{
	// Where to walk now to get to Goal in the end.
	FVector Aim(const AActor& Who, const FVector& Goal);

	// After every step. True while a search is on.
	bool Note(const AActor& Who, const FVector& Goal, float Speed, float ReachCm, const AActor* Ignore);

	// They are there, or want something else.
	void Forget(const AActor& Who);

	// Don't wait until they have been standing before it for a moment.
	void LookNow(const AActor& Who);
}
