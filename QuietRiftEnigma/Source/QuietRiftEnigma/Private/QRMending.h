#pragma once

#include "CoreMinimal.h"

class AActor;
class UQRInventoryComponent;
struct FQRUpkeep;

// Worn and broken machines (QRUpkeepRules.h): what one is missing and who
// puts it right. The same for a power piece and a powered bench.
namespace QRMending
{
	// Null for a thing that does not wear.
	FQRUpkeep* StateOf(AActor* Machine);
	FName PartFor(const AActor* Machine);
	int32 PartsFor(const AActor* Machine);
	FString NameOf(const AActor* Machine);
	// "2 x Fastener Set"
	FString Bill(const AActor* Machine);

	// F would mend it: it is broken and the parts are in the pack, or it is
	// worn and somebody holds the part in their hands.
	bool Offers(const UQRInventoryComponent* Pack, AActor* Machine);
	// Host: takes the parts and does it.
	bool Mend(AActor* Machine, UQRInventoryComponent* From);

	// For the prompt. Empty while it runs well.
	FString Note(AActor* Machine);
	// "The Grinder has broken down. It needs 2 x Fastener Set."
	FString Broke(const TArray<TWeakObjectPtr<AActor>>& Machines, bool bAsleep);
}
