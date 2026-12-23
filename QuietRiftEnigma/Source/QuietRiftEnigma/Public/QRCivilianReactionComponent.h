#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRWorldGenTypes.h"
#include "QRCivilianReactionComponent.generated.h"

class AQRFactionCamp;
class AActor;


/**
 * Reaction state of a civilian when a raid is incoming or active.
 */
UENUM(BlueprintType)
enum class EQRCivilianMode : uint8
{
	Normal     UMETA(DisplayName = "Normal"),
	AlertCalm  UMETA(DisplayName = "Alerted (calm)"),
	Fight      UMETA(DisplayName = "Fight"),
	Flee       UMETA(DisplayName = "Flee"),
	Hide       UMETA(DisplayName = "Hide"),
};


/**
 * Drop on any friendly AQRNPCActor (player-side villagers, traders,
 * researchers) and they react to raiders that reach the colony.
 *
 * Trigger (S4-P5): about once a second the component looks for a live
 * raider (an AQRNPCActor carrying UQRRaidPartyAI) within TriggerRadiusCm.
 * The raid LAUNCH is only a HUD warning now (the camp broadcasts it); the
 * old launch-time check compared the plan's target with each villager,
 * and with raids aimed at other camps it never fired.
 *
 * Choice (S4-P6, user design): morale decides.
 *   • Injured, or morale below FleeMoraleThreshold      → Flee
 *   • Morale at or above FightMoraleThreshold           → Fight: a colonist
 *     with no weapon first runs to the nearest weapon rack with a kit
 *     (AQRArmoryRackActor), takes one, then engages. No rack → Hide.
 *   • Anything in between                               → Hide
 * Morale is per colonist: the colony registry record (seeded from colony
 * morale), a stable temperament offset from the name (±10), +25 for guards.
 * The kit goes back on the rack at stand-down, death or despawn.
 *
 * Places (2026-12-22, AQRDefencePiece): whoever hides goes into the nearest
 * safe room and shuts the door; whoever flees runs to a rally point; both come
 * back when it is over. A kit has one magazine: when that is empty the fighter
 * reloads at the nearest ammunition locker or depot, and with none left uses
 * the gun as a club or hides. Creative worlds count no rounds. A guard on a
 * watch post stays up there. Raiders are looked up in UQRDefenceDirector's
 * list, so nobody searches the world.
 */
UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QUIETRIFTENIGMA_API UQRCivilianReactionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRCivilianReactionComponent();

	// A live raider this close (cm) to me triggers a reaction.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Civilian",
		meta = (ClampMin = "500", ClampMax = "50000"))
	float TriggerRadiusCm = 5000.0f;

	// Morale below this → Flee.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Civilian",
		meta = (ClampMin = "0", ClampMax = "100"))
	float FleeMoraleThreshold = 35.0f;

	// Morale at or above this → Fight (via the weapon rack).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Civilian",
		meta = (ClampMin = "0", ClampMax = "100"))
	float FightMoraleThreshold = 65.0f;

	// Health fraction below this → Flee regardless of morale.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Civilian",
		meta = (ClampMin = "0", ClampMax = "1"))
	float FleeHealthThreshold = 0.40f;

	// Movement speed while fleeing / running to the rack (cm/s).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Civilian",
		meta = (ClampMin = "50", ClampMax = "1000"))
	float FleeSpeed = 400.0f;

	// How far (cm, 2D) a would-be fighter will run for a weapon rack.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Civilian|Fight",
		meta = (ClampMin = "500", ClampMax = "50000"))
	float ArmorySearchRadiusCm = 8000.0f;

	// ── Fight mode ───────────────────────────────────────────────
	// Seconds between shots while in Fight. Civilians are not soldiers —
	// slow, deliberate fire.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Civilian|Fight",
		meta = (ClampMin = "0.3", ClampMax = "10"))
	float FireIntervalSeconds = 1.8f;

	// Max engagement range (cm). Beyond this a fighter with a weapon
	// closes in on the last known raider position.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Civilian|Fight",
		meta = (ClampMin = "500", ClampMax = "10000"))
	float EngageRangeCm = 3000.0f;

	// Damage per landed shot with an own weapon and no rack kit. A real
	// weapon in the hand slot hits ~50% harder; a rack kit uses the
	// rack's KitDamage.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Civilian|Fight",
		meta = (ClampMin = "1", ClampMax = "100"))
	float FightDamage = 10.0f;

	// Hit probability per shot — civilians under stress miss a lot.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Civilian|Fight",
		meta = (ClampMin = "0.05", ClampMax = "1"))
	float FightHitChance = 0.55f;

	UPROPERTY(BlueprintReadOnly, Category = "QR|Civilian|State")
	EQRCivilianMode Mode = EQRCivilianMode::Normal;

	// Towards a safe room or a rally point, not in it yet: doors open for them.
	bool IsRunningForCover() const { return Shelter.IsValid() && !bAtShelter; }

	UFUNCTION(BlueprintCallable, Category = "QR|Civilian")
	void EnterMode(EQRCivilianMode NewMode, FVector ThreatLocation);

	// This colonist's morale as the reaction reads it (0..100).
	UFUNCTION(BlueprintPure, Category = "QR|Civilian")
	float GetMorale() const;

	// Put a checked-out rack kit back (stand-down, death, despawn).
	void ReleaseArmoryKit();
	bool HasRackKit() const { return bHasKit; }
	bool HasWeapon() const { return bHasKit || IsArmed(); }

	// A guard going on watch: a weapon first. True when armed already or
	// nothing is to be had; false with the rack to go to.
	bool ReadyForWatch(FVector& OutRack);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	FVector LastThreatLocation = FVector::ZeroVector;
	float StateTimer = 0.0f;
	float FireCooldown = 0.0f;
	float ScanCooldown = 0.0f;
	float SecondsSinceThreat = 0.0f;
	float BlockedSeconds = 0.0f;

	// Rack this fighter is running to, and the one whose kit it holds.
	TWeakObjectPtr<class AQRArmoryRackActor> TargetRack;
	TWeakObjectPtr<class AQRArmoryRackActor> HeldKitRack;
	bool bHasKit = false;

	class UQRDefenceDirector* Director() const;
	mutable TWeakObjectPtr<class UQRDefenceDirector> Planner;
	bool TakeKit(class AQRArmoryRackActor& Rack);

	double RackSince = -1000.0, RackAsked = -1000.0;   // the walk to a rack before a watch

	// ── Taking cover ──────────────────────────────────
	// The safe room or rally point they make for or are at.
	TWeakObjectPtr<class AQRDefencePiece> Shelter;
	bool  bAtShelter = false;
	float ShelterSeconds = 0.0f;
	bool  bLookedAfter = false;       // had what the place offers, once a stay
	bool  bDrill = false;             // hides for practice (UQRDefenceDirector::CallDrill)
	void  JoinDrill();
	void  ChooseShelter();
	// On the way there or in it. False = there is none; do it the old way.
	bool  TickShelter(float DeltaTime);
	void  LeaveShelter();
	void  LookAfterSelf();
	void  ChangeMorale(float Delta) const;

	// ── Rounds ────────────────────────────────────────
	int32 KitRounds = 0;              // in the kit's magazine and pockets
	FName KitLoad;                    // how those are loaded (QRCartridgeRules.h)
	int32 SinceReload = 0;
	float ReloadLeft = 0.0f;
	bool  bToldDry = false;
	double NextNoise = 0.0;           // world seconds: a burst is one noise to the animals
	TWeakObjectPtr<AActor> RoundsFrom;
	// A gun of their own, or null (a kit, a blade, nothing).
	class UQRItemInstance* OwnGun() const;
	FName RoundsKind() const;
	// Something to shoot with right now; loads what they carry.
	bool  HasRound();
	void  SpendRound();
	// Running for rounds. True while that is what they are doing.
	bool  TickRoundsRun(float DeltaTime);
	bool  Strike(AActor& Target) const;

	// In a gun nest whose gun would fire: that is weapon enough. The gun works
	// by itself while somebody stands at it (AQRDefencePiece::WorkGun).
	bool AtMountedGun() const;

	// Morale / health / weapon → Flee, Hide or Fight.
	void DecideReaction(const FVector& ThreatLocation);

	// Fight, phase 1: run to a rack and take a kit. False while still
	// on the way (or after falling back to Hide).
	bool TickArmoryRun(float DeltaTime);

	// Nearest live raider within range, or null. Refreshes
	// LastThreatLocation when found.
	AActor* AcquireFightTarget(float RangeCm);
	// A hunter from the wild that is their business (QRPressure::MindedCm).
	AActor* NearestBeast(float Stretch = 1.0f) const;
	bool bFromBeast = false;          // what they react to is an animal, not a raid
	// One aimed shot at the target: hit roll, then engine damage so the
	// target's TakeDamage/Survival pipeline resolves it.
	// False when something stands between the fighter and the target (the
	// shot is not taken); true for a shot fired, hit or miss.
	bool FireAtTarget(AActor* Target);
	bool bNoLineOfFire = false;

	bool IsArmed() const;
	float GetHealthFraction() const;
};
