#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRSaveTypes.h"
#include "QRCampMoves.generated.h"

class AQRCapitalOutpost;
class AQRFactionCamp;
class AQRGameMode;

/**
 * The others do not stay as they were on the first day. Hungry camps move in
 * with a neighbour, beaten raiders pack up, crowded camps found a second place
 * (QRCampMoveRules.h), and the capital mans its empty posts and goes back to
 * lost ones (QROutpostRules.h). Never before a player's eyes. On the game
 * mode, looked at four times a day by the mission director's beat.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRCampMoves : public UActorComponent
{
	GENERATED_BODY()

public:
	static UQRCampMoves* Get(const UObject* WorldContext);

	void Look();
	// Camps founded in play stand again. Before the camps' numbers are put back.
	void Restore(const FQRCampMovesSaveData& In);
	void Capture(FQRCampMovesSaveData& Out) const { Out = Record; }

	// qr.CampMoves: the next look finds a reason for this one.
	FString Force(const FString& What);

private:
	AQRGameMode* Game() const;
	void Tell(const FText& Line) const;
	void TendPosts(float Hours);
	void TendCamps(float Hours, double Now);
	bool Join(AQRFactionCamp& From, bool bForced, double Now);
	bool Settle(AQRFactionCamp& From, bool bAll, double Now);
	AQRFactionCamp* Raise(const FQRFoundedCampSaveData& Row) const;

	FQRCampMovesSaveData Record;
	double LastLook = -1.0;
};
