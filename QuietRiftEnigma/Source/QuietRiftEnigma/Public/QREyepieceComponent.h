#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QREyepieceComponent.generated.h"

class AQRCharacter;
class AQRNPCColonist;
class UQRItemInstance;
class UQRMapCornerWidget;

/**
 * The map eyepiece in the pack, the late map on the HUD (encyclopedia 4.3 and 5;
 * numbers in QREyepieceRules.h). One on every player's character.
 *
 * Once a second the host looks into the pack, uses the charge up or fills it
 * beside a grid that has power, and tells the wearer alone how it stands. The
 * wearer's own machine puts the small sheet on the HUD or takes it away
 * (UQRMapCornerWidget). Without an eyepiece the HUD stays as it is.
 *
 * Nothing is saved here: the lens is a fitted part of the item and the charge is
 * its durability, so both go wherever the item goes.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQREyepieceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQREyepieceComponent();

	// An engineer of ours, and an eyepiece without a lens in the pack: the talk
	// menu offers it. Read from replicated state, so a guest can ask it too.
	bool CanAsk(const AQRNPCColonist* Who) const;
	// Pressed there. The host decides; the answer comes back into the menu.
	void AskToFit(AQRNPCColonist* Who);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	// QREyepiece::EState, and how full it is.
	UPROPERTY(Replicated)
	uint8 State = 0;
	UPROPERTY(Replicated)
	uint8 Percent = 0;
	UPROPERTY(Replicated)
	bool bFilling = false;

	// The switch in the settings of the wearer's machine.
	UFUNCTION(Server, Reliable)
	void Server_Want(bool bOn);
	UFUNCTION(Server, Reliable)
	void Server_AskToFit(int32 Number, AQRNPCColonist* Who);

	AQRCharacter* Wearer() const;
	bool NearPower() const;
	void Tend(AQRCharacter& Me);             // host
	void Fit(AQRNPCColonist* Who);           // host
	void ShowOrHide(AQRCharacter& Me);       // the wearer's machine
	void TakeDown();

	TWeakObjectPtr<UQRItemInstance> Held;    // host: the one looked through
	double Charge = 0.0;                     // host: exact; the item gets it in steps
	float Written = 0.0f;
	double LastHour = -1.0;
	bool bWanted = true;
	bool bTold = true;                       // the wearer's machine: what the host heard last

	UPROPERTY(Transient)
	TObjectPtr<UQRMapCornerWidget> Sheet;
};
