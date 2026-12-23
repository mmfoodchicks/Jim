#include "QRSurvivalComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRFoodRules.h"
#include "QRSicknessRules.h"
#include "QRGameplayTags.h"
#include "QRCoreSettings.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Net/UnrealNetwork.h"
#include "UObject/UnrealType.h"

namespace QRSurvivalFood
{
	// From the project's day length, so lengths stay right if that is tuned.
	static float SecondsPerHour()
	{
		const UQRCoreSettings* S = GetDefault<UQRCoreSettings>();
		return ((S && S->DayLengthSeconds > 0.0f) ? S->DayLengthSeconds : 1200.0f) / 24.0f;
	}
	static float GameHours(float Seconds) { return Seconds / SecondsPerHour(); }

	static QRSick::EKind KindOf(EQRInjuryType Type)
	{
		return Type == EQRInjuryType::Illness ? QRSick::EKind::Queasy : Type == EQRInjuryType::Parasites ? QRSick::EKind::Worms
			: Type == EQRInjuryType::FoodSickness ? QRSick::EKind::BadFood : Type == EQRInjuryType::Fever ? QRSick::EKind::Fever : QRSick::EKind::None;
	}

	static EQRInjuryType TypeOf(QRSick::EKind Kind)
	{
		return Kind == QRSick::EKind::Queasy ? EQRInjuryType::Illness : Kind == QRSick::EKind::Worms ? EQRInjuryType::Parasites
			: Kind == QRSick::EKind::BadFood ? EQRInjuryType::FoodSickness : Kind == QRSick::EKind::Fever ? EQRInjuryType::Fever : EQRInjuryType::None;
	}

	// Came with food or water, so it has symptoms besides the damage.
	static bool FromFood(const FQRInjury& Injury) { return Injury.Poison != 0 || KindOf(Injury.Type) != QRSick::EKind::None; }

	// What a poisoning or a sickness does; nothing for other causes.
	static QRFood::FSymptom SymptomOf(const FQRInjury& Injury)
	{
		const int32 Severity = static_cast<int32>(Injury.Severity);
		const QRSick::EKind Kind = KindOf(Injury.Type);
		if (Kind != QRSick::EKind::None) return QRSick::SymptomOf(Kind, Severity);
		return QRFood::SymptomOf(Injury.Type == EQRInjuryType::Toxin ? static_cast<QRFood::EPoison>(Injury.Poison) : QRFood::EPoison::None,
			static_cast<QRFood::EHarm>(Severity + 1));
	}

	// Hours a sickness still runs in the hours ahead; asleep it is over sooner.
	static float SleepWorth(const FQRInjury& Injury, bool bAsleep) { return bAsleep ? FMath::Max(1.0f, QRSick::RestCounts(KindOf(Injury.Type))) : 1.0f; }
	static float HoursIn(const FQRInjury& Injury, float Ahead, bool bAsleep)
	{
		return FMath::Clamp(Injury.RemainingHours / SleepWorth(Injury, bAsleep), 0.0f, Ahead);
	}
}

UQRSurvivalComponent::UQRSurvivalComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 1.0f;
	SetIsReplicatedByDefault(true);
}

void UQRSurvivalComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQRSurvivalComponent, Health);
	DOREPLIFETIME(UQRSurvivalComponent, ArmourDamageReduction);
	DOREPLIFETIME(UQRSurvivalComponent, Hunger);
	DOREPLIFETIME(UQRSurvivalComponent, Thirst);
	DOREPLIFETIME(UQRSurvivalComponent, Fatigue);
	DOREPLIFETIME(UQRSurvivalComponent, CoreTemperature);
	DOREPLIFETIME(UQRSurvivalComponent, Oxygen);
	DOREPLIFETIME(UQRSurvivalComponent, ActiveInjuries);
	DOREPLIFETIME(UQRSurvivalComponent, ActiveStatusTags);
	DOREPLIFETIME(UQRSurvivalComponent, bIsDead);
}

void UQRSurvivalComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!GetOwner()->HasAuthority() || bIsDead) return;

	DrainNeeds(DeltaTime);
	ApplyNeedDamage(DeltaTime);
	TickInjuries(DeltaTime);
	if (!bIsDead) PassFood(QRSurvivalFood::GameHours(DeltaTime));
	if (!bIsDead) TickRegen(DeltaTime);
	RefreshStatusTags();
}

