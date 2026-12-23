#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRInteractable.h"
#include "QRMissionSpot.generated.h"

class UPointLightComponent;
class USphereComponent;
class UStaticMeshComponent;
namespace QRQuest { struct Prop; }

/**
 * A thing out there that belongs to a side quest: a keepsake in the grass, a
 * vent to take readings at, a crate in the sand. Which one it is are three
 * numbers; words and mesh come from QRMissionQuestRules.h on every machine.
 * Placed and saved by UQRMissionQuests, never on its own.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRMissionSpot : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRMissionSpot();

	// Host, before FinishSpawning. Way -1 = it belongs to the first task.
	void Setup(int32 InQuest, int32 InWay, int32 InNumber);
	int32 GetQuest() const { return int32(QuestPlusOne) - 1; }
	int32 GetNumber() const { return Number; }
	bool IsUsed() const { return bUsed; }
	// Host: seen to. What was picked up is gone, the rest stays as it is.
	void MarkUsed();
	// Host: its quest is over. It can no longer be used, and it goes when
	// nobody is near enough to see it go.
	void Retire();
	const QRQuest::Prop* About() const;

	// IQRInteractable
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	void Dress();
	void Stand(bool bUpright);
	UFUNCTION() void OnRep_What() { Dress(); }
	UFUNCTION() void OnRep_Used();

	UPROPERTY(VisibleAnywhere, Category = "QR|Quest")
	TObjectPtr<USphereComponent> Reach;       // small things are easy to aim at
	UPROPERTY(VisibleAnywhere, Category = "QR|Quest")
	TObjectPtr<UStaticMeshComponent> Look;
	UPROPERTY(VisibleAnywhere, Category = "QR|Quest")
	TObjectPtr<UPointLightComponent> Glint;   // small things are easy to miss

	UPROPERTY(ReplicatedUsing = OnRep_What)
	uint8 QuestPlusOne = 0;
	UPROPERTY(ReplicatedUsing = OnRep_What)
	uint8 WayPlusOne = 0;
	UPROPERTY(Replicated)
	uint8 Number = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Used)
	bool bUsed = false;
	UPROPERTY(ReplicatedUsing = OnRep_Used)
	bool bOver = false;
	FTimerHandle Going;
};
