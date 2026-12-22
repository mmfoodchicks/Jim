#include "../../Source/QRSurvival/Public/QRSurvivalRules.h"
#include <cstdio>
#include <tuple>

using namespace QRSurvivalRules;

static constexpr bool Near(float A, float B, float Eps = 1e-3f) { return (A > B ? A - B : B - A) < Eps; }

// Hunger points one serving restores (the component's own normalisation:
// a day's 2200 kcal fills the bar).
static constexpr float HungerFrom(float Calories) { return Calories / 2200.0f * 100.0f; }
static constexpr float ThirstFrom(float ML)       { return ML / 2500.0f * 100.0f; }

int main()
{
	// Per-second defaults are the per-day figures at a 1200 s day.
	static_assert(Near(HungerPerSecondDefault * 1200.0f, HungerPerDay));
	static_assert(Near(PerSecond(ThirstPerDay, 600.0f), ThirstPerSecondDefault * 2.0f));
	static_assert(PerSecond(10.0f, 0.0f) == 0.0f);

	// A New Survival start (80 / 80) with nothing: thirst bites first, on day
	// two, and food on day three. Tense, not instant.
	constexpr float DaysToDehydrated = (80.0f - 10.0f) / ThirstPerDay;
	constexpr float DaysToStarving   = (80.0f - 10.0f) / HungerPerDay;
	static_assert(DaysToDehydrated > 0.9f && DaysToDehydrated < 1.5f);
	static_assert(DaysToStarving > 1.8f && DaysToStarving < 3.0f);

	// Winnable on berries and water: under 12 berries and 7 creek drinks a
	// day hold both bars level (berries carry water too).
	constexpr FFood Berry = FoodFor("FOD_LANTERN_BERRY_RIPE");
	static_assert(Berry.bKnown);
	constexpr float BerriesPerDay = HungerPerDay / HungerFrom(Berry.CaloriesRaw);
	static_assert(BerriesPerDay > 4.0f && BerriesPerDay < 12.0f);
	constexpr float DrinksPerDay = (ThirstPerDay - BerriesPerDay * ThirstFrom(Berry.WaterML)) / ThirstFrom(250.0f);
	static_assert(DrinksPerDay > 2.0f && DrinksPerDay < 7.0f);
	// One roast a day is most of a day's food.
	static_assert(HungerFrom(FoodFor("FOD_CAMP_ROAST").CaloriesCooked) > HungerPerDay * 0.8f);

	// From the first warning (35%) to damage (10%) there is time to act.
	static_assert((35.0f - 10.0f) / ThirstPerSecondDefault > 300.0f);
	// Then health holds for minutes, not seconds, and thirst kills before hunger.
	static_assert(100.0f / NeedDamagePerSecond(false, true, false) >= 400.0f);
	static_assert(NeedDamagePerSecond(true, false, false) < NeedDamagePerSecond(false, true, false));
	static_assert(NeedDamagePerSecond(false, false, false) == 0.0f);

	// Healing needs both needs met and no wound.
	static_assert(CanRegen(0.5f, 0.5f, false) && !CanRegen(0.5f, 0.5f, true));
	static_assert(!CanRegen(0.2f, 0.9f, false) && !CanRegen(0.9f, 0.2f, false));

	// Death is not a refill, and not a death loop either.
	static_assert(Near(ReviveNeed(0.0f, 100.0f), 30.0f) && ReviveNeed(55.0f, 100.0f) == 55.0f);
	static_assert(ReviveNeed(0.0f, 100.0f) > 10.0f);

	// Injuries: a minor one of any kind is survivable untreated from full
	// health; a severe bleed or infection is not shrugged off.
	for (EKind K : {EKind::Bleeding, EKind::Infection, EKind::Toxin, EKind::Fracture, EKind::Concussion, EKind::Other})
	{
		if (InjuryTotalDamage(K, 0, 1200.0f) >= 40.0f) return 1;
		if (InjuryRule(K, 0).GameHours <= 0.0f || InjuryRule(K, 2).GameHours <= 0.0f) return 2;   // none is permanent
		if (InjuryTotalDamage(K, 2, 1200.0f) < InjuryTotalDamage(K, 0, 1200.0f)) return 3;
		if (InjuryRule(K, 9).DamagePerSecond != InjuryRule(K, 2).DamagePerSecond) return 4;
		if (InjuryRule(K, -3).DamagePerSecond != InjuryRule(K, 0).DamagePerSecond) return 5;
	}
	static_assert(InjuryTotalDamage(EKind::Bleeding, 2, 1200.0f) > 80.0f);
	static_assert(InjuryTotalDamage(EKind::Infection, 2, 1200.0f) > 100.0f);
	static_assert(InjuryRule(EKind::Fracture, 2).DamagePerSecond == 0.0f);

	// Load: the GDD curve. Empty pockets walk free, the limit is under half
	// speed, and no load stops you dead.
	static_assert(LoadSpeed(0.0f) == 1.0f && LoadSpeed(-1.0f) == 1.0f);
	static_assert(Near(LoadSpeed(0.5f), 0.725f) && Near(LoadSpeed(1.0f), 0.45f) && LoadSpeed(2.0f) == 0.35f);

	// Breath: seconds of sprint to empty, then the wait to run again.
	{
		const float Dt = 1.0f / 60.0f;
		for (const auto& [Load, Least, Most] : {std::tuple{0.0f, 19.0f, 21.0f}, std::tuple{0.84f, 7.0f, 9.0f}})
		{
			FBreath B;
			float T = 0.0f;
			while (B.CanRun() && T < 60.0f) { B.Tick(true, Load, Dt); T += Dt; }
			if (T < Least || T > Most || !B.bWinded || B.Left != 0.0f) return 7;
			// Winded: letting go of Shift for a moment is not enough.
			float Rest = 0.0f;
			while (!B.CanRun() && Rest < 60.0f) { B.Tick(false, Load, Dt); Rest += Dt; }
			if (Rest < 3.0f || Rest > 4.0f || B.Left < BreathRecovered) return 8;
			while (B.Left < BreathMax && Rest < 60.0f) { B.Tick(false, Load, Dt); Rest += Dt; }
			if (Rest > 10.0f || B.Left != BreathMax) return 9;
		}
		// A few jumps in a row cost something and never lock a rested runner.
		FBreath B;
		for (int I = 0; I < 5; ++I) B.Spend(BreathJumpCost);
		if (!B.CanRun() || B.Left != 70.0f || B.Resting != 0.0f) return 10;
		// Short of empty there is no lock-out: stop and start as you like.
		B.Left = 1.0f;
		B.Tick(false, 0.0f, Dt);
		if (!B.CanRun()) return 11;
	}

	// Wear: a composite vest (400 points, stops 32%) takes over 90 rifle
	// hits of 40; a wooden shield (120) blocks nine of them whole.
	static_assert(WearFrom(0.0f) == 0.0f && WearFrom(-5.0f) == 0.0f);
	static_assert(400.0f / WearFrom(40.0f * 0.32f) > 90.0f);
	static_assert(120.0f / WearFrom(40.0f) >= 9.0f);

	// Food table: ids resolve to the right class.
	static_assert(FoodFor("FOD_RAW_MEAT").RawRisk > 0.3f && FoodFor("FOD_COOKED_MEAT").RawRisk == 0.0f);
	static_assert(FoodFor("FOD_COOKED_MEAT").CaloriesRaw > FoodFor("FOD_RAW_MEAT").CaloriesRaw);
	static_assert(FoodFor("FOD_HAULER_MEAT_LARGE").CaloriesRaw > FoodFor("FOD_BOAR_MEAT").CaloriesRaw);
	static_assert(FoodFor("FOD_POTATO_MUTATED").RawRisk > FoodFor("FOD_POTATO_EARTH").RawRisk);
	static_assert(FoodFor("MUT_FOD_LATTICE_TUBER").RawRisk == FoodFor("FOD_POTATO_MUTATED").RawRisk);
	static_assert(FoodFor("FOD_RUSTCAP_CAP").bKnown && FoodFor("FOD_MRE_ASSORTED").CaloriesRaw == 1200.0f);
	static_assert(FoodFor("FOD_REED_PORRIDGE").RawRisk == 0.0f && FoodFor("FOD_HOT_PORRIDGE").bKnown);
	static_assert(!FoodFor("FOD_GRAIN_SACK").bKnown && !FoodFor("FOD_SOMETHING_NEW").bKnown && !FoodFor("").bKnown);
	// Nothing in the table feeds for free or starves: every known serving has calories.
	for (const char* Id : {"FOD_MRE", "FOD_FIELD_RATION", "FOD_RATION_BAR", "FOD_SHIPBOARD_FOOD", "FOD_DRIED_FRUIT",
		"FOD_CAMP_ROAST", "FOD_COOKED_MEAT", "FOD_JERKY_STRIP", "FOD_TUBER_STEW", "FOD_HOT_PORRIDGE",
		"FOD_POTATO_EARTH", "FOD_LATTICE_TUBER", "FOD_REED_GRAIN", "FOD_LANTERN_BERRY_RIPE", "FOD_MELTPOD_GEL",
		"FOD_AROMA_POD", "FOD_NULLMINT_NODE", "FOD_MAWCAP_CAP", "FOD_RAW_MEAT", "FOD_DRAY_MEAT_LARGE"})
	{
		const FFood F = FoodFor(Id);
		if (!F.bKnown || F.CaloriesRaw <= 0.0f || F.CaloriesCooked < F.CaloriesRaw || F.RawRisk < 0.0f || F.RawRisk > 0.5f)
		{
			std::printf("bad food row %s\n", Id);
			return 6;
		}
	}

	std::puts("survival_rules ok");
	return 0;
}
