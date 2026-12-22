#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRSurfaceWake.generated.h"

class AQRCharacter;
class UQRPrologueSubsystem;
class UStaticMeshComponent;

// The surface half of the opening (PROLOGUE_DESIGN.md 8): a new survival
// player wakes beside cradle 614 in the crash clearing instead of standing
// at the start point, hears the pod report, and gets the controls back
// eight seconds later. The game's title shows once per profile at first
// daylight. Rules and timings: Prologue/QRSurfaceWakeRules.h.
//
// Host only, never saved, never replicated. Everything here is optional:
// Begin() returns null and changes nothing when the cradle, the ground beside
// it or the prologue subsystem is missing, and the normal start stands.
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

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY() TObjectPtr<UQRPrologueSubsystem> Hub;
	TWeakObjectPtr<AQRCharacter> Sleeper;
	bool bShipWasPlayed = false;

	float WaitSeconds = 0.f;     // behind the loading screen
	float WakeSeconds = 0.f;
	float FreeSeconds = 0.f;
	bool bRunning = false;
	bool bLockHeld = false;
	bool bFadeHeld = false;
	bool bFree = false;

	void Start(AQRCharacter* Host, bool bShipPlayed);
	void Say(const TCHAR* CueName, const FText& Fallback);
	// Gives back everything the wake took. Safe to call twice.
	void Release();
	void TickTitle(float DeltaSeconds);

	static UStaticMeshComponent* FindCradle(UWorld* World);
	static bool FindStandSpot(AQRCharacter* Host, const UStaticMeshComponent* Cradle, FVector& OutSpot);
	static void CarryShipCodex(UWorld* World);
};