void UQRSurvivalComponent::DrainNeeds(float DeltaTime)
{
	Hunger  = FMath::Max(0.0f, Hunger  - HungerDrainPerSecond  * DeltaTime);
	Thirst  = FMath::Max(0.0f, Thirst  - ThirstDrainPerSecond  * DeltaTime);

	// Sprint burns fatigue faster — multiplier read from config so designers
	// can retune without code changes. Owner state is reflected (we don't
	// hard-link to AQRCharacter so any sprinting subclass works).
	// Standing still recovers fatigue (replaces the drain); moving drains
	// it, x3 only while actually sprinting -- bIsSprinting stays true with
	// Shift held at a standstill, so it's gated on speed too.
	if (!QueryOwnerIsMoving())
	{
		Fatigue = FMath::Min(MaxFatigue, Fatigue + FatigueIdleRegenPerSecond * DeltaTime);
	}
	else
	{
		const float FatigueMult = QueryOwnerIsSprinting() ? SprintFatigueDrainMultiplier : 1.0f;
		Fatigue = FMath::Max(0.0f, Fatigue - FatigueDrainPerSecond * FatigueMult * DeltaTime);
	}

	// Oxygen drains in environments that have OxygenDrainPerSecond > 0.
	// Triggers / volumes / suit gear should set this on entry/exit.
	if (OxygenDrainPerSecond > 0.0f)
	{
		Oxygen = FMath::Max(0.0f, Oxygen - OxygenDrainPerSecond * DeltaTime);
	}
	else if (Oxygen < MaxOxygen)
	{
		Oxygen = FMath::Min(MaxOxygen, Oxygen + OxygenRefillPerSecond * DeltaTime);
	}
}

void UQRSurvivalComponent::ApplyNeedDamage(float DeltaTime)
{
	float Dmg = QRSurvivalRules::NeedDamagePerSecond(IsStarving(), IsDehydrated(), IsExhausted()) * DeltaTime;

	// Hypothermia (cold)
	if (CoreTemperature < 35.0f)
		Dmg += (35.0f - CoreTemperature) * 0.1f * DeltaTime;

	// Hyperthermia (hot) — symmetric. Scales with how far over the threshold.
	if (CoreTemperature > HyperthermiaThreshold)
		Dmg += (CoreTemperature - HyperthermiaThreshold) * 0.1f * DeltaTime;

	// Suffocation — sharp damage curve, kills fast when oxygen is critical.
	if (IsSuffocating())
		Dmg += 2.0f * DeltaTime;

	if (Dmg > 0.0f) DrainHealth(Dmg);
}

void UQRSurvivalComponent::TickInjuries(float DeltaTime)
{
	const float HoursElapsed = QRSurvivalFood::GameHours(DeltaTime);

	const float HealthBefore = Health;
	for (int32 i = ActiveInjuries.Num() - 1; i >= 0; --i)
	{
		FQRInjury& Inj = ActiveInjuries[i];
		const bool bFromFood = QRSurvivalFood::FromFood(Inj);
		if (Inj.DamagePerSecond > 0.0f)
		{
			const float Least = bFromFood && !HasNeeds() ? FMath::Min(Health, QRSick::BedriddenHealth) : 0.0f;
			Health = FMath::Max(Least, Health - Inj.DamagePerSecond * DeltaTime);
		}
		if (bFromFood && HasNeeds())
		{
			const QRFood::FSymptom Sick = QRSurvivalFood::SymptomOf(Inj);
			Thirst  = FMath::Max(0.0f, Thirst  - Sick.Water * HoursElapsed);
			Hunger  = FMath::Max(0.0f, Hunger  - Sick.Food  * HoursElapsed);
			Fatigue = FMath::Max(0.0f, Fatigue - Sick.Rest  * HoursElapsed);
		}

		if (Inj.RemainingHours > 0.0f)
		{
			Inj.RemainingHours -= HoursElapsed;
			if (Inj.RemainingHours <= 0.0f)
				ActiveInjuries.RemoveAt(i);
		}
	}

	// Wound damage never told anyone: low-health listeners only heard hits.
	if (Health != HealthBefore) OnHealthChanged.Broadcast(Health);
	if (Health <= 0.0f && !bIsDead) TriggerDeath();
}

void UQRSurvivalComponent::TickRegen(float DeltaTime)
{
	if (HealthRegenPerSecond <= 0.0f || Health >= MaxHealth) return;
	const bool bWoundOrSick = HasInjury(EQRInjuryType::Bleeding) || IsIll();
	if (!QRSurvivalRules::CanRegen(Hunger / MaxHunger, Thirst / MaxThirst, bWoundOrSick)) return;
	Health = FMath::Min(MaxHealth, Health + HealthRegenPerSecond * DeltaTime);
	OnHealthChanged.Broadcast(Health);
}

