#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRCampRules.h"
#include "QRSaveTypes.h"
#include "QRNeighbourDirector.generated.h"

class AQRCapitalOutpost;
class AQRCharacter;
class AQRFactionCamp;
class AQRGameMode;
class AQRRefugee;

/**
 * People who walk out of another camp and come to the colony. A camp has
 * reasons to lose people (AQRFactionCamp::WantsOut: its leader died, hunger,
 * too few left to hold it); this lets one small group go at a time, brings
 * them to the edge of the colony after a few hours on foot, and carries out
 * the answer a player gives them. Rules and numbers: QRCampRules.h.
 *
 * Host only, on the game mode, made on first use and looked at once a second
 * by the mission director's beat. The group is Record; the people standing
 * there (AQRRefugee) are made again from it after a load.
 *
 * It also keeps the save's word on the capital's posts (AQRCapitalOutpost),
 * on its anger and on the wrecks others went through (QRDaysPass.h).
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRNeighbourDirector : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRNeighbourDirector();

	UPROPERTY() FQRNeighbourSaveData Record;

	// The host's own, null on a guest's machine.
	static UQRNeighbourDirector* Get(const UObject* WorldContext);

	void Look();
	// Our own people want to come home, or somebody wants the empty camp
	// (UQRLegacyDirector, QRCamp::Why Home and Empty). They set out at once. People
	// = those of them we know, Many = how many when we know none. They leave From
	// only when they are taken in. False = another group is on its way.
	bool Send(const AQRFactionCamp* From, QRCamp::Why Reason, const TArray<FQRNPCSaveData>& Known, int32 Many);
	// So many strangers heard of the camp. False = another group is about, or was not long ago.
	bool DrawnHere(int32 Many);
	// A first name nobody of the colony has.
	static FString FreshName(const UObject* WorldContext, uint32 Seed);
	// The group left its camp only to ask and goes back when it is turned away.
	bool IsVisit() const;
	// Walkable ground at XY.
	static bool Ground(const UWorld* World, const FVector& XY, FVector& Out);
	// The story is at the chapter about these people: it may not wait for a
	// camp to come to grief by itself.
	void NoteStoryWaits() { bStoryWaits = true; }
	// A save was applied over this session.
	void Loaded();
	// The record as it is saved, with the posts as they stand now.
	void Capture(FQRNeighbourSaveData& Out) const;
	// What the save says about one post, whichever of the two comes first.
	void RestorePost(AQRCapitalOutpost& Post) const;

	// A player's answer, from the parley panel (QRParley::TakeIn, SendOn).
	FString Answer(AQRCharacter* Player, int32 Action, bool& bDone);
	// One of them died. By = the player who did it, if one did.
	void LostOne(AQRRefugee* Who, AQRCharacter* By);

	// Where they stand, while they wait.
	bool FindWaiting(FVector& Out) const;

private:
	AQRGameMode* Game() const;
	AQRFactionCamp* CampOf(FName Id) const;
	void SetOut(bool bForStory);
	void Arrive(bool bAgain);
	void WalkOff();
	// They live here now. bAsked = a player said so.
	void MoveIn(bool bAsked);
	const FQRNPCSaveData* KnownAs(const FString& Name) const;
	bool RaidersAbout() const;
	// Walkable ground Far from From, near the direction Yaw.
	bool Edge(const FVector& From, double Far, float Yaw, FVector& Out) const;
	FString Origin() const;      // "the raider hideout in the north", or empty

	TArray<TWeakObjectPtr<AQRRefugee>> People;
	double LastHours = -1.0;
	bool bStoryWaits = false;
	// The save knows the capital's mood and the capital does not stand yet.
	bool bCapitalWaits = false;
};
