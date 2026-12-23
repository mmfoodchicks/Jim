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

	// ── What can be sown ──────────────────────────────────────────
	// One piece is the seed. Encyclopedia, Farming 4.5: unknown crops go into a
	// quarantine plot, classified ones into production. Hours and yields are
	// ours, about the same food a day for each (nullmint is medicine).
	struct FCrop
	{
		std::string_view Id;
		float Hours;          // to a ripe crop
		float Times;          // pieces, on the farmer's four
		bool  bThirsty;       // quick beside water, slow without
		bool  bWild;          // a trial first, unless people know the food
	};
	inline constexpr FCrop Crops[]={
		{"FOD_LATTICE_TUBER",      72.f, 1.f,   false, false},   // the crew's own, from the first day
		{"FOD_POTATO_EARTH",       72.f, 1.f,   false, false},
		{"FOD_REED_GRAIN",         84.f, 1.75f, true,  true},
		{"FOD_LANTERN_BERRY_RIPE", 60.f, 3.f,   false, true},
		{"FOD_MELTPOD_GEL",        84.f, 1.5f,  true,  true},
		{"FOD_NULLMINT_NODE",      96.f, 1.f,   false, true},
		{"FOD_MAWCAP_CAP",         96.f, 1.f,   true,  true},
		{"FOD_RUSTCAP_CAP",        72.f, 2.f,   false, true}};
	constexpr const FCrop* FindCrop(std::string_view Id)
	{
		for (const FCrop& One : Crops) if (One.Id==Id) return &One;
		return nullptr;
	}
	constexpr float Pace(bool bThirsty, bool bWater) { return !bThirsty ? 1.f : bWater ? 1.25f : .8f; }
	// A trial gives one piece and the answer, and dusts the beds around it.
	constexpr float TrialSpores=.5f;

	// ── What stands on the bed ────────────────────────────────────
	// The bed shows its crop, so one look tells what the prompt says. The
	// design gives no stages, spacing or sizes: every number here is ours.
	enum class Stage : unsigned char { Bare, Sprout, Young, Grown, Ripe };
	// Bare is also the first hours after sowing or a harvest, before
	// anything is up. Ripe is only what the bed itself calls harvestable.
	constexpr Stage StageOf(bool bSown, bool bRipe, float Hours, float CycleHours)
	{
		if (!bSown) return Stage::Bare;
		if (bRipe) return Stage::Ripe;
		const float Share=CycleHours>0.f ? Hours/CycleHours : 0.f;
		return Share<.06f ? Stage::Bare : Share<.30f ? Stage::Sprout : Share<.65f ? Stage::Young : Stage::Grown;
	}
	// How much of the full plant is up.
	constexpr float SizeAt(Stage At)
	{
		return At==Stage::Ripe ? 1.f : At==Stage::Grown ? .78f : At==Stage::Young ? .48f : At==Stage::Sprout ? .22f : 0.f;
	}

	// Which plant a crop is. Leaf is the Earth crop, the rest are ours.
	enum class Plant : unsigned char { Leaf, Bulb, Reed, Cap, Cup, Thorn };
	constexpr bool Has(std::string_view Id, std::string_view Word) { return Id.find(Word)!=std::string_view::npos; }
	constexpr Plant PlantOf(std::string_view Crop)
	{
		return Has(Crop,"LATTICE") || Has(Crop,"TUBER") || Has(Crop,"BULB") ? Plant::Bulb
			: Has(Crop,"REED") || Has(Crop,"GRAIN") || Has(Crop,"FIBER") ? Plant::Reed
			: Has(Crop,"MAWCAP") || Has(Crop,"RUSTCAP") ? Plant::Cap
			: Has(Crop,"BRINE") || Has(Crop,"MELTPOD") ? Plant::Cup
			: Has(Crop,"THORN") ? Plant::Thorn : Plant::Leaf;
	}
	// The room a ripe plant gets, cm. A model is scaled to fit inside it,
	// whatever size it was imported at. (The wild models measure, height by
	// width: bulb 27x67, reed 131x83, cap 80x100, cup 24x96, thorn 46x71.)
	struct FRoom { float HeightCm=0.f, WidthCm=0.f; };
	constexpr FRoom RoomFor(Plant Kind)
	{
		return Kind==Plant::Bulb ? FRoom{24.f,56.f} : Kind==Plant::Reed ? FRoom{100.f,60.f}
			: Kind==Plant::Cap ? FRoom{46.f,54.f} : Kind==Plant::Cup ? FRoom{18.f,56.f}
			: Kind==Plant::Thorn ? FRoom{42.f,58.f} : FRoom{52.f,56.f};
	}
	constexpr float Fit(FRoom Room, float ModelHeightCm, float ModelWidthCm)
	{
		if (ModelHeightCm<.1f || ModelWidthCm<.1f) return 0.f;
		return std::min(Room.HeightCm/ModelHeightCm,Room.WidthCm/ModelWidthCm);
	}

	// Four rows of five on the 3 m bed. X runs along a row, Y across the
	// rows; both are shares (-1..1) of the bed's half size.
	constexpr int BedRows=4, RowPlants=5, BedPlants=BedRows*RowPlants;
	constexpr float RowX(int Index) { return -.80f+.40f*float(Index%RowPlants); }
	constexpr float RowY(int Index) { return -.75f+.50f*float(Index/RowPlants); }

	// The same bed on every machine and after a load: chance is read from
	// where the bed stands, never rolled. 0..1.
	constexpr float Dice(unsigned Seed, int Index, unsigned Which)
	{
		unsigned H=Seed*2654435761u+unsigned(Index)*40503u+Which*2246822519u;
		H^=H>>15; H*=2246822519u; H^=H>>13; H*=3266489917u; H^=H>>16;
		return float(H&0xFFFFu)/65535.f;
	}

	// One plant of the bed. A contaminated row droops and has gaps; a
	// mutated one stands crooked and overgrown.
	struct FStem { bool bUp=false; float Height=0.f, Width=0.f, LeanDeg=0.f, TurnDeg=0.f; };
	constexpr FStem StemAt(Stage At, State How, unsigned Seed, int Index)
	{
		FStem Out;
		const float Size=SizeAt(At);
		if (Size<=0.f || Index<0 || Index>=BedPlants) return Out;
		// A sprout has not lived long enough to show trouble.
		const bool bSick=How==State::Contaminated && At!=Stage::Sprout;
		if (bSick && (unsigned(Index)+Seed)%3u==0u) return Out;
		Out.bUp=true;
		Out.TurnDeg=360.f*Dice(Seed,Index,1);
		const float Mix=Dice(Seed,Index,2), Tilt=Dice(Seed,Index,3);
		if (How==State::Mutated)
		{
			Out.Height=Size*(1.05f+.55f*Mix);
			Out.Width=Size*(1.f+.15f*Mix);
			Out.LeanDeg=8.f+10.f*Tilt;
		}
		else if (bSick)
		{
			Out.Height=Size*(.55f+.20f*Mix);
			Out.Width=Size*(.85f+.10f*Mix);
			Out.LeanDeg=24.f+14.f*Tilt;
		}
		else
		{
			Out.Height=Out.Width=Size*(.90f+.15f*Mix);
			Out.LeanDeg=4.f*Tilt;
		}
		return Out;
	}
	// Longest side of the crop lying at a ripe plant's foot, cm. Larger than
	// life so a ripe bed reads from a few steps away.
	constexpr float ProduceCm(State How) { return How==State::Mutated ? 21.f : 16.f; }
}
