#pragma once

#include "CoreMinimal.h"

class AActor;
class ACharacter;
class APawn;
enum class EQRFootSurface : uint8;
namespace QRNoiseRules { enum class EStance : unsigned char; }

// The noise rule (QRNoiseRules.h) asked about somebody in the world. The
// animals' ears, the raiders' and the meter on the player's HUD all call
// HeardAtCm, so the meter never shows anything the world does not act on.
// Works on every machine: a guest's own meter reads the guest's own pawn.
namespace QRNoise
{
	// What the feet are on. Footsteps sound like it, and it decides how far
	// they carry.
	EQRFootSurface SurfaceUnder(const ACharacter& Walker);

	// In the saddle the animal makes the steps.
	QRNoiseRules::EStance StanceOf(const APawn* Who);

	// How far off their steps are heard right now. Ground, pack, sled and
	// weather count for people; of an animal only its pace does.
	float HeardAtCm(const APawn* Who);

	// How far off a raider with this look-out range picks them out.
	float NoticedAtCm(const APawn* Who, float LookCm);

	// A shot or a blow by somebody playing on this machine: their meter jumps
	// and falls back. The animals hear it through ReportDisturbance.
	void Struck(const AActor* By, float RadiusCm);

	// Steps or the last blow, whichever is louder.
	float MeterCm(const APawn* Who);
}
