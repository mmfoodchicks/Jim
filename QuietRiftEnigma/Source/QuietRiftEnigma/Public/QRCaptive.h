#pragma once

#include "CoreMinimal.h"
#include "QRCaptiveRules.h"
#include "QRInteractable.h"
#include "QRNPCActor.h"
#include "QRCaptive.generated.h"

/**
 * Somebody who put the gun down, or who was locked up by others. F opens the
 * parley panel with what can be said to them. The person is a record on the
 * host (UQRCaptiveDirector), saved there; this is only their body.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRCaptive : public AQRNPCActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRCaptive();

	FGuid Id;                    // host only

	UPROPERTY(Replicated)
	uint8 WhoId = 0;             // QRCaptive::Who
	UPROPERTY(Replicated)
	uint8 StateId = 0;           // QRCaptive::State
	// What can be said to them now (QRCaptive::Offers).
	UPROPERTY(Replicated)
	int32 Offers = 0;
	UPROPERTY(Replicated)
	FString Called;
	UPROPERTY(Replicated)
	FString FromCamp;

	QRCaptive::Who Who() const { return static_cast<QRCaptive::Who>(WhoId); }
	QRCaptive::State Stands() const { return static_cast<QRCaptive::State>(StateId); }
	// "Harper, a guard", or what they are when nobody has asked their name.
	FString Title() const;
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
	TWeakObjectPtr<AQRCharacter> HurtBy;
	double HurtAt = 0.0;
};
