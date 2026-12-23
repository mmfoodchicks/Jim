#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRNPCBrainComponent.generated.h"

class AActor;
class UQRCivilianReactionComponent;
class USkeletalMeshComponent;
class UAnimSequence;


/**
 * One civilian's living brain. Drop on any AActor (typically
 * AQRNPCActor) and the actor stops being a statue:
 *
 *   Idle       — stand at HomePosition for a moment, glance around.
 *   Wander     — pick a random nav-rough point within WanderRadius and
 *                walk there at WalkSpeed.
 *   Work       — head to AssignedWorkPost during work hours; stand
 *                there as long as it's day.
 *   Sleep      — head to AssignedBed at night and stay put.
 *   Socialize  — walk toward the nearest other brain-carrying NPC.
 *   Reacting   — UQRCivilianReactionComponent owns the body (Flee /
 *                Fight / Hide). Brain idles in that case.
 *
 * Two-Hz think, direct-interp movement (no NavMesh dep), idempotent
 * across save/load. Same code-only FSM treatment wildlife uses, so
 * the dev map's NPCs walk around and look populated immediately
 * without per-NPC behavior tree authoring.
 */
UENUM(BlueprintType)
enum class EQRNPCBrainState : uint8
{
	Idle,
	Wander,
	Work,
	Sleep,
	Socialize,
	Reacting,
};


UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QUIETRIFTENIGMA_API UQRNPCBrainComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRNPCBrainComponent();

	// ── Movement ──────────────────────────────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain",
		meta = (ClampMin = "20", ClampMax = "600"))
	float WalkSpeed = 130.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain",
		meta = (ClampMin = "100", ClampMax = "20000"))
	float WanderRadius = 1500.0f;

	// Threshold (cm) considered "arrived" at a target point.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain",
		meta = (ClampMin = "20", ClampMax = "500"))
	float ArriveRadius = 80.0f;

	// ── Schedule ──────────────────────────────────────────────────
	// Day fraction [0..1] where work starts / ends, in the GAME's day
	// convention (AQRGameMode::GetDayProgress / QRSkyManager): 0 =
	// sunrise, 0.25 = noon, 0.5 = sunset, > 0.5 = night (the brain
	// sleeps then). Defaults: 0.05 (~07:12) -> 0.45 (~16:48). The old
	// 0.30 -> 0.70 assumed 0 = midnight: work ran 13:12 -> sunset.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Schedule",
		meta = (ClampMin = "0", ClampMax = "1"))
	float WorkStartFrac = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Schedule",
		meta = (ClampMin = "0", ClampMax = "1"))
	float WorkEndFrac = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Schedule")
	FVector AssignedWorkPost = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Schedule")
	FVector AssignedBed = FVector::ZeroVector;

	// Drop both pegged at the actor's spawn location -- a brand new NPC
	// with no designer wiring still wanders around its spawn point
	// instead of standing in the void.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Schedule")
	bool bUseSpawnLocationAsHome = true;

	// ── Socialization ─────────────────────────────────────────────
	// Probability per think tick (2 Hz) of choosing Socialize over
	// Wander while idle in daytime. Higher = chattier village vibe.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Social",
		meta = (ClampMin = "0", ClampMax = "1"))
	float SocializeChance = 0.08f;

	// Max range (cm) the NPC will look for a chat partner.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Social",
		meta = (ClampMin = "200", ClampMax = "5000"))
	float SocialRangeCm = 1500.0f;

	// ── Animation (single-node mode, no AnimBP graph needed) ──────
	// The owner's SkeletalMeshComponent is forced into AnimationSingleNode
	// mode on BeginPlay and these two sequences are swapped based on
	// per-frame velocity. Sidesteps the empty ABP_QRPlayer state machine
	// (UE Python can't author state-machine node graphs, so a stock
	// AnimBP is impractical) -- direct PlayAnimation gets civilians
	// moving on the same Mannequin skeleton without manual editor work.
	// Designer can override per-class or per-instance from BP.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Animation")
	TSoftObjectPtr<UAnimSequence> IdleAnim;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Animation")
	TSoftObjectPtr<UAnimSequence> WalkAnim;

	// Optional run sequence -- played when speed >= RunSpeedThreshold.
	// Falls back to WalkAnim if unset.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Animation")
	TSoftObjectPtr<UAnimSequence> RunAnim;

	// Sleep loop played while State == Sleep. Falls back to IdleAnim.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Animation")
	TSoftObjectPtr<UAnimSequence> SleepAnim;

	// Work loop played while State == Work and the NPC is stationary at
	// their work post. Falls back to IdleAnim.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Animation")
	TSoftObjectPtr<UAnimSequence> WorkAnim;

	// Talk loop played while State == Socialize and stationary. Falls
	// back to IdleAnim.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Animation")
	TSoftObjectPtr<UAnimSequence> TalkAnim;

	// Death pose held when the NPC dies. Falls back to a T-pose freeze.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Animation")
	TSoftObjectPtr<UAnimSequence> DeathAnim;

	// Melee swing flashed by combat AI (raid party / guards).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Animation")
	TSoftObjectPtr<UAnimSequence> AttackAnim;

	// Play a one-shot on top of the state loop; the loop resumes after
	// DurationSec. Combat AI calls this on attack swings.
	UFUNCTION(BlueprintCallable, Category = "QR|NPC|Brain")
	void FlashAnim(UAnimSequence* Seq, float DurationSec = 1.0f);

	// Convenience: flash the assigned AttackAnim.
	UFUNCTION(BlueprintCallable, Category = "QR|NPC|Brain")
	void FlashAttack();

	// The body mesh was swapped (outfit leader change): restart the
	// current loop on the next anim update.
	void RefreshAnimation() { LastPlayedAnim = nullptr; }

	// Speed (cm/s) above which the brain swaps to WalkAnim. Hysteresis
	// covered by ApplyAnimForVelocity only switching on state change.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Animation",
		meta = (ClampMin = "1", ClampMax = "300"))
	float WalkSpeedThreshold = 15.0f;

	// Speed (cm/s) above which the brain swaps to RunAnim (if assigned).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Animation",
		meta = (ClampMin = "50", ClampMax = "1000"))
	float RunSpeedThreshold = 220.0f;

	// ── State (read-only at runtime) ──────────────────────────────
	UPROPERTY(BlueprintReadOnly, Category = "QR|NPC|Brain|State")
	EQRNPCBrainState State = EQRNPCBrainState::Idle;

	UPROPERTY(BlueprintReadOnly, Category = "QR|NPC|Brain|State")
	FVector HomePosition = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "QR|NPC|Brain|State")
	FVector CurrentTarget = FVector::ZeroVector;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	// Counts legs abandoned because the NPC was blocked (wall, cliff).
	// Callers with their own waypoint cursor (guard patrol) watch it to
	// skip an unreachable waypoint instead of stalling on it forever.
	int32 GetBlockedLegCount() const { return BlockedLegCount; }

	// ── Player orders (colonist talk menu) ────────────────────────
	// Follow: keep within FollowDistanceCm of Leader, running to catch
	// up, ignoring the work/sleep schedule. Hold: stand at a point.
	// Both still yield to the civilian-reaction FSM -- a raid trumps an
	// order. A leader that dies or despawns drops the order by itself.
	UFUNCTION(BlueprintCallable, Category = "QR|NPC|Brain|Orders")
	void OrderFollow(AActor* Leader);

	UFUNCTION(BlueprintCallable, Category = "QR|NPC|Brain|Orders")
	void OrderHold(const FVector& Where);

	// Back to the daily schedule.
	UFUNCTION(BlueprintCallable, Category = "QR|NPC|Brain|Orders")
	void ClearOrders();

	UFUNCTION(BlueprintPure, Category = "QR|NPC|Brain|Orders")
	bool IsFollowing() const { return FollowLeader.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "QR|NPC|Brain|Orders")
	bool IsHolding() const { return bHoldOrder; }

	// Still on the way to where they want to be (their bed, their bench).
	bool IsUnderway() const;

	// ── Bad weather (Private/QRStormShelter.h) ────────────────────
	// Where they wait it out, or zero.
	const FVector& StormPlace() const { return StormSpot; }
	// Their work line while they do; empty otherwise.
	FString StormWords() const;

	// How close a follower keeps to its leader.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Brain|Orders",
		meta = (ClampMin = "150", ClampMax = "2000"))
	float FollowDistanceCm = 350.0f;

