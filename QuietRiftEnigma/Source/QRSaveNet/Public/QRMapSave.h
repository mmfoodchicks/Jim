#pragma once

#include "CoreMinimal.h"
#include "QRMapSave.generated.h"

// What the map keeps in a save (v16) and sends to a guest. The numbers
// behind Kind, Flags and Ground are in the game module's QRMapRules.h.

// One thing drawn on a sheet.
USTRUCT()
struct QRSAVENET_API FQRMapMark
{
	GENERATED_BODY()

	// The same thing has the same number on every sheet.
	UPROPERTY() int32 Id = 0;
	UPROPERTY() uint8 Kind = 0;     // QRMap::EMark
	UPROPERTY() uint8 Flags = 0;    // QRMap::EMarkFlag
	UPROPERTY() float X = 0.f;      // world metres
	UPROPERTY() float Y = 0.f;
	UPROPERTY() float RadiusM = 0.f;   // a rumour: somewhere inside this ring
	UPROPERTY() int32 Day = 0;
	UPROPERTY() FString Label;         // empty = the name of its kind
};

// One sheet: a player's own, or the one on the cartography board.
USTRUCT()
struct QRSAVENET_API FQRMapSheetSave
{
	GENERATED_BODY()

	UPROPERTY() FString Owner;          // a guest's key; empty for the host and the board
	UPROPERTY() TArray<uint8> Ground;   // QRMap::FGround::Pack
	UPROPERTY() TArray<FQRMapMark> Marks;
	// Rubbed out by hand; carried to the board so it goes there as well.
	UPROPERTY() TArray<int32> Removed;
};

// A scout who is out.
USTRUCT()
struct QRSAVENET_API FQRScoutTrip
{
	GENERATED_BODY()

	UPROPERTY() FString Who;            // the colonist's name, as in FQRNPCSaveData
	UPROPERTY() uint8 Reach = 0;        // QRMap::EReach
	UPROPERTY() float Sector = 0.f;     // sixteenths of a turn from north, clockwise
	UPROPERTY() float ReachM = 0.f;
	UPROPERTY() float HomeX = 0.f;      // metres
	UPROPERTY() float HomeY = 0.f;
	UPROPERTY() float LeaveHour = 0.f;  // total game hours
	UPROPERTY() float BackHour = 0.f;
	UPROPERTY() float StormHours = 0.f; // sat out on the way, added to BackHour already
};

// A card on the board: what somebody saw out there.
USTRUCT()
struct QRSAVENET_API FQRScoutReport
{
	GENERATED_BODY()

	UPROPERTY() int32 Id = 0;
	UPROPERTY() FString Who;
	UPROPERTY() int32 Day = 0;
	UPROPERTY() FString Text;
	UPROPERTY() bool bPinned = false;       // copied to the map by hand
	UPROPERTY() TArray<FQRMapMark> Seen;    // what pinning adds
};

USTRUCT()
struct QRSAVENET_API FQRMapSaveData
{
	GENERATED_BODY()

	UPROPERTY() FQRMapSheetSave Board;
	UPROPERTY() FQRMapSheetSave Host;
	UPROPERTY() TArray<FQRMapSheetSave> Guests;
	UPROPERTY() TArray<FQRScoutTrip> Trips;
	UPROPERTY() TArray<FQRScoutReport> Reports;
	UPROPERTY() int32 LastReport = 0;
	UPROPERTY() int32 ReportsPinned = 0;    // over the whole game, for the story
	UPROPERTY() bool bScoutsGoOut = true;   // without being told, every morning
};
