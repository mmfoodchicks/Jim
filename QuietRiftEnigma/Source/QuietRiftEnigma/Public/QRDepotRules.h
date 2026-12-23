#pragma once
#include <algorithm>
#include <cstdint>
#include <string_view>

// What each kind of depot is for, where a thing belongs, and which way a
// porter carries it. No engine types: Tools/Tests/depot_rules.cpp runs this
// file on its own, over every item of the game.
//
// Master GDD 9 names the stores: log yard (logs, planks, bulk wood), stick
// and fibre racks, stone pile (stone, cut stone, clay, grit), scrap heap
// (scrap metal, panels, parts), ore bins, pantry, armoury and ammunition
// locker, medical store, research store. It also gives the shortage rule:
//   StorageDeficitMod = Clamp(Target / max(Current, 1), .5, 3)
// Ours: the targets, how much longer a pantry keeps food, and the place of
// things the design does not name (hides and cloth on the racks, glass and
// ceramics with the stone, armour with the weapons).
namespace QRDepot
{
	enum class Kind : std::uint8_t { General, Timber, Fiber, Stone, Scrap, Ore, Pantry, Armory, Medical, Research };
	inline constexpr int KindCount=10;

	struct FAbout
	{
		std::string_view Id;      // what an order, a save and a directive call it
		const char* Name;
		const char* Holds;
		int Base, PerHead;        // pieces wanted in store
	};
	inline constexpr FAbout Kinds[KindCount]={
		{"General",  "General Store",   "everything",                                    0,0},
		{"Timber",   "Log Yard",        "logs, planks, bark and charcoal",              16,1},
		{"Fiber",    "Fiber Rack",      "sticks, reeds, fiber, rope, cloth and hides",  16,1},
		{"Stone",    "Stone Pile",      "stone, brick, clay, sand, glass and ceramics", 16,1},
		{"Scrap",    "Scrap Heap",      "scrap metal, panels, parts and wire",          12,1},
		{"Ore",      "Ore Bins",        "ores, crystals, magnet stone and ingots",      8,1},
		{"Pantry",   "Pantry",          "food. It keeps twice as long here",            6,2},
		{"Armory",   "Armory Locker",   "weapons, ammunition, attachments and armor",   10,2},
		{"Medical",  "Medical Store",   "bandages, splints and medicine",               4,1},
		{"Research", "Research Store",  "reference parts, cores, data and samples",     3,0}};

	constexpr const FAbout& About(Kind Of) { return Kinds[int(Of)<KindCount ? int(Of) : 0]; }
	// -1 = no such kind.
	constexpr int Find(std::string_view Id)
	{
		for (int I=0; I<KindCount; ++I) if (Kinds[I].Id==Id) return I;
		return -1;
	}
	constexpr int Target(Kind Of,int Heads) { return About(Of).Base+About(Of).PerHead*std::max(Heads,0); }

	// How fast food goes off in there, 1 = as listed.
	constexpr float SpoilScale(Kind Of) { return Of==Kind::Pantry ? .5f : 1.f; }

	constexpr float Deficit(int Wanted,int Have)
	{
		return std::clamp(float(Wanted)/float(std::max(Have,1)),.5f,3.f);
	}

	// ── Where a thing belongs ─────────────────────────────────────────────

	// The item categories this file knows, by the number of EQRItemCategory.
	// QRDepotActor.cpp checks that they still agree.
	inline constexpr int CatFood=1, CatWeapon=3, CatAmmo=4, CatAttachment=5, CatReference=7, CatMedicine=10, CatBlueprint=12;

