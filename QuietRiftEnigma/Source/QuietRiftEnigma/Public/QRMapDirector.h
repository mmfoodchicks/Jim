#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/TimerHandle.h"
#include "QRMapSave.h"
#include "QRMapRules.h"
#include "QRMapDirector.generated.h"

class AQRCartographyBoard;
class AQRCharacter;
class AQRGameMode;
class AQRNPCColonist;
class UQRMapComponent;

/**
 * The host's map keeper. It holds every player's sheet and the one on the
 * cartography board, opens ground as people walk, writes down places they
 * come close to, joins sheets at the board, and runs the scouts' trips.
 *
 * Sheets belong to the player, not to the pawn, so death, a respawn or a
 * guest coming back changes nothing. A player's screen reads its sheet
 * through UQRMapComponent, which the keeper puts on each pawn.
 *
 * Rules and numbers: QRMapRules.h. Words: QRMapWords.h. Nothing happens in
 * a level without a generated world (the ship, the menu).
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRMapDirector : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	struct FSheet
	{
		QRMap::FGround Ground;
		TArray<FQRMapMark> Marks;
		TArray<int32> Removed;
	};

	static UQRMapDirector* Get(const UObject* WorldContext);

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// Saves (v16). Apply also sends the villagers whose trips are still on.
	void Capture(FQRMapSaveData& Out) const;
	void Apply(const FQRMapSaveData& In);

	// ── A player's sheet ─────────────────────────────────────────
	FSheet& SheetOf(const AQRCharacter* Player);
	// Set by hand. Each returns the line to show, empty when all went well.
	FString PlacePin(AQRCharacter* Player, uint8 Kind, float Xm, float Ym);
	FString RubOut(AQRCharacter* Player, int32 Id);

	// Everybody's sheet and the board learn the land and the places round a
	// point, as if scouts had been there.
	void Survey(const FVector& Middle, double RadiusM);

	// A survivor talks about a place nobody here has seen. Empty when they
	// know of none. Marks a ring on the listener's sheet once the colony
	// can draw maps.
	FString Rumour(AQRCharacter* Listener, const AQRNPCColonist* Teller);

	// ── The board ────────────────────────────────────────────────
	// F on the board: both sheets learn what the other knows. False where
	// there is no generated world.
	bool UseBoard(AQRCharacter* Player, AQRCartographyBoard* Table);
	FString PinReport(AQRCharacter* Player, int32 ReportId);
	void SetScoutsGoOut(AQRCharacter* Player, bool bGo);
	// Who: a scout in camp. PinId: a "Scout here" mark, or 0 for the
	// blankest way.
	FString SendScout(AQRCharacter* Player, AQRNPCColonist* Who, int32 PinId);

	// ── For the story ────────────────────────────────────────────
	int32 BoardsStanding() const { return Boards.Num(); }
	int32 GetReportsPinned() const { return ReportsPinned; }
	// Pins of a kind (QRMap::EMark, Count = any) on all the sheets and the board.
	int32 CountPins(int32 Kind) const;

	void AddBoard(AQRCartographyBoard* Table);
	void RemoveBoard(AQRCartographyBoard* Table);

	// Ground, the way the world generator sees it.
	static double PlayableRadiusM(const UObject* WorldContext);
	// Which of QRMap::Countries (QRMapPaint.h); 0 = no particular kind.
	static int CountryAt(const UObject* WorldContext, double Xm, double Ym);
	static int CountryOf(FName Biome);
	// "Razorstone Ridge"; empty where the land is of no particular kind.
	static FString CountryNameAt(const UObject* WorldContext, const FVector& Where);
	static FString TitleOf(const FQRMapMark& Mark);

private:
	struct FPlace
	{
		QRMap::EMark Kind = QRMap::EMark::Landmark;
		double X = 0.0, Y = 0.0;   // metres
		double SightM = QRMap::PlaceSightM;
		FString Name;
	};

	AQRGameMode* Game() const;
	void Beat();
	void CollectPlaces(TArray<FPlace>& Out) const;
	bool HomeSpot(FPlace& Out) const;
	UQRMapComponent* LinkOf(AQRCharacter* Player);
	FString KeyOf(const AQRCharacter* Player) const;
	static FQRMapMark MarkFor(const FPlace& Place, int32 Day);
	static bool AddMark(FSheet& Sheet, const FQRMapMark& Mark);
	// Takes off what was rubbed out on another sheet.
	static void Forget(FSheet& From, const TArray<int32>& Gone);
	// Everybody at the board sees what just changed on it.
	void ShareBoard(const AQRCharacter* Except);

	void PublishBoard();
	void FileReport(const FString& Who, const FString& Text, TArray<FQRMapMark>&& Seen);
	void TickScouts(AQRGameMode& Mode);
	void SetOut(AQRNPCColonist& Scout, QRMap::EReach Reach, double Sector, double ReachM);
	bool SendBlankest(AQRNPCColonist& Scout, QRMap::EReach Longest);
	bool GetsHurt(const FQRScoutTrip& Trip, const AQRNPCColonist& Scout) const;
	void ComeHome(const FQRScoutTrip& Trip, AQRNPCColonist& Scout);
	AQRCartographyBoard* FirstBoard() const;
	FString WhyNoTrips(const AQRGameMode& Mode) const;
	AQRNPCColonist* FindScout(const FString& Name) const;
	void TellEveryone(const FString& Line, bool bGood) const;

	TMap<FString, FSheet> People;
	FSheet Board;
	TArray<FQRScoutTrip> Trips;
	TArray<FQRScoutReport> Reports;
	int32 LastReport = 0;
	int32 ReportsPinned = 0;
	bool bScoutsGoOut = true;
	bool bNothingLeft = false;   // no blank way within any scout's reach
	double LastScoutHour = 0.0;  // when the trips were last looked at

	TArray<TWeakObjectPtr<AQRCartographyBoard>> Boards;
	TArray<FPlace> Places;
	uint32 Beats = 0;
	FTimerHandle BeatTimer;
};