void UQRSurvivalComponent::RefreshStatusTags()
{
	FGameplayTagContainer NewTags;

	if (IsStarving())   NewTags.AddTag(QRGameplayTags::Status_Starving);
	else if (Hunger / MaxHunger < 0.35f) NewTags.AddTag(QRGameplayTags::Status_Hungry);

	if (IsDehydrated()) NewTags.AddTag(QRGameplayTags::Status_Dehydrated);
	else if (Thirst / MaxThirst < 0.35f) NewTags.AddTag(QRGameplayTags::Status_Thirsty);

	if (IsExhausted())  NewTags.AddTag(QRGameplayTags::Status_Exhausted);
	if (CoreTemperature < 35.0f) NewTags.AddTag(QRGameplayTags::Status_Hypothermia);
	if (IsOverheating()) NewTags.AddTag(QRGameplayTags::Status_Hyperthermia);

	if (IsSuffocating()) NewTags.AddTag(QRGameplayTags::Status_Suffocating);
	else if (IsLowOxygen()) NewTags.AddTag(QRGameplayTags::Status_LowOxygen);

	for (const FQRInjury& Inj : ActiveInjuries)
	{
		switch (Inj.Type)
		{
		case EQRInjuryType::Bleeding:   NewTags.AddTag(QRGameplayTags::Status_Bleeding);   break;
		case EQRInjuryType::Fracture:   NewTags.AddTag(QRGameplayTags::Status_Fracture);   break;
		case EQRInjuryType::Infection:  NewTags.AddTag(QRGameplayTags::Status_Infection);  break;
		case EQRInjuryType::Concussion: NewTags.AddTag(QRGameplayTags::Status_Concussion); break;
		case EQRInjuryType::Toxin:      NewTags.AddTag(QRGameplayTags::Status_Toxin);      break;
		default: break;
		}
	}

	if (NewTags != ActiveStatusTags)
	{
		ActiveStatusTags = NewTags;
		OnStatusChanged.Broadcast(ActiveStatusTags);
	}
}

void UQRSurvivalComponent::SetArmourDamageReduction(float NewValue)
{
	ArmourDamageReduction = FMath::Clamp(NewValue, 0.0f, 0.95f);
}

void UQRSurvivalComponent::ApplyDamage(float Amount, EQRInjuryType InjuryType, AActor* DamageCauser)
{
	if (bIsDead || Amount <= 0.0f) return;

	// Owner hook first (shield block + hit feedback). Every damage source
	// funnels through here, so a raised shield now stops raider and NPC
	// hits too -- it used to live only in AQRCharacter::TakeDamage.
	if (PreDamageFilter)
	{
		Amount = PreDamageFilter(Amount, DamageCauser);
		if (Amount <= 0.0f) return;
	}

	// Armour mitigates what's left.
	Amount *= (1.0f - FMath::Clamp(ArmourDamageReduction, 0.0f, 0.95f));
	Health = FMath::Max(0.0f, Health - Amount);
	OnHealthChanged.Broadcast(Health);

	if (InjuryType != EQRInjuryType::None &&
		(InjuryType != EQRInjuryType::Bleeding || Amount >= BleedInjuryMinDamage))
	{
		AddInjury(InjuryType, Amount > 40.0f ? EQRInjurySeverity::Severe
			: Amount > 20.0f ? EQRInjurySeverity::Moderate : EQRInjurySeverity::Minor);
	}

	if (Health <= 0.0f) TriggerDeath();
}

void UQRSurvivalComponent::DrainHealth(float Amount)
{
	if (bIsDead || Amount <= 0.0f) return;
	Health = FMath::Max(0.0f, Health - Amount);
	OnHealthChanged.Broadcast(Health);
	if (Health <= 0.0f) TriggerDeath();
}

void UQRSurvivalComponent::ApplyHealing(float Amount)
{
	if (bIsDead || Amount <= 0.0f) return;
	Health = FMath::Min(MaxHealth, Health + Amount);
	OnHealthChanged.Broadcast(Health);
}

void UQRSurvivalComponent::Revive()
{
	bIsDead = false;
	Health  = MaxHealth;
	// Not refilled: dying used to be the quickest meal in the game.
	Hunger  = QRSurvivalRules::ReviveNeed(Hunger, MaxHunger);
	Thirst  = QRSurvivalRules::ReviveNeed(Thirst, MaxThirst);
	Fatigue = MaxFatigue;
	Oxygen  = MaxOxygen;
	CoreTemperature = 37.0f;
	ActiveInjuries.Empty();
	RestoreFood({}, {});
	ActiveStatusTags = FGameplayTagContainer();
	OnHealthChanged.Broadcast(Health);
	OnStatusChanged.Broadcast(ActiveStatusTags);
}

