#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Wildlife/QRPenRules.h"
#include "QRMountHusbandryComponent.generated.h"

class AActor;
class ACharacter;
class AQRCharacter;
class AQRDepotActor;
class AQRPenPiece;
class AQRWildlifeAIController;
class AQRWildlifeBase;
class UQRWeatherComponent;
class UStaticMeshComponent;
class UQRInventoryComponent;
class UQRItemInstance;
struct FQRMountSaveData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMountTamed);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMountPanicked);

// What some hours in a pen were like (UQRPenDirector works it out).
struct FQRPenHours
{
	double Hours = 0.0;
	double Fed = 0.0, FeedQuality = 1.0;     // share of what it wanted
	double Watered = 0.0; bool bFresh = false;
	QRPen::FMood Mood;                       // its own want, wounds and sickness are filled in here
	QRPen::FHand Hand;                       // farmer, pen, leader
	double Protocol = 0.0;
	bool bFarmer = false;                    // one works there now: training goes on
	bool bHeld = true;                       // the gate is shut
};

/**
 * Taming, care, stress and riding for a tameable AQRWildlifeBase (Master GDD
 * chapter 22, Mounts addendum). Pure rules are in Wildlife/QRMountRules.h and
 * Wildlife/QRPenRules.h.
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
 *   Lead:   the small ones, pack animals and the young are led, not ridden.
 *           A hobble kit puts a wild young or badly hurt one on the rope.
 *   Pen:    see AQRPenPiece. There it needs food and water, tames by itself,
 *           gives milk or eggs, has young, and falls sick in the dirt.
 *   Gear:   F with a saddle, harness, pack frame ... in the hand puts it on.
 *
 * The parts: QRMountHusbandryComponent.cpp (care, stress, riding, save),
 * QRMountLead.cpp (F, lead, packs, gear), QRMountPen.cpp (life in a pen).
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

	// Server: the ground this one is the elite of (AQRFaunaStreamer's cell x,
	// cell y, slot), which has it back if nobody keeps it after all. Z < 0: none.
	FIntVector EliteGround = FIntVector(0, 0, -1);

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

	// Milk or eggs, none for the others.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount")
	FName ProductId;

	// Days of a farmer's work for one level of training (book).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Mount")
	float BaseTrainDays = 10.0f;

	// Who holds its lead. Not saved: after a load it waits where it stood.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Mount|State")
	TObjectPtr<AQRCharacter> Leader = nullptr;

	// Wild, on the rope of a hobble kit.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Mount|State")
	bool bHobbled = false;

	// It lives in a pen.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Mount|State")
	bool bPenned = false;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Mount|State")
	bool bSick = false;

	// It has had its medicine and only needs time.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Mount|State")
	bool bTreated = false;

	// Milk or eggs somebody can take.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Mount|State")
	uint8 Waiting = 0;

	// 0..3 (QRPen::MaxTraining).
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Mount|State")
	uint8 TrainLevel = 0;

	// What it wears, by QRPen::EPlace; None is nothing.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Gear, Category = "QR|Mount|State")
	TArray<FName> Gear;

	UFUNCTION()
	void OnRep_Gear();

	// ── API ─────────────────────────────────────────────────────
	// The part of its life that goes on anywhere. Hours in a pen come from
	// UQRPenDirector through LiveInPen.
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
	// Somebody's animal, or on the way to it: not the wild's any more.
	bool IsKept() const { return bIsTamed || DaysTamed > 0.0f || bPenned || bHobbled || Leader || CurrentRider; }
	// Row in QRPen::Beasts, -1 for an animal nobody pens.
	int32 Beast() const;
	// "Moss", or "the Ridge Courser".
	FString Called(bool bStart = false) const;
	// ", hungry", for the name over it. Empty when it wants nothing.
	FString Wanting() const;
	// A name of the player's own (H on a tame animal in reach). Server.
	bool Rename(AQRCharacter& By, const FString& Wanted);
	// Tame, alive and close enough for this person to name.
	static AQRWildlifeBase* Nameable(const AQRCharacter& By, AActor* Target);
	// It still has the name the game gave it.
	bool HasGivenName() const;

	// ── F, lead, packs and gear (QRMountLead.cpp) ───────────────
	// F on the animal. Server. True when the press was used.
	bool Interact(AQRCharacter* By);
	// Reads replicated state only, so a guest's prompt is right.
	bool CanInteract(const AQRCharacter* By) const;
	FText Prompt(const AQRCharacter* By) const;
	// Something in the hand is meant for it, or it is on the rope: this comes
	// before what the species itself does with F (milking a wild Herdling).
	bool ComesFirst(const AQRCharacter* By) const;
	// It is on a lead, called, or walking to a full trough: true when that
	// was this think.
	bool ThinkKept(AQRWildlifeAIController& Brain);
	bool OnLead() const { return Leader != nullptr; }
	// The animal this person has on a lead, null for none.
	static UQRMountHusbandryComponent* LedBy(const AActor* Person);
	// Host: a porter takes it along on their round (UQRRouteDirector), or
	// leaves it (null).
	void SetDrover(AActor* Person);
	AActor* GetDrover() const { return Drover.Get(); }
	// Free to go: tame, grown, well, and nobody has it.
	bool FreeForWork() const;
	// It waits where it stands.
	void DropLead();
	// The nearest free tame animal comes. False when there is none in earshot.
	static bool Whistle(AQRCharacter* By);
	QRPen::EGear Wears(QRPen::EPlace Where) const;
	// Load its back takes now, 0 without a pack frame.
	float PackKg() const;
	// What a hit on it is multiplied with.
	float HurtScale() const { return float(QRPen::HurtScale(Wears(QRPen::EPlace::Body))); }
	float MaxStamina() const { return StaminaMax * float(QRPen::StaminaScale(TrainLevel)); }
	float PanicAt() const;

	// ── Life in a pen (QRMountPen.cpp, server) ──────────────────
	AQRPenPiece* GetPen() const { return HomePen.Get(); }
	// Into a pen, or out of it (null). bCaught: driven in just now.
	void SetPen(AQRPenPiece* Pen, bool bCaught = false, bool bThroughChute = false);
	double WantsMeals(double Hours) const;
	double WantsLitres(double Hours) const;
	enum ELife : uint8 { Quiet = 0, BecameTame = 1, GrewUp = 2, GotWell = 4, Cleared = 8, BrokeOut = 16 };
	// Hours go by for one in a pen. What happened, ELife flags.
	uint8 LiveInPen(const FQRPenHours& How);
	void FallSick();
	// One dose of a medicine that helps (QRPen::IsCure). Hours until it is well.
	double Treat(double Farming, double Protocol);
	bool IsFreshCatch() const { return Keep.Unseen > 0.0; }
	bool Courts() const;
	double GetHunger() const { return Keep.Hunger; }
	double GetThirst() const { return Keep.Thirst; }
	QRPen::EWorry GetWorry() const;
	// Takes what waits; how much there was.
	int32 TakeProduct();
	// A wild one walks to that pen's trough, eats for an hour and leaves, if
	// nobody shuts the gate. StayHours over 0: it is in there already.
	void Lure(AQRPenPiece& To, double StayHours = 0.0);
	bool IsLured() const { return LureSince > 0.0; }
	// Its herd went on while it eats here: it goes back to where they are.
	void HerdMoved(const FVector& By) { if (!WildHome.IsNearlyZero()) WildHome += By; }
	void Born(const FString& KeptBy);
	static UClass* ClassOf(FName SpeciesId);

	// F while riding: call first in AQRCharacter::TryInteract on the
	// pressing machine. True when the press was a dismount.
	static bool HandleInteractKey(AQRCharacter* Rider);
	static UQRMountHusbandryComponent* RiddenBy(const AActor* Rider);
	// 0..1 of its running breath, for the rider's HUD.
	float GetBreathShare() const { return MaxStamina() > 0.0f ? Stamina / MaxStamina() : 1.0f; }

	// May this person walk up without the animal running? Used by the AI.
	bool ToleratesHandler(const APawn* Person, bool bHurtByThem) const;
	bool CarriesFodder(const APawn* Person) const;

	// Hooks from the animal and its AI (server).
	void NotifyDamaged(float Damage);
	void NotifyNoise(const FVector& Origin, float Radius, bool bLoud);
	void NotifyOwnerDied();

	// Save support. Capture lists every tame or part-tamed animal; Restore
	// spawns them again. Call Restore after worldgen has placed its fauna.
	static void CaptureTamed(UWorld* World, TArray<FQRMountSaveData>& Out);
	static int32 RestoreTamed(UWorld* World, const TArray<FQRMountSaveData>& Records);

	UFUNCTION(Server, Unreliable)
	void Server_RideInput(FVector Direction, bool bRun);

	UFUNCTION(Server, Reliable)
	void Server_Dismount();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;
	virtual void BeginPlay() override;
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
	AQRWildlifeBase* Self() const;
	AQRWildlifeAIController* Mind() const;

	// One function decides what F does, for the prompt and for the deed.
	enum class EDeed : uint8 { Nothing, GetOff, Taken, Frightened, PutOn, Treat, Hobble, LetGo, Collect, Ride, Lead,
		Feed, Unload, Load, GiveBack, Strip };
	EDeed NextDeed(const AQRCharacter& By, AQRDepotActor*& Depot) const;
	void HandFeed(AQRCharacter& By);
	void PutOn(AQRCharacter& By, UQRItemInstance& Held);
	void Strip(AQRCharacter& By);
	void GiveOrDrop(AQRCharacter& By, FName Item);
	void WorkPack(AQRCharacter& By, EDeed What, AQRDepotActor* Depot);
	void RefreshPack();
	void ShowGear();          // on the body, every machine (QRMountDress.cpp)
	float CargoKg() const;
	float GearKg() const;
	void Shed();              // load, gear and hobble onto the ground
	void TakeLead(AQRCharacter& By);
	bool ThinkLured(AQRWildlifeAIController& Brain);
	void EndLure(AQRWildlifeAIController& Brain);
	bool WantsFood() const;
	FString FreshName() const;
	void Grow(double Hours);
	bool PassSickness(double Hours);   // true when it is well again
	void ShowNeeds();

	// What the hours leave behind (server; saved with the mount record).
	struct FKeep
	{
		double Hunger = 0.0, Thirst = 0.0;   // 0 fed .. 1 starving
		double Training = 0.0;               // 0..3
		double Grown = 0.0;                  // days a young one has lived with people
		double Clock = 0.0;                  // hours towards the next milk or egg
		double Ill = 0.0;                    // hours until it is well, 0 = well
		double Unseen = 0.0;                 // hours a fresh catch is still watched
		double UpsetFor = 0.0;               // hours above QRPen::BreachStress
	};
	FKeep Keep;
	TWeakObjectPtr<AQRPenPiece> HomePen;
	TWeakObjectPtr<AActor> Drover;
	TWeakObjectPtr<AQRPenPiece> WorkPen;   // where it goes again after the round
	TWeakObjectPtr<AQRPenPiece> LuredTo;
	double LureLeavesAt = 0.0;               // game hour, 0 while it is on its way
	double LureSince = 0.0;                  // seconds, 0 = nothing draws it
	bool bAtGate = false;
	FVector WildHome = FVector::ZeroVector;  // where it goes back to
	bool bCalled = false;                    // it comes to a whistle: the lead ends beside them
	double CalledAt = 0.0, HeadwayAt = 0.0;  // seconds: when, and when it last got anywhere
	FVector CalledSpot = FVector::ZeroVector;

	// For the prompt and the name on every machine.
	UPROPERTY(Replicated)
	uint8 Worry = 0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> GearParts;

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
