#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_ShellmawAmbusher.generated.h"

// PRD_SHELLMAW_AMBUSHER — Buried ambush beast; hides as mineral hump then opens trapdoor maw
// Biomes: WetBasins, CraterWalls | Role: Buried Ambush / Jump-scare predator
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_ShellmawAmbusher : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_ShellmawAmbusher();

	// Whether the ambusher is currently buried (disguised as terrain)
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Buried, Category = "ShellmawAmbusher")
	bool bIsBuried = true;

	UFUNCTION()
	void OnRep_Buried();

	// Detection radius while buried (very small — hard to spot)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ShellmawAmbusher")
	float BuriedDetectionRadius = 180.0f;

	// Detection radius while surfaced
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ShellmawAmbusher")
	float SurfacedDetectionRadius = 800.0f;

	// Maw snap damage on emerge
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ShellmawAmbusher")
	float MawSnapDamage = 90.0f;

	// Grab duration (target is held, taking periodic bleed)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ShellmawAmbusher")
	float GrabDurationSeconds = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ShellmawAmbusher")
	float GrabBleedPerSecond = 12.0f;

	// Cooldown before reburying after surfacing
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ShellmawAmbusher")
	float ReburyCooldownSeconds = 20.0f;

	UFUNCTION(BlueprintCallable, Category = "ShellmawAmbusher")
	void Emerge();

	UFUNCTION(BlueprintCallable, Category = "ShellmawAmbusher")
	void Rebury();

	UFUNCTION(BlueprintCallable, Category = "ShellmawAmbusher")
	virtual void TriggerMawSnap(AActor* Target);

	// Server clock. A fresh emergence consumes the opening swing.
	double SurfacedAt = -1.0;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnThreatDetected_Implementation(AActor* Threat) override;
	virtual void OnDied_Implementation(AActor* Killer) override;
	virtual void BeginPlay() override;
	virtual bool IsConcealed() const override { return bIsBuried; }

protected:
	// How a hidden body looks, on every machine. The Shellmaw itself is a
	// hump either way; the species built on it sink into the ground.
	virtual void ShowBuried(bool /*bBuried*/) {}
	// Lower the body and its hit hull by Share of its height (0 = up), over
	// Seconds (0 = at once). The capsule stays where it is.
	void SinkBody(float Share, float Seconds = 0.0f);

private:
	void StepSink();
	void PlaceSunk();

	FTimerHandle SinkTimer;
	bool bSurfaceKnown = false;
	FVector SurfaceBody = FVector::ZeroVector;
	FRotator SurfaceTurn = FRotator::ZeroRotator;
	float SunkCm = 0.0f;       // how far down it is now
	float HullSunkCm = 0.0f;   // and how far the hull has been lowered
	float SinkToCm = 0.0f;
	float SinkRateCm = 0.0f;   // per second
};
