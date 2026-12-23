#pragma once

#include "CoreMinimal.h"
#include "QRInteractable.h"
#include "QRNPCActor.h"
#include "QRCampPerson.generated.h"

class AQRFactionCamp;

/**
 * Somebody who lives at another camp: a guard, the one who leads it, or
 * somebody who just goes about their day there. In the world only while a
 * player is near (UQRCampPeople), and never saved: the camp counts them.
 * Where nobody has a quarrel with the colony, F gets a word out of them.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRCampPerson : public AQRNPCActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRCampPerson();

	enum class EPart : uint8 { Walker, Guard, Leader };

	// Set before FinishSpawning.
	UPROPERTY(Replicated)
	TObjectPtr<AQRFactionCamp> Camp;
	UPROPERTY(Replicated)
	uint8 PartId = 0;
	EPart Part() const { return static_cast<EPart>(PartId); }

	// Leaves people alone. Written by the host as the camp's mood changes.
	UPROPERTY(Replicated)
	bool bPeaceful = true;

	int32 Number = 0;             // which of them
	bool bOff = false;            // running away, or walking in
	double OffUntil = 0.0;

	// IQRInteractable
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual EQRNPCUniform ComputeUniform() const override;
	virtual void OnNPCDied() override;

private:
	// The player who hurt them last and when (host only).
	TWeakObjectPtr<AQRCharacter> HurtBy;
	double HurtAt = 0.0;
	int32 Said = 0;
};
