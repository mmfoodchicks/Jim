#pragma once

#include "CoreMinimal.h"

class AQRGameMode;
struct FQRNeighbourSaveData;

/**
 * What the rest of the moon does while the days pass, beside the camps' own
 * plans. Host only; UQRNeighbourDirector's beat calls it and keeps its record.
 *
 * Imrie (QRImrieRules.h): the capital's anger, his two warnings and the guard he
 * sends himself. Wrecks (QRScavengedRules.h): what lies open there goes.
 */
namespace QRDaysPass
{
	void Imrie(AQRGameMode& Mode, float Hours, FQRNeighbourSaveData& Record);
	void Wrecks(AQRGameMode& Mode, double Now, float Hours, FQRNeighbourSaveData& Record);

	// A save was applied, or is being written. Without a capital the record stays as it is.
	void Capture(const AQRGameMode& Mode, FQRNeighbourSaveData& Out);
	// False = the capital does not stand yet, ask again.
	bool Restore(AQRGameMode& Mode, const FQRNeighbourSaveData& Record);
}
