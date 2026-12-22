#pragma once

#include <string_view>

// Engine-free survival numbers: how fast the needs fall, what an injury
// costs, what a serving of food is worth. Tested by
// Tools/Tests/survival_rules.cpp. All "per day" figures are per GAME day;
// the per-second defaults on UQRSurvivalComponent are these at the default
// 1200 s day.
namespace QRSurvivalRules
{
	// Points of a 0..100 bar lost per game day.
	//   Food:  full to starving in about 2.6 days.
	//   Water: full to dehydrated in about 1.3 days.
	//   Rest:  a day on your feet costs 40; sprinting burns three times that.
	constexpr float HungerPerDay  = 34.0f;
	constexpr float ThirstPerDay  = 67.0f;
	constexpr float FatiguePerDay = 40.0f;
	constexpr float DefaultDaySeconds = 1200.0f;

	constexpr float PerSecond(float PerDay, float DaySeconds)
	{
		return DaySeconds > 0.0f ? PerDay / DaySeconds : 0.0f;
	}

	constexpr float RegenPerDay = 100.0f;   // see CanRegen

	// The component's defaults (plain constants: UHT reads the initialisers).
	constexpr float HungerPerSecondDefault  = HungerPerDay  / DefaultDaySeconds;
	constexpr float ThirstPerSecondDefault  = ThirstPerDay  / DefaultDaySeconds;
	constexpr float FatiguePerSecondDefault = FatiguePerDay / DefaultDaySeconds;
	constexpr float RegenPerSecondDefault   = RegenPerDay   / DefaultDaySeconds;

	// Health lost per second to unmet needs. Slow enough to walk to water
	// once the warning shows: 100 HP lasts ~8 min dry, ~17 min starving.
	constexpr float StarvingDamagePerSecond    = 0.10f;
	constexpr float DehydratedDamagePerSecond  = 0.20f;
	constexpr float ExhaustedDamagePerSecond   = 0.03f;

	constexpr float NeedDamagePerSecond(bool bStarving, bool bDehydrated, bool bExhausted)
	{
		return (bStarving ? StarvingDamagePerSecond : 0.0f)
			+ (bDehydrated ? DehydratedDamagePerSecond : 0.0f)
			+ (bExhausted ? ExhaustedDamagePerSecond : 0.0f);
	}

	// A fed, watered body with no open wound or sickness mends on its own:
	// a full bar per game day. Nothing else healed the player without
	// medicine, so every scratch was permanent.
	constexpr float RegenNeedFraction = 0.35f;
	constexpr bool CanRegen(float HungerFrac, float ThirstFrac, bool bWoundOrSick)
	{
		return !bWoundOrSick && HungerFrac >= RegenNeedFraction && ThirstFrac >= RegenNeedFraction;
	}

	// Sleep heals too: per game hour slept, on top of the fatigue it restores.
	constexpr float SleepHealPerHour = 4.0f;

	// Dying is not a meal. A revived survivor keeps the food and water they
	// had, lifted to this fraction so they don't die again on the spot.
	constexpr float ReviveNeedFloor = 0.30f;
	constexpr float ReviveNeed(float Current, float Max)
	{
		const float Floor = Max * ReviveNeedFloor;
		return Current > Floor ? Current : Floor;
	}

	// Chance that one drink of raw water makes you sick.
	constexpr float RawWaterSickChance = 0.25f;

	// ── Load ─────────────────────────────────────────────────────
	// Load = carried weight / carry capacity. GDD v1.5:
	//   speed  = base * clamp(1 - 0.55 * load, 0.35, 1)
	//   breath = base drain * (1 + 1.8 * load);  no sprint from load 0.85
	constexpr float LoadSpeed(float Load)
	{
		const float M = 1.0f - 0.55f * (Load > 0.0f ? Load : 0.0f);
		return M < 0.35f ? 0.35f : M;
	}