bool UQRSurvivalComponent::ConsumeFood(UQRItemInstance* FoodItem)
{
	if (!FoodItem || !FoodItem->Definition) return false;
	if (FoodItem->Quantity <= 0) return false;  // prevent multi-consume exploit on same instance

	const FQRFoodStats& Stats  = FoodItem->Definition->FoodStats;
	const UQRItemDefinition* Def = FoodItem->Definition;

	// Cooked or sealed: the body gets the full count out of it. What poison a
	// food carries is not decided here (Swallow).
	const bool bIsSafe = FoodItem->EdibilityState == EQREdibilityState::Safe
		|| FoodItem->EdibilityState == EQREdibilityState::Researched || FoodItem->IsSealed();

	float Cals    = bIsSafe ? Stats.CaloriesCooked : Stats.CaloriesRaw;
	float WaterML = Stats.WaterContentML;
	// Authored FoodStats win. A definition with none (all zero, or the
	// item catalog's one generic guess of 120 / 220 / 30) takes the per-id
	// serving from QRSurvivalRules, and only then a generic one.
	const bool bBlank   = Stats.CaloriesRaw <= 0.0f && Stats.CaloriesCooked <= 0.0f && Stats.WaterContentML <= 0.0f;
	const bool bGeneric = Stats.CaloriesRaw == 120.0f && Stats.CaloriesCooked == 220.0f && Stats.WaterContentML == 30.0f;
	if (bBlank || bGeneric)
	{
		const QRSurvivalRules::FFood Known =
			QRSurvivalRules::FoodFor(TCHAR_TO_ANSI(*Def->ItemId.ToString().ToUpper()));
		if (Known.bKnown)
		{
			Cals    = bIsSafe ? Known.CaloriesCooked : Known.CaloriesRaw;
			WaterML = Known.WaterML;
		}
		else if (bBlank)
		{
			Cals    = bIsSafe ? FallbackFoodCalories : FallbackFoodCalories * 0.6f;
			WaterML = FallbackFoodWaterML;
		}
	}

	const UQRCoreSettings* Core = GetDefault<UQRCoreSettings>();
	const float DailyCal   = (Core && Core->BaseDailyCalorieNeed > 0.0f) ? Core->BaseDailyCalorieNeed : 2200.0f;
	const float DailyWater = (Core && Core->BaseDailyWaterNeedML > 0.0f) ? Core->BaseDailyWaterNeedML : 2500.0f;
	Hunger = FMath::Min(MaxHunger, Hunger + (Cals / DailyCal) * MaxHunger);
	Thirst = FMath::Min(MaxThirst, Thirst + (WaterML / DailyWater) * MaxThirst);

	// Food gone off fills the stomach like any other. The bill comes a few
	// hours later, whatever it was and whoever eats it.
	const int32 Rot = QRSick::SpoiledSeverity(FoodItem->SpoilProgress);
	if (Rot >= 0)
	{
		FQRMeal Bad;
		Bad.Food      = Def->ItemId;
		Bad.Sickness  = static_cast<uint8>(QRSick::EKind::BadFood);
		Bad.Dose      = static_cast<float>(Rot + 1);
		Bad.HoursLeft = QRSick::FeltAfter(QRSick::EKind::BadFood);
		Swallow(Bad);
	}

	// The caller removes the eaten unit (ConsumeInstance) -- decrementing
	// here left a zero-quantity ghost stack in the hand/grid.
	return true;
}

void UQRSurvivalComponent::SpreadInfectionNearby(float RadiusCm, EQRInjuryType Type, float Chance)
{
	AActor* Owner = GetOwner();
	if (!Owner) return;

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(NAME_None, /*bTraceComplex=*/false, Owner);
	Owner->GetWorld()->OverlapMultiByObjectType(
		Overlaps,
		Owner->GetActorLocation(),
		FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(RadiusCm),
		Params
	);

	for (const FOverlapResult& Hit : Overlaps)
	{
		AActor* Other = Hit.GetActor();
		if (!Other) continue;
		UQRSurvivalComponent* OtherSurv = Other->FindComponentByClass<UQRSurvivalComponent>();
		if (!OtherSurv || OtherSurv->bIsDead) continue;
		if (FMath::FRand() < Chance)
			OtherSurv->AddInjury(Type, EQRInjurySeverity::Minor);
	}
}

void UQRSurvivalComponent::DrinkWater(float WaterML, bool bIsPurified)
{
	const UQRCoreSettings* Core = GetDefault<UQRCoreSettings>();
	const float DailyWater = (Core && Core->BaseDailyWaterNeedML > 0.0f) ? Core->BaseDailyWaterNeedML : 2500.0f;
	const float TakenML = FMath::Min(WaterML, (MaxThirst - Thirst) / MaxThirst * DailyWater);
	Thirst = FMath::Min(MaxThirst, Thirst + (WaterML / DailyWater) * MaxThirst);

	if (bIsPurified)
	{
		// Clean water is half the cure, as far as the body still takes it.
		for (int32 Index = ActiveInjuries.Num() - 1; Index >= 0; --Index)
		{
			FQRInjury& Ill = ActiveInjuries[Index];
			const float Sooner = QRSick::WaterCounts(QRSurvivalFood::KindOf(Ill.Type), TakenML);
			if (Sooner <= 0.0f) continue;
			Ill.RemainingHours -= Sooner;
			if (Ill.RemainingHours <= 0.0f) ActiveInjuries.RemoveAt(Index);
		}
	}
	else if (FMath::FRand() < QRSurvivalRules::RawWaterSickChance)
	{
		FQRMeal Sip;
		Sip.Sickness  = static_cast<uint8>(QRSick::EKind::Queasy);
		Sip.Dose      = 1.0f;
		Sip.HoursLeft = QRSick::FeltAfter(QRSick::EKind::Queasy);
		// A long drink is several gulps: one illness is on the way, not three.
		if (!Meals.ContainsByPredicate([&Sip](const FQRMeal& Meal) { return Meal.Sickness == Sip.Sickness; })) Swallow(Sip);
	}
}

