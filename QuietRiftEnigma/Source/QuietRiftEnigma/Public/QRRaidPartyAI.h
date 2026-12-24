#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRTypes.h"
#include "QRWorldGenTypes.h"
#include "QRDefenceRules.h"
#include "QRRaidPartyAI.generated.h"

class AActor;
class AQRFramePiece;
class UQRDefenceDirector;
class UQRInventoryComponent;
class UQRSurvivalComponent;


/**
 * Raid-party AI state. Drives the tick-based FSM in UQRRaidPartyAI.
 *
 *   Marching — along the route to the store they are after (or to
 *              TargetLocation). Fights whoever they would turn on.
 *   Engage   — attacks the closest valid target. Returns to Marching
 *              when no targets remain.
 *   Retreat  — wounded, called back or done: home to CampOrigin with what is
 *              in the sack. The camp gets both back.
 *   Dead     — killed in combat. Tick disabled.
 *   Breaking — hammering down the wall, door or gate in the way.
 *   Looting  — at a depot, locker or weapon rack, filling the sack.
 *   Holding  — covers the others, or keeps the defenders looking the wrong way.
 */
UENUM(BlueprintType)
enum class EQRRaidPartyState : uint8
{
	Marching UMETA(DisplayName = "Marching"),
	Engage   UMETA(DisplayName = "Engaging"),
	Retreat  UMETA(DisplayName = "Retreating"),
	Dead     UMETA(DisplayName = "Dead"),
	Breaking UMETA(DisplayName = "Breaking in"),
	Looting  UMETA(DisplayName = "Looting"),
	Holding  UMETA(DisplayName = "Holding"),
};


/**
 * Lightweight AI for one raid-party NPC. Drop on any AActor with a
 * UQRSurvivalComponent and the actor will march toward TargetLocation
 * (set by AQRFactionCamp when the raid launches), engage anything it
 * sees, retreat when wounded.
 *
 * UQRDefenceDirector plans the party: who takes, covers, comes in from the
 * side or draws people away, which store and which way in. This component
 * walks, breaks in, loots, shoots and carries (QRDefenceRules.h).
 *
 * Tick-based — no behavior tree asset needed for v1. Real BTs are a
 * follow-on once NavMesh is in place. This component is the bridge
 * between the strategy layer (UQRCampSimComponent decides "send 5
 * soldiers to this location") and physical NPC actors taking that
 * action in the world.
 */
UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QUIETRIFTENIGMA_API UQRRaidPartyAI : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRRaidPartyAI();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Raid")
	FVector TargetLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Raid")
	FVector CampOrigin = FVector::ZeroVector;

	// Source camp id — emitted when this NPC dies so the camp can
	// update its surviving-military count.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Raid")
	FName SourceCampId;

	// The launching camp actor (the movement sweeps ignore it; reports
	// go to its sim without a world scan). Set by AQRFactionCamp.
	UPROPERTY()
	TWeakObjectPtr<AActor> SourceCamp;

	// Which launch this raider belongs to (FQRRaidPlan::RaidSerial): the
	// camp credits a successful raid once per serial, not per returner.
	UPROPERTY(BlueprintReadOnly, Category = "QR|Raid")
	int32 RaidSerial = 0;

	// This raider is the launching camp's leader, out with a big raid. If
	// they die here the camp loses its leader for good
	// (AQRFactionCamp::OnLeaderDied). Set by the camp at spawn.
	UPROPERTY(BlueprintReadOnly, Category = "QR|Raid")
	bool bCampLeader = false;

	// At home and with no quarrel (UQRCampPeople): looks for nobody until hurt.
	bool bPeaceful = false;
	// Fires from afar without being on a raid.
	bool bMarksman = false;
	// Somebody at peace was struck by a player.
	TFunction<void(AActor*)> Crossed;
	// The one in charge of a post or a garrison.
	bool bCommands = false;
	// Whose people these are, when they are out on no raid (a camp's id).
	FName Serves;
	// Hurt and alone, they have made up their mind once (UQRCaptiveDirector).
	bool bThought = false;
	// They put the gun down: whoever posted them has one less.
	TFunction<void()> GaveUp;
	// Out of the fight for good, without dying. The body goes right after.
	void StepDown();

	// 2D distance from CampOrigin that counts as "home" on retreat. Set
	// by the camp to clear its mesh (the old 300 cm sat inside it).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Raid")
	float HomeArriveRadiusCm = 300.0f;

	// March / engage / retreat speeds (cm/s).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Raid|Movement",
		meta = (ClampMin = "50", ClampMax = "1000"))
	float MarchSpeed = 220.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Raid|Movement",
		meta = (ClampMin = "50", ClampMax = "1500"))
	float EngageSpeed = 320.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Raid|Combat",
		meta = (ClampMin = "100", ClampMax = "10000"))
	float PerceptionRadius = 1500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Raid|Combat",
		meta = (ClampMin = "50", ClampMax = "1000"))
	float AttackRadius = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Raid|Combat",
		meta = (ClampMin = "0", ClampMax = "500"))
	float AttackDamage = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Raid|Combat",
		meta = (ClampMin = "0.2", ClampMax = "10"))
	float AttackInterval = 1.5f;

	// Below this fraction of MaxHealth, the NPC retreats.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Raid|Combat",
		meta = (ClampMin = "0", ClampMax = "1"))
	float RetreatHealthFrac = 0.30f;

	UPROPERTY(BlueprintReadOnly, Category = "QR|Raid|State")
	EQRRaidPartyState State = EQRRaidPartyState::Marching;

	UPROPERTY(BlueprintReadOnly, Category = "QR|Raid|State")
	EQRRaidExperienceTier ExperienceTier = EQRRaidExperienceTier::Competent;

	// ── The plan (UQRDefenceDirector) ─────────────────────
	QRDefence::Part Part = QRDefence::Part::Cover;
	QRDefence::Goal Goal = QRDefence::Goal::None;
	TWeakObjectPtr<AActor> Store;      // the depot, locker or rack
	TArray<FVector> Route;             // where to go, one after the other
	TArray<FVector> WayOut;            // out of the house: inside, outside
	bool  bInside = false;             // came through that way
	bool  bClimbed = false;            // took the stairs; WayOut leads down them first
	bool  bByOpenWay = false;          // and nothing had to be broken for it
	int32 StoresTried = 0;

	static QRDefence::Tier TierOf(EQRRaidExperienceTier Tier) { return static_cast<QRDefence::Tier>(static_cast<uint8>(Tier)); }
	// Out on a raid. A guard at a post of the capital is not.
	bool IsRaiding() const { return RaidSerial > 0; }
	// Whom they are after now.
	AActor* Foe() const { return CurrentTarget.Get(); }
	// Turn on whoever did it, as when hit: a shout, or the owner's own filter.
	void HurtBy(AActor* Causer) { NoteHurtBy(Causer); }
	// Somebody who would do ours harm: raiders and foreign guards, but not the
	// guards of a camp that leaves us alone.
	static bool IsFoe(const AActor& Who);
	bool IsLaden() const { return SackKg() > 0.0f; }
	float SackKg() const;
	// Still up, still after goods and with an empty sack.
	bool WantsGoods() const;
	UQRInventoryComponent* OpenSack();
	const UQRInventoryComponent* GetSack() const { return Sack; }
	void StartRoute();
	// Called back: home, with what they have.
	void SendHome();
	// Out of time: off the field. What they carried stays where they stood.
	void TakeOffField();

	// Restamp speeds / perception / damage / retreat threshold from the
	// experience ladder. Inexperienced -> loud, panicky, soft hits.
	// Competent -> baseline. Veteran -> wide perception, faster march,
	// holds longer before retreat. Fanatic -> won't retreat.
	UFUNCTION(BlueprintCallable, Category = "QR|Raid")
	void ApplyExperienceTier(EQRRaidExperienceTier Tier);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	// Owner died: state -> Dead, tick off, the loss reported once.
	void NotifyOwnerDied();

