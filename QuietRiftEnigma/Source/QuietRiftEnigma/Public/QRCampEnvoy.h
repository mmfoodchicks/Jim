#pragma once

#include "CoreMinimal.h"
#include "QRInteractable.h"
#include "QRNPCActor.h"
#include "QRCampEnvoy.generated.h"

class AQRFactionCamp;

/**
 * The person at another camp's gate. A camp that talks keeps one at its
 * edge while a player is near (AQRFactionCamp::TendGate). F opens the
 * parley panel (UQRParleyWidget). They stand their post, carry no weapon
 * and give no name. Hurting or killing them costs the camp's trust.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRCampEnvoy : public AQRNPCActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRCampEnvoy();

	// Whose gate this is. Set before FinishSpawning.
	UPROPERTY(Replicated)
	TObjectPtr<AQRFactionCamp> Camp;

	// Alive, and their camp is not at war with the colony. Any machine.
	bool CanTalk() const;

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
	// The player who hurt them last and when (host only). Null when an
	// animal or a raider has struck since.
	TWeakObjectPtr<AQRCharacter> HurtBy;
	double HurtAt = 0.0;
};