void UQRSurvivalComponent::Rest(float GameHours)
{
	Fatigue = FMath::Min(MaxFatigue, Fatigue + GameHours * 12.5f);
	if (bIsDead || GameHours <= 0.0f) return;
	// Nothing heals while a sickness runs, asleep as little as awake.
	const float Well = GameHours - SickToll(GameHours, /*bAsleep*/ true).Hours;
	PassHours(GameHours, /*bAsleep*/ true);
	if (Well > 0.0f) ApplyHealing(Well * QRSurvivalRules::SleepHealPerHour);
}

void UQRSurvivalComponent::AddInjury(EQRInjuryType Type, EQRInjurySeverity Severity)
{
	// Don't stack same injury type
	for (FQRInjury& Existing : ActiveInjuries)
	{
		if (Existing.Type == Type)
		{
			// A worse wound of the same kind takes the worse wound's rate
			// and duration -- it used to keep the Minor 0.1/s forever.
			if (Severity > Existing.Severity)
			{
				Existing.Severity = Severity;
				InitInjury(Existing);
			}
			return;
		}
	}

	FQRInjury New;
	New.Type     = Type;
	New.Severity = Severity;
	InitInjury(New);
	ActiveInjuries.Add(New);
}

void UQRSurvivalComponent::InitInjury(FQRInjury& Inj)
{
	if (QRSurvivalFood::KindOf(Inj.Type) != QRSick::EKind::None)
	{
		const QRFood::FSymptom Sick = QRSurvivalFood::SymptomOf(Inj);
		Inj.DamagePerSecond = Sick.Health;
		Inj.RemainingHours  = Sick.Hours;
		Inj.Poison          = 0;
		return;
	}

	// A fracture used to be permanent until a splint that no item provided;
	// every injury now runs its course, and treatment ends it at once.
	QRSurvivalRules::EKind Kind = QRSurvivalRules::EKind::Other;
	switch (Inj.Type)
	{
	case EQRInjuryType::Bleeding:   Kind = QRSurvivalRules::EKind::Bleeding;   break;
	case EQRInjuryType::Infection:  Kind = QRSurvivalRules::EKind::Infection;  break;
	case EQRInjuryType::Toxin:      Kind = QRSurvivalRules::EKind::Toxin;      break;
	case EQRInjuryType::Fracture:   Kind = QRSurvivalRules::EKind::Fracture;   break;
	case EQRInjuryType::Concussion: Kind = QRSurvivalRules::EKind::Concussion; break;
	default: break;
	}
	const QRSurvivalRules::FInjuryRule Rule = QRSurvivalRules::InjuryRule(Kind, static_cast<int>(Inj.Severity));
	Inj.DamagePerSecond = Rule.DamagePerSecond;
	Inj.RemainingHours  = Rule.GameHours;
	Inj.Poison          = 0;   // FallIll names the poison when it was food
}

bool UQRSurvivalComponent::TreatInjury(EQRInjuryType Type, float HealBoost)
{
	for (int32 i = 0; i < ActiveInjuries.Num(); ++i)
	{
		if (ActiveInjuries[i].Type == Type)
		{
			ActiveInjuries.RemoveAt(i);
			// The cure clears the body too, or the next bite would bring it back.
			if (Type == EQRInjuryType::Toxin) for (int32 Kind = 1; Kind <= QRFood::Kinds; ++Kind) InBody[Kind] = 0.0f;
			ClearSickness(Type);
			if (HealBoost > 0.0f) ApplyHealing(HealBoost);
			return true;
		}
	}
	return false;
}

bool UQRSurvivalComponent::HasInjury(EQRInjuryType Type) const
{
	for (const FQRInjury& Inj : ActiveInjuries)
	{
		if (Inj.Type == Type) return true;
	}
	return false;
}

void UQRSurvivalComponent::TriggerDeath()
{
	bIsDead = true;
	Health  = 0.0f;
	ActiveInjuries.Empty();
	RestoreFood({}, {});
	OnDeath.Broadcast();
}

void UQRSurvivalComponent::OnRep_Health()  { OnHealthChanged.Broadcast(Health); }
void UQRSurvivalComponent::OnRep_Hunger()  {}
void UQRSurvivalComponent::OnRep_Thirst()  {}
void UQRSurvivalComponent::OnRep_Fatigue() {}
void UQRSurvivalComponent::OnRep_Oxygen()  {}

void UQRSurvivalComponent::RefillOxygen(float Amount)
{
	if (bIsDead || Amount <= 0.0f) return;
	Oxygen = FMath::Min(MaxOxygen, Oxygen + Amount);
}

