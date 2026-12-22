#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "QRTypes.h"
#include "QRSurvivalRules.h"
#include "QRSurvivalComponent.generated.h"

class UQRItemInstance;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSurvivalStatusChanged, FGameplayTagContainer, ActiveStatuses);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHealthChanged, float, NewHealth);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDeath);

// One active injury record
USTRUCT(BlueprintType)
struct QRSURVIVAL_API FQRInjury
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	EQRInjuryType Type = EQRInjuryType::None;

	UPROPERTY(BlueprintReadOnly)
	EQRInjurySeverity Severity = EQRInjurySeverity::Minor;

	// Remaining duration in game-hours (negative = permanent until treated)
	UPROPERTY(BlueprintReadOnly)
	float RemainingHours = 24.0f;

	// DPS applied to the character per real-second
	UPROPERTY(BlueprintReadOnly)
	float DamagePerSecond = 0.0f;

	// Health per real-second restored if treated correctly
	UPROPERTY(BlueprintReadOnly)
	float HealRateIfTreated = 0.0f;

	// A Toxin that came from food: which poison (QRFood::EPoison), and with it
	// the symptoms. 0 for every other cause.
	UPROPERTY(BlueprintReadOnly)
	uint8 Poison = 0;

	bool operator==(const FQRInjury& Other) const
	{
		return Type == Other.Type && Severity == Other.Severity;
	}
};

// Something swallowed that the body has not felt yet (QRFoodRules.h). Save v16.
USTRUCT()
struct QRSURVIVAL_API FQRMeal
{
	GENERATED_BODY()

	UPROPERTY() FName Food;              // the raw food it came from
	UPROPERTY() uint8 Poison = 0;        // QRFood::EPoison in this world
	// Not poison but one of the sicknesses (QRSick::EKind). Dose is then the
	// load of parasites, or 1 for spoiled and 2 for rotten.
	UPROPERTY() uint8 Sickness = 0;
	UPROPERTY() float Dose = 0.0f;       // mg
	UPROPERTY() float HoursLeft = 0.0f;  // game hours until it is felt
	UPROPERTY() bool  bCooked = false;
	UPROPERTY() bool  bTaste = false;    // a careful tenth of a serving
	UPROPERTY() bool  bGentle = false;   // never more than mildly ill
};

class UQRSurvivalComponent;
// A meal has been felt; the last value is a QRFood::EHarm, for a sickness its
// severity + 1. Heard for every body in every world of this process: check the
// world.
DECLARE_MULTICAST_DELEGATE_ThreeParams(FQRMealFelt, UQRSurvivalComponent& /*Body*/, const FQRMeal& /*Meal*/, uint8 /*Harm*/);

