#pragma once
#include <algorithm>
#include <cmath>
#include <string_view>

// Engine-free rules for crop contamination (Master GDD §16, Merge Patch
// v1.17: CrossContamExposure = ToxicSoil + InfectedWater + SporeLoad +
// FarmerCrossContamScore). Tested by Tools/Tests/crop_rules.cpp.
namespace QRCrop
{
	// ── Soil: the worldgen biome under the plot ───────────────────
	// Mineral-toxic and rot-heavy ground. Names are the worldgen profile ids.
	constexpr float Soil(std::string_view Biome)
	{
		return Biome=="ThermalCracks" ? 2.f : Biome=="WetBasins" ? 1.5f :
			Biome=="ShallowFens" || Biome=="MagneticRidges" || Biome=="GlassDunes" ? 1.f :
			Biome=="CraterFloors" ? .5f : 0.f;
	}
	// Wood ash limes a bed for a week of game time.
	constexpr float LimeHours=168.f;
	constexpr float LimeRelief=1.5f;
	constexpr float SoilNow(float Raw, float LimeHoursLeft)
	{
		return LimeHoursLeft>0.f ? std::max(0.f,Raw-LimeRelief) : std::max(0.f,Raw);
	}

	// ── Water: what the bed was last watered with ─────────────────
	// Rain = no pool or creek in reach. Pool and creek water is raw, the
	// same water the canteen marks unsafe. Carried = safe canteen water
	// the player poured, which lasts until its hours run out.
	enum class Water : unsigned char { Rain, Pool, Brine };
	constexpr float WaterRisk(Water Kind, bool bTreated, float CarriedHoursLeft)
	{
		if (CarriedHoursLeft>0.f) return 0.f;
		const float Raw=Kind==Water::Brine ? 2.f : Kind==Water::Pool ? 1.f : 0.f;
		// Water Safety research: the crew boils or filters what it draws.
		return bTreated ? Raw*.5f : Raw;
	}
	// 250 mL keeps one bed on clean water for 12 game hours, three days at most.
	constexpr float CarriedHoursCap=72.f;
	constexpr float CarriedHours(float HoursLeft, int ML)
	{
		return std::min(CarriedHoursCap,std::max(0.f,HoursLeft)+12.f*float(std::max(ML,0))/250.f);
	}
	// mL worth pouring: no more than fills the bed to its cap.
	constexpr int PourML(float HoursLeft, int Have)
	{
		const float Room=std::max(0.f,CarriedHoursCap-std::max(0.f,HoursLeft));
		return std::min(std::max(Have,0),int(Room/12.f*250.f));
	}

	// ── Farmer: hands and tools ───────────────────────────────────
	constexpr float HandsCap=3.f;
	// Lifting a native crop or a tainted row dirties the hands that next
	// touch an Earth crop. A scrubbed farmer stays clean while the wash lasts.
	constexpr float HandsAfterHarvest(float Score, bool bNativeCrop, bool bTaintedRow, float WashHoursLeft)
	{
		if (WashHoursLeft>0.f) return 0.f;
		return std::min(HandsCap,std::max(0.f,Score)+(bTaintedRow ? 1.5f : bNativeCrop ? 1.f : 0.f));
	}
	// Wears off by half each game day.
	inline float HandsDecay(float Score, float Hours)
	{
		return Score<=0.f || Hours<=0.f ? std::max(0.f,Score) : Score*std::exp2(-Hours/24.f);
	}
	constexpr bool Dirty(float Score) { return Score>=.5f; }
	constexpr float WashHours=48.f;

	// ── The crop ──────────────────────────────────────────────────
	constexpr float Pressure(float SoilTerm, float WaterTerm, float Spores, float Hands)
	{
		return std::max(0.f,SoilTerm)+std::max(0.f,WaterTerm)+std::max(0.f,Spores)+std::max(0.f,Hands);
	}
	// Exposure accumulates: the crop answers to the mean pressure over its
	// grow cycle, so one dirty visit does little and a bad site does a lot.
	constexpr float Mean(float Sum, float Hours) { return Hours>0.f ? Sum/Hours : 0.f; }

	enum class State : unsigned char { Stable, Contaminated, Mutated };
	// Only crops with a mutant cultivar are vulnerable: native plants are
	// the local biology, not its victim.
	constexpr State Growing(bool bVulnerable, bool bMutated, float MeanPressure, float Hours, float Threshold)
	{
		if (bMutated) return State::Mutated;
		if (!bVulnerable || Hours<6.f) return State::Stable;
		return MeanPressure>=Threshold*.5f ? State::Contaminated : State::Stable;
	}
	constexpr bool Mutates(bool bVulnerable, float MeanPressure, float Threshold)
	{
		return bVulnerable && MeanPressure>=Threshold;
	}
	// The design names one mutant cultivar. Anything else falls back to a
	// MUT_<id> item if the item table has one.
	constexpr std::string_view MutantOf(std::string_view Crop)
	{
		return Crop=="FOD_POTATO_EARTH" ? std::string_view("FOD_POTATO_MUTATED") : std::string_view();
	}

	// What to tell the player to fix first.
	enum class Cause : unsigned char { None, Soil, Water, Spores, Hands };
	constexpr Cause Worst(float SoilTerm, float WaterTerm, float Spores, float Hands)
	{
		Cause Best=Cause::None;
		float Top=0.f;
		if (Spores>Top) { Top=Spores; Best=Cause::Spores; }
		if (SoilTerm>Top) { Top=SoilTerm; Best=Cause::Soil; }
		if (WaterTerm>Top) { Top=WaterTerm; Best=Cause::Water; }
		if (Hands>Top) { Top=Hands; Best=Cause::Hands; }
		return Best;
	}
}
