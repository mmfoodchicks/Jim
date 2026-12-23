#pragma once

#include "CoreMinimal.h"
#include "QRInteractable.h"
#include "QRNPCActor.h"
#include "QRMissionStranger.generated.h"

/**
 * Somebody who came to the fence and asks for something (side quests "Food
 * For Names" and "One More Mouth"). Stands and waits; F opens the sheet with
 * the answers (UQRMissionSheetWidget). Taken along to another camp they follow
 * whoever offered it, and F tells them to wait or to come on. A body on the
 * host's record (UQRMissionQuests), never saved as a person.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRMissionStranger : public AQRNPCActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRMissionStranger();

	enum EMood : uint8 { Asks, Follows, Waits, Leaves };

	// Host, before FinishSpawning.
	void Setup(FName InQuest, const FString& InName);
	void SetMood(EMood Now);
	EMood GetMood() const { return EMood(Mood); }
	FName GetQuest() const { return Quest; }
	// Host: they walk off and are gone.
	void WalkOff(const FVector& AwayFrom);

	// IQRInteractable
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void OnNPCDied() override;
	virtual EQRNPCUniform ComputeUniform() const override;

private:
	UPROPERTY(Replicated)
	FName Quest;
	// DisplayName itself is not replicated.
	UPROPERTY(Replicated)
	FString Called;
	UPROPERTY(Replicated)
	uint8 Mood = Asks;

	// The player who hurt them last and when (host only). Null when an animal
	// or a raider has struck since.
	TWeakObjectPtr<AQRCharacter> HurtBy;
	double HurtAt = 0.0;
};
