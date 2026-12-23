#pragma once

#include "CoreMinimal.h"
#include "QRPowerNote.generated.h"

// One grid as every player reads it (UQRPowerSheetWidget). The host writes the
// lines at each step of the grid: only it knows every piece on the line.
USTRUCT()
struct FQRGridNote
{
	GENERATED_BODY()

	UPROPERTY() uint8 State = 0;             // QRPower::State; Unplugged = the list of what hangs on no line
	UPROPERTY() uint8 BankPercent = 0;       // how full its battery banks are
	UPROPERTY() bool bBanks = false;
	UPROPERTY() FVector At = FVector::ZeroVector;
	UPROPERTY() FString Sum;                 // "Can make 4.1 kW, needs 2.4 kW"
	UPROPERTY() FString Stored;              // "5.2 of 16 kWh, empty in 3 h"
	UPROPERTY() TArray<FString> Makes;
	UPROPERTY() TArray<FString> Needs;
	UPROPERTY() TArray<FString> Dark;        // what stands still for want of power
	UPROPERTY() TArray<FString> Help;        // what would help, the easiest first
};