float UQRSurvivalComponent::GetMovementSpeedMultiplier() const
{
	float Mult = 1.0f;
	// Fracture is the big mover — broken leg means slowed for sure.
	for (const FQRInjury& Inj : ActiveInjuries)
	{
		if (Inj.Type == EQRInjuryType::Fracture)
		{
			Mult *= (Inj.Severity >= EQRInjurySeverity::Severe) ? 0.55f : 0.75f;
		}
		else if (Inj.Type == EQRInjuryType::Bleeding && Inj.Severity >= EQRInjurySeverity::Severe)
		{
			Mult *= 0.85f;
		}
		else if (QRSurvivalFood::FromFood(Inj))
		{
			Mult *= QRSurvivalFood::SymptomOf(Inj).Speed;
		}
	}
	if (IsExhausted())  Mult *= 0.75f;
	if (IsSuffocating()) Mult *= 0.7f;
	return FMath::Max(0.5f, Mult); // floor so player always has some agency
}

bool UQRSurvivalComponent::IsSprintBlockedByCondition() const
{
	if (IsExhausted())   return true;
	if (IsSuffocating()) return true;
	for (const FQRInjury& Inj : ActiveInjuries)
	{
		if (Inj.Type == EQRInjuryType::Fracture &&
		    Inj.Severity >= EQRInjurySeverity::Severe) return true;
		if (QRSurvivalFood::FromFood(Inj) && QRSurvivalFood::SymptomOf(Inj).bNoRunning) return true;
	}
	return false;
}

// ── Poison in food ───────────────────────────────────────────────

FQRMealFelt& UQRSurvivalComponent::OnMealFelt()
{
	static FQRMealFelt Event;
	return Event;
}

void UQRSurvivalComponent::Swallow(const FQRMeal& Meal)
{
	if (bIsDead || !GetOwner() || !GetOwner()->HasAuthority()) return;
	Meals.Add(Meal);
}

float UQRSurvivalComponent::PoisonInBody(uint8 Poison, bool bWithMeals) const
{
	static_assert(UE_ARRAY_COUNT(InBody) == QRFood::Kinds + 1, "one entry for each kind of poison");
	if (Poison == 0 || Poison > QRFood::Kinds) return 0.0f;
	float Mg = InBody[Poison];
	if (bWithMeals)
	{
		for (const FQRMeal& Meal : Meals)
			if (Meal.Poison == Poison) Mg = QRFood::AfterDose(Mg, Meal.Dose, Meal.bGentle);
	}
	return Mg;
}

uint8 UQRSurvivalComponent::GetFoodPoison() const
{
	for (const FQRInjury& Injury : ActiveInjuries)
		if (Injury.Type == EQRInjuryType::Toxin) return Injury.Poison;
	return 0;
}

void UQRSurvivalComponent::PassFood(float GameHours)
{
	InBody[0] = QRSick::WormsAfter(InBody[0], GameHours);
	for (int32 Kind = 1; Kind <= QRFood::Kinds; ++Kind)
		if (InBody[Kind] > 0.0f) InBody[Kind] = QRFood::AfterHours(InBody[Kind], GameHours);
	for (FQRMeal& Meal : Meals) Meal.HoursLeft -= GameHours;
	for (int32 Index = 0; Index < Meals.Num();)
	{
		if (Meals[Index].HoursLeft > 0.0f) { ++Index; continue; }
		const FQRMeal Meal = Meals[Index];
		Meals.RemoveAt(Index);
		Feel(Meal);
		if (bIsDead) return;
	}
}

void UQRSurvivalComponent::Feel(const FQRMeal& Meal)
{
	QRFood::EHarm Harm = QRFood::EHarm::None;
	if (Meal.Sickness != 0)
	{
		Harm = static_cast<QRFood::EHarm>(FallSick(Meal));
	}
	else if (Meal.Poison > 0 && Meal.Poison <= QRFood::Kinds && Meal.Dose > 0.0f)
	{
		float& Mg = InBody[Meal.Poison];
		Mg = QRFood::AfterDose(Mg, Meal.Dose, Meal.bGentle);
		Harm = QRFood::HarmOf(Mg);
		if (Harm != QRFood::EHarm::None) FallIll(Meal.Poison, static_cast<uint8>(Harm));
		// A careful taste costs a little, and never a life.
		const float Cost = Meal.bTaste ? FMath::Min(QRFood::TasteCost(Meal.Dose / QRFood::TasteShare), Health - 1.0f) : 0.0f;
		if (Cost > 0.0f) DrainHealth(Cost);
	}
	OnMealFelt().Broadcast(*this, Meal, static_cast<uint8>(Harm));
}