// Manages all survival vitals: health, hunger, thirst, fatigue, temperature, and injuries
UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QRSURVIVAL_API UQRSurvivalComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRSurvivalComponent();

	// ── Config ───────────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float MaxHealth = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float MaxHunger = 100.0f;   // 0 = starving, 100 = full

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float MaxThirst = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float MaxFatigue = 100.0f;  // 100 = fully rested

	// Bar points per real second. Defaults are QRSurvivalRules' per-game-day
	// figures at the 1200 s day: food lasts ~2.6 days, water ~1.3, and a day
	// on your feet costs 40 rest. (The old 0.01 / 0.015 / 0.005 took 8, 5 and
	// 16 game days to empty: no need ever mattered.)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float HungerDrainPerSecond = QRSurvivalRules::HungerPerSecondDefault;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float ThirstDrainPerSecond = QRSurvivalRules::ThirstPerSecondDefault;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float FatigueDrainPerSecond = QRSurvivalRules::FatiguePerSecondDefault;

	// Health regained per real second while fed, watered and free of
	// bleeding, infection and poison. 0 turns natural healing off (NPCs).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config",
		meta = (ClampMin = "0.0"))
	float HealthRegenPerSecond = QRSurvivalRules::RegenPerSecondDefault;

	// Below this hunger %, health starts draining
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float StarvationThreshold = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float DehydrationThreshold = 0.1f;

	// ── Oxygen ─────────────────────────────────
	// Game premise: limited oxygen on the moon surface. Suit/Mask refills
	// Oxygen; consumption is constant when outside breathable air. Pause
	// drain by setting OxygenDrainPerSecond to 0 indoors / in safe zones.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float MaxOxygen = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float OxygenDrainPerSecond = 0.0f; // 0 by default — outdoor zones set this on entry

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float LowOxygenThreshold = 0.30f;  // tag warning fires below this fraction

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float SuffocationThreshold = 0.05f; // health drain starts below this

	// ── Sprint locomotion ──────────────────────
	// Multiplier applied to FatigueDrainPerSecond when the owning character
	// has bIsSprinting==true (read reflectively so non-AQRCharacter owners
	// just behave neutrally). 3x is enough for a noticeable burn without
	// making sprint useless.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config",
		meta = (ClampMin = "1.0", ClampMax = "10.0"))
	float SprintFatigueDrainMultiplier = 3.0f;

	// Fatigue recovered per second while the owner is standing still
	// (horizontal speed under ~10 cm/s). Replaces the drain while idle.
	// Rest() had no caller anywhere, so fatigue used to be a one-way
	// meter: ~5 h of walking left the player permanently exhausted.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config",
		meta = (ClampMin = "0.0"))
	float FatigueIdleRegenPerSecond = 0.05f;

	// Hits below this (post-armour) don't open a Bleeding wound -- a
	// single shotgun pellet or a scratch used to start a 300 s bleed.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config",
		meta = (ClampMin = "0.0"))
	float BleedInjuryMinDamage = 8.0f;

	// Used when an item definition's FoodStats were never authored (all
	// zero). No seeder writes FoodStats yet, so without this every meal
	// restored nothing.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float FallbackFoodCalories = 450.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float FallbackFoodWaterML = 150.0f;

	// Oxygen regained per second whenever OxygenDrainPerSecond is 0
	// (breathable air). Nothing used to refill it at all.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config",
		meta = (ClampMin = "0.0"))
	float OxygenRefillPerSecond = 8.0f;

	// ── Hyperthermia ───────────────────────────
	// Symmetric with the existing hypothermia path (CoreTemperature < 35).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Config")
	float HyperthermiaThreshold = 39.0f;

	// ── Vitals (Replicated) ───────────────────
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Health, Category = "Survival|Vitals")
	float Health = 100.0f;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Hunger, Category = "Survival|Vitals")
	float Hunger = 80.0f;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Thirst, Category = "Survival|Vitals")
	float Thirst = 80.0f;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Fatigue, Category = "Survival|Vitals")
	float Fatigue = 100.0f;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Survival|Vitals")
	float CoreTemperature = 37.0f; // Celsius

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Oxygen, Category = "Survival|Vitals")
	float Oxygen = 100.0f;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Survival|Vitals")
	TArray<FQRInjury> ActiveInjuries;

	// Currently active status tags (e.g. Status.Bleeding, Status.Need.Hungry)
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Survival|Vitals")
	FGameplayTagContainer ActiveStatusTags;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Survival|Vitals")
	bool bIsDead = false;

	// ── Events ───────────────────────────────
	UPROPERTY(BlueprintAssignable, Category = "Survival|Events")
	FOnSurvivalStatusChanged OnStatusChanged;

	UPROPERTY(BlueprintAssignable, Category = "Survival|Events")
	FOnHealthChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Survival|Events")
	FOnDeath OnDeath;

	// ── Interface ────────────────────────────
	// Combat / hazard damage: runs PreDamageFilter (shield), then armour,
	// then may open an injury. DamageCauser is optional; a null causer is
	// treated as unblockable by the owner's filter (DoT zones, falls).
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Survival")
	void ApplyDamage(float Amount, EQRInjuryType InjuryType = EQRInjuryType::None,
		AActor* DamageCauser = nullptr);

	// Internal attrition (starvation, thirst, suffocation, temperature).
	// No armour, no shield, no injury -- body armour must not make you
	// immune to starving.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Survival")
	void DrainHealth(float Amount);

	// Native hook the owning pawn installs (e.g. AQRCharacter's shield +
	// hit feedback). Receives the incoming amount and causer, returns the
	// amount to keep. Not a UPROPERTY; capture weak pointers only.
	TFunction<float(float /*Amount*/, AActor* /*DamageCauser*/)> PreDamageFilter;

	// ── Armour ──────────────────────────────
	// Wear-protection: fraction of incoming damage absorbed by equipped
	// armour, 0..0.95. Stamped by the character whenever clothing changes
	// (head/chest/legs aggregated). ApplyDamage multiplies (1 - this).
	UPROPERTY(BlueprintReadWrite, Replicated, Category = "Survival|Armour",
		meta = (ClampMin = "0", ClampMax = "0.95"))
	float ArmourDamageReduction = 0.0f;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Survival|Armour")
	void SetArmourDamageReduction(float NewValue);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Survival")
	void ApplyHealing(float Amount);

	// Bring a dead survivor back: clears bIsDead, refills health (and the
	// other vitals), wipes injuries + status tags, and broadcasts so the
	// HUD updates. Used by the respawn path so the same pawn is reused
	// (inventory + HUD survive) rather than spawning a fresh one.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Survival")
	void Revive();

	// Applies one serving of FoodItem's nutrition. Does NOT touch the
	// item -- the caller removes one unit (UQRInventoryComponent::
	// ConsumeInstance) when this returns true.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Survival")
	bool ConsumeFood(UQRItemInstance* FoodItem);

	// ── Poison in food (QRFoodRules.h, server) ──
	// ConsumeFood feeds; Swallow carries what else was in it. UQRFoodLore
	// works out the dose, because poison belongs to the world. The body feels
	// a meal after a while; doses of one poison add up and fade over hours.
	void Swallow(const FQRMeal& Meal);

	// mg of one poison (QRFood::EPoison) in the body now, and with every meal
	// of it that is still on the way.
	float PoisonInBody(uint8 Poison, bool bWithMeals = false) const;

	static FQRMealFelt& OnMealFelt();

	// Which food poison this body suffers from (QRFood::EPoison), 0 = none.
	// Replicated with the injuries, so screens may ask.
	uint8 GetFoodPoison() const;

	// For saves: meals on the way, and mg in the body by kind of poison. The
	// first entry is the load of parasites.
	void CaptureFood(TArray<FQRMeal>& OutMeals, TArray<float>& OutInBody) const;
	void RestoreFood(const TArray<FQRMeal>& SavedMeals, const TArray<float>& SavedInBody);

	// ── Sickness (QRSicknessRules.h, server) ────
	// One dose of nullmint, antitoxin, antibiotic or antiparasitic, against
	// everything in this body it helps against, also what is not felt yet.
	// False = it would be wasted. Open wounds and bones are TreatInjury's.
	bool TakeMedicine(FName ItemId, float Heal);

	// Hours the clock skipped. Sleep counts for more than waiting. What a
	// sickness takes in them it takes, so ask SickToll first: somebody it would
	// kill is not let to bed.
	void PassHours(float GameHours, bool bAsleep);
	// What the sicknesses of this body cost in the hours ahead.
	struct FSickToll { float Health = 0.0f, Water = 0.0f, Food = 0.0f, Rest = 0.0f, Hours = 0.0f; };
	FSickToll SickToll(float GameHours, bool bAsleep) const;

	// Poisoned, infected or sick: nothing heals by itself.
	UFUNCTION(BlueprintPure, Category = "Survival")
	bool IsIll() const;

	// What a sickness leaves of a day's work, 1 = well (colonists).
	float GetWorkFactor() const;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Survival")
	void DrinkWater(float WaterML, bool bIsPurified = false);

	// Attempt to spread a disease to survivors within RadiusCm (shared-meal / shared-source contamination).
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Survival")
	void SpreadInfectionNearby(float RadiusCm, EQRInjuryType Type, float Chance);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Survival")
	void Rest(float GameHours);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Survival")
	void AddInjury(EQRInjuryType Type, EQRInjurySeverity Severity);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Survival")
	bool TreatInjury(EQRInjuryType Type, float HealBoost = 0.0f);

	UFUNCTION(BlueprintPure, Category = "Survival")
	bool HasInjury(EQRInjuryType Type) const;

	UFUNCTION(BlueprintPure, Category = "Survival")
	bool IsStarving() const  { return Hunger / MaxHunger < StarvationThreshold; }

	UFUNCTION(BlueprintPure, Category = "Survival")
	bool IsDehydrated() const { return Thirst / MaxThirst < DehydrationThreshold; }

	UFUNCTION(BlueprintPure, Category = "Survival")
	bool IsExhausted() const  { return Fatigue <= 10.0f; }

	UFUNCTION(BlueprintPure, Category = "Survival")
	bool IsLowOxygen() const  { return Oxygen / MaxOxygen < LowOxygenThreshold; }

	UFUNCTION(BlueprintPure, Category = "Survival")
	bool IsSuffocating() const { return Oxygen / MaxOxygen < SuffocationThreshold; }

	UFUNCTION(BlueprintPure, Category = "Survival")
	bool IsOverheating() const { return CoreTemperature > HyperthermiaThreshold; }

	UFUNCTION(BlueprintPure, Category = "Survival")
	float GetHealthPercent() const { return Health / MaxHealth; }

	// Composite movement penalty from injuries + survival state. Returns a
	// multiplier in [0.5, 1.0] — 1.0 = no penalty, 0.5 = halved speed.
	// Fracture: 0.6x. Severe bleeding: 0.85x. Exhausted/Suffocating: 0.7x.
	// Multipliers stack multiplicatively, then clamp to 0.5 floor so the
	// player still has some control even when wrecked.
	UFUNCTION(BlueprintPure, Category = "Survival")
	float GetMovementSpeedMultiplier() const;

	// True when sprint should be denied — exhausted OR suffocating OR
	// severe-fracture. Called by AQRCharacter::CanSprint via reflection.
	UFUNCTION(BlueprintPure, Category = "Survival")
	bool IsSprintBlockedByCondition() const;

	// Refill oxygen — usually called by a respirator / suit when in a
	// pressurized zone, or by triggering an indoor volume.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Survival")
	void RefillOxygen(float Amount);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	void DrainNeeds(float DeltaTime);
	void ApplyNeedDamage(float DeltaTime);
	void TickInjuries(float DeltaTime);
	void PassFood(float GameHours);
	void Feel(const FQRMeal& Meal);
	void FallIll(uint8 Poison, uint8 Harm);
	uint8 FallSick(const FQRMeal& Meal);          // the QRFood::EHarm of it
	bool ClearSickness(EQRInjuryType Type);       // what is on the way; was there anything
	// People of the camp have no hunger of their own, and a meal never kills them.
	bool HasNeeds() const { return HungerDrainPerSecond > 0.0f || ThirstDrainPerSecond > 0.0f; }

	TArray<FQRMeal> Meals;
	float InBody[7] = {};   // mg by QRFood::EPoison; [0] = parasites, 1 makes a person ill
	void TickRegen(float DeltaTime);
	void RefreshStatusTags();
	void TriggerDeath();

	UFUNCTION() void OnRep_Health();
	UFUNCTION() void OnRep_Hunger();
	UFUNCTION() void OnRep_Thirst();
	UFUNCTION() void OnRep_Fatigue();
	UFUNCTION() void OnRep_Oxygen();

	// Reflectively look up the owner's bIsSprinting flag.
	bool QueryOwnerIsSprinting() const;

	// True when the owner is moving horizontally faster than ~10 cm/s.
	bool QueryOwnerIsMoving() const;

	// Damage-per-second + duration for an injury's type and severity.
	static void InitInjury(FQRInjury& Injury);
};
