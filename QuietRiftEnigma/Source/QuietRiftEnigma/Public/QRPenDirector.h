#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Wildlife/QRPenRules.h"
#include "QRPenDirector.generated.h"

class AQRNPCColonist;
class AQRPenPiece;
class AQRWildlifeBase;
class UQRMountHusbandryComponent;

// A job at the pens, the most pressing first.
enum class EQRPenChore : uint8 { None, Shut, Mend, Treat, Water, Feed, Collect, Muck };
struct FQRPenChore
{
	EQRPenChore What = EQRPenChore::None;
	TWeakObjectPtr<AActor> On;     // the piece, or the animal
};

// A pen and an animal somebody keeps, as every player reads them on the
// settlement screen (UQRColonyBoardComponent). Per cents go in steps of five.
USTRUCT()
struct FQRPenNote
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() uint8 Gate = 0;        // QRPen::EWorry: None, Open or Broken
	UPROPERTY() uint8 Taken = 0;
	UPROPERTY() uint8 Places = 0;
	UPROPERTY() uint8 Meals = 0;       // in the troughs that serve it
	UPROPERTY() uint8 Litres = 0;      // in the waterers
	UPROPERTY() uint8 Dirt = 0;
	UPROPERTY() uint8 Sickening = 0;   // 100: one of them falls sick
};

USTRUCT()
struct FQRAnimalNote
{
	GENERATED_BODY()

	UPROPERTY() FString Name;          // empty while it has none
	UPROPERTY() FString Kind;
	UPROPERTY() uint8 Pen = 0;         // its pen's place in the list, from 1; 0 = in none
	UPROPERTY() uint8 Worry = 0;       // QRPen::EWorry
	UPROPERTY() uint8 Hunger = 0;
	UPROPERTY() uint8 Thirst = 0;
	UPROPERTY() uint8 Upset = 0;
	UPROPERTY() uint8 Trust = 100;     // 100: tame
	UPROPERTY() uint8 Training = 0;    // 0..3
	UPROPERTY() uint8 Gear = 0;        // bit per row of QRPen::Gears
	UPROPERTY() bool bYoung = false;
	UPROPERTY() FString Said;          // the dog: this instead of all the rest
};

/**
 * Knows every pen piece and every animal in a pen. Once a second it looks who
 * stands where: a tame animal in a pen lives there, a wild one belongs to it
 * once the gate shuts behind it. As the clock runs (long sleeps too) it lets
 * the hours pass for them: fodder and water, mood, trust, dirt, sickness and
 * young. The rules are in Wildlife/QRPenRules.h, what it does to one animal
 * in QRMountPen.cpp, what the farmers do about it in QRWorkFarming.cpp.
 *
 * Server only.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRPenDirector : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UQRPenDirector* Get(const UObject* WorldContext);

	void Enter(AQRPenPiece* Piece);
	void Leave(AQRPenPiece* Piece);
	TArray<AQRPenPiece*> Pieces() const;
	TArray<AQRPenPiece*> Pens() const;
	// Troughs, waterers or a chute beside that pen, or pits near it.
	TArray<AQRPenPiece*> Serving(const AQRPenPiece& Pen, QRPen::EPiece What) const;

	// The pen that spot is in.
	AQRPenPiece* PenAt(const FVector& At) const;
	TArray<UQRMountHusbandryComponent*> HeadsIn(const AQRPenPiece& Pen) const;

	// From the game mode's clock, sleeping included.
	void PassHours(double Hours);

	// Share of the animals whose dirt goes into a pit (QRPressure::Camp::Clean).
	double CleanShare() const;
	// What the settlement screen says about them, looked at every five seconds.
	void Publish(TArray<FQRPenNote>& Yards, TArray<FQRAnimalNote>& Animals);
	// Everybody within that distance of the pen reads it.
	void TellNear(const AQRPenPiece& Pen, double WithinCm, const FString& Line) const;

	// ── For the farmers (QRWorkFarming.cpp) ──
	TArray<FQRPenChore> Chores(const AQRPenPiece& Pen) const;
	// All of them, whoever may already be at it.
	int32 ChoresWaiting() const;
	FQRPenChore TakeChore(const AQRNPCColonist& Farmer, double WithinCm);
	// bLater: it could not be done. Nobody tries again for ten minutes.
	void EndChore(const AActor* On, bool bLater);
	// "Filling the trough", "Milking Moss".
	FString Named(EQRPenChore What, const AQRPenPiece& Piece, const UQRMountHusbandryComponent* Care) const;

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

private:
	// What one pen has around it, worked out once a second.
	struct FAround
	{
		double Farming = 0.0;     // the best farmer who minds it
		bool bFarmer = false;
		bool bHandler = false;    // somebody stands near
		bool bHunters = false;
		bool bLamp = false;
		bool bPit = false;
		double Protocol = 0.0;
	};
	// What a waterer fills from.
	struct FWell
	{
		bool bPool = false, bSky = false;
		double LookedAt = -1000.0;
	};

	void Look();
	void SeeWhoIsWhere(const TArray<AQRPenPiece*>& Yards);
	FAround AroundOf(const AQRPenPiece& Pen, const TArray<FVector>& Hunters) const;
	void CallToTrough(const TArray<AQRPenPiece*>& Yards);
	void FillWaterers(double Hours);
	void LivePen(AQRPenPiece& Pen, double Hours, double DayProgress);
	void HaveYoung(AQRPenPiece& Pen, const TArray<UQRMountHusbandryComponent*>& In, int32& PlacesTaken, double Days);
	void Tell(const FString& Line) const;

	TArray<TWeakObjectPtr<AQRPenPiece>> Known;
	TMap<TWeakObjectPtr<const AQRPenPiece>, FAround> Around;
	TMap<TWeakObjectPtr<const AQRPenPiece>, FWell> Wells;
	TMap<TWeakObjectPtr<const AQRPenPiece>, double> NextWord;    // game hour of the next complaint
	TMap<TWeakObjectPtr<const AQRPenPiece>, double> NextCall;    // game hour the trough draws again
	// Looks in a row: a wild one behind an open gate, or one whose pen is gone.
	TMap<TWeakObjectPtr<UQRMountHusbandryComponent>, int32> Loose;
	TMap<TWeakObjectPtr<const AActor>, double> Hands;       // chores somebody is at, until when (seconds)
	TMap<TWeakObjectPtr<const AActor>, double> Put;         // chores put off, until when (seconds)
	double Owed = 0.0;        // game hours not yet passed on
	int32 Idle = 0;
	int32 NotesIn = 0;        // seconds until the notes are written again
	FTimerHandle Beat;
};
