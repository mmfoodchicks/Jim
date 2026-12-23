#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRInteractable.h"
#include "QRWakeKitBag.generated.h"

class AQRCharacter;
class UBoxComponent;
class UPointLightComponent;

/**
 * The orange emergency kit on its cord beside cradle 614. The bag itself is
 * dressing of the crash clearing (SM_QR_TorporKit); this is what makes it
 * something to open, once per world, with a strobe that says so. What is in it:
 * QRSurfaceWake::KitItems. That it was opened is kept with the looted
 * containers (UQRLootedRegistry), so it needs nothing of its own in the save.
 */
UCLASS(NotPlaceable)
class QUIETRIFTENIGMA_API AQRWakeKitBag : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRWakeKitBag();

	// Server: puts it over the clearing's bag, unless that has been opened or is not there.
	static AQRWakeKitBag* Place(UWorld* World);
	static bool WasOpened(const UWorld* World);

	virtual void Tick(float DeltaSeconds) override;

	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

private:
	UPROPERTY() TObjectPtr<UBoxComponent> Bag;
	UPROPERTY() TObjectPtr<UPointLightComponent> Strobe;
};
