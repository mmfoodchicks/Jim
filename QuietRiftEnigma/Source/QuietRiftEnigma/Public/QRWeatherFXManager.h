#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRTypes.h"
#include "QRWeatherFXManager.generated.h"

class APawn;
class UNiagaraSystem;
class UNiagaraComponent;
class USoundBase;
class UAudioComponent;
class UQRWeatherComponent;


/**
 * One mapping from weather event → Niagara FX + ambient loop. The
 * FX attach to the player's body so the storm follows them around
 * regardless of world position.
 */
USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRWeatherFXBinding
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) EQRWeatherEvent Event = EQRWeatherEvent::None;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UNiagaraSystem> FX;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<USoundBase>     AmbientLoop;
	// FX offset from the pawn root (cm). Rain wants to start above the
	// head, not at the capsule centre.
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector FXOffset = FVector::ZeroVector;
};


/**
 * What the weather looks and sounds like to the player at this machine, and
 * the lines that announce it: signs beforehand, what it does, when it is over.
 *
 * The game mode spawns one; it replicates, so every guest has their own. Twice
 * a second it compares what it shows with the weather on the game state, which
 * also covers a new body after a death and somebody who joins mid-storm. Under
 * a roof the rain and dust are not drawn and the wind is a murmur. The belt at
 * the rim of the world (QRWorldEdge.h) has a dust storm of its own.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWeatherFXManager : public AActor
{
	GENERATED_BODY()

public:
	AQRWeatherFXManager();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Weather")
	TArray<FQRWeatherFXBinding> Bindings;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Look();
	void Say(const UQRWeatherComponent& Sky);
	void Tell(const FString& Copy, float Seconds) const;
	void Show(EQRWeatherEvent Event, float Strength, bool bOnlySound, APawn* On);
	void Hide(float FadeSeconds);
	const FQRWeatherFXBinding* FindBinding(EQRWeatherEvent Event) const;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> ActiveFXComp;

	UPROPERTY()
	TObjectPtr<UAudioComponent> ActiveAudioComp;

	FTimerHandle LookTimer;
	TWeakObjectPtr<APawn> ShownOn;
	EQRWeatherEvent Shown = EQRWeatherEvent::None;
	bool bShownFaint = false;   // only the wind that runs ahead of it
	float Loud = -1.0f;
	float Thick = 0.0f;         // the strength it is drawn with

	EQRWeatherEvent SaidEvent = EQRWeatherEvent::None;
	uint8 SaidSign = 0;
};
