#pragma once

#include "CoreMinimal.h"
#include "QRRouteNote.generated.h"

// A depot as every player's panel knows it: a guest has no copy of the ones
// far away.
USTRUCT()
struct FQRStoreNote
{
	GENERATED_BODY()
	UPROPERTY() FVector At = FVector::ZeroVector;
	UPROPERTY() FString Name;
	bool operator==(const FQRStoreNote& O) const { return At == O.At && Name == O.Name; }
};

// One round between two depots (UQRRouteDirector), ready to read.
USTRUCT()
struct FQRRouteNote
{
	GENERATED_BODY()
	UPROPERTY() int32 Id = 0;
	UPROPERTY() FVector From = FVector::ZeroVector;
	UPROPERTY() FVector To = FVector::ZeroVector;
	UPROPERTY() FString Text;
	bool operator==(const FQRRouteNote& O) const { return Id == O.Id && Text == O.Text && From == O.From && To == O.To; }
};
