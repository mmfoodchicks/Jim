#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRInteractable.h"
#include "Prologue/QRPrologueTypes.h"
#include "QRIssueLocker.generated.h"

class UBoxComponent;
class UQRItemDefinition;
class UQRPrologueSubsystem;
class UStaticMeshComponent;

/**
 * Hands out what a station of the assessment needs, for a signature: the kit
 * locker, the rack of the range and the box with the crash axe. What belongs
 * to a station (StripStationId) stays there: it is taken back when the player
 * walks out, and can be put back by hand before that.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRIssueLocker : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRIssueLocker();

	// "ITEM:QTY[:slotN][:mlN][:roundsN];…" (QRAssessmentRules.h reads it).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prologue") FString GrantSpec;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prologue") FName StripStationId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prologue") FText PromptText;

	// It has been signed for (or had nothing in it to give).
	bool WasServed() const { return bServed; }

	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	bool StationWaits() const;
	void Give(AQRCharacter& To);
	bool TakeBack(AQRCharacter& From);
	void ShowGoods(bool bShown);
	UFUNCTION() void HandleStation(FName Which, EQRStationEvent Event);

	UPROPERTY() TObjectPtr<UBoxComponent> Reach;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Goods;
	UPROPERTY() TObjectPtr<UQRPrologueSubsystem> Hub;
	TArray<FName> Lent;     // ids out of this box that go back into it
	bool bServed = false;
	bool bOut = false;      // the player has them now
};
