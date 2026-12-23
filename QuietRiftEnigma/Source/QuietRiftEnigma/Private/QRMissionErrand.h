#pragma once
#include "CoreMinimal.h"
#include "QRMissionMeasure.h"
#include "QRSaveTypes.h"

class AQRCharacter;
class AQRFactionCamp;
class AQRMissionSpot;
class AQRMissionStranger;
class AQRNPCColonist;
class AQRWildlifeBase;
namespace QRMap { enum class EMark : std::uint8_t; }

// One errand that is running: its record, which is saved, and the people and
// things in the world it is about, which are found again after a load. The
// side quests are the first to use it; a task of the board or a contract of
// another camp that asks for "Near", "Quiet", "Arrived" and so on can fill one
// in and call the same three functions.
struct FQRErrand
{
	FQRErrandSaveData Saved;

	TWeakObjectPtr<AQRNPCColonist>     Subject;    // of the camp
	TWeakObjectPtr<AQRNPCColonist>     Teller;
	TWeakObjectPtr<AQRMissionStranger> Stranger;
	TWeakObjectPtr<AQRFactionCamp>     Camp;
	TWeakObjectPtr<AQRFactionCamp>     Foe;        // a contract: the raiders in it, or a third camp
	TWeakObjectPtr<AQRWildlifeBase>    Animal;
	TWeakObjectPtr<AActor>             Thing;      // a locked room
	TArray<TWeakObjectPtr<AQRMissionSpot>> Spots;  // as many as Saved.Spots

	bool  bOut = false;        // its things stand in the world
	bool  bOver = false;       // ended, about to be dropped from the list
	bool  bGuard = false;      // whatever watches over the place has come
	bool  bAnimalDead = false; // the body may be gone before anybody looks
	int32 Missed = 0;          // looks in a row without somebody it needs
	int32 TasksSeen = -1;      // how much practice they had at the last look

	// The goal of its step with ids and numbers in place (QRTask::Put).
	mutable char GoalText[192] = {};
};

namespace QRMissionErrand
{
	enum EStep : uint8 { First, Choice, Chosen };

	// Is this the kind of work that keeps somebody inside the camp?
	bool StaysInCamp(EQRNPCRole Job);
	// Everybody who is playing and alive.
	TArray<AQRCharacter*, TInlineAllocator<4>> Players(const UWorld* World);
	// Nearest of them to a place, over the ground. Null when nobody plays.
	AQRCharacter* NearestPlayer(const UWorld* World, const FVector& To, double& OutCm);
	// Solid ground at a point of the map. Not: what else stands there.
	bool Ground(const UWorld* World, const FVector& XY, FVector& Out, const AActor* Not = nullptr);
	// "1.2 km north-east of the camp".
	FString Direction(const FVector& From, const FVector& To);
	// "about 2.5 km to the north-east", for what nobody has seen yet.
	FString Roughly(const FVector& From, const FVector& To);
	// A place's name inside a sentence, "the Whitebox Medbay", and the way back
	// to what the map writes beside its mark.
	FString The(const FString& Name);
	FString LabelOf(const FString& Spoken);
	// The camp of that id, standing or not.
	AQRFactionCamp* CampNamed(const UWorld* World, FName CampId);
	// Has any player this on the sheet?
	bool OnAnyMap(const UWorld* World, QRMap::EMark Kind, const FVector& At);
	// The same for whatever stands there.
	bool Known(const UWorld* World, const FVector& At);
	// Draws it on every player's sheet; what somebody has rubbed out stays out.
	void Draw(const UWorld* World, QRMap::EMark Kind, const FVector& At, const FString& Label);

	// One reading: the errand's own (QRDirective::ErrandReads) or the colony's.
	// -1 = this build cannot measure it.
	int32 Read(const QRMissionMeasure::FColony& Colony, const FQRErrand& E, const QRDirective::Clause& Clause);
	bool Holds(const QRMissionMeasure::FColony& Colony, const FQRErrand& E, const char* Clauses);
	// Does this goal ask for such a reading? "Back" and so on.
	bool Asks(const char* Goal, std::string_view Measure);
	// Everything is done but telling them ("Back"), so they can be told.
	bool ReadyToTell(const QRMissionMeasure::FColony& Colony, const FQRErrand& E, const char* Goal);
	// The raid or storm this waits for has gone by, whatever it cost.
	bool ThreatOver(const UWorld* World, const FQRErrand& E);
	// How much of what a raid asks for stands: guard, kits, shelter, walls,
	// medicine, light.
	int32 Readiness(const UWorld* World);
	// The bench a task is about lacks nothing it was told to make.
	bool Idle(const FQRErrand& E);            // it has nothing to do at all

	struct FProgress { int32 Done = 0; int32 Target = 0; bool bMet = false; };
	// Once a second: reads every clause of the step and keeps the best of each.
	FProgress Advance(const QRMissionMeasure::FColony& Colony, FQRErrand& E, const char* Goal, float Hours, float Seconds);
	// The same without changing anything, for the tracker.
	FProgress Look(const QRMissionMeasure::FColony& Colony, const FQRErrand& E, const char* Goal);
	// Forget what was read for the step before.
	void ResetStep(FQRErrand& E);
}