protected:
	virtual void BeginPlay() override;

	// A raider removed without reporting (load wipe, level change) hands
	// its soldier back to the camp, so DeployedMilitary can't leak.
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	TWeakObjectPtr<AActor> CurrentTarget;
	float AttackTimer = 0.0f;
	float StateTimer  = 0.0f;

	// Raid accounting: reported once (death or return), and whether this
	// raider landed a hit (a raid that hurt nobody isn't a success).
	bool bReported    = false;
	bool bDealtDamage = false;

	// No-progress / no-hit timers so a raid always ends (S4-P7, M4).
	float BlockedSeconds  = 0.0f;
	float SecondsSinceHit = 0.0f;

	// Hurt from out of sight (a rifle across the valley): go after whoever
	// did it until this world time, instead of marching on as if nothing
	// happened. Installed as the owner's survival damage filter.
	void NoteHurtBy(AActor* Causer);
	double AggroUntil = 0.0;
	float ThinkTimer = 0.5f;
	bool bHurtHooked = false;

	class UQRCampSimComponent* FindSourceSim() const;
	void ReportReturnedAndDespawn();

	void SetState(EQRRaidPartyState NewState);

	bool MoveToward(const FVector& Destination, float Speed, float DeltaTime);
	bool ShouldRetreat() const;

	// One state each.
	void March(float DeltaTime);
	void Fight(float DeltaTime);
	void GoOnHome(float DeltaTime);
	void BreakIn(float DeltaTime);
	void TakeGoods();
	void Hold(float DeltaTime);

	UQRDefenceDirector* Director() const;
	// Whom to turn on now, looked up three times a second.
	AActor* LookForFight();
	bool AtStore() const;
	// On the floor their store stands on, not under it or over it.
	bool OnItsFloor(const AActor& Shelf) const;
	// Stairs lead on from here to that place.
	bool StairsTo(const FVector& There) const;
	// Something is in the way: a wall to break, or a rock to walk round.
	// True when neither helped for a while.
	bool Hindered(const FVector& Aim, float DeltaTime);
	AQRFramePiece* PieceAhead(const FVector& Aim) const;
	// This way leads nowhere: another store, or home.
	void GiveUpHere();
	void GoHome();
	void LetGoOf(AActor* Target);
	bool ShootAt(AActor& Target, bool bOnPost);
	void SwingArm() const;
	void FaceTo(const FVector& At) const;
	float Pace() const;
	void DropSack();

	UPROPERTY() TObjectPtr<UQRInventoryComponent> Sack;
	mutable TWeakObjectPtr<UQRDefenceDirector> Planner;
	TWeakObjectPtr<AQRFramePiece> Wall;
	TWeakObjectPtr<AActor> Shunned;    // could not be got at: leave them alone
	double ShunUntil = 0.0;
	float DetourLeft = 0.0f;   // seconds they may still look for a way round a rock
	float LookTimer = 0.0f;
	float ShotTimer = 0.0f;
	float BreakSeconds = 0.0f;
	float HeldSeconds = 0.0f;
	int32 Detours = 0;
	int32 RouteLeg = 0;
	int32 HomeLeg = 0;
	bool bHomeward = false;            // broke off to hammer on the way back
};
