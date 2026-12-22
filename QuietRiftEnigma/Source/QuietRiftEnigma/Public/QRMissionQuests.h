#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRSaveTypes.h"
#include "QRMissionQuests.generated.h"

class AQRCharacter;
class AQRGameMode;
class AQRMissionSpot;
class AQRMissionStranger;
class AQRNPCColonist;
class AQRWildlifeBase;
struct FQRBoardLine;
struct FQRErrand;
struct FQRQuestNote;
namespace QRQuest { struct Quest; struct Way; struct Effect; }
namespace QRTask { struct Case; }

/**
 * The side quests (Mission and Leadership Bible 1.4.1, section 4). What each
 * one says, asks and does stands in QRMissionQuestRules.h; this runs them on
 * the host: it finds the person, the place or the event a quest needs, puts
 * its things into the world, reads its goals once a second, takes the answer
 * of whoever stands in front of the person who asked, and carries out what
 * follows from it. Three may be open at once and two of one sort never follow
 * each other.
 *
 * Where to read it: the tracker and the talk panel, both through
 * UQRColonyBoardComponent, so guests read and answer like the host.
 *
 * The repeatable missions ("tasks", QRMissionTaskRules.h) are rows of the same
 * make and run beside them, two at once, on a clock of their own: whatever the
 * camp lacks most is asked for, never the same kind twice in a row. They stand
 * on the mission board of a depot and can be dropped there.
 *
 * Sits on the game mode. Clock: UQRMissionDirector's beat (Look). A creative
 * game has none.
 *
 * Sources: QRMissionQuests.cpp (life of a quest), QRMissionQuestStarts.cpp
 * (what brings one up), QRMissionQuestEffects.cpp (what follows),
 * QRMissionTasks.cpp (what the camp lacks).
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRMissionQuests : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRMissionQuests();

	// The host's own, null on a guest's machine.
	static UQRMissionQuests* Get(const UObject* WorldContext);

	void Look();

	// ── Told by others ───────────────────────────────────────────
	// A player spoke with somebody of the camp (UQRMissionDirector::NoteTalk).
	void NoteTalk(const FString& Name);
	// F on one of the things out there. OutLine = what the player reads.
	bool UseSpot(AQRMissionSpot& Spot, AQRCharacter& By, FString& OutLine);
	// Is this what a player has to answer about right now?
	bool AsksFor(FName Id) const;
	// The stranger at the fence died. By = the player who did it, if one did.
	void StrangerDied(const AQRMissionStranger& Who, const AQRCharacter* By);

	// A tame animal broke out of its pen (the pens call this, once for each
	// breach). It runs on, and "Pen Break" may follow.
	void NoteBreakout(AQRWildlifeBase* Animal);

	// A player, guest or host, has studied an animal or a plant (hold V).
	void NoteStudy(const AQRCharacter* By, const AActor* Subject);

	// ── The repeatable missions ──────────────────────────────────
	// Dropped at a depot: it ends without anything following from it.
	bool Drop(FName Id);
	int32 CountOpen(bool bTasks) const;
	// The hunts of the board (UQRMissionDirector::RollNewMission) keep step
	// with them.
	bool HasRoomForHunt() const;
	bool HadLately(FName Id) const { return Kept.TaskAbout.Contains(Id); }
	void NoteHunt(FName Id);
	// How much faster somebody walks who is on a way with a light and a bunk
	// half way (1 = no such way here).
	static float WayPace(const AActor* Who);

	// ── The answer ───────────────────────────────────────────────
	// UQRColonyRelayComponent::Server_Order: action AnswerFrom + way, the site
	// is the person or thing that is asked, the record is the quest.
	static constexpr int32 AnswerFrom = 80;
	static constexpr double AnswerCm = 950.0;    // the sheet closes itself at 8 m
	FString Choose(AQRCharacter* By, const AActor* Holder, FName Id, int32 Way, bool& bDone);

	// ── For the screens ──────────────────────────────────────────
	void Publish(TArray<FQRBoardLine>& Lines, TArray<FQRQuestNote>& Notes) const;

	// ── Saves (v16) ──────────────────────────────────────────────
	void Capture(FQRQuestSaveData& Out) const;
	void Apply(const FQRQuestSaveData& In);

	// Console: qr.Quest <id> begins one now, without its pace; qr.Quest lists
	// the side quests, qr.Quest tasks the repeatable missions.
	FString ForceBegin(FName Id);
	FString Describe() const;
	FString DescribeTasks();

private:
	AQRGameMode* Game() const;

	// ── Life of a quest (QRMissionQuests.cpp) ────────────────────
	void Advance(FQRErrand& E, float Hours, float Seconds);
	// False: somebody or something it needs is gone for good.
	bool FindAgain(FQRErrand& E, FString& OutWhy);
	void Begin(const TSharedRef<FQRErrand>& E);
	void Enter(FQRErrand& E, uint8 Step);
	void End(FQRErrand& E, const char* Effects, const char* Words);
	void Forget(FQRErrand& E);                   // its things leave the world
	void PutOut(FQRErrand& E);                   // its things stand in the world
	void Settle();                               // drops the ended ones
	const QRQuest::Quest* RuleOf(const FQRErrand& E) const;
	const QRQuest::Way* WayOf(const FQRErrand& E) const;
	const char* GoalOf(const FQRErrand& E) const;
	bool IsOpen(const FQRErrand& E, const QRQuest::Way& Way, FString* OutWhy = nullptr) const;
	AActor* HolderOf(const FQRErrand& E) const;
	FString LineOf(const FQRErrand& E) const;
	FString Fill(const char* Text, const FQRErrand& E) const;
	void Tell(const FString& Line) const;
	const FQRErrandPastSaveData* PastOf(FName Id) const;
	bool Pay(AQRCharacter& By, const char* Cost, FString& OutShort) const;
	void KeepMoods(float Hours);

	// ── What brings one up (QRMissionQuestStarts.cpp) ────────────
	void SeekNew();
	bool Stage(const QRQuest::Quest& Quest, FQRErrand& E);
	void WatchEvents();
	// Somebody of the camp who tells it: whoever does that work before others.
	AQRNPCColonist* SomebodyElse(const FString& Than, EQRNPCRole First = EQRNPCRole::Unassigned) const;
	bool IsBusy(const FString& Name) const;                  // is a quest about them already?
	bool Taken(FName Id, const FVector& Place) const;        // had its quest before
	static int32 PlaceKey(FName Id, const FVector& Place);

	// ── What the camp lacks (QRMissionTasks.cpp) ─────────────────
	void SeekTask();
	// How bad this lack is now, 0..1, with everything the task speaks of
	// filled in. 0 = there is no such lack, or nothing to do about it.
	float Lacks(const QRTask::Case& Case, FQRErrand& E) const;
	bool LacksPeople(const QRTask::Case& Case, FQRErrand& E, float& OutNeed) const;
	bool LacksAbroad(const QRTask::Case& Case, FQRErrand& E, float& OutNeed) const;
	int32 ScoreOf(const QRTask::Case& Case, FQRErrand& E, float& OutNeed) const;
	static FName AboutOf(const FQRErrandSaveData& S);        // row and subject, for "not again so soon"
	void Remember(FName About);
	AActor* KeepWord(const FQRErrand& E) const;              // the part is in the wreck they were told of
	void KeepRoads();

	// ── What follows (QRMissionQuestEffects.cpp) ─────────────────
	void Carry(FQRErrand& E, const char* Effects);
	void Do(FQRErrand& E, const QRQuest::Effect& Effect);
	void SpawnStranger(FQRErrand& E, bool bAgain);
	void SpawnAnimal(FQRErrand& E);

	TArray<TSharedPtr<FQRErrand>> Open;
	FQRQuestSaveData Kept;             // everything but Open
	double LastHours = -1.0;
	int32 Beats = 0;
	double StormEndedAt = -1000.0;     // game hours
	bool bStorm = false;
	TWeakObjectPtr<AQRWildlifeBase> Runaway;
	double LooseSince = -1000.0;       // game hours
	TWeakObjectPtr<AQRCharacter> Actor;   // the player whose deed is being carried out
	TArray<FVector> LitRoads;          // those of Kept.Roads whose lamp and bunk still stand
	FVector RoadsFrom = FVector::ZeroVector;
};