	enum class Where : std::uint8_t { Begins, Ends, Holds };
	struct FRule { std::string_view Part; Where At; Kind Home; };
	// The first rule that fits wins.
	inline constexpr FRule Rules[]={
		// Spoiled seed and mutated crops are samples, not food.
		{"MUT_",Where::Begins,Kind::Research}, {"_MUTATED",Where::Ends,Kind::Research},
		{"FOD_",Where::Begins,Kind::Pantry}, {"MAT_BULK_MEAT",Where::Begins,Kind::Pantry},
		{"RAW_GRAIN",Where::Begins,Kind::Pantry}, {"RAW_SALT",Where::Begins,Kind::Pantry},
		{"MED_",Where::Begins,Kind::Medical}, {"RAW_HERB",Where::Begins,Kind::Medical},
		{"WPN_",Where::Begins,Kind::Armory}, {"AMO_",Where::Begins,Kind::Armory}, {"ATT_",Where::Begins,Kind::Armory}, {"MAG_",Where::Begins,Kind::Armory},
		{"ARM_",Where::Begins,Kind::Armory}, {"KIT_",Where::Begins,Kind::Armory}, {"_VEST",Where::Ends,Kind::Armory},
		{"_BARDING",Where::Ends,Kind::Armory}, {"CLEANING_KIT",Where::Ends,Kind::Armory},
		{"REF_",Where::Begins,Kind::Research}, {"TEC_",Where::Begins,Kind::Research}, {"REM_",Where::Begins,Kind::Research},
		{"_LOG",Where::Ends,Kind::Timber}, {"_PLANK",Where::Ends,Kind::Timber}, {"_BARK",Where::Ends,Kind::Timber},
		{"MAT_CHARCOAL",Where::Begins,Kind::Timber},
		{"_INGOT",Where::Ends,Kind::Ore}, {"_VEIN",Where::Ends,Kind::Ore}, {"_CRYSTAL",Where::Ends,Kind::Ore},
		{"SPARKSTONE",Where::Holds,Kind::Ore}, {"MAGNET",Where::Holds,Kind::Ore}, {"MAT_MINERAL_",Where::Begins,Kind::Ore},
		{"MAT_FROSTSPARK",Where::Begins,Kind::Ore}, {"MAT_FLUX_",Where::Begins,Kind::Ore}, {"MAT_STRIKE_",Where::Begins,Kind::Ore},
		{"MAT_VITRIFIED",Where::Begins,Kind::Ore}, {"MAT_BLACKGLASS",Where::Begins,Kind::Ore},
		{"MAT_DARKGLASS",Where::Begins,Kind::Ore}, {"MAT_RAZOR_",Where::Begins,Kind::Ore},
		{"MAT_STONE_",Where::Begins,Kind::Stone}, {"MAT_BRICK",Where::Begins,Kind::Stone}, {"MAT_CLAY",Where::Begins,Kind::Stone},
		{"MAT_CERAMIC",Where::Begins,Kind::Stone}, {"MAT_GLASS_",Where::Begins,Kind::Stone}, {"MAT_GRAVEL",Where::Begins,Kind::Stone},
		{"_GRIT",Where::Ends,Kind::Stone}, {"_SAND",Where::Ends,Kind::Stone}, {"MAT_LIME_",Where::Begins,Kind::Stone},
		{"MAT_MORTAR",Where::Begins,Kind::Stone},
		{"MAT_BRANCH",Where::Begins,Kind::Fiber}, {"MAT_REED_",Where::Begins,Kind::Fiber}, {"MAT_FIBER_",Where::Begins,Kind::Fiber},
		{"_FIBER",Where::Ends,Kind::Fiber}, {"MAT_ROPE",Where::Begins,Kind::Fiber}, {"_ROPE",Where::Ends,Kind::Fiber},
		{"_CORD",Where::Ends,Kind::Fiber}, {"MAT_CLOTH",Where::Begins,Kind::Fiber}, {"RAW_FABRIC",Where::Begins,Kind::Fiber},
		{"MAT_SINEW",Where::Begins,Kind::Fiber}, {"_HIDE",Where::Holds,Kind::Fiber}, {"MAT_LEATHER",Where::Begins,Kind::Fiber},
		{"CMP_CLOTH",Where::Begins,Kind::Fiber}, {"CMP_LEATHER",Where::Begins,Kind::Fiber}, {"THREAD_SPOOL",Where::Ends,Kind::Fiber},
		{"MAT_SCRAP",Where::Begins,Kind::Scrap}, {"RAW_METAL_SCRAP",Where::Begins,Kind::Scrap}, {"MAT_POLYMER",Where::Begins,Kind::Scrap},
		{"MAT_RUBBER",Where::Begins,Kind::Scrap}, {"CMP_",Where::Begins,Kind::Scrap}, {"RAW_ANTENNA",Where::Begins,Kind::Scrap},
		{"RAW_BATTERY",Where::Begins,Kind::Scrap}, {"RAW_CAPACITOR",Where::Begins,Kind::Scrap}, {"RAW_CIRCUIT",Where::Begins,Kind::Scrap},
		{"RAW_POWER",Where::Begins,Kind::Scrap}, {"RAW_REGULATOR",Where::Begins,Kind::Scrap}, {"RAW_WIRE",Where::Begins,Kind::Scrap}};

	constexpr bool Matches(const FRule& Rule,std::string_view Id)
	{
		const std::size_t N=Rule.Part.size();
		if (Id.size()<N) return false;
		return Rule.At==Where::Begins ? Id.substr(0,N)==Rule.Part :
			Rule.At==Where::Ends ? Id.substr(Id.size()-N)==Rule.Part : Id.find(Rule.Part)!=std::string_view::npos;
	}

	// Id in capitals. General = tools, clothes, packs, seed and whatever has no store of its own.
	constexpr Kind HomeOf(std::string_view Id,int Category)
	{
		for (const FRule& Rule : Rules) if (Matches(Rule,Id)) return Rule.Home;
		switch (Category)
		{
		case CatFood: return Kind::Pantry;
		case CatWeapon: case CatAmmo: case CatAttachment: return Kind::Armory;
		case CatMedicine: return Kind::Medical;
		case CatReference: case CatBlueprint: return Kind::Research;
		default: return Kind::General;
		}
	}

	// 2 = made for it, 1 = may lie there, 0 = the wrong store. An axe or a
	// pick may lie anywhere and is never tidied away: the crew leaves it where
	// the load goes and takes it up there again.
	constexpr int Fit(Kind Store,Kind Home,bool bTool)
	{
		return bTool ? 1 : Store==Home ? 2 : Store==Kind::General ? 1 : 0;
	}

	// Whether a porter carries a stack on from one store to another. From a
	// wrong store always. From a general store only if no bench that can draw
	// on it now would lose it: carrying logs out of the reach of the sawbench
	// is not tidying up.
	constexpr bool MovesOn(int FitHere,int FitThere,bool bBenchLosesIt)
	{
		return FitThere>FitHere && (FitHere==0 || !bBenchLosesIt);
	}

	// Tidying waits until nothing else calls (a bench short of parts scores
	// 1 and more), and what its own store lacks most goes first.
	inline constexpr float SortBase=.4f;
	constexpr float SortBias(Kind Home,int Heads,int InItsStores) { return Deficit(Target(Home,Heads),InItsStores); }
}
