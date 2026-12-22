#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "QRTypes.h"
#include "QRWildlifeAIController.generated.h"

class AQRWildlifeBase;
class AQRWaterSource;
class UQRMountHusbandryComponent;

/**
 * Code-only AI controller for AQRWildlifeBase pawns. Drives a small
 * state machine via a 4Hz think timer plus AAIController::MoveToLocation
 * for navmesh-aware pathing.
 *
 * Why no UBehaviorTree asset: the BT graph (composites, decorators,
 * task nodes, connections) isn't authorable via Python in UE 5.x, and
 * the wildlife behaviour we need is simple enough that a C++ FSM is
 * cheaper to maintain than 27 BT assets. Designer can still author a
 * UBehaviorTree later and assign it to the pawn's BehaviorTree
 * property — AQRWildlifeBase::BeginPlay will RunBehaviorTree on it
 * and our controller will respect that (we no-op think while a BT is
 * driving).
 *
 * State machine (per pawn->BehaviorRole):
 *   Prey:      Idle -> Wandering <-> Grazing; Alert/Flee on threat.
 *   Predator:  Idle -> Wandering; Stalking/Charging/Attacking on prey.
 *   Scavenger: Idle -> Wandering; visits nearby carrion while safe.
 *   Ambient:   Idle -> Wandering forever, no perception reaction.
 *   Hazard:    Static, no movement.
 */
UCLASS(BlueprintType)
class QUIETRIFTENIGMA_API AQRWildlifeAIController : public AAIController
{
	GENERATED_BODY()

public:
	AQRWildlifeAIController();
	virtual void Tick(float DeltaSeconds) override;
	// Walls as ever, and smoke (UQRFieldEffects). Ears do not ask this.
	virtual bool LineOfSightTo(const AActor* Other, FVector ViewPoint = FVector(ForceInit), bool bAlternateChecks = false) const override;

	// Distance in cm at which this animal sees a threat (prey) or prey
	// (predator). 1500 cm = 15 m by default.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|Wildlife",
		meta = (ClampMin = "100.0"))
	float PerceptionRadius = 1500.0f;

	// Wander radius around the pawn's spawn-time home location.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|Wildlife",
		meta = (ClampMin = "100.0"))
	float WanderRadius = 800.0f;

	// Once fleeing, the animal stops fleeing once this far from the
	// threat. Should be >= PerceptionRadius * 2 so it doesn't immediately
	// re-perceive and re-flee.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|Wildlife",
		meta = (ClampMin = "500.0"))
	float SafeFleeDistance = 3500.0f;

	// Distance at which a predator can start an attack swing.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|Wildlife",
		meta = (ClampMin = "50.0"))
	float AttackRange = 250.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|Wildlife",
		meta = (ClampMin = "0.0"))
	float AttackDamage = 12.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|Wildlife",
		meta = (ClampMin = "0.25"))
	float AttackIntervalSeconds = 1.5f;

	// Frequency of the AI think tick. 0.25s = 4Hz, plenty for wildlife.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|Wildlife",
		meta = (ClampMin = "0.05", ClampMax = "5.0"))
	float ThinkIntervalSeconds = 0.25f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|Wildlife",
		meta = (ClampMin = "0.0"))
	float IdleDwellMin = 2.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|Wildlife",
		meta = (ClampMin = "0.5"))
	float IdleDwellMax = 6.0f;

	// A target handed over by NotifyThreat (damage, herd alert) is kept
	// this long even when the animal's own perception can't see it, so
	// a herd-mate alerted from 40 m away doesn't drop it on the next think.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|Wildlife",
		meta = (ClampMin = "0.0", ClampMax = "60.0"))
	float PushedTargetMemorySeconds = 8.0f;

	// AI LOD. Farther than DormantDistance from every player the animal
	// sleeps (no scans, no movement, no nav tiles); it wakes inside
	// WakeDistance. The gap is hysteresis.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|Wildlife|LOD",
		meta = (ClampMin = "1000.0"))
	float DormantDistance = 35000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|Wildlife|LOD",
		meta = (ClampMin = "1000.0"))
	float WakeDistance = 30000.0f;

	// Called by AQRWildlifeBase::NotifyThreat: make Threat this animal's
	// current target and remember it for PushedTargetMemorySeconds.
	void SetThreatTarget(AActor* Threat);
	// Called when something hurts this animal. Kept apart from
	// SetThreatTarget: its own sightings and herd alerts also push a
	// target, and those are no reason to run from it.
	void NoteHurtBy(AActor* Causer);
	static void ReportDisturbance(UWorld* World, AActor* Source, const FVector& Origin,
		float Radius, bool bDeath);

	// Scales how far hunters pick a player out (QRWildlifeEcology::HuntNotice).
	// 1 = as designed; lower it if the opening area is too dangerous.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|Wildlife",
		meta = (ClampMin = "0.0", ClampMax = "3.0"))
	float PlayerNoticeScale = 1.0f;

	// Mounts (UQRMountHusbandryComponent, server).
	// A rider steers: drop every plan and stay out of the way.
	void YieldToRider();
	// Left here by its rider, or in a pen: wander only this far from Spot.
	void StayNear(const FVector& Spot, float RadiusCm = 450.f);
	// Its own master again, with its range round Spot.
	void RoamFree(const FVector& Spot);
	// Panic: run from a point for the blind-flee window.
	void Bolt(const FVector& From);

	// For AQRWildlifeBase::SpeciesThink (server).
	AActor* HuntTarget() const { return CurrentTarget; }
	const FVector& Home() const { return HomeLocation; }
	// The middle of its range moves; it keeps wandering WanderRadius around it.
	void MoveHome(const FVector& Spot) { HomeLocation = Spot; }
	// Its herd is on the way to the next pasture: no rest and no detours.
	void SetTrekking(bool bOn) { bTrekking = bOn; }
	// Walk to a point now, whatever it was doing. False: no path was asked for.
	bool WalkTo(const FVector& Spot);
	// The same for one Gap away, in legs its nav mesh reaches.
	void LegTo(const FVector& Spot, double Gap);
	// Stand still and forget the target.
	void Halt();

	// A night visit to the camp (UQRPredatorDirector, server): what it walks
	// to between fights and frights. QRWildlifeErrand.cpp.
	enum class EErrand : uint8 { None, Goal, Prowl, Away };
	void SendTo(AActor* Goal);
	void SendTo(const FVector& Spot, bool bAway);
	void DropErrand();
	EErrand GetErrand() const { return Errand; }
	const AActor* GetErrandGoal() const { return ErrandGoal.Get(); }

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<AQRWildlifeBase> WildlifePawn;

	// Threat (prey side) or target prey (predator side). Same field reused.
	UPROPERTY(Transient)
	TObjectPtr<AActor> CurrentTarget;

	FVector HomeLocation = FVector::ZeroVector;
	float DwellUntilSec = 0.0f;

	// Alert-state entry time — the alert beat used to reuse the stale
	// idle DwellUntilSec, freezing prey for up to ~6.5s (or skipping the
	// beat entirely).
	float AlertStartSec = 0.0f;

	// While fleeing with NO known target (hit from outside perception),
	// keep running until this time instead of standing down on the next
	// 0.25s think.
	float NoTargetFleeUntilSec = 0.0f;

