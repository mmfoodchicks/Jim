#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRInteractable.h"
#include "QRFallenMark.generated.h"

class AQRCharacter;
class UBoxComponent;

/**
 * Lies where a player fell while somebody else is still standing. F starts to
 * help them up: stay beside them for some seconds, medicine in the pack makes it
 * shorter. Nobody in time, or the fallen player gives up (holds the jump key):
 * they wake at the start as if they had been alone. Numbers: QRDownedRules.h.
 *
 * To the rest of the game the fallen player is dead (bIsDead): nothing hunts
 * them, nothing hurts them, they do nothing.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRFallenMark : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRFallenMark();

	// Server.
	static AQRFallenMark* Put(AQRCharacter& Body, float Seconds);
	static AQRFallenMark* Of(const AQRCharacter& Body);
	static bool AnyoneUp(const UWorld* World);
	static FString NameOf(const AQRCharacter& Body);

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// IQRInteractable
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "QR")
	TObjectPtr<UBoxComponent> Frame;

	UPROPERTY(Replicated)
	TObjectPtr<AQRCharacter> Fallen;

	UPROPERTY(Replicated)
	FString FallenName;

	UPROPERTY(Replicated)
	bool bHelped = false;

	TWeakObjectPtr<AQRCharacter> Helper;
	FName  Aid;               // what the helper gives, None = bare hands
	double Support = 0.0;
	double Left = 0.0;        // seconds until it is over
	double Done = 0.0;        // seconds helped

	void LetGo(const TCHAR* Why);
	void StayWith(const AQRCharacter& Body);
	void GetUp();
	void TellOthers() const;
};
