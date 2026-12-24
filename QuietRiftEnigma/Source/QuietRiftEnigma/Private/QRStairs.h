#pragma once

#include "CoreMinimal.h"
#include "QRStairRules.h"

class AActor;
class AQRFramePiece;
class UWorld;

// People on stairs: they walk on the flat (FQRNPCMovement), so somebody has to
// tell them which way leads to another floor. Used by FQRNPCMovement::StepToward;
// the shape and the rules are QRStairRules.h.
namespace QRStairs
{
	// Every flight that stands, on the host.
	void Built(AQRFramePiece& Piece);
	void Gone(const AQRFramePiece& Piece);

	// The goal lies on another floor and there are stairs to it: where to walk now.
	bool Via(const AActor& Who, const FVector& Goal, FVector& OutAim, bool& bOutStraight);

	// The height of the lowest floor of the house under a place, where its doors are.
	double Street(const UWorld& World, const FVector& At);

	// False: somebody at There stands on an upper floor, and no stairs lead up to it
	// from Here. Ladders do not count, nobody but a player climbs one.
	bool Reaches(const UWorld* World, const FVector& Here, const FVector& There);
}
