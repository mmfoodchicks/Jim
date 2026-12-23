#pragma once

// Micro-research: small colony-wide studies bought one level at a time at a
// Research Bench. Engine-free; tested by Tools/Tests/micro_research.cpp,
// which also checks that the table below is DT_MicroResearch.csv row for
// row. The table lives in code so a guest and a packaged build have it
// without an import step.
//
// A level multiplies: +5 % three times is 1.05^3, and "-8 %" three times
// is 0.92^3. Scalar() is the number a caller multiplies its base value by.

#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>

namespace QRMicro
{
	struct Cost
	{
		const char* Item = nullptr;
		int Count = 0;          // 0 = must be at the bench, is kept
	};

	struct Def
	{
		const char* Id;
		const char* Name;
		const char* Family;     // EQRResearchFamily entry name
		const char* Stat;       // what callers ask ColonyBonus() for
		float Factor;           // per level
		int MaxLevels;
		float Points;           // research points per level
		Cost Costs[2];
		const char* What;       // the thing that changes, for the panel
		bool Live = true;       // false: nothing in the game reads it yet, so it is not sold
	};

	inline constexpr std::array<Def, 21> Table{{
		{"MR_HARVEST_YIELD_WOOD", "Improved Wood Harvest", "Materials", "HarvestYield_Wood", 0.05f, 5, 50.f,
			{{"MAT_SMOKEBARK_RESIN", 1}}, "wood from each tree"},
		{"MR_HARVEST_YIELD_STONE", "Improved Stone Harvest", "Materials", "HarvestYield_Stone", 0.05f, 5, 50.f,
			{{"MAT_SPARKSTONE_SHARD", 2}}, "stone and ore from each node"},
		{"MR_FOOD_PRESERVATION", "Food Preservation", "Food", "FoodSpoilRateReduction", 0.08f, 5, 60.f,
			{{"MAT_SMOKEBARK_BARK", 2}}, "food spoil speed"},
		{"MR_WATER_FILTER_EFFICIENCY", "Water Filter Efficiency", "Water", "WaterFilterRate", 0.1f, 3, 70.f,
			{{"MAT_REED_FIBER", 3}}, "filter pellets and filter parts from each craft"},
		{"MR_CRAFT_SPEED", "Crafting Efficiency", "Materials", "CraftTimeReduction", 0.05f, 5, 50.f,
			{{"CMP_RIVET_SET", 1}}, "crafting time"},
		{"MR_MEDICINE_POTENCY", "Medicine Potency", "Medicine", "MedicineEffectivenessBonus", 0.1f, 5, 80.f,
			{{"MAT_FUNGAL_SPORE", 1}, {"MAT_SMOKEBARK_RESIN", 1}}, "healing from medicine"},
		{"MR_RESEARCH_RATE", "Research Throughput", "Materials", "ResearchPointsPerSecond", 0.05f, 5, 100.f,
			{{"MAT_MUSHROOM_MYCELIUM", 2}}, "research bench speed"},
		{"MR_NPC_WORK_RATE", "Labor Optimization", "Materials", "NPCWorkRateBonus", 0.05f, 5, 80.f,
			{{"MAT_BRANCH", 3}}, "colonist work speed"},
		{"MR_CROP_YIELD", "Crop Mutation Study", "Agriculture", "CropYieldBonus", 0.08f, 5, 90.f,
			{{"MAT_LANTERN_SEED", 2}}, "crop harvest"},
		{"MR_PEST_WATCHING", "Pest Watching", "Agriculture", "CropStormReduction", 0.08f, 5, 70.f,
			{{"MAT_FIBER_BUNDLE", 2}, {"MAT_FLUX_PEBBLE", 2}}, "crop lost to storms"},
		{"MR_PATROL_DETECTION", "Guard Pattern Optimization", "Military", "PatrolDetectionRadius", 0.1f, 3, 70.f,
			{{"MAT_THORN_QUILL", 3}}, "distance at which guards spot raiders"},
		{"MR_RAID_EARLY_WARNING", "Raid Early Warning", "Military", "RaidDetectionLeadTime", 0.15f, 3, 100.f,
			{{"CMP_WIRE_COIL", 2}, {"CMP_FUSE_PACK", 1}}, "warning time before a raid arrives"},
		{"MR_SHORING_HABIT", "Shoring Habit", "Materials", "CaveInReduction", 0.1f, 5, 70.f,
			{{"MAT_FLUX_PEBBLE", 2}, {"MAT_CLEAR_GRIT", 2}}, "how fast digging loosens the roof of a cave"},
		{"MR_LEATHER_YIELD", "Tanning Efficiency", "Materials", "HarvestYield_Leather", 0.08f, 5, 60.f,
			{{"MAT_SMOKEBARK_RESIN", 1}, {"MAT_BOAR_HIDE", 1}}, "leather sheets from each tanning"},
		{"MR_FUEL_EFFICIENCY", "Generator Fuel Efficiency", "Electronics", "FuelConsumptionReduction", 0.08f, 5, 80.f,
			{{"MAT_SCRAP_METAL", 2}}, "generator fuel use"},
		{"MR_REMNANT_INTERFERENCE", "Remnant Signal Suppression", "Remnant", "RemnantWakeChanceReduction", 0.1f, 3, 150.f,
			{{"REF_TOOLMAKING_JIG", 0}, {"CMP_WIRE_COIL", 3}}, "how fast a Remnant site is stirred"},
		{"MR_LOAD_BALANCING", "Load Balancing", "Materials", "ColonistCarry", 0.08f, 5, 60.f,
			{{"MAT_FIBER_BUNDLE", 2}, {"MAT_BINDING_ROPE", 1}}, "goods a colonist carries at a time"},
		{"MR_RUNNER_ORDERS", "Runner Orders", "Materials", "ColonistPace", 0.05f, 5, 70.f,
			{{"MAT_SCRAP_METAL", 2}, {"MAT_BINDING_ROPE", 1}}, "how fast colonists walk to and from work"},
		{"MR_FIELD_DRESSING", "Field Dressing", "Food", "MeatYield", 0.08f, 5, 60.f,
			{{"MAT_FIBER_BUNDLE", 2}, {"MAT_FLUX_PEBBLE", 2}}, "meat from each animal"},
		{"MR_HIDE_SAFE_CUTS", "Hide-Safe Cuts", "Materials", "HideYield", 0.08f, 5, 60.f,
			{{"MAT_CHARCOAL_CHUNK", 1}, {"MAT_CLEAR_GRIT", 2}}, "hides from each animal"},
		{"MR_BETTER_SHORTLISTS", "Better Shortlists", "Materials", "StudyLists", 1.0f, 1, 80.f,
			{{"MAT_SCRAP_METAL", 2}, {"MAT_FLUX_PEBBLE", 2}}, "chances a day to ask for other studies"},
	}};