void UQRSurvivalComponent::FallIll(uint8 Poison, uint8 Harm)
{
	const EQRInjurySeverity Severity = static_cast<EQRInjurySeverity>(Harm - 1);   // Mild = Minor
	const QRFood::FSymptom Sick = QRFood::SymptomOf(static_cast<QRFood::EPoison>(Poison), static_cast<QRFood::EHarm>(Harm));
	const auto FindToxin = [this]() { return ActiveInjuries.FindByPredicate([](const FQRInjury& I) { return I.Type == EQRInjuryType::Toxin; }); };

	FQRInjury* Ill = FindToxin();
	if (!Ill || Severity > Ill->Severity)
	{
		AddInjury(EQRInjuryType::Toxin, Severity);
		Ill = FindToxin();
		if (!Ill) return;
		Ill->Poison          = Poison;
		Ill->DamagePerSecond = Sick.Health;
		Ill->RemainingHours  = Sick.Hours;
	}
	else if (Ill->Severity == Severity)
	{
		// As bad as what is there already: it lasts longer, and is no better.
		if (Ill->Poison == 0) Ill->Poison = Poison;
		Ill->DamagePerSecond = FMath::Max(Ill->DamagePerSecond, Sick.Health);
		Ill->RemainingHours  = FMath::Max(Ill->RemainingHours, Sick.Hours);
	}
}

// ── Sickness ───────────────────────────────────────────────

uint8 UQRSurvivalComponent::FallSick(const FQRMeal& Meal)
{
	const QRSick::EKind Kind = static_cast<QRSick::EKind>(Meal.Sickness);
	const EQRInjuryType Type = QRSurvivalFood::TypeOf(Kind);
	if (Type == EQRInjuryType::None) return 0;
	const bool bWasSick = HasInjury(Type);
	int32 Worse = -1;
	switch (Kind)
	{
	case QRSick::EKind::Worms:
		InBody[0] += FMath::Max(0.0f, Meal.Dose);
		Worse = QRSick::WormSeverity(InBody[0]);
		break;
	case QRSick::EKind::BadFood:
		Worse = Meal.Dose >= 2.0f ? 1 : 0;
		break;
	default:
		Worse = bWasSick ? 1 : 0;   // raw water again, on a sick stomach
		break;
	}
	if (Worse < 0) return 0;

	AddInjury(Type, static_cast<EQRInjurySeverity>(Worse));
	FQRInjury* Ill = ActiveInjuries.FindByPredicate([Type](const FQRInjury& I) { return I.Type == Type; });
	// The same again starts the days over; it never makes it better.
	if (Ill) Ill->RemainingHours = FMath::Max(Ill->RemainingHours, QRSurvivalFood::SymptomOf(*Ill).Hours);
	if (Kind == QRSick::EKind::Worms && !bWasSick)
		SpreadInfectionNearby(QRSick::WormSpreadCm, EQRInjuryType::Parasites, QRSick::WormSpreadChance);
	return static_cast<uint8>(Worse + 1);
}

bool UQRSurvivalComponent::ClearSickness(EQRInjuryType Type)
{
	const QRSick::EKind Kind = QRSurvivalFood::KindOf(Type);
	if (Kind == QRSick::EKind::None) return false;
	const uint8 Sickness = static_cast<uint8>(Kind);
	bool bAny = Meals.RemoveAll([Sickness](const FQRMeal& Meal) { return Meal.Sickness == Sickness; }) > 0;
	if (Kind == QRSick::EKind::Worms)
	{
		bAny |= InBody[0] > 0.0f;
		InBody[0] = 0.0f;
	}
	return bAny;
}

bool UQRSurvivalComponent::TakeMedicine(FName ItemId, float Heal)
{
	const QRSick::EMedicine Medicine = QRSick::MedicineOf(TCHAR_TO_ANSI(*ItemId.ToString()));
	if (bIsDead || Medicine == QRSick::EMedicine::Other) return false;

	bool bHelped = Medicine == QRSick::EMedicine::Antibiotic && TreatInjury(EQRInjuryType::Infection);
	for (int32 Index = 1; Index <= QRSick::Kinds; ++Index)
	{
		const QRSick::EKind Kind = static_cast<QRSick::EKind>(Index);
		if (!QRSick::Ends(Medicine, Kind)) continue;
		const EQRInjuryType Type = QRSurvivalFood::TypeOf(Kind);
		const bool bOnTheWay = ClearSickness(Type);
		bHelped |= TreatInjury(Type) || bOnTheWay;
	}

	if (FQRInjury* Toxin = ActiveInjuries.FindByPredicate([](const FQRInjury& I) { return I.Type == EQRInjuryType::Toxin; }))
	{
		const int32 Was  = static_cast<int32>(Toxin->Severity);
		const int32 Left = QRSick::PoisonAfter(Medicine, Was);
		if (Left < 0)
		{
			bHelped |= TreatInjury(EQRInjuryType::Toxin);
		}
		else if (Left < Was)
		{
			const uint8 Poison = Toxin->Poison;
			const float Before = Toxin->RemainingHours;
			Toxin->Severity = static_cast<EQRInjurySeverity>(Left);
			InitInjury(*Toxin);
			Toxin->Poison = Poison;
			if (Poison != 0)
			{
				const QRFood::FSymptom Sick = QRSurvivalFood::SymptomOf(*Toxin);
				Toxin->DamagePerSecond = Sick.Health;
				Toxin->RemainingHours  = Sick.Hours;
			}
			if (Before > 0.0f) Toxin->RemainingHours = FMath::Min(Toxin->RemainingHours, Before);
			for (int32 Kind = 1; Kind <= QRFood::Kinds; ++Kind) InBody[Kind] = FMath::Min(InBody[Kind], QRSick::MostFor(Left));
			bHelped = true;
		}
	}
	if (bHelped && Heal > 0.0f) ApplyHealing(Heal);
	return bHelped;
}

