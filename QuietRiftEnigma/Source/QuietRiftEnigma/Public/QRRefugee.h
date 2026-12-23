#pragma once

#include "CoreMinimal.h"
#include "QRCampRules.h"
#include "QRInteractable.h"
#include "QRNPCActor.h"
#include "QRRefugee.generated.h"

/**
 * One of a small group that left another camp and asks to be let into the
 * colony. They walk up, stand at its edge and wait; F opens the parley panel
 * (UQRParleyWidget) with the choice. The group itself is a record on the host
 * (UQRNeighbourDirector): these are only its bodies, never saved as people.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRRefugee : public AQRNPCActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRRefugee();

	// What the panel shows. The camp itself is far off and may not exist on a
	// guest's machine, so its name travels with them. Empty = nobody's camp.
	UPROPERTY(Replicated)
	FString FromCamp;

	// QRCamp::Why, and how many of them stand here.
	UPROPERTY(Replicated)
	uint8 Reason = 0;
	UPROPERTY(Replicated)
	uint8 GroupCount = 1;

	// Somebody who once lived in the colony: their name. Empty = a stranger.
	UPROPERTY(Replicated)
	FString Called;

	// They have their answer and walk away.
	UPROPERTY(Replicated)
	bool bLeaving = false;

	bool CanTalk() const;

	// IQRInteractable
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void OnNPCDied() override;

private:
	// The player who hurt them last and when (host only). Null when an
	// animal or a raider has struck since.
	TWeakObjectPtr<AQRCharacter> HurtBy;
	double HurtAt = 0.0;
};
