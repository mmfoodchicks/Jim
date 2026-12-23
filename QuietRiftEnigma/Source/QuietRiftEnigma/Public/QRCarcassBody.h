#pragma once

#include "CoreMinimal.h"
#include "QRHarvestableBase.h"
#include "QRCarcassBody.generated.h"

class AQRCarcassSite;
class AQRWildlifeBase;
struct FQRCarcassSaveData;
struct FQRWildlifeDrop;

/**
 * What is left on a dead animal, worked with the normal tool swing
 * (QRCharacterTools.cpp) instead of spilling on the ground.
 *
 *  - One stroke is one cut. A cut hands over a share of what is left;
 *    the number of cuts grows with body mass (QRButcherRules.h).
 *  - Meat and bone come off under any tool. Hide, sinew and glands need a
 *    knife edge (a stone flake counts): another tool wastes that share.
 *  - Bare hands (F) tear off one or two scraps of raw meat, then nothing.
 *  - The carcass site spoils the meat by stage and lets scavengers eat it,
 *    and saves what is left (AQRCarcassSite::CaptureAll).
 *
 * Server side holds the truth; clients only need the prompt.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRCarcassBody : public AQRHarvestableBase
{
	GENERATED_BODY()

public:
	AQRCarcassBody();

	// Called once, on the server, when the animal dies. Rolled is the
	// animal's death table already rolled (quantity in MinQuantity).
	static AQRCarcassBody* Lay(AQRWildlifeBase* Animal, const TArray<FQRWildlifeDrop>& Rolled, AQRCarcassSite* Remains);
	void Capture(FQRCarcassSaveData& Out) const;
	static AQRCarcassBody* Restore(AQRWildlifeBase* Animal, const FQRCarcassSaveData& Saved, AQRCarcassSite* Remains);

	int32 MeatLeft() const;
	bool  TakeBite();                          // a scavenger feeds
	void  Spoil(int32 PreviousAge, int32 Age); // carcass site, on a stage change

	virtual FText GetInteractVerb() const override;
	virtual void  OnDepleted_Implementation() override;
	virtual void  BeginPlay() override;

private:
	struct FPart
	{
		FName ItemId;
		int32 Left = 0;
		int32 Initial = 0;
		uint8 Kind = 0;      // QRButcher::EPart
		int32 Offered = 0;   // share on the table for the next cut
	};
	TArray<FPart> Parts;
	int32 CutCount = 2;
	int32 CutsMade = 0;     // before it was saved
	int32 TearsLeft = 1;
	bool  bScrapOffered = false;
	TWeakObjectPtr<AQRCarcassSite> RemainsSite;

	static AQRCarcassBody* Put(AQRWildlifeBase* Animal, TArray<FPart>&& Found, int32 CutsLeft, int32 Tears, AQRCarcassSite* Remains);
	void Offer();

	UFUNCTION()
	void HandleCut(AQRHarvestableBase* Node, TArray<FQRHarvestYield> Yields);
};
