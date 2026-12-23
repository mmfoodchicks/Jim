#pragma once

#include "CoreMinimal.h"

class UQRItemInstance;

struct FQRApartPart
{
	FName ItemId;
	int32 Count = 0;
	FName Load;   // how these rounds are loaded (QRCartridgeRules.h), none for all else
};

/**
 * Taking one particular thing apart: what comes out of it as it is now. The
 * engine side of QRDismantleRules.h, used by the panel (to show it) and by the
 * bench (to do it), so the two can't differ. Nothing in it is random.
 */
struct QRCRAFTINGRESEARCH_API FQRApart
{
	FText Reason;                  // why it can't be done; empty when it can
	FName Station;                 // station tag of the bench that does it
	int32 Batch = 1;               // so many go in together
	float Seconds = 0.0f;
	TArray<FQRApartPart> Parts;    // what comes out
	TArray<FQRApartPart> Sound;    // what a sound one gives; empty when that is the same
	TArray<FQRApartPart> Whole;    // fitted gun parts and loaded rounds: always whole
	bool bWaterLost = false;       // there is water in it, which is poured out

	bool Possible() const { return Reason.IsEmpty(); }

	static FQRApart Of(const UQRItemInstance* Thing);
	// Whether a station (its tag) takes anything apart.
	static bool DoneAt(FName StationTag);
	// Why a thing of this kind stays whole: "food is for eating." Empty when
	// it can be taken apart.
	static FString WhyNot(FName ItemId);

	// A job stands in a station's queue among the recipes under a name of its
	// own. A request names one thing ("APART:<item>:<its guid>"); the queue
	// keeps only the kind ("APART:<item>"), because the thing itself then
	// lies on the bench (UQRCraftingComponent::BenchThings).
	static FName RequestFor(const UQRItemInstance* Thing);
	static FName JobFor(FName ItemId);
	static bool IsJob(FName Id);
	static FName ItemOf(FName Job);
	static FGuid GuidOf(FName Request);
	// "Take apart: Carbine"
	static FText JobName(FName Job);

	// "2 Scrap Metal, 1 Screw Set"
	static FString List(const TArray<FQRApartPart>& Things);
};