void UQRSurvivalComponent::PassHours(float GameHours, bool bAsleep)
{
	if (bIsDead || GameHours <= 0.0f || !GetOwner() || !GetOwner()->HasAuthority()) return;
	const float HealthBefore = Health;
	const FSickToll Toll = SickToll(GameHours, bAsleep);
	// Nobody in the colony dies of a meal, and nobody dies without having seen it.
	Health  = FMath::Max(FMath::Min(Health, HasNeeds() ? 1.0f : QRSick::BedriddenHealth), Health - Toll.Health);
	Thirst  = FMath::Max(0.0f, Thirst  - Toll.Water);
	Hunger  = FMath::Max(0.0f, Hunger  - Toll.Food);
	Fatigue = FMath::Max(0.0f, Fatigue - Toll.Rest);
	for (int32 Index = ActiveInjuries.Num() - 1; Index >= 0; --Index)
	{
		FQRInjury& Ill = ActiveInjuries[Index];
		if (!QRSurvivalFood::FromFood(Ill)) continue;   // a wound is not slept off
		Ill.RemainingHours -= GameHours * QRSurvivalFood::SleepWorth(Ill, bAsleep);
		if (Ill.RemainingHours <= 0.0f) ActiveInjuries.RemoveAt(Index);
	}
	if (Health != HealthBefore) OnHealthChanged.Broadcast(Health);
	PassFood(GameHours);
}

UQRSurvivalComponent::FSickToll UQRSurvivalComponent::SickToll(float GameHours, bool bAsleep) const
{
	FSickToll Toll;
	for (const FQRInjury& Ill : ActiveInjuries)
	{
		if (!QRSurvivalFood::FromFood(Ill)) continue;
		const float Ran = QRSurvivalFood::HoursIn(Ill, GameHours, bAsleep);
		Toll.Hours   = FMath::Max(Toll.Hours, Ran);
		Toll.Health += Ill.DamagePerSecond * Ran * QRSurvivalFood::SecondsPerHour();
		if (!HasNeeds()) continue;
		const QRFood::FSymptom Sick = QRSurvivalFood::SymptomOf(Ill);
		Toll.Water += Sick.Water * Ran;
		Toll.Food  += Sick.Food  * Ran;
		Toll.Rest  += Sick.Rest  * Ran;
	}
	return Toll;
}

bool UQRSurvivalComponent::IsIll() const
{
	return HasInjury(EQRInjuryType::Infection) || HasInjury(EQRInjuryType::Toxin) || HasInjury(EQRInjuryType::Illness)
		|| HasInjury(EQRInjuryType::Parasites) || HasInjury(EQRInjuryType::FoodSickness) || HasInjury(EQRInjuryType::Fever);
}

float UQRSurvivalComponent::GetWorkFactor() const
{
	float Left = 1.0f;
	for (const FQRInjury& Injury : ActiveInjuries)
	{
		const int32 Severity = static_cast<int32>(Injury.Severity);
		const QRSick::EKind Kind = QRSurvivalFood::KindOf(Injury.Type);
		// The worst one counts, not all of them on top of each other.
		if (Kind != QRSick::EKind::None) Left = FMath::Min(Left, QRSick::WorkOf(Kind, Severity));
		else if (Injury.Type == EQRInjuryType::Toxin || Injury.Type == EQRInjuryType::Infection) Left = FMath::Min(Left, QRSick::WorkPoisoned(Severity));
	}
	return Left;
}

void UQRSurvivalComponent::CaptureFood(TArray<FQRMeal>& OutMeals, TArray<float>& OutInBody) const
{
	OutMeals = Meals;
	OutInBody.Reset();
	for (const float Mg : InBody) OutInBody.Add(Mg);
}

void UQRSurvivalComponent::RestoreFood(const TArray<FQRMeal>& SavedMeals, const TArray<float>& SavedInBody)
{
	Meals = SavedMeals;
	for (int32 Kind = 0; Kind < UE_ARRAY_COUNT(InBody); ++Kind)
		InBody[Kind] = SavedInBody.IsValidIndex(Kind) ? FMath::Max(0.0f, SavedInBody[Kind]) : 0.0f;
}

bool UQRSurvivalComponent::QueryOwnerIsMoving() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->GetVelocity().SizeSquared2D() > FMath::Square(10.0f);
}

bool UQRSurvivalComponent::QueryOwnerIsSprinting() const
{
	const AActor* Owner = GetOwner();
	if (!Owner) return false;
	const FBoolProperty* Prop = FindFProperty<FBoolProperty>(Owner->GetClass(), TEXT("bIsSprinting"));
	if (!Prop) return false;
	return Prop->GetPropertyValue_InContainer(Owner);
}
