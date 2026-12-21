#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "QRTypes.h"
#include "QRColonyStateComponent.generated.h"

// Snapshot of one NPC's needs summary for the colony report
USTRUCT(BlueprintType)
struct QRCOLONYAI_API FQRSurvivorRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FName SurvivorId;
	UPROPERTY(BlueprintReadOnly) FText DisplayName;
	UPROPERTY(BlueprintReadOnly) EQRNPCRole CurrentRole = EQRNPCRole::Unassigned;
	UPROPERTY(BlueprintReadOnly) float Health = 100.0f;
	UPROPERTY(BlueprintReadOnly) float Morale = 50.0f;
	UPROPERTY(BlueprintReadOnly) EQRNPCMoodState Mood = EQRNPCMoodState::Stable;
	UPROPERTY(BlueprintReadOnly) float FieldMorale=0.f;
	UPROPERTY(BlueprintReadOnly) bool bIsLeader = false;
	UPROPERTY(BlueprintReadOnly) EQRLeaderType LeaderType = EQRLeaderType::None;
	UPROPERTY(BlueprintReadOnly) bool bIsAlive = true;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnColonyReportReady);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSurvivorDied, FName, SurvivorId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnColonyMoraleChanged, float, NewMorale);

// Central colony-level aggregation component (attached to the GameState or ColonyActor)
UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QRCOLONYAI_API UQRColonyStateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRColonyStateComponent();

	// ── Survivor Registry ─────────────────────
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Colony")
	TArray<FQRSurvivorRecord> SurvivorRecords;

	// ── Aggregate Colony Stats ────────────────
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Colony")
	float ColonyMorale = 50.0f;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Colony")
	int32 PopulationCount = 0;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Colony")
	int32 WorkerCount = 0;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Colony")
	float FoodSupplyDays = 0.0f;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Colony")
	float WaterSupplyDays = 0.0f;

	// ── Camp Style ────────────────────────────
	// Tags representing the camp's culture/philosophy
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Colony")
	FGameplayTagContainer CampStyleTags;

	// ── Leadership Stability ──────────────────
	// Accumulates each time a leader is promoted or replaced. Decays over time.
	// High instability drags colony morale down and is visible in the colony report UI.
	// Range [0..100]. Each leadership swap adds to this; it decays 4 pts per game hour.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Colony")
	float LeadershipInstabilityScore = 0.0f;

	// Per-colonist morale drifts toward RestingMorale by this many points
	// per game day (AdvanceGameHours), so losses heal over time.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colony", meta = (ClampMin = "0"))
	float MoraleRecoveryPerDay = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colony", meta = (ClampMin = "0", ClampMax = "100"))
	float RestingMorale = 50.0f;

	// ── Ending State ─────────────────────────
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Colony")
	EQREndingPath ActiveEndingPath = EQREndingPath::None;

	// ── Events ───────────────────────────────
	UPROPERTY(BlueprintAssignable, Category = "Colony|Events")
	FOnColonyReportReady OnColonyReportReady;

	UPROPERTY(BlueprintAssignable, Category = "Colony|Events")
	FOnSurvivorDied OnSurvivorDied;

	UPROPERTY(BlueprintAssignable, Category = "Colony|Events")
	FOnColonyMoraleChanged OnColonyMoraleChanged;

	// ── Interface ────────────────────────────
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Colony")
	void RegisterSurvivor(FQRSurvivorRecord Record);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Colony")
	void UpdateSurvivorRecord(FName SurvivorId, float NewHealth, float NewMorale, EQRNPCMoodState Mood);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Colony")
	void MarkSurvivorDead(FName SurvivorId);

	// Drop a living survivor's record without a death (the NPC despawned,
	// e.g. a load wiping the village before respawning it from the save).
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Colony")
	void UnregisterSurvivor(FName SurvivorId);

	// Set colony morale outright (save load, cheats): every living record
	// moves to it too, so the next RecalculateColonyStats doesn't snap the
	// aggregate back to the records' old average.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Colony")
	void SetColonyMorale(float NewMorale);

	// Per-NPC morale from the registry, or ColonyMorale when the id isn't
	// registered.
	UFUNCTION(BlueprintPure, Category = "Colony")
	float GetSurvivorMorale(FName SurvivorId) const;

	// The record's own morale without the field overlay, for the save.
	// Negative when the id has no living record.
	float GetSurvivorBaseMorale(FName SurvivorId) const;

	// Leadership instability decays in GAME hours (S4-P12); the owner
	// (AQRGameMode) drives it. The 60 s tick only refreshes the report.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Colony")
	void AdvanceGameHours(float DeltaGameHours);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Colony")
	void RecalculateColonyStats();

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Colony")
	void ApplyColonyMoraleEvent(float Delta);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Colony")
	void SetEndingPath(EQREndingPath Path);

	// Call whenever a leader is promoted, demoted, or replaced.
	// Severity [0..50]: 0 = new leader first promotion, higher = repeat swap on same role.
	// World-found leaders should pass severity 0 — the colony respects their background.
	// Applies an immediate morale hit and raises LeadershipInstabilityScore.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Colony")
	void ApplyLeadershipChurn(float Severity);

	UFUNCTION(BlueprintPure, Category = "Colony")
	int32 CountSurvivorsWithRole(EQRNPCRole Role) const;

	UFUNCTION(BlueprintPure, Category = "Colony")
	bool HasLeaderOfType(EQRLeaderType Type) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
