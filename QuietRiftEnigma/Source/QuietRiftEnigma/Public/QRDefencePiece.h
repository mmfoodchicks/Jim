#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRInteractable.h"
#include "QRBuildTypes.h"
#include "QRDefenceRules.h"
#include "QRDefencePiece.generated.h"

class AQRNPCActor;
class AQRCharacter;
class UBoxComponent;
class UQRDefenceDirector;
class UQRInventoryComponent;
class UQRItemDefinition;
class UQRItemInstance;
class UStaticMeshComponent;

/**
 * One place the colony defends from (GDD "Colony defence"): a watch post a
 * guard stands on, a safe room people hide in, a rally point they run to, or
 * an ammunition locker the fighters draw rounds from. Placed through build
 * mode; UQRDefenceDirector knows them all and sends people to them, so the
 * player only builds and stocks. The gate is a wall piece (AQRFramePiece).
 *
 * Later on two guns on a mount: a nest that fires while a guard is in it, and
 * a turret that fires by itself on power from the grid. Both shoot rifle
 * rounds out of their own box, wear with every shot and want a cleaning kit.
 * They only ever aim at raiders on the director's list, so nobody of the
 * colony, no guest, no animal and nobody at the gate is ever a target.
 *
 * F: puts in the stack in the hand if it belongs here; at a locker with a gun
 * in the hand it hands out rounds; otherwise it is filled from the depots in
 * reach. Crouched, F takes something back out. People who pass by top it up
 * on their own. At a gun F first mends it, with the part in the pack; after
 * that it switches a turret on or off. Rules and numbers: QRDefenceRules.h.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRDefencePiece : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRDefencePiece();

	// Catalogue rows, used when DT_BuildCatalog has no row of that id. Costs
	// and gates are mirrored by DEFENCE_PIECES in qr_seed_data_tables.py.
	static const TMap<FName, FQRBuildPieceRow>& Plans();
	static bool IsDefencePiece(FName Id) { return PlaceOf(Id) != QRDefence::Place::None; }
	static QRDefence::Place PlaceOf(FName Id);
	static FString Hint(FName Id);
	// What it is put together from, without collision: the build ghost.
	static void Preview(AActor& Ghost, FName Id);
	// The ground it needs, from the middle of the piece, for the placing check.
	static void Footprint(FName Id, FVector& OutCentre, FVector& OutHalf);

	// Which piece this is. Call before FinishSpawning.
	void Configure(FName InPieceId);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_PieceId, Category = "QR|Defence")
	FName PieceId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Defence")
	TObjectPtr<UQRInventoryComponent> Stock;

	QRDefence::Place GetPlace() const { return PlaceOf(PieceId); }
	FText PrettyName() const;

	// ── Stock (host) ─────────────────────────────────────
	static QRDefence::Good GoodOf(const UQRItemDefinition* Def);
	int32 CountOf(QRDefence::Good What) const;
	// Food, drink or medicine for people who shelter here.
	bool Supplied() const;
	// One armful from the depots in reach, when something is short.
	bool TopUp();
	// Rounds of this gun; how many there were, at most Count, and how they are
	// loaded. Without OutLoad only good ones are taken.
	int32 TakeRounds(FName Rounds, int32 Count, FName* OutLoad = nullptr);
	int32 RoundsOf(FName Rounds) const;
	// One helping or dressing used by somebody sheltering here.
	bool Use(QRDefence::Good What);
	// Everything in it onto the ground (the piece is taken down).
	void Spill();
	// The same for any store: each stack with its own state, in a ring.
	static void Scatter(UQRInventoryComponent* From, const FVector& Around, TMap<FName, int32>* OutWhat = nullptr);
	// Call after a save put things back in.
	void NoteStock();

	// ── Safe room (host) ─────────────────────────────────
	bool HasRoom() const { return Inside.Num() < QRDefence::RoomFor; }
	int32 PeopleIn() const { return PeopleInside; }
	bool GoIn(AQRNPCActor* Who);
	void ComeOut(AQRNPCActor* Who);
	bool Holds(const AActor* Who) const;
	FVector DoorAt() const;

	// ── Watch post (host) ────────────────────────────────
	FVector FootAt() const;
	FVector DeckAt() const;
	// How uneven the ground under a piece may be.
	static constexpr double GroundStepCm = 35.0;
	// Up the stairs from the foot; false when somebody else has the post.
	bool StepUp(AQRNPCActor* Who, bool bUpThere = false);
	void StepDown();
	AQRNPCActor* GetWatcher() const { return Watcher.Get(); }
	// Somebody is up there and awake.
	bool Manned() const;
	// Time on watch goes by. True each time a turn of it is done.
	bool WatchPassed(float Seconds);
	// The post this body stands on or is climbing, or null.
	static AQRDefencePiece* PostUnder(const AActor* Who);
	bool IsPost() const { return QRDefence::IsPost(GetPlace()); }

	// ── Gun nest and turret ──────────────────────────────
	bool IsGun() const { return QRDefence::IsGun(GetPlace()); }
	// On every machine: why it fires or does not.
	QRDefence::GunState GunNow() const { return static_cast<QRDefence::GunState>(GunWord); }
	bool IsSwitchedOn() const { return bSwitchedOn; }
	// Host from here on. Its exact condition, 0 wrecked .. 1 clean.
	float GetCondition() const { return Condition; }
	void RestoreGun(float InCondition, bool bOn);
	// kW it asks the grid for right now.
	float GetLoadKW() const;
	bool HasPower() const;
	// Called once a second: wear, power, rounds, and a burst at the nearest
	// raider it can see. Returns the rounds fired; bOutWanted = one was in
	// reach, whether it could fire or not.
	int32 WorkGun(UQRDefenceDirector& Plan, double GameHours, bool& bOutWanted);
	// Raiders have something to beat on: a turret that is not wrecked yet.
	bool CanBeHit() const { return GetPlace() == QRDefence::Place::Turret && Condition > 0.0f && !IsActorBeingDestroyed(); }
	// One blow or shot by a raider. True when that was the last of it.
	bool TakeBlow(float Damage, const AActor* By);
	// It has fired in the last second and a half: the gunner has no hand free.
	bool Firing() const;
	// Half of it put right with one part out of this pack or store.
	bool Care(UQRInventoryComponent* From);

	// Said with the first press of a removal.
	FString RemovalWarning() const;

	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION() void OnRep_PieceId();
	UFUNCTION() void OnRep_Aim();

	UPROPERTY(VisibleAnywhere, Category = "QR|Defence")
	TObjectPtr<USceneComponent> Anchor;

	// What turns with the gun hangs on this.
	UPROPERTY(VisibleAnywhere, Category = "QR|Defence")
	TObjectPtr<USceneComponent> Swivel;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBoxComponent>> Solids;

private:
	void ApplyLook();
	void ApplyLimits();
	// The stack in the hand, if it belongs in here.
	UQRItemInstance* Offered(const AQRCharacter* By) const;
	// The rounds the gun in the hand fires, none for anything else.
	static FName RoundsForHand(const AQRCharacter* By);
	UQRItemInstance* FirstStack(QRDefence::Good What) const;
	// Rifle rounds for a gun from the nearest locker or depot.
	bool FillBelt(float WithinCm, int32 Most);
	bool SeesToItself();      // the crew's care, out of a depot
	// Swings the gun towards AimYaw. True while there is some way to go.
	bool TurnGun(float DeltaSeconds);
	void NoteGun(bool bPower);
	static bool HasCarePart(const AQRCharacter* By, float InCondition);

	// For the prompt on every machine: food, drink, medicine, rounds.
	UPROPERTY(Replicated) uint16 HeldFood = 0;
	UPROPERTY(Replicated) uint16 HeldDrink = 0;
	UPROPERTY(Replicated) uint16 HeldMedicine = 0;
	UPROPERTY(Replicated) uint16 HeldRounds = 0;
	UPROPERTY(Replicated) uint8 PeopleInside = 0;
	UPROPERTY(Replicated) FText WatcherName;
	UPROPERTY(Replicated) bool bSwitchedOn = true;
	UPROPERTY(Replicated) uint8 GunWord = 0;            // QRDefence::GunState
	UPROPERTY(Replicated) uint8 ConditionPercent = 100;
	UPROPERTY(ReplicatedUsing = OnRep_Aim) float AimYaw = 0.0f;   // from the way it was built

	TArray<TWeakObjectPtr<AQRNPCActor>> Inside;
	TWeakObjectPtr<AQRNPCActor> Watcher;
	float Climb = 0.0f;        // 0 at the foot, 1 on the deck
	float WatchSeconds = 0.0f;
	float Condition = 1.0f;
	double WornAt = -1.0;      // game hour of the last wear by weather
	float JamLeft = 0.0f;
	double FiredAt = -100.0;
	bool bLooked = false;
};
