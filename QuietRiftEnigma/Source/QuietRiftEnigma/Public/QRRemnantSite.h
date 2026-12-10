#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRWorldGenTypes.h"
#include "QRRemnantSite.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UPointLightComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRemnantWakeStateChanged,
	EQRRemnantWakeState, NewState);

/**
 * Source Culture Zero (SC-0) infrastructure — a Remnant site placed
 * by the worldgen pipeline. Drives the five-state wake FSM from
 * Master GDD §13:
 *
 *   Dormant   — quiet, safe to approach, basic research yield
 *   Stirring  — mild atmospheric FX, slightly better yield, alerts patrols
 *   Active    — full data access, stronger pulses
 *   Hostile   — automated defenses engage, area takes damage
 *   Subsiding — returning toward Active
 *
 * Wake state escalates by external trigger — usually the player's
 * Rift research progress crosses a threshold, or a player physically
 * enters the proximity radius while research is at certain tiers.
 * For v1 we expose explicit SetWakeState calls; UQRResearchComponent
 * will broadcast events that bump the state in a later pass.
 *
 * The Kind field decides which of the four canonical structure types
 * this is (Signal Spire / Power Core / Data Archive / Resonance
 * Chamber). Designer picks a mesh per kind in BP; default constructor
 * uses a placeholder.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRRemnantSite : public AActor
{
	GENERATED_BODY()

public:
	AQRRemnantSite();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Remnant")
	TObjectPtr<USphereComponent> ProximitySphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Remnant")
	TObjectPtr<UStaticMeshComponent> StructureMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Remnant")
	TObjectPtr<UPointLightComponent> PulseLight;

	// What kind of remnant this is. Drives mesh + yield + escalation.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Remnant")
	EQRRemnantStructureType Kind = EQRRemnantStructureType::SignalSpire;

	// Current wake state (replicated so all clients see pulses).
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_WakeState, Category = "QR|Remnant")
	EQRRemnantWakeState WakeState = EQRRemnantWakeState::Dormant;

	// Hostile-state damage dealt to any actor inside the sphere per
	// second. Multiplied by overlap dwell time so a quick pass deals
	// less than camping near the structure.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Remnant",
		meta = (ClampMin = "0", ClampMax = "500"))
	float HostileDamagePerSecond = 25.0f;

	// Auto-subside timer: once Hostile state has been active for this
	// many seconds, the FSM falls back to Subsiding. 0 = no auto.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Remnant",
		meta = (ClampMin = "0", ClampMax = "600"))
	float HostileAutoSubsideSeconds = 30.0f;

	// Research yield multiplier per wake state. Higher state → higher
	// yield until Hostile, then it drops and risk spikes.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Remnant")
	TMap<EQRRemnantWakeState, float> ResearchYieldByState;

	// Event for UI / VFX / faction alert subscribers.
	UPROPERTY(BlueprintAssignable, Category = "QR|Remnant|Events")
	FOnRemnantWakeStateChanged OnWakeStateChanged;

	// Push the state. Server-only — clients see it via OnRep.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "QR|Remnant")
	void SetWakeState(EQRRemnantWakeState NewState);

	UFUNCTION(BlueprintPure, Category = "QR|Remnant")
	float CurrentResearchYieldScalar() const;

	// Stable id ("Remnant_00".."Remnant_03"), stamped by the spawner in
	// placement order. Same seed + worldgen version = same ids, so the
	// per-site study cooldown survives a reload.
	UPROPERTY(BlueprintReadOnly, Category = "QR|Remnant")
	FName SiteId;

	// Remnant research points granted per Study, before the wake-state
	// yield scalar (ResearchYieldByState).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Remnant|Study",
		meta = (ClampMin = "0"))
	float BaseStudyPoints = 40.0f;

	// One study per site per this many game hours.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Remnant|Study",
		meta = (ClampMin = "0"))
	float StudyCooldownGameHours = 24.0f;

	// Total game hours at the last study. -1 = never studied. Saved
	// (FQRGameSaveData::RemnantLastStudyHours) so quit-and-resume does
	// not reset the cooldown.
	UPROPERTY(BlueprintReadWrite, Category = "QR|Remnant|Study")
	float LastStudyGameHour = -1.0f;

	// E on the site: grant Remnant research points, record a codex
	// entry. OutMessage is the HUD line (success or why not). Server.
	bool TryStudy(AActor* By, FText& OutMessage);

	// Pick the structure mesh for Kind. Replaces a mesh this function
	// assigned earlier; leaves a designer-set mesh alone. BeginPlay
	// calls it; the spawner stamps Kind before BeginPlay (deferred
	// spawn), so it normally runs once with the right Kind.
	UFUNCTION(BlueprintCallable, Category = "QR|Remnant")
	void ApplyKindVisual();

	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnRep_WakeState();

	UFUNCTION()
	void HandleSphereBeginOverlap(UPrimitiveComponent* Overlapped,
		AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& Sweep);

	UFUNCTION()
	void HandleSphereEndOverlap(UPrimitiveComponent* Overlapped,
		AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex);

	// Apply the visual treatment matching the current wake state
	// (light pulse rate / color / intensity).
	void ApplyVisualForState();

private:
	// True when ApplyKindVisual (not a designer) set StructureMesh.
	bool bAutoAssignedMesh = false;

	float HostileTimer = 0.0f;
	TSet<TWeakObjectPtr<AActor>> OverlapsInside;
};