	// ── Breath ───────────────────────────────────────────────────
	// The short-term cost of running, 0..100: a full breath sprints 20 s
	// with empty pockets and 8 s near the weight limit, and is back in ten.
	// (The Rest bar is the day-long cost.) Kept only on the machine that
	// controls the pawn; never saved.
	constexpr float BreathMax         = 100.0f;
	constexpr float BreathSprintDrain = 5.0f;    // per second, unloaded
	constexpr float BreathRegen       = 12.0f;   // per second
	constexpr float BreathRestDelay   = 1.0f;    // seconds after the last effort
	constexpr float BreathRecovered   = 30.0f;   // once winded, run again from here
	constexpr float BreathJumpCost    = 6.0f;
	constexpr float BreathVaultCost   = 10.0f;

	struct FBreath
	{
		float Left    = BreathMax;
		float Resting = BreathRestDelay;   // seconds since the last effort
		bool  bWinded = false;             // ran dry; no sprint until recovered

		constexpr bool CanRun() const { return !bWinded && Left > 0.0f; }

		constexpr void Spend(float Cost)
		{
			Resting = 0.0f;
			Left = Left > Cost ? Left - Cost : 0.0f;
			if (Left <= 0.0f) bWinded = true;
		}

		constexpr void Tick(bool bSprinting, float Load, float DeltaSeconds)
		{
			if (bSprinting)
			{
				Spend(BreathSprintDrain * (1.0f + 1.8f * (Load > 0.0f ? Load : 0.0f)) * DeltaSeconds);
				return;
			}
			Resting += DeltaSeconds;
			if (Resting < BreathRestDelay || Left >= BreathMax) return;
			Left += BreathRegen * DeltaSeconds;
			if (Left > BreathMax) Left = BreathMax;
			if (Left >= BreathRecovered) bWinded = false;
		}
	};

	// ── Wear ─────────────────────────────────────────────────────
	// Armour and shields lose a point of condition for this much damage
	// stopped: a plate vest outlasts about fifty hard hits.
	constexpr float DamagePerWearPoint = 3.0f;
	constexpr float WearFrom(float DamageStopped)
	{
		return DamageStopped > 0.0f ? DamageStopped / DamagePerWearPoint : 0.0f;
	}

	// ── Injuries ─────────────────────────────────────────────────
	enum class EKind { Bleeding, Infection, Toxin, Fracture, Concussion, Other };

	struct FInjuryRule
	{
		float DamagePerSecond;
		float GameHours;       // every injury ends by itself; treatment ends it now
	};

	// Severity: 0 minor, 1 moderate, 2 severe or worse.
	// Untreated cost at a 1200 s day (50 s per game hour):
	//   bleeding   20 / 45 / 90 HP     infection  24 / 63 / 120 HP
	//   toxin      18 / 40 / 80 HP     fracture   no damage, slows for 2-4 days
	constexpr FInjuryRule InjuryRule(EKind Kind, int Severity)
	{
		const int S = Severity < 0 ? 0 : (Severity > 2 ? 2 : Severity);
		switch (Kind)
		{
		case EKind::Bleeding:   return S == 0 ? FInjuryRule{0.10f, 4.0f}  : S == 1 ? FInjuryRule{0.18f, 5.0f}   : FInjuryRule{0.30f, 6.0f};
		case EKind::Infection:  return S == 0 ? FInjuryRule{0.02f, 24.0f} : S == 1 ? FInjuryRule{0.035f, 36.0f} : FInjuryRule{0.05f, 48.0f};
		case EKind::Toxin:      return S == 0 ? FInjuryRule{0.06f, 6.0f}  : S == 1 ? FInjuryRule{0.10f, 8.0f}   : FInjuryRule{0.20f, 8.0f};
		case EKind::Fracture:   return S == 0 ? FInjuryRule{0.0f, 48.0f}  : S == 1 ? FInjuryRule{0.0f, 72.0f}   : FInjuryRule{0.0f, 96.0f};
		case EKind::Concussion: return FInjuryRule{0.01f, 12.0f};
		default:                return FInjuryRule{0.0f, 4.0f};
		}
	}

	constexpr float InjuryTotalDamage(EKind Kind, int Severity, float DaySeconds)
	{
		const FInjuryRule R = InjuryRule(Kind, Severity);
		return R.DamagePerSecond * R.GameHours * (DaySeconds / 24.0f);
	}