public:
	// How long an animal flees blind after damage from an unseen source.
	UPROPERTY(EditAnywhere, Category = "QR|Wildlife|AI",
		meta = (ClampMin = "1", ClampMax = "30"))
	float BlindFleeSeconds = 6.0f;

private:
	void RequestRoam(const FVector& Goal);
	bool RecoverRoam(float Now,EQRWildlifeAIState State);
	void SteerAround(const FVector& Goal);
	FVector Steering = FVector::ZeroVector;
	FVector Checkpoint = FVector::ZeroVector;
	float SteerUntil = 0.f;
	float ProgressAt = -1.f;
	float WalkAskedAt = -10.f;   // the last WalkTo
	int32 FailedLegs = 0;
	float LogStallAfter = 0.f;
	// One detour side per stall episode, so a blocked animal works along
	// an obstacle instead of swaying left and right in front of it.
	int32 SteerSide = 1;
	bool bSteerEpisode = false;

	// True when the errand took this think. bBigger: a heavier hunter is
	// about, and that comes first.
	bool RunErrand(float Now, bool bBigger);
	// Within a bite of a thing that does not move, with no wall between;
	// else the spot beside it to walk to and the way still to go.
	bool CanTouch(const AActor& Goal, FVector& OutSpot, double& OutGap) const;
	EErrand Errand = EErrand::None;
	TWeakObjectPtr<AActor> ErrandGoal;
	FVector ErrandSpot = FVector::ZeroVector;
	FVector ErrandMark = FVector::ZeroVector;   // where it last made headway
	double ErrandBest = 0.0;
	float ErrandSince = 0.f;                    // of the last headway
	float ErrandUntil = 0.f;                    // 0: not under way yet
	float ErrandEatAt = 0.f;

	// A chase that stops closing on its target (deep water, a cliff, a
	// wall the nav mesh does not cross) gives up instead of swaying at the
	// edge, and leaves that target alone while it stays near where it was.
	double ChaseAnchor = 0;
	double ChaseSince = -1;
	int32 ChasePathFails = 0;
	TWeakObjectPtr<AActor> Unreachable;
	FVector UnreachableAt = FVector::ZeroVector;
	float UnreachableUntil = 0.f;
	bool IsUnreachable(const AActor* Target, float Now) const;
	// Forgets the unreachable target once its time is up, it has moved from
	// where the chase failed, or it is close enough to bite now.
	void RefreshUnreachable(float Now);

	// Body-to-body attack reach against Target standing at Where.
	struct FReach
	{
		double Distance = 0;
		double Rise = 0;
		double Height = 0;
		double Reach = 0;
	};
	FReach MeasureReach(const AActor* Target, const FVector& Where) const;

	// Who last hurt it, and until when it remembers. A stalled chase after
	// that one ends in a retreat instead of wandering under its guns.
	TWeakObjectPtr<AActor> HurtBy;
	float HurtUntilSec = 0.f;
	bool WasHurtBy(const AActor* Target, float Now) const;
	// Drops the current target and resets every steering and pursuit
	// field, then sends the animal to wander (or to flee when bFlee and the
	// target hurt it). bRemember marks the target unreachable for a while.
	void DisengageTarget(float Now, bool bRemember, bool bFlee, const TCHAR* Why);

	float NextAttackAtSec = 0.0f;
	bool bMoveOutstanding = false;
	// World time until which a pushed target survives an empty scan.
	float PushedTargetUntilSec = 0.0f;
	// Seconds until the next dormancy distance check.
	float NextLODCheckSec = 0.0f;
	// World time the pawn started its current fall (-1 = on the ground).
	float FallingSinceSec = -1.0f;
	// Beyond DormantDistance of every player at the last LOD check. Starts
	// true, so a fresh spawn does no AI work (and builds no nav tiles) until
	// the first check with a player pawn says it is near. Also covers an
	// animal that should sleep but can't yet (still settling / falling).
	bool bFarFromPlayers = true;

	/** Once a second: sleep the pawn beyond DormantDistance from every
	 *  player, wake it inside WakeDistance. */
	void UpdateDormancy(float Now);
	/** Dead wildlife, or a dead player / NPC (survival component). */
	static bool IsActorDead(const AActor* Actor);

	FTimerHandle ThinkTimerHandle;

	/** Periodic state-machine update. */
	void Think();

	/** Apply the pawn's current state-driven speed and broadcast. */
	void SetState(EQRWildlifeAIState NewState);

	bool IsPredatorRole() const;
	bool IsAmbientRole() const;
	bool IsHazardRole() const;

	/** Within PerceptionRadius — player counts; in future, other
	 *  predators could too. Returns nullptr if nothing detected. */
	AActor* ScanForThreat() const;

	/** Within PerceptionRadius — looks for prey-role wildlife. */
	AActor* ScanForPrey(bool bAmbush = false) const;

	/** Pick a navmesh-projected wander destination around HomeLocation. */
	FVector PickWanderTarget() const;
	bool CanForage() const;
	bool StartWaterTrip(float Now);
	void FinishRoam(float Now);
	TWeakObjectPtr<AQRWaterSource> WaterSource;
	FVector DrinkGoal = FVector::ZeroVector;
	FVector DrinkFacing = FVector::ForwardVector;
	float NextWaterSec = 0;
	float WaterDeadline = 0;
	float NextGrazeSec = 0;
	float NextRestSec = 0;
	float InvestigateUntil = 0;
	bool bStartled = false;
	bool IsGroundHunter() const;
	FVector NoiseOrigin = FVector::ZeroVector;
	FVector LastKnown = FVector::ZeroVector;
	FVector PathGoal = FVector::ZeroVector;
	bool IsHerdMate(const AQRWildlifeBase* Other, double Range) const;
	bool StartRest(float Now);
	bool Senses(const APawn* Subject, double Distance) const;
	float HuntStart = 0;
	float LastSeen = 0;
	float RestUntil = 0;
	TWeakObjectPtr<class AQRCarcassSite> FoodSite;
	float NextScentCheck = 0;
	float FoodDeadline = 0;
	float EatAt = 0;
	bool FollowScent(float Now);
	TWeakObjectPtr<AActor> Pursued;

	TWeakObjectPtr<UQRMountHusbandryComponent> Mount;
	// > 0: a tame animal's leash around HomeLocation (cm).
	float StayRadius = 0.f;
	bool bTrekking = false;
	// A hunter that has just picked out a person holds its stalk this
	// long before it may charge, so the growl is a warning and not a bill.
	float StalkHoldUntil = 0.f;
	void OnHuntSpotted(float Now);

	/** Vector-away-from-threat destination, projected to navmesh. */
	FVector PickFleeTarget(const AActor* Threat) const;
	FVector EscapeFrom(const FVector& Origin) const;

	/** Apply an attack swing if cooldown ready and target alive. */
	void TryAttack(AActor* Target);

	/** True if AQRWildlifeBase::BehaviorTree is set on the pawn -- in
	 *  that case the BT is in charge and our state machine should
	 *  step aside. */
	bool IsPawnBTDriven() const;
};
