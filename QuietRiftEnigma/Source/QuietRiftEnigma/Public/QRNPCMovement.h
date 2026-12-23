#pragma once

#include "CoreMinimal.h"

class AActor;

/**
 * Shared ground movement for the code-driven NPCs (villagers, the
 * civilian reaction, haulers, raiders). They have no CharacterMovement,
 * so each used to roll its own straight-line SetActorLocation: Z-locked
 * (hovering downhill, stuck on any 5 cm rise), unswept (through walls),
 * or swept with no slide (stopped dead at the first wall).
 *
 * One step:
 *   1. lift the capsule by StepHeightCm and sweep horizontally (so a
 *      kerb or a root doesn't stop it), sliding along anything blocking;
 *   2. sweep straight down and land on the first walkable hit within
 *      the step limit (stairs up, slopes down), with a small clearance;
 *   3. report whether real progress was made, so callers can time out
 *      a blocked leg instead of standing still forever.
 *
 * Whoever gets nowhere looks for a way round, through doors and gates
 * (Private/QRWayfinder.h), and Blocked is only reported when there is none.
 *
 * Queries use the Pawn trace channel with Pawn objects ignored: walls,
 * terrain and build pieces block; trigger volumes (overlap-only) and
 * other pawns (villagers, wildlife, the player) do not.
 */
enum class EQRNPCMoveResult : uint8
{
	Moved,      // made at least some real progress
	Arrived,    // within AcceptRadiusCm (2D) of the destination
	Blocked,    // barely moved: something is in the way
};

struct QUIETRIFTENIGMA_API FQRNPCMovement
{
	// Step Actor toward Dest (2D) by Speed * DeltaSeconds. Faces the move
	// direction. IgnoreActor (optional) is skipped by the sweeps -- a
	// raider ignores its own camp. bFindWay false: straight or not at all
	// (raiders break walls down instead of walking round them).
	static EQRNPCMoveResult StepToward(AActor* Actor, const FVector& Dest,
		float Speed, float DeltaSeconds, float AcceptRadiusCm = 50.0f,
		const AActor* IgnoreActor = nullptr, float StepHeightCm = 45.0f, bool bFindWay = true);

	// Snap Actor onto the ground below/around it (spawn, teleport).
	static void SnapToGround(AActor* Actor, const AActor* IgnoreActor = nullptr);
};
