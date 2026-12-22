#pragma once

#include "CoreMinimal.h"

class AActor;
class AQRWreckHatch;
namespace QRWreck { struct FRoom; }

// Where the locked rooms of a wreck stand (QRWreckRules.h says which rooms a
// wreck has, AQRWreckHatch is one of them). Worked out on the server from the
// wreck as it really stands: hulls lie differently in every world.
namespace QRWreckRooms
{
	struct FSite
	{
		AActor* Host = nullptr;
		FName Id;                    // QRWreck::FRoom::Site
		FGuid Guid;                  // the same in every session
		FVector Middle = FVector::ZeroVector;   // on the ground
		double RadiusCm = 900.0;     // everything solid lies inside
		bool bFromInside = false;    // a hall one walks into: doors on its inner walls
		TArray<FTransform> Known;    // exact places, for the first rooms of the list
	};

	// Puts up the rooms that are not standing yet and adds them to Standing.
	// True when none is missing. False: the ground was not there yet, or there
	// is no room for one; ask again a little later. On the last try a room with
	// something nobody can do without (its Sure pool) is put up where it fits
	// least badly.
	bool Furnish(const FSite& Site, TArray<TWeakObjectPtr<AQRWreckHatch>>& Standing, bool bLastTry = false);

	// One number per room and world: what is in it, and whether it exists.
	uint32 SeedOf(const AActor* InWorld, const FGuid& Site, const QRWreck::FRoom& Room);
}