	// ── Food ─────────────────────────────────────────────────────
	// One serving. Raw = eaten as found / not yet trusted, Cooked = safe.
	// Risk = chance of food poisoning when eaten untrusted.
	struct FFood
	{
		float CaloriesRaw;
		float CaloriesCooked;
		float WaterML;
		float RawRisk;
		bool  bKnown;
	};

	constexpr bool Has(std::string_view Id, std::string_view Part)
	{
		return Id.find(Part) != std::string_view::npos;
	}

	// Per-item servings by id (upper case), for definitions with no authored
	// FoodStats: those were all zero, or one generic guess, so a berry and a
	// roast fed you the same. Authored stats (DT_ItemStats) take precedence.
	constexpr FFood FoodFor(std::string_view Id)
	{
		// Sealed Earth food: safe, dense, dry.
		if (Has(Id, "FOD_MRE"))            return {1200.0f, 1200.0f, 50.0f, 0.0f, true};
		if (Has(Id, "FIELD_RATION"))       return {700.0f, 700.0f, 40.0f, 0.0f, true};
		if (Has(Id, "RATION_BAR"))         return {400.0f, 400.0f, 10.0f, 0.0f, true};
		if (Has(Id, "SHIPBOARD_FOOD"))     return {450.0f, 450.0f, 80.0f, 0.0f, true};
		if (Has(Id, "DRIED_FRUIT"))        return {250.0f, 250.0f, 20.0f, 0.0f, true};
		// Cooked dishes: the same either way, no risk.
		if (Has(Id, "CAMP_ROAST"))         return {650.0f, 650.0f, 60.0f, 0.0f, true};
		if (Has(Id, "COOKED_MEAT"))        return {600.0f, 600.0f, 60.0f, 0.0f, true};
		if (Has(Id, "JERKY"))              return {350.0f, 350.0f, 5.0f, 0.0f, true};
		if (Has(Id, "TUBER_STEW"))         return {700.0f, 700.0f, 250.0f, 0.0f, true};
		if (Has(Id, "PORRIDGE"))           return {500.0f, 500.0f, 200.0f, 0.0f, true};
		// Bulk stores are not a serving you bite into.
		if (Has(Id, "GRAIN_SACK") || Has(Id, "TUBER_CRATE")) return {0.0f, 0.0f, 0.0f, 0.0f, false};
		// Crops.
		if (Has(Id, "MUTATED") || Id.starts_with("MUT_")) return {80.0f, 180.0f, 60.0f, 0.25f, true};
		if (Has(Id, "POTATO"))             return {70.0f, 160.0f, 60.0f, 0.10f, true};
		if (Has(Id, "LATTICE_TUBER"))      return {90.0f, 200.0f, 50.0f, 0.10f, true};
		if (Has(Id, "REED_GRAIN"))         return {60.0f, 180.0f, 5.0f, 0.05f, true};
		// Forage: little food, some water.
		if (Has(Id, "BERRY"))              return {80.0f, 80.0f, 60.0f, 0.03f, true};
		if (Has(Id, "MELTPOD"))            return {40.0f, 40.0f, 150.0f, 0.03f, true};
		if (Has(Id, "AROMA_POD"))          return {30.0f, 30.0f, 20.0f, 0.03f, true};
		if (Has(Id, "NULLMINT"))           return {20.0f, 20.0f, 20.0f, 0.0f, true};
		if (Has(Id, "_CAP"))               return {50.0f, 110.0f, 40.0f, 0.20f, true};
		// Raw meat of any animal: filling, and a real risk until cooked.
		// (Cooking makes a different item, so trusted raw meat is still raw.)
		if (Has(Id, "MEAT_LARGE"))         return {450.0f, 450.0f, 80.0f, 0.35f, true};
		if (Has(Id, "_MEAT"))              return {300.0f, 300.0f, 60.0f, 0.35f, true};
		return {0.0f, 0.0f, 0.0f, 0.0f, false};
	}
}