	inline constexpr const Def* Find(std::string_view Id)
	{
		for (const Def& D : Table) if (Id == D.Id) return &D;
		return nullptr;
	}

	inline constexpr const Def* FindStat(std::string_view Stat)
	{
		for (const Def& D : Table) if (Stat == D.Stat) return &D;
		return nullptr;
	}

	// A stat named "...Reduction" makes its value smaller.
	inline constexpr bool Reduces(std::string_view Stat)
	{
		constexpr std::string_view Tail = "Reduction";
		return Stat.size() >= Tail.size() && Stat.substr(Stat.size() - Tail.size()) == Tail;
	}

	inline constexpr int ClampLevels(const Def& D, int Levels)
	{
		return Levels < 0 ? 0 : Levels > D.MaxLevels ? D.MaxLevels : Levels;
	}

	// The number to multiply the base value by at this many levels.
	inline constexpr float Scalar(const Def& D, int Levels)
	{
		const float Step = Reduces(D.Stat) ? 1.f - D.Factor : 1.f + D.Factor;
		float Out = 1.f;
		for (int I = 0, N = ClampLevels(D, Levels); I < N; ++I) Out *= Step;
		return Out;
	}

	// Signed change in whole percent: +16 or -22.
	inline int Percent(const Def& D, int Levels)
	{
		return int(std::lround((Scalar(D, Levels) - 1.f) * 100.f));
	}

	// Whole units after a yield bonus. The fraction left over is carried by
	// the caller so 1.05 x 1 becomes one extra unit every twentieth time
	// rather than never. Carry stays in [0, 1).
	inline constexpr int ScaleCount(int Base, float Scale, float& Carry)
	{
		if (Base <= 0) return 0;
		const float Exact = float(Base) * (Scale < 0.f ? 0.f : Scale) + Carry;
		const int Whole = int(Exact);
		Carry = Exact - float(Whole);
		return Whole;
	}

	// One level may be paid for when the last paid level is finished.
	inline constexpr bool CanBuy(const Def& D, int Levels, bool PaidAlready)
	{
		return D.Live && !PaidAlready && Levels < D.MaxLevels;
	}

	// Points -> finished? Leaves the remainder out: each level is paid on its own.
	inline constexpr bool Finishes(const Def& D, float Points) { return Points >= D.Points; }

	// "+16 % wood from each tree (level 3 of 5)", or what the first level gives.
	inline std::string Words(const Def& D, int Levels)
	{
		char Buffer[160];
		const int Have = ClampLevels(D, Levels);
		if (Have <= 0)
			std::snprintf(Buffer, sizeof(Buffer), "No effect yet. Level 1 gives %+d %% %s.", Percent(D, 1), D.What);
		else if (Have >= D.MaxLevels)
			std::snprintf(Buffer, sizeof(Buffer), "%+d %% %s (level %d of %d, complete).", Percent(D, Have), D.What, Have, D.MaxLevels);
		else
			std::snprintf(Buffer, sizeof(Buffer), "%+d %% %s (level %d of %d). Next level: %+d %%.",
				Percent(D, Have), D.What, Have, D.MaxLevels, Percent(D, Have + 1));
		return Buffer;
	}
}
