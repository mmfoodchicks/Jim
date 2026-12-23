#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"

class AActor;
class UWorld;

// One step of a body on two legs, worked out without moving anybody. Those who
// walk (QRNPCMovement.cpp) and those who look for a way (QRWayfinder.cpp) ask
// the same thing, so a way that was found can be walked.
struct FQRNPCStep
{
	UWorld* World = nullptr;
	FCollisionShape Shape;
	FCollisionQueryParams Query;
	float HalfHeight = 90.0f;

	FQRNPCStep(const AActor& Who, const AActor* Ignore);

	// From and Out are the middle of the body. Slides along whatever is in the
	// way. False: no ground within DropCm; Out hangs in the air then.
	bool Take(const FVector& From, const FVector& Way, float HighCm, float DropCm, FVector& Out) const;

	// Room to stand at this spot, between UpCm above it and DownCm below.
	bool Stand(const FVector& At, float UpCm, float DownCm, FVector& Out) const;

	// Nothing in the way between two places at about the same height.
	bool Clear(const FVector& From, const FVector& To) const;

private:
	FVector Slide(const FVector& Start, const FVector& Way) const;
	bool Land(const FVector& Top, float MaxDown, FVector& Out) const;
};
