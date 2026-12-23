#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "QRCampPiece.h"
#include "QRFeverRules.h"
#include "QRCampLife.generated.h"

namespace QRCreed { enum class EDeed; }
namespace QRFind { struct FCamp; }
namespace QRStrain { enum class EKind : unsigned char; struct FRow; }
enum class EQRNPCRole : uint8;
class AQRCharacter;
class AQRGameMode;
class AQRNPCColonist;
struct FQRCampLifeSaveData;

// One line about the camp on the settlement screen, in the host's words.
USTRUCT()
struct FQRCampLine
{
	GENERATED_BODY()

	UPROPERTY() FString Head;        // "WATER"
	UPROPERTY() FString Text;        // "2 days, 12 L not boiled"
	UPROPERTY() bool bWorry = false;

	bool operator==(const FQRCampLine& Other) const { return Head == Other.Head && Text == Other.Text && bWorry == Other.bWorry; }
};

/**
 * How the crew lives: what they drink, where they sleep, what goes round, whom
 * they lost. Knows every AQRCampPiece, lets the hours pass for them, and takes
 * the one daily step after the meals (DayPassed). Rules: QRWellRules.h.
 *
 * Server only; everybody reads the outcome on the settlement screen
 * (UQRColonyBoardComponent::Camp).
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRCampLife : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UQRCampLife* Get(const UObject* WorldContext);

	void Enter(AQRCampPiece* Piece);
	void Leave(AQRCampPiece* Piece);
	TArray<AQRCampPiece*> Things(EQRCampThing What) const;

	// From the game mode's clock, sleeping included.
	void PassHours(double Hours);
	// The turn of the day, after everybody has eaten.
	void DayPassed(int32 Days);

	// For the settlement screen, looked at every few seconds.
	void Publish(TArray<FQRCampLine>& Out);

	// ── Water (QRCampWater.cpp) ──
	// Litres in all casks and catchers, and what the wreck still had.
	double CleanLitres() const;
	double RawLitres() const;
	double WaterDays() const;             // clean water for everybody
	bool IsThirsty() const;
	float ThirstPace() const;             // what a dry camp leaves of the work
	// The next leg of somebody who fetches water. False = nothing to fetch, or not theirs.
	bool FetchWater(AQRNPCColonist& Who);
	bool IsFetching(const AQRNPCColonist& Who) const;
	// A cook with a burning fire in front of them; false = there is nothing to boil.
	bool BoilWater(AQRNPCColonist& Cook, class UQRCraftingComponent& Fire);

	// ── Homes (QRCampHomes.cpp) ──
	// What a bed and the room round it are worth, and what is missing. Any machine.
	static FString HomeLine(const class AQRFramePiece& Bed);
	// Their place at a mess table in the free hours; false = there is none.
	bool SeatFor(const AQRNPCColonist& Who, FVector& Out) const;
	int32 Seats() const;

	// ── Health (QRCampHealth.cpp) ──
	// The sickbed somebody was given; whether they lie in it; where to go for that.
	const AQRCampPiece* SickbedOf(const AQRNPCColonist& Who) const;
	bool InSickbed(const AQRNPCColonist& Who) const;
	bool LiesDown(const AQRNPCColonist& Who, FVector& Out) const;

	// ── Heads and the dead (QRCampHeads.cpp, QRStrainRules.h) ──
	void Strain(AQRNPCColonist& Who, QRStrain::EKind Kind, const FString& About);
	// What helped (bits of QRStrain::EHelp): everybody it helps, or the head of one department.
	void Relieve(uint32 With, EQRNPCRole Desk = EQRNPCRole::Unassigned);
	static const QRStrain::FRow* StrainOf(const AQRNPCColonist& Who);   // null = nothing
	const QRStrain::FRow* HeadOver(const AQRNPCColonist& Who) const;    // what weighs on the head at their desk
	float Reach(const AQRNPCColonist& Who) const;                       // how far they are sent, of 1
	float Unanswered(EQRNPCRole Desk) const;                            // what requests given up on take, 0..0.15
	FString StrainLine(const AQRNPCColonist& Who) const;
	void NoteDeath(const AQRNPCColonist& Dead);
	void RaidEnded(bool bLoss);
	void HoldService(AQRCharacter& By);
	int32 Unmourned() const { return FMath::Max(0, TheDead().Num() - Served); }
	bool ServiceSpot(const AQRNPCColonist& Who, FVector& Out) const;    // where they stand while one is held

	// ── What the camp is known for (QRCampCreed.cpp, QRCreedRules.h) ──
	void Deed(QRCreed::EDeed What);
	float FitOf(const AQRNPCColonist& Who) const;         // -1..1, 0 in a camp that took no side
	FString CreedLine(const AQRNPCColonist& Who) const;
	FString Quarrel(const AQRNPCColonist& Who) const;     // what they mind about the camp; empty = nothing
	FString Amends(const AQRNPCColonist& Who) const;
	int32 WhoFits(const TArray<FString>& Names) const;    // which of them would come here

	// Three other studies on the bench's list. False = not again today.
	bool OtherStudies();

	// Points on top of somebody's own morale: their nature, and the others round them.
	float MoodOf(const AQRNPCColonist& Who) const;

	void Capture(FQRCampLifeSaveData& Out) const;
	void Restore(const FQRCampLifeSaveData& In);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	AQRGameMode* Mode() const;
	TArray<AQRNPCColonist*> Crew() const;
	void Tell(const FString& Line) const;

	// Water
	void WaterHours(double Hours);
	void WaterDay(int32 Days);
	void LookForShore();
	const FVector* ShoreFor(const FVector& Cask) const;
	bool FindShoreNear(const FVector& From, FVector& Out) const;
	FQRCampLine WaterLine() const;

	// Health
	void SurveyHealth();
	void HealthHours(double Hours);
	void HealthDay(int32 Days);
	void TendSickbeds(const TArray<AQRNPCColonist*>& People, double Hours);
	FQRCampLine HealthLine() const;
	QRFever::FCamp Dirt;              // as last looked at
	double NextHealthSurvey = 0.0, NextSickLook = 0.0;      // world seconds
	double SickHours = 0.0;           // not yet counted
	double FeverQuiet = 0.0;          // game hour; before it nothing starts. 0 = never looked
	double FeverTold = -1000.0;
	int32 FeverNow = 0;
	TMap<TWeakObjectPtr<AActor>, double> PlayerSafe;        // players who had it

	// Heads and the dead
	void HeadHours(double Hours);
	void TendService(double Hours);
	TArray<FString> TheDead() const;
	void NameTheDead();
	FQRCampLine StrainsLine() const;
	double StrainOwed = 0.0;
	double ServiceLeft = 0.0;         // game hours
	TWeakObjectPtr<const AQRCampPiece> ServiceAt;
	FString ServiceFor;
	int32 ServiceCount = 0;
	int32 Served = 0;                 // so many of the dead have had theirs

	// What the camp is known for
	void CreedHours();
	void CreedDay(int32 Days);
	FQRCampLine CreedBoardLine() const;
	UFUNCTION() void HandleTech(FName Id);
	TArray<float> CreedSeen;          // the vector at the last look; empty = not looked yet

	// People at far wrecks, and those who hear of the camp (QRCampFinds.cpp, QRFindRules.h)
	void FindHours();
	void FindDay(int32 Days);
	bool PutSomebodyAt(const class AQRCrashSiteActor& Site);
	void PartWays();
	QRFind::FCamp HowItLooks() const;
	FQRCampLine FindsLine() const;
	TArray<FGuid> FoundAt;            // wrecks where somebody was
	TArray<TWeakObjectPtr<AQRCrashSiteActor>> Sites;        // where somebody still could be
	TSet<TWeakObjectPtr<AQRNPCColonist>> Greeted;
	double NextFindLook = 0.0, NextSites = 0.0;             // world seconds
	int32 MostPlayers = 1;

	// The three studies on the bench's list (QRCampStudies.cpp, QRStudyRules.h)
	void StudyHours();
	void StudyDay();
	void DrawStudies();
	int32 AskedIn = 0;                // beats until the board's requests are read again

	// Homes
	void LookAtHomes();
	FQRCampLine HomesLine() const;
	double NextHomeLook = 0.0;        // world seconds

	TArray<TWeakObjectPtr<AQRCampPiece>> Known;

	// One trip for water.
	struct FTrip
	{
		TWeakObjectPtr<AQRCampPiece> To;
		FVector From = FVector::ZeroVector;   // the water's edge
		bool bFull = false;
		double Until = 0.0;           // world seconds; later than that they are stuck
		double Nearest = 0.0;         // to the goal of this way, so far
		double NearestAt = 0.0;
	};
	void SetLeg(FTrip& Trip, const AQRNPCColonist& Who, const FVector& Goal) const;
	TMap<TWeakObjectPtr<AQRNPCColonist>, FTrip> Trips;
	double NextShoreLook = 0.0;       // world seconds
	double NoTripBefore = 0.0;
	TArray<FVector> Shores;           // fresh water near a cask; it stays there
	int32 ShoreTurn = 0;
	bool bTankKnown = false;
	double Tank = 0.0;
	double DryDays = 0.0;
	bool bToldRaw = false, bToldLow = false;

	float Spirit = 0.0f;              // what all of them do to each other's mood
	int32 HeadsNow = 0;
	int32 LinesIn = 0;
	double SinceLook = 0.0;
};