protected:
	virtual void BeginPlay() override;

private:
	// 2 Hz "what should I be doing now" planner. Cheap.
	void Think();

	// Blocked-leg give-up (S4-P8): after BlockedGiveUpSeconds of no real
	// progress the leg is abandoned, and the same target is not retried
	// for AbandonCooldownSeconds (Think re-assigns work / bed targets
	// every 0.5 s, which would otherwise grind into the same wall).
	float   BlockedSeconds  = 0.0f;
	int32   BlockedLegCount = 0;
	FVector AbandonedTarget = FVector::ZeroVector;
	float   AbandonedUntil  = -1.0f;
	static constexpr float BlockedGiveUpSeconds   = 2.5f;
	static constexpr float AbandonCooldownSeconds = 20.0f;

	// True while they are under a roof, or on the way to one.
	bool ThinkStorm(bool bToBed);
	enum class EStorm : uint8 { None, CarryOn, Shelter, NoRoof };
	EStorm Storm = EStorm::None;
	bool bStormBed = false;
	bool bStormCharged = false;      // left out in it, once a storm
	FVector StormSpot = FVector::ZeroVector;
	TArray<FVector> StormTried;      // could not be got to
	double NextStormLook = 0.0;
	int32 StormLegs = 0;

	// Per-frame interpolation toward CurrentTarget at WalkSpeed.
	bool StepTowardTarget(float DeltaSeconds);

	bool IsWorkHour() const;
	bool IsNightHour() const;

	FVector PickWanderPoint() const;
	AActor* FindSocialPartner() const;

	// Cache the reaction component once; it OWNS the body while in
	// Flee/Fight/Hide so the brain just yields to it.
	UPROPERTY()
	TWeakObjectPtr<UQRCivilianReactionComponent> Reaction;

	// True when the owner carries a UQRRaidPartyAI: raiders spawn as
	// AQRNPCActor (which has this brain by default), and without this
	// yield the brain's villager schedule would fight the raid FSM for
	// the actor transform every frame. The brain stays dormant for
	// movement but keeps driving anims (velocity-based walk/run).
	bool bYieldToRaidAI = false;

	// A hauler colonist's logistics FSM walks the body while it's on a
	// run (not Idle); the brain stops stepping so the two don't fight
	// over the transform. Probed at think rate (the colonist can attach
	// the component after the brain's BeginPlay).
	UPROPERTY()
	TWeakObjectPtr<class UQRHaulerComponent> Hauler;

	// One-shot anim overlay countdown; state-loop swaps pause while > 0.
	float FlashTimeRemaining = 0.0f;

	// Cached on BeginPlay so the per-frame anim swap doesn't pay for a
	// FindComponentByClass every tick.
	UPROPERTY()
	TWeakObjectPtr<USkeletalMeshComponent> CachedMesh;

	bool bAnimIsWalking = false;
	FVector LastFrameLocation = FVector::ZeroVector;
	// Frame-to-frame motion, smoothed over ~0.15 s so replicated (bursty)
	// movement and one-frame hitches do not flicker the clip.
	FVector SmoothedVelocity = FVector::ZeroVector;
	// QRLocomotion::EGait of the last pick, for hysteresis.
	uint8 LastGait = 0;

	// Token for the last-played anim asset (path hash) so we can avoid
	// PlayAnimation calls that would restart the current sequence.
	UPROPERTY()
	TSoftObjectPtr<UAnimSequence> LastPlayedAnim;

	void ApplyAnimForState(float DeltaSeconds);
	void PlayIfDifferent(class UAnimSequence* Seq);

	float ThinkAccumulator = 0.0f;
	float StateTimer = 0.0f;

	// Player orders (see OrderFollow / OrderHold).
	TWeakObjectPtr<AActor> FollowLeader;
	bool    bHoldOrder = false;
	FVector HoldPoint  = FVector::ZeroVector;

	// Think() helper: true when an order set this think's target.
	bool ThinkOrders();
};
