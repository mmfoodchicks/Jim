#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "QRFaunaStreamer.h"
#include "Wildlife/QRPressureRules.h"
#include "QRPredatorDirector.generated.h"

class AQRCharacter;
class AQRDepotActor;
class AQRGameMode;
class AQRWildlifeBase;
struct FQRPredatorSaveData;

/**
 * Hunters and the camp (Encyclopedia 4.4). Noise, light, the smell of meat
 * and what the camp keeps raise one number, the predator pressure
 * (Wildlife/QRPressureRules.h). First there are tracks in the morning, then
 * calls at night; past what a hunter living in the area dares, its pack leaves
 * its ground (AQRFaunaStreamer::Lead) and comes for meat, for the tame
 * animals or for the stores. They fight and flee as they do in the wild; this
 * only names what each one goes for next, and counts what they got.
 *
 * With nobody within SeenFromCm the visit is settled by the numbers, and the
 * news waits for the first person back.
 *
 * Server only. Saved (v16).
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRPredatorDirector : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UQRPredatorDirector* Get(const UObject* WorldContext);

	// A shot or a blow. Near the camp it is remembered for some hours.
	static void Heard(const UWorld* World, const FVector& Where, float RadiusCm);

	float GetPressure() const { return Pressure; }
	// "hunters circle the camp at night: the noise and the raw meat in the stores"
	FString Describe() const;
	bool IsVisitOn() const { return Visit.bOn; }
	// Lamps and open fires they keep out of, after dark.
	bool IsLit(const FVector& At) const;
	// The same whatever the hour: what the last look found burning there.
	bool UnderLamp(const FVector& At) const;

	// ── The animals of a visit (AQRWildlifeAIController) ──
	bool StillWorth(const AActor& Goal) const;
	void Reached(AQRWildlifeBase& Animal, AActor& Goal);
	void NoWay(AQRWildlifeBase& Animal, const AActor* Goal);
	// Walked into the light: that way is closed, and out of it again first.
	void Dazzled(AQRWildlifeBase& Animal, const AActor* Goal);
	void NextFor(AQRWildlifeBase& Animal);
	// A Trench Digger is through one of our walls: the way is open to all.
	void DugThrough(const AQRWildlifeBase& Animal);

	// ── Our people (UQRCivilianReactionComponent) ───────
	// The nearest hunter that is after something of ours, or in the camp. The
	// list is made once a second. Null = none that near.
	AQRWildlifeBase* NearestHunter(const FVector& From, float WithinCm) const;

	void Capture(FQRPredatorSaveData& Out) const;
	void Restore(const FQRPredatorSaveData& In);

	// Cheat. Sets the pressure (below 0: leaves it) and may call a pack now.
	FString Force(float NewPressure, bool bNow);

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	enum class EGoal : uint8 { Loose, Remains, RawStore, Pantry, Herd };
	struct FGoal
	{
		TWeakObjectPtr<AActor> Actor;
		EGoal Kind = EGoal::Loose;
		bool bOutside = false;    // a decoy: beyond the camp
	};
	struct FGuest
	{
		TWeakObjectPtr<AQRWildlifeBase> Animal;
		int32 Prowls = 0;
		bool bFed = false;
		bool bOut = false;    // dead or running: counted
	};
	struct FVisit
	{
		bool bOn = false;
		AQRFaunaStreamer::FPack Pack;
		const QRPressure::Visitor* Kind = nullptr;
		FVector Stage = FVector::ZeroVector;
		float Seconds = 0.0f;
		int32 Size = 0;           // that really turned up
		int32 Beaten = 0;
		int32 Fed = 0;
		int32 Bites = 0;          // off bodies
		float Kilos = 0.0f;       // out of stores and off the ground
		bool bKill = false;
		bool bAnyHour = false;    // called by the cheat: daylight does not end it
		bool bSeen = false;       // a watch post has called them out
		TArray<FGuest> Guests;
		TArray<TWeakObjectPtr<AActor>> Barred;   // no way in, or in the light
		TArray<TWeakObjectPtr<AActor>> Rammed;   // pens whose gate took one blow
		TMap<FName, int32> Taken;
		// The tame animals that were there, by name, and those that died.
		TArray<TPair<TWeakObjectPtr<AQRWildlifeBase>, FString>> Herd;
		TArray<FString> Killed;
	};

	void Step();
	void Look();
	void OnHour(int64 Hour, bool bSkipped);
	void Morning();
	void Call();
	bool Consider(double Hour, bool bSkipped, bool bForced);
	bool StartVisit(const AQRFaunaStreamer::FPack& Pack, const QRPressure::Visitor& Kind);
	void Unseen(const AQRFaunaStreamer::FPack& Pack, const QRPressure::Visitor& Kind, bool bAsleep);
	void RunVisit(float Seconds);
	void LookForHunters();
	void EndVisit(const TCHAR* Why);
	void Settle(bool bFed);

	void GatherGoals(TArray<FGoal>& Out) const;
	static int32 Rank(EGoal Kind, QRPressure::Want First);
	FGuest* GuestOf(const AQRWildlifeBase& Animal);
	// Takes up to so many kilos of the best food for a hunter; what went.
	int32 Rob(AQRDepotActor& Store, float& Kg, TMap<FName, int32>& Out) const;
	static bool KeepsShut(const AActor& Store);

	FString Because() const;
	static FString Listed(const TMap<FName, int32>& Things);
	bool AnybodyNear(double WithinCm) const;
	// To everybody within WithinCm of the camp. False: nobody was there.
	bool Tell(const FString& Line, bool bBad, double WithinCm) const;

	float  Pressure = 0.0f;
	float  Noise = 0.0f;
	double QuietUntil = 0.0;    // game hours
	int32  Mornings = 0;        // that began with tracks; no visit before the first
	double LastHour = -1.0;

	bool    bCamp = false;
	FVector Middle = FVector::ZeroVector;
	QRPressure::Camp Seen;
	TArray<FVector4> Lights;    // place, and how far it keeps them off
	int32 Lamps = 0;

	TArray<TWeakObjectPtr<AQRWildlifeBase>> Hunters;
	double NextCry = 0.0;
	FVisit Visit;
	FString News;               // for the first person back at the camp
	FTimerHandle Beat;
};
