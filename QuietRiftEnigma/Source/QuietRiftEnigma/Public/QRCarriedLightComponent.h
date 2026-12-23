#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRCarriedLightComponent.generated.h"

class AQRCharacter;
class UNiagaraComponent;
class UPointLightComponent;
class USpotLightComponent;
class UQRItemInstance;
namespace QRCarryLight { enum class ETold; }

/**
 * The light a player carries: a resin torch in the hand, a headlamp in the pack
 * (numbers in QRCarryLightRules.h). One on every player's character.
 *
 * The host looks four times a second at what is held, burns the torch down or
 * uses the lamp's charge up, and tells every machine what is lit and how well.
 * Each machine makes its own lights: the carrier sees theirs from the eyes,
 * the others see it on the body.
 *
 * L puts the torch in the hand out and lights it again; without a torch it
 * switches the headlamp. Nothing is saved here: burn time and charge are the
 * durability of the items and go wherever they go.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRCarriedLightComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRCarriedLightComponent();

	// The key, on the carrier's machine.
	void Switch();

	// How many times farther off this one is picked out for the light carried;
	// 1 by day and without a light. Host and every machine.
	static float SeenTimes(const AActor* Who);
	bool IsLit() const { return Lit != 0; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	// QRCarryLight::EKind as bits, and what is left of the torch and the lamp.
	UPROPERTY(Replicated)
	uint8 Lit = 0;
	UPROPERTY(Replicated)
	uint8 TorchLeft = 0;
	UPROPERTY(Replicated)
	uint8 LampLeft = 0;

	UFUNCTION(Server, Reliable)
	void Server_Switch();

	AQRCharacter* Carrier() const;
	void DoSwitch();                         // host
	void Tend(AQRCharacter& Me);             // host
	void Tell(AQRCharacter& Me, QRCarryLight::ETold What) const;
	UQRItemInstance* FindLamp(const AQRCharacter& Me) const;

	void Shine(AQRCharacter& Me);            // every machine that draws
	void PutOut();

	// Host.
	TWeakObjectPtr<UQRItemInstance> Torch, Lamp;
	double TorchNow = 0.0, LampNow = 0.0;    // exact; the item gets it in steps
	float TorchWritten = 0.0f, LampWritten = 0.0f;
	double LastHour = -1.0;
	bool bDoused = false;                    // the torch in the hand is held unlit
	bool bLampOn = false;
	bool bTorchLowSaid = false, bLampLowSaid = false, bJamSaid = false;
	float SinceTended = 0.0f;

	// This machine.
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Flame;
	UPROPERTY(Transient)
	TObjectPtr<USpotLightComponent> Beam;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Fire;
};
