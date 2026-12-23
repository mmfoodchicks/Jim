#pragma once

#include "CoreMinimal.h"
#include "QRUpkeepRules.h"
#include "QRUpkeep.generated.h"

// How worn one machine is (QRUpkeepRules.h). On AQRPowerPiece and, for a
// bench, on its UQRCraftingComponent. Only the host changes it.
USTRUCT()
struct QRLOGISTICS_API FQRUpkeep
{
	GENERATED_BODY()

	// In percent, as every machine reads it.
	UPROPERTY() uint8 Wear = 0;
	UPROPERTY() bool bBroken = false;
	// The host's exact figure.
	float Exact = 0.0f;

	void Set(float Points, bool bStopped)
	{
		Exact = FMath::Clamp(Points, 0.0f, 100.0f);
		Wear = uint8(FMath::RoundToInt(Exact));
		bBroken = bStopped;
	}
	// Host: a while of work or rest. True when it has just stopped.
	bool Age(float ADay, float Hours, bool bWorking, float Times)
	{
		if (bBroken || ADay <= 0.0f || Hours <= 0.0f) return false;
		const bool bStops = FMath::FRand() < QRUpkeep::ChanceIn(Exact, Hours);
		Set(QRUpkeep::After(Exact, ADay, Hours, bWorking, Times), bStops);
		return bStops;
	}
	void Repair() { Set(QRUpkeep::AfterRepair(Exact), false); }
	bool WantsService() const { return bBroken || float(Wear) >= QRUpkeep::ServiceAt; }
	bool WantsCrew() const { return bBroken || float(Wear) >= QRUpkeep::CrewServiceAt; }
};
