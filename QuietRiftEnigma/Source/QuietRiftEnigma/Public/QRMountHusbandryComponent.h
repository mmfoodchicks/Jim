#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRMountHusbandryComponent.generated.h"

class AActor;
class ACharacter;
class AQRCharacter;
class UQRWeatherComponent;
class UQRInventoryComponent;

// A tamed animal as plain data, for the save system to copy field by field.
struct QUIETRIFTENIGMA_API FQRMountRecord
{
	FName SpeciesId;
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.0f;
	float Health = 0.0f;
	float DaysTamed = 0.0f;
	bool bIsTamed = false;
	float Stress = 0.0f;
	float HoursSinceLastCare = 0.0f;
	FString MountName;
	FString KeeperName;
	// What a pack animal carries: one id and one count per stack.
	TArray<FName> CargoIds;
	TArray<int32> CargoCounts;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMountTamed);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMountPanicked);


/**
 * Taming, care, stress and riding for a tameable AQRWildlifeBase (Master GDD
 * chapter 22, Mounts addendum). Pure rules are in Wildlife/QRMountRules.h.
 *
 * What a player does:
 *   Wild:   crouch with fodder in the pack, walk up, F to feed. One feed
 *           per QRMountRules::MinCareHours adds a day of trust; at
 *           BaseTameDays it is tame, named and marked as theirs.
 *   Tame:   F rides, crouch + F feeds and calms. WASD steers by the view,
 *           Shift runs on the mount's stamina, F gets off beside it.
 *   Stress: gunfire, wounds, weather and long rides raise it. At
 *           PanicThreshold the mount throws its rider, bolts, and refuses
 *           handling until stress is under QRMountRules::CalmStress.
 *           A tame animal stays tame.
 *
 * Everything that changes state runs on the server. The mount is owned by
 * the rider's controller while ridden so the rider's client can send
 * Server_RideInput / Server_Dismount.
 */
UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QUIETRIFTENIGMA_API UQRMountHusbandryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRMountHusbandryComponent();

	// ── Tuning ──────────────────────────────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount",
		meta = (ClampMin = "1", ClampMax = "30"))
	float BaseTameDays = 7.0f;

	// Per-day chance an unattended taming session breaks (animal not
	// fed within FeedIntervalHours).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount",
		meta = (ClampMin = "0", ClampMax = "1"))
	float P_tameFailPerDay = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount",
		meta = (ClampMin = "1", ClampMax = "48"))
	float FeedIntervalHours = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount",
		meta = (ClampMin = "50", ClampMax = "100"))
	float PanicThreshold = 85.0f;

	// Stress decay (points per game-hour while not under stressors).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount",
		meta = (ClampMin = "0", ClampMax = "20"))
	float StressDecayPerHour = 1.5f;

	// Extra stress per game-hour while a rider is mounted.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount",
		meta = (ClampMin = "0", ClampMax = "20"))
	float StressFromRidingPerHour = 3.0f;

	// Stress from active weather event each tick.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount",
		meta = (ClampMin = "0", ClampMax = "10"))
	float StressFromWeatherPerHour = 0.8f;

	// Panic wears off this fast (stress per game-hour) once the animal
	// is left alone.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount",
		meta = (ClampMin = "0", ClampMax = "100"))
	float PanicRecoveryPerHour = 20.0f;

	// What it accepts from a hand.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount")
	TArray<FName> FodderItemIds;

	// Rider plus pack plus cargo it carries at full speed (kg).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount|Ride",
		meta = (ClampMin = "40"))
	float CarryCapacityKg = 120.0f;

	// False for a pack animal: it is led and loaded, never ridden
	// (Tetherback Packgrazer). Its class answers F on a tame one.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount|Ride")
	bool bRideable = true;

	// The pack animal's load, owned by the animal. Saved with the mount
	// record as ids and counts.
	UPROPERTY(Transient)
	TObjectPtr<UQRInventoryComponent> Packs;

	// Ridden speeds in cm/s. 0 = the animal's own walk / flee speed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount|Ride", meta = (ClampMin = "0"))
	float RideWalkSpeed = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount|Ride", meta = (ClampMin = "0"))
	float RideRunSpeed = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount|Ride", meta = (ClampMin = "1"))
	float StaminaMax = 100.0f;

	// Per second while running / while walking or standing.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount|Ride", meta = (ClampMin = "0"))
	float StaminaDrainRun = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount|Ride", meta = (ClampMin = "0"))
	float StaminaRegen = 6.0f;

	// ── State ───────────────────────────────────────────────────
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Mount|State")
	float DaysTamed = 0.0f;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Mount|State")
	bool bIsTamed = false;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Mount|State",
		meta = (ClampMin = "0", ClampMax = "100"))
	float CurrentStressPool = 0.0f;

	// Game-hours since the last successful Feed/Pet interaction.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Mount|State")
	float HoursSinceLastCare = 0.0f;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_CurrentRider, Category = "QR|Mount|State")
	TObjectPtr<AActor> CurrentRider = nullptr;

	UFUNCTION()
	void OnRep_CurrentRider();

	// Thrown its rider or bolted; refuses handling until calm.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Mount|State")
	bool bPanicking = false;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Mount|State")
	float Stamina = 100.0f;

	// Given when it is tamed.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Mount|State")
	FString MountName;

	// Player name of whoever tamed it. Anyone in the colony may ride it.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Mount|State")
	FString KeeperName;

	UPROPERTY(BlueprintAssignable, Category = "QR|Mount|Events")
	FOnMountTamed OnTamed;

	UPROPERTY(BlueprintAssignable, Category = "QR|Mount|Events")
	FOnMountPanicked OnPanicked;

	// ── API ─────────────────────────────────────────────────────
	UFUNCTION(BlueprintCallable, Category = "QR|Mount")
	void TickGameHours(float DeltaGameHours);

	// Care from a colonist farmer (no item needed). Calms by 20 and, when
	// the animal is not tame yet, adds a day of trust. False when it is
	// panicking.
	UFUNCTION(BlueprintCallable, Category = "QR|Mount")
	bool FeedOrPet();

	UFUNCTION(BlueprintCallable, Category = "QR|Mount")
	void ApplyStress(float Amount);

	// Server. Seats the rider. Fails when not tame, occupied, panicking,
	// or stressed past the threshold (which also sets off the panic).
	UFUNCTION(BlueprintCallable, Category = "QR|Mount")
	bool TryMount(AActor* Rider);

	// Server. Puts the rider on clear ground beside the mount.
	UFUNCTION(BlueprintCallable, Category = "QR|Mount")
	void Dismount();

	// Server. Throws the rider and sends the animal running.
	UFUNCTION(BlueprintCallable, Category = "QR|Mount")
	void Panic();

	bool IsRidden() const { return CurrentRider != nullptr; }

	// F on the animal. Server. True when the press was used.
	bool Interact(AQRCharacter* By);
	// Reads replicated state only, so a guest's prompt is right.
	bool CanInteract(const AQRCharacter* By) const;
	FText Prompt(const AQRCharacter* By) const;

	// F while riding: call first in AQRCharacter::TryInteract on the
	// pressing machine. True when the press was a dismount.
	static bool HandleInteractKey(AQRCharacter* Rider);
	static UQRMountHusbandryComponent* RiddenBy(const AActor* Rider);
	// 0..1 of its running breath, for the rider's HUD.
	float GetBreathShare() const { return StaminaMax > 0.0f ? Stamina / StaminaMax : 1.0f; }

	// May this person walk up without the animal running? Used by the AI.
	bool ToleratesHandler(const APawn* Person, bool bHurtByThem) const;
	bool CarriesFodder(const APawn* Person) const;

	// Hooks from the animal and its AI (server).
	void NotifyDamaged(float Damage);
	void NotifyNoise(const FVector& Origin, float Radius, bool bLoud);
	void NotifyOwnerDied();

	// Save support. Capture lists every tame or part-tamed animal; Restore
	// spawns them again. Call Restore after worldgen has placed its fauna.
	static void CaptureTamed(UWorld* World, TArray<FQRMountRecord>& Out);
	static int32 RestoreTamed(UWorld* World, const TArray<FQRMountRecord>& Records);

	UFUNCTION(Server, Unreliable)
	void Server_RideInput(FVector Direction, bool bRun);

	UFUNCTION(Server, Reliable)
	void Server_Dismount();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	// Run on every machine: attach or free the rider's body.
	void SeatRider(ACharacter* Person);
	void UnseatRider(ACharacter* Person);
	// Server: forget the rider and hand the animal back to its AI.
	void ReleaseSeat();
	bool FindDismountSpot(const ACharacter* Person, FVector& Out) const;
	FName FindFodder(const AQRCharacter* By) const;
	void Say(const AQRCharacter* To, const FString& Line) const;
	void BecomeTame(const AQRCharacter* By);
	void SetPanicking(bool bNow);
	float LoadKg(const ACharacter* Person) const;

	// Server only.
	bool bEverCared = false;
	bool bSeated = false;
	bool bWinded = false;
	FVector RideDirection = FVector::ZeroVector;
	bool bRideRun = false;
	double LastRideInputAt = 0.0;
	double NextInputSendAt = 0.0;
	double NextStressNoteAt = 0.0;
	// Who this machine has attached to the seat (clients).
	TWeakObjectPtr<ACharacter> ShownRider;
	// Collision the rider had before sitting (each machine).
	uint8 SavedPawnResponse = 0;
	bool bSavedResponse = false;
};
