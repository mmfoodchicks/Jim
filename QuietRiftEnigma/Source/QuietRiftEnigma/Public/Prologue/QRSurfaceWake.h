#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRSurfaceWake.generated.h"

class AQRCharacter;
class AQRWakeKitBag;
class UCameraComponent;
class UParticleSystemComponent;
class UPointLightComponent;
class UQRPrologueSubsystem;
class UStaticMeshComponent;

/**
 * MQ_000, the surface half of the opening (PROLOGUE_DESIGN.md 8). A new
 * survival player wakes INSIDE cradle 614 in the crash clearing: cracked glass,
 * a red light, the pod's report. They pull the manual release, the lid is blown
 * off, they climb out, and three things are left to do: open the emergency kit,
 * dress the cut on their arm, walk out into the first light. Then the game's
 * title, the pod's beacon, a flare, and two flares that answer it. Rules and
 * timings: Prologue/QRSurfaceWakeRules.h.
 *
 * Host only, never saved, never replicated. What it leaves behind is: the
 * mission, the wound, the opened kit. A save made in the middle comes back with
 * the pod open and only what is still to do. Everything here is optional:
 * Begin() returns null and changes nothing when the cradle, the ground beside
 * it or the prologue subsystem is missing, and the normal start stands.
 */
UCLASS(NotPlaceable)
class QUIETRIFTENIGMA_API AQRSurfaceWake : public AActor
{
	GENERATED_BODY()

public:
	AQRSurfaceWake();

	// The game mode calls this once, when a world is ready and before the
	// loading screen lifts. bCrashPodStart and bShipPlayed are the travel
	// options Start=CrashPod and Prologue=1.
	static AQRSurfaceWake* Begin(AQRCharacter* Host, bool bCrashPodStart, bool bShipPlayed, bool bCreative, bool bResumedSave);

	// The wake's jobs are not done yet: the story's first chapter waits (UQRStoryDirector).
	static bool IsUnfinished(const UWorld* World);

	// One of the clearing's pieces by its mesh, e.g. SM_QR_Cradle614. Null without the art packs.
	static UStaticMeshComponent* FindPiece(UWorld* World, FName MeshName);

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	enum class EStage : uint8 { Lying, Pulling, Open, Climbing, Out, Calling };

	UPROPERTY() TObjectPtr<UQRPrologueSubsystem> Hub;
	UPROPERTY() TObjectPtr<UCameraComponent> Eye;
	UPROPERTY() TObjectPtr<UPointLightComponent> Alarm;
	UPROPERTY() TObjectPtr<UPointLightComponent> HandleLight;
	UPROPERTY() TObjectPtr<USceneComponent> Handle;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Shell;   // the lid from inside
	UPROPERTY() TObjectPtr<UStaticMeshComponent> FlyingLid;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> GroundLid;       // the clearing's, hidden until it lands

	UPROPERTY() TArray<TObjectPtr<UParticleSystemComponent>> Smoke;

	TWeakObjectPtr<AQRCharacter> Sleeper;
	TWeakObjectPtr<AQRWakeKitBag> Kit;   // gone = opened, or never there
	EStage Stage = EStage::Lying;
	bool bShipWasPlayed = false;
	bool bResumed = false;

	float WaitSeconds = 0.f;     // behind the loading screen
	float WakeSeconds = 0.f;
	float StageSeconds = 0.f;
	float LidSeconds = -1.f;     // since it left; < 0 = still on, or lying where it landed
	bool bRinging = false;
	bool bLockHeld = false;
	bool bFadeHeld = false;
	bool bInPod = false;         // the pawn is hidden beside the pod and the view is this actor's
	bool bWasDamageable = true;
	bool bPromptUp = false;

	float OutSeconds = 0.f;
	float KitSeconds = -1.f;
	float LightSeconds = -1.f;   // since they stood in the sun
	float CallSeconds = 0.f;
	bool bEchoSaid = false;
	bool bThrough = false;
	FVector SunSpot = FVector::ZeroVector;
	FString Listed;

	// ── In the pod ──
	void LieDown(AQRCharacter* Host);
	void BuildShell();
	void BlowLid();
	void SettleLid();
	void ClimbOut(AQRCharacter* Host);
	void TickPod(AQRCharacter* Host, float DeltaSeconds);
	void TickLid(float DeltaSeconds);
	void TickHead(const AQRCharacter* Host, float DeltaSeconds);
	bool IsAsked(const TCHAR* ActionName, const FKey& Fallback) const;
	void Say(const TCHAR* CueName, const FText& Fallback);
	// Gives back everything the wake took. Safe to call twice.
	void Release();

	// ── Outside ──
	void StepOut(AQRCharacter* Host);
	void TickOutside(AQRCharacter* Host, float DeltaSeconds);
	void TickTitle();
	void TickCall(float DeltaSeconds);
	void ListTask(const FString& Line);
	void ShowBandagePrompt(const AQRCharacter* Host);
	FVector FindSunSpot(const AQRCharacter* Host) const;
	int32 FreeRays(const FVector& Feet, const AQRCharacter* Host) const;
	void Answer(const FVector& From, const FText& Caption);
	float DayProgress() const;

	static bool FindStandSpot(const AQRCharacter* Host, const UStaticMeshComponent* Cradle, FVector& OutSpot);
	static bool FindFooting(const AQRCharacter* Host, const FVector& Over, FVector& OutFeet);
	static void CarryShipCodex(UWorld* World);
};
