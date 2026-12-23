#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRInteractable.h"
#include "QRCryoPodActor.generated.h"

class AQRScreenFX;
class UBoxComponent;
class UCameraComponent;
class UPointLightComponent;
class UProceduralMeshComponent;

/**
 * A cradle in Cryo Bay C. Cradle 614 is the player's: F on it, once the
 * assessment is done, begins the pod scene. All others are scenery; those of
 * people who are up and about stand open until lights-out, the rest are shut
 * over their sleepers.
 *
 * While the player lies in it the actor is their view: the camera hangs where
 * the eyes are, the head turns as far as a neck strapped to a headrest does.
 * The cinematic (AQRPrologueCinematic) says what happens and when; it moves the
 * cradle as a pod through the fall by placing the eyes. Whatever ends the
 * scene, Release gives body, view, screen and HUD back, once.
 *
 * Built from plain boxes in memory until the real model exists.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRCryoPodActor : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRCryoPodActor();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prologue") FName CradleId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prologue") bool bIsPlayerCradle = false;

	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

	// Lies Who down: their view is here now, their body out of sight and out of harm.
	bool Occupy(AQRCharacter* Who);
	bool IsOccupied() const { return bOccupied; }
	void Release();

	// The lid. Shut in no time = at once. Clear glass lets one look in and out; frosted hides the sleeper.
	void SetLid(bool bShut, float OverSeconds);
	void SetGlass(bool bClear);

	// Puts the eyes of whoever lies here at a place, the cradle facing a way.
	void PlaceEyes(const FVector& Eyes, const FQuat& Facing);
	FVector EyePlace() const;
	// Pressed back into the rest, centimetres.
	void PressHead(const FVector& By) { HeadShift = By; }
	// Turns the head to a point over so many seconds; the player's own hand on the mouse ends it.
	void TurnHeadTo(const FVector& Point, float TableDegrees, float OverSeconds);
	// One frame of looking, with the screen effects on top.
	void Look(AQRScreenFX* Effects, float DeltaSeconds);
	UCameraComponent* GetEye() const { return Eye; }

	// Where somebody lies in here whose eyes are so far above their feet: their feet, and which way they face.
	FTransform Seat(double EyesAboveFeet) const;
	// The glow of the entry, on the player's face.
	void SetFire(const FLinearColor& Tone, float Candela);

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UBoxComponent> Block;
	UPROPERTY() TObjectPtr<USceneComponent> Inside;        // the cradle's own frame: X head to feet, Z out of the glass
	UPROPERTY() TObjectPtr<USceneComponent> Hinge;
	UPROPERTY() TObjectPtr<UCameraComponent> Eye;
	UPROPERTY() TObjectPtr<UPointLightComponent> Reading;
	UPROPERTY() TObjectPtr<UPointLightComponent> Fire;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Pane;
	UPROPERTY() TObjectPtr<AActor> GlassClock;             // tagged PRO_LidHUD, so the hub writes on it

	TWeakObjectPtr<AQRCharacter> Sleeper;
	FTransform Home;
	bool bOccupied = false;
	bool bWasDamageable = true;
	bool bHudWasShown = true;

	float LidFrom = 0.f, LidTo = 0.f, LidAge = 0.f, LidOver = 0.f;   // 0 shut .. 1 open
	float LidOpen = 0.f;

	double BaseYaw = 90.0;                                 // control rotation that looks straight ahead
	float OwnFov = 90.f;
	FVector HeadShift = FVector::ZeroVector;
	bool bAssist = false;
	double AssistFrom = 0.0, AssistTo = 0.0, AssistPitchFrom = 0.0;
	float AssistAge = 0.f, AssistOver = 0.f;
	FRotator HeadWas = FRotator::ZeroRotator;

	void Build();
	void HideHud(bool bHide);
};
