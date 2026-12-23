#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AIController.h"
#include "QRTypes.h"
#include "QRInteractable.h"
#include "QRWildlifeBase.generated.h"

class UQRSurvivalComponent;
class UBehaviorTree;
class UAIPerceptionComponent;
class UStaticMeshComponent;
class USkeletalMesh;
class UAnimSequence;
class UQRWildlifeMotionSet;
class USoundBase;
class AQRWildlifeAIController;

// Drop entry when the animal is harvested/killed
USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRWildlifeDrop
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	int32 MinQuantity = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	int32 MaxQuantity = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "1"))
	float DropChance = 1.0f;
};

// Base class for all wildlife — prey, predators, and ambient creatures
UCLASS(Abstract, BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlifeBase : public ACharacter, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRWildlifeBase();

	// ── Identity ─────────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife")
	FName SpeciesId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife")
	FText SpeciesDisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife")
	EQRWildlifeBehaviorRole BehaviorRole = EQRWildlifeBehaviorRole::Prey;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife")
	EQRBiomeType PreferredBiome = EQRBiomeType::Forest;

	// ── Elite kinds (Wildlife/QRWildlife_Elites.h) ──
	// Wears this species' body, motions and stand-in mesh. None: its own.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wildlife|Elite")
	FName BodyOfSpecies;

	bool IsElite() const { return !BodyOfSpecies.IsNone(); }
	// What it is at heart: an elite forages and hunts like its parent.
	FName KindId() const { return IsElite() ? BodyOfSpecies : SpeciesId; }

	// Colour laid over that body, and light of its own.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wildlife|Elite")
	FLinearColor SkinTint = FLinearColor::White;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wildlife|Elite")
	FLinearColor SkinGlow = FLinearColor::Black;

	// Said once to everybody who comes near enough to see it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wildlife|Elite")
	FText SightLine;

	// ── Stats ─────────────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife")
	float MaxHealth = 80.0f;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Wildlife")
	float CurrentHealth;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife")
	float MoveSpeedWalk = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife")
	float MoveSpeedFlee = 600.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife")
	float MoveSpeedCharge = 500.0f;

	// Detection range for threat awareness
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife")
	float ThreatDetectionRadius = 1500.0f;

	// How loud this animal is (0 = silent; affects player stealth)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife")
	float NoiseFactor = 0.3f;

	// Mass in kg (affects player carry weight of carcass)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife")
	float MassKg = 50.0f;

	// ── Critical-hit zone (headshots / weak spots) ──
	// Local-space (actor-relative, cm) centre of the weak point. If
	// bAutoCritFromBody is true this is recomputed in BeginPlay to the
	// head position (front + up) from the body dims. Armoured species
	// override it to a flank / underbelly in their constructor and set a
	// lower multiplier so the head is NOT the soft spot.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Combat")
	FVector CritZoneCenterLocal = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Combat", meta = (ClampMin = "5"))
	float CritZoneRadiusCm = 35.0f;

	// Damage multiplier when a shot lands in the crit zone. 2.0 = double.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Combat", meta = (ClampMin = "1.0"))
	float CritDamageMultiplier = 2.0f;

	// If true, BeginPlay auto-places CritZoneCenterLocal at the head
	// (front-upper) from the body dims. Turn off (or set the offset in a
	// ctor) for armoured species whose weak point isn't the head.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Combat")
	bool bAutoCritFromBody = true;

	// Armoured-head species: the skull/plating is too tough, so the auto
	// crit zone moves to the soft underbelly (lower, slightly rear)
	// instead of the head. Set true in the species constructor.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Combat")
	bool bArmoredHead = false;

	// ── Physical size (real-world) ────────────
	// Nose-to-tail length and ground-to-back height, in metres. These
	// drive the collision capsule and (when bAutoFitMeshToBody is true)
	// rescale the skeletal mesh in BeginPlay so the animal renders at its
	// canonical in-game size regardless of the source FBX scale.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Size", meta = (ClampMin = "0.1"))
	float BodyLengthMeters = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Size", meta = (ClampMin = "0.1"))
	float BodyHeightMeters = 1.0f;

	// If true, BeginPlay scales GetMesh() so its rendered height matches
	// BodyHeightMeters. Turn off for a BP whose mesh is already authored
	// at the correct scale.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Size")
	bool bAutoFitMeshToBody = true;

	// Share of every hit the hide stops (bible BaseDR).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife", meta = (ClampMin = "0", ClampMax = "0.9"))
	float HideArmour = 0.0f;

	// If true, BeginPlay drops the skinned body so its ACTUAL lowest
	// vertex rests on the capsule bottom (grounds meshes whose pivot
	// isn't at their feet -- e.g. a hip-pivoted Fab mesh, which is why
	// the German Shepherd looked like it floated). Set FALSE on the
	// floater-archetype species (gas bladders, swarms) whose
	// canon is to hover above the ground.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Size")
	bool bGroundBodyToFeet = true;

	// Optional explicit override for the placeholder mesh. Leave blank to
	// let BeginPlay auto-derive from the class name (e.g. AQRWildlife_
	// AshbackBoar -> /Game/Meshes/wildlife/SM_ANM_AshbackBoar). Only used
	// when no SkeletalMesh is assigned to GetMesh().
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Visual")
	FString FallbackMeshPath;

	// ── Skinned body + single-node animations (optional) ─────────
	// When DefaultBodyMesh resolves, BeginPlay assigns it to GetMesh()
	// (unless a designer already picked one) and -- if IdleAnim is also
	// set -- drives Idle/Walk/Run swaps through AnimationSingleNode on a
	// slow timer. Same no-AnimBP pattern the NPC brain uses; species
	// with nothing configured here pay nothing and keep the shape-coded
	// FallbackMesh placeholder.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Visual")
	TSoftObjectPtr<USkeletalMesh> DefaultBodyMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Visual|Animation")
	TSoftObjectPtr<UAnimSequence> IdleAnim;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Visual|Animation")
	TSoftObjectPtr<UAnimSequence> WalkAnim;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Visual|Animation")
	TSoftObjectPtr<UAnimSequence> RunAnim;

	// Held (non-looping) when the animal dies. Falls back to the
	// FallbackMesh topple when unset.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Visual|Animation")
	TSoftObjectPtr<UAnimSequence> DeathAnim;

	// Speed (cm/s) above which WalkAnim / RunAnim take over.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Visual|Animation",
		meta = (ClampMin = "1", ClampMax = "500"))
	float WalkAnimSpeedThreshold = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Visual|Animation",
		meta = (ClampMin = "50", ClampMax = "2000"))
	float RunAnimSpeedThreshold = 450.0f;

	// Turn the skinned body so its authored forward (toes ahead of feet,
	// or head ahead of hips in the reference pose) lines up with the
	// actor's +X. Off, or when the skeleton gives no clear answer, the
	// body uses MeshYawFallback. qr.DebugLocomotion 1 shows the result.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Visual")
	bool bAutoMeshFacing = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Visual",
		meta = (ClampMin = "-180", ClampMax = "180"))
	float MeshYawFallback = 0.0f;

	// ── Attack (read by AQRWildlifeAIController) ──
	// Damage applied per swing. Predators set this high; prey leave it
	// low (only used if a prey species enters the Attacking state, e.g.
	// a cornered boar). The controller copies these on possession.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Combat", meta = (ClampMin = "0.0"))
	float AttackDamage = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Combat", meta = (ClampMin = "50.0"))
	float AttackRange = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Combat", meta = (ClampMin = "0.25"))
	float AttackIntervalSeconds = 1.5f;

	// ── Behavior Tree ─────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	TObjectPtr<UBehaviorTree> BehaviorTree;

	// ── AI State ─────────────────────────────
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "AI")
	EQRWildlifeAIState AIState = EQRWildlifeAIState::Idle;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_IsDead, Category = "AI")
	bool bIsDead = false;

	// A guest sees the body go down too: before this only the host ran
	// the death pose, so a guest's kill stood frozen and still blocked.
	UFUNCTION()
	void OnRep_IsDead();

	bool bDeathLootRolled = false;

	// ── Drops ────────────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drops")
	TArray<FQRWildlifeDrop> DeathDrops;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drops")
	TArray<FQRWildlifeDrop> HarvestDrops;

	// Time before carcass despawns (game-hours)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drops")
	float CarcassDespawnHours = 8.0f;

	// Bodies at or above this mass are butchered with a tool; lighter ones
	// drop their table on the ground as before.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drops", meta = (ClampMin = "0"))
	float ButcherMinMassKg = 8.0f;

	// Herd/pack grouping ID (0 = solitary)
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "AI")
	int32 HerdGroupId = 0;

	// Where the fauna streamer sets up a species that lets others come to
	// it: beside a herd's feeding ground, or at the rim of a water pool.
	enum class ELurk : uint8 { Anywhere, Herd, Water };
	ELurk Lurk = ELurk::Anywhere;

	// Member indices count accepted placements. Only the server plans trips.
	void JoinHerd(int32 Group, int32 Member);
	bool bHerdLead = false;
	int32 HerdMember = 0;

	// Slow() state. Server only.
	float SlowScale = 1.0f;
	double SlowUntil = 0.0;

	UPROPERTY(ReplicatedUsing=OnRep_Juvenile, BlueprintReadOnly, Category="QR|Wildlife")
	bool bJuvenile = false;

	UFUNCTION()
	void OnRep_Juvenile();

	// Minimum time between herd-alert waves from this animal. Species
	// overrides of OnThreatDetected call AlertHerd back, so without this
	// gate two herd-mates re-alert each other in unbounded mutual
	// recursion (EXCEPTION_STACK_OVERFLOW).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI",
		meta = (ClampMin = "0.5", ClampMax = "60"))
	float HerdAlertCooldownSeconds = 3.0f;

	// World-seconds of the last alert this animal sent OR received.
	double LastHerdAlertTime = -1.0e9;

	// ── Interface ────────────────────────────
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Wildlife")
	void TakeDamage_Wildlife(float Amount, AActor* DamageCauser);

	// Bridges the engine damage pipeline (weapon fire, explosions, anything
	// calling AActor::TakeDamage / UGameplayStatics::ApplyDamage) into our
	// custom wildlife health model.
	virtual float TakeDamage(float DamageAmount, const struct FDamageEvent& DamageEvent,
		AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Wildlife")
	TArray<FQRWildlifeDrop> Harvest();

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Wildlife")
	void SetAIState(EQRWildlifeAIState NewState);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Wildlife")
	void AlertHerd(AActor* Threat);

	// THE entry point for "this animal has noticed Threat". Runs the
	// species' OnThreatDetected override, hands the threat to the AI
	// controller as its target (only if the override left the animal in a
	// state that uses a target -- a buried Shellmaw out of snap range stays
	// buried), then alerts the herd (cooldown-gated, so a no-op when the
	// override already did). Called from the controller's detection edge,
	// from AlertHerd for each mate, and from damage. Re-entrancy guarded.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Wildlife")
	void NotifyThreat(AActor* Threat);

	// Far-from-every-player sleep (AI LOD): movement, nav invoker and the
	// anim-swap timer stop. Driven by the AI controller.
	void SetDormant(bool bNewDormant);
	bool IsDormant() const { return bDormant; }

	// Nav-invoker LOD (2026-12-11). The invoker starts OFF: hundreds of
	// worldgen animals each registering one at spawn queued nav tiles all
	// over the dynamic, invoker-only navmesh. The wildlife controller turns
	// it on for an awake animal within DormantDistance of a player;
	// SetDormant(true) turns it off again.
	void SetNavInvokerActive(bool bActive);

	UFUNCTION(BlueprintPure, Category = "Wildlife")
	bool IsDead() const { return bIsDead; }
	// Server. A body as it lay when the game was saved: no drops, no news, no
	// brain. Its carcass site says how long it stays.
	static AQRWildlifeBase* LayDown(UWorld* World, UClass* Kind, const FVector& At, float Yaw, bool bYoung);

	// Alive but out of it: knocked down. Everybody leaves it alone.
	virtual bool IsDown() const { return false; }

	// ── Voice and messages ───────────────────
	// One creature cue, pitched by body mass, is every hunter's warning
	// until per-species audio exists. Swap per species in a Blueprint.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife|Audio")
	TSoftObjectPtr<USoundBase> VoiceSound;

	enum class EVoice : uint8 { Stalk, Charge, Warn };

	// Server: every machine near enough hears it at the animal.
	void Voice(EVoice Kind);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_Voice(uint8 Kind);

	// Server: a HUD line for one player, host or guest.
	void Tell(const APawn* For, const FText& Line);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_Tell(APawn* For, const FText& Line);

	// F on the animal (IQRInteractable). Only tameable species answer.
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

	// "Gale (Ridge Courser)" once named, else the species name.
	virtual FText InteractName() const;

	FBox FieldStudyBounds() const;

	UFUNCTION(BlueprintPure, Category = "Wildlife")
	float GetHealthPercent() const { return MaxHealth > 0 ? CurrentHealth / MaxHealth : 0.0f; }

	UFUNCTION(BlueprintNativeEvent, Category = "Wildlife")
	void OnDied(AActor* Killer);
	virtual void OnDied_Implementation(AActor* Killer);

	// What is left of a blow from Causer before hide and armour.
	virtual float HurtFrom(const AActor* /*Causer*/, float Amount) const { return Amount; }
	// Out of health. True = it was knocked down and lives.
	virtual bool GoesDown(AActor* /*Causer*/) { return false; }

	// Species reaction to a threat. Don't call directly -- go through
	// NotifyThreat. The base default (species with no override) picks a
	// role-appropriate state: predators stalk, prey / scavengers go Alert.
	UFUNCTION(BlueprintNativeEvent, Category = "Wildlife")
	void OnThreatDetected(AActor* Threat);
	virtual void OnThreatDetected_Implementation(AActor* Threat);

	// ── Species hooks (server; AQRWildlifeAIController calls them) ──
	// Once per think of an awake animal. True = the species did its own
	// thinking this time and the controller does nothing more.
	virtual bool SpeciesThink(AQRWildlifeAIController& /*Brain*/, float /*Now*/) { return false; }
	// A docile animal that lets this person walk up to it.
	virtual bool ToleratesPerson(const APawn* /*Person*/, bool /*bHurtByThem*/) const { return false; }
	// Hidden from every other animal's senses (burrowed, lying low).
	virtual bool IsConcealed() const { return false; }
	// Damage of the next attack; Base is the controller's AttackDamage.
	virtual float AttackDamageAgainst(const AActor* /*Target*/, float Base) const { return Base; }
	// One of this animal's attacks landed on Target.
	virtual void OnAttackLanded(AActor* /*Target*/) {}

	// Server: move at Scale of its speed for Seconds (a hamstring). The
	// controller ends it.
	void Slow(float Scale, float Seconds);
	void ExpireSlow(double Now);

	// Server: the SightLine, about once a second while it is awake.
	void ShowItself(double Now);

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	// Sizes the capsule from BodyLength/HeightMeters, syncs nav-agent +
	// step height, and (optionally) rescales the mesh to match. Called in
	// BeginPlay on both server and clients so visuals match everywhere.
	void ApplyBodySizing();

	// Placeholder body shown when GetMesh() has no SkeletalMesh assigned
	// (the v15 species classes don't ship a skeletal mesh, so without this
	// a spawned animal is an invisible capsule). An engine basic shape,
	// shape-coded by role: Cube = predator, Cylinder = prey, Sphere =
	// other. Hidden automatically if a real skeletal mesh is present.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wildlife|Visual")
	TObjectPtr<UStaticMeshComponent> FallbackMesh;

	// Generates runtime navmesh tiles around this animal so NavMesh
	// pathing works in the runtime-populated world.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wildlife|AI")
	TObjectPtr<class UNavigationInvokerComponent> NavInvoker;

	// Loads an engine basic-shape mesh into FallbackMesh sized to the body,
	// or hides it if a skeletal mesh is set. Called from BeginPlay.
	void SetupFallbackVisual();

	// Makes the capsule + visible body block ECC_Visibility so weapon
	// traces register hits. Called from BeginPlay (must run after profile
	// registration, otherwise the "Pawn" profile wipes the response).
	void SetupHitCollision();

	// Assigns DefaultBodyMesh into GetMesh() and starts the anim-swap
	// timer when IdleAnim is configured. Runs FIRST in BeginPlay so
	// ApplyBodySizing / SetupFallbackVisual see the real mesh.
	void SetupSkinnedBody();

	// SkinTint and SkinGlow over whichever body shows.
	void PaintBody();

	// 0.15s timer: velocity-driven Idle/Walk/Run single-node swap.
	void TickAnimSwap();
	UPROPERTY(Transient)
	TObjectPtr<UQRWildlifeMotionSet> MotionSet;

public:
	bool HasMotionSet() const { return MotionSet != nullptr; }
protected:

	FTimerHandle AnimSwapTimer;
	TWeakObjectPtr<UAnimSequence> LastPlayedAnim;
	// QRLocomotion::EGait of the last swap, for hysteresis.
	uint8 LastGait = 0;

private:
	// NotifyThreat in progress on this animal. Two species deal damage
	// synchronously from their threat override (SutureWisp filament bind,
	// Shellmaw snap), so damage -> notify -> override -> damage could
	// otherwise recurse between two of them.
	bool bInThreatDispatch = false;

	// Last time damage turned into a NotifyThreat (1 s throttle; stamped
	// before dispatch).
	double LastDamageNotifyTime = -1.0e9;

	bool bDormant = false;

	// Pose, collision and movement of a dead body. Server and clients. One
	// that was dead before this machine saw it lies there already.
	void ShowDeath(bool bLong = false);
	bool bDeathShown = false;
	double NextVoiceAt = 0.0;
	double NextSightAt = 0.0;
	TArray<TWeakObjectPtr<APawn>> SeenBy;
};
