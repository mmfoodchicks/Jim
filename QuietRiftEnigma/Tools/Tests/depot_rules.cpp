// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/depot_rules.cpp -o /tmp/depot && /tmp/depot
// Run it from QuietRiftEnigma/: it also sorts every item of DT_ItemStats.csv.
#include "../../Source/QuietRiftEnigma/Public/QRDepotRules.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <string>
using namespace QRDepot;

int main()
{
	// Every kind has its own name, and an order finds it by that name.
	for (int I=0; I<KindCount; ++I)
	{
		assert(Find(Kinds[I].Id)==I && Kinds[I].Name[0] && Kinds[I].Holds[0]);
		for (int J=0; J<I; ++J) assert(std::string_view(Kinds[I].Name)!=Kinds[J].Name);
	}
	static_assert(Find("Fridge")==-1 && Find("")==-1 && Find("General")==0);

	// The design's own examples.
	static_assert(HomeOf("MAT_GLASSBARK_LOG",8)==Kind::Timber && HomeOf("RAW_WOOD_PLANK",8)==Kind::Timber);
	static_assert(HomeOf("MAT_BRANCH",8)==Kind::Fiber && HomeOf("MAT_REED_FIBER",8)==Kind::Fiber && HomeOf("MAT_BINDING_ROPE",8)==Kind::Fiber);
	static_assert(HomeOf("MAT_STONE_CHUNK",8)==Kind::Stone && HomeOf("MAT_CLAY_BINDING",8)==Kind::Stone && HomeOf("MAT_SAND_GRIT",8)==Kind::Stone);
	static_assert(HomeOf("MAT_SCRAP_METAL",8)==Kind::Scrap && HomeOf("CMP_PLATE_PANEL",6)==Kind::Scrap && HomeOf("RAW_WIRE",8)==Kind::Scrap);
	static_assert(HomeOf("MAT_SPARKSTONE_CORE",8)==Kind::Ore && HomeOf("RAW_METAL_INGOT",8)==Kind::Ore && HomeOf("MAT_SUNWIRE_VEIN",8)==Kind::Ore);
	static_assert(HomeOf("FOD_LATTICE_TUBER",1)==Kind::Pantry && HomeOf("SOMETHING_NEW",CatFood)==Kind::Pantry);
	static_assert(HomeOf("WPN_REVOLVER",3)==Kind::Armory && HomeOf("AMO_RIFLE",4)==Kind::Armory && HomeOf("ATT_EXT_MAG",5)==Kind::Armory);
	static_assert(HomeOf("MED_SPLINT",10)==Kind::Medical && HomeOf("REF_LAUNCH_DRIVE",7)==Kind::Research && HomeOf("TEC_DATA_CORE",8)==Kind::Research);
	// Look-alikes: the glass tree is wood, its leaf glass is not stone.
	static_assert(HomeOf("MAT_GLASSBARK_BARK",8)==Kind::Timber && HomeOf("MAT_GLASS_BOTTLE",8)==Kind::Stone && HomeOf("MAT_GLASSROOT_CRYSTAL",8)==Kind::Ore);
	static_assert(HomeOf("CMP_THREAD_SPOOL",6)==Kind::Fiber && HomeOf("CMP_WAXED_THREAD_SPOOL",6)==Kind::Fiber && HomeOf("CMP_SAFETY_WIRE_SPOOL",6)==Kind::Scrap);
	// A crop that turned must not stand among the food.
	static_assert(HomeOf("FOD_POTATO_MUTATED",1)==Kind::Research && HomeOf("MUT_FOD_LATTICE_TUBER",1)==Kind::Research);
	// Clothes, packs, tokens and tools have no store of their own.
	static_assert(HomeOf("COS_HOODIE",18)==Kind::General && HomeOf("PACK_FIELD_SATCHEL",17)==Kind::General);
	static_assert(HomeOf("LDR_PROOF_TOKEN",0)==Kind::General && HomeOf("TOL_WRENCH",2)==Kind::General && HomeOf("",0)==Kind::General);

	// Fitting: the own store, then a general one; a wrong one is wrong.
	static_assert(Fit(Kind::Timber,Kind::Timber,false)==2 && Fit(Kind::General,Kind::Timber,false)==1 && Fit(Kind::Pantry,Kind::Timber,false)==0);
	static_assert(Fit(Kind::General,Kind::General,false)==2 && Fit(Kind::Ore,Kind::General,false)==0);
	// An axe left at the yard is at home there, and not better off in the armoury.
	static_assert(Fit(Kind::Timber,Kind::Armory,true)==1 && Fit(Kind::Armory,Kind::Armory,true)==1 && Fit(Kind::General,Kind::General,true)==1);

	// Moving on never goes back and forth: every move is a step up in fit.
	for (int Home=0; Home<KindCount; ++Home)
		for (int A=0; A<KindCount; ++A)
			for (int B=0; B<KindCount; ++B)
				for (int Tool=0; Tool<2; ++Tool)
				{
					const int Here=Fit(Kind(A),Kind(Home),Tool), There=Fit(Kind(B),Kind(Home),Tool);
					assert(!(MovesOn(Here,There,false) && MovesOn(There,Here,false)));
					assert(!MovesOn(Here,Here,false));
				}
	static_assert(MovesOn(0,2,true) && MovesOn(0,1,true) && MovesOn(1,2,false) && !MovesOn(1,2,true) && !MovesOn(2,1,false));

	// The shortage rule of the design, at both ends and between.
	static_assert(Deficit(16,0)==3.f && Deficit(16,8)==2.f && Deficit(16,16)==1.f && Deficit(16,64)==.5f && Deficit(0,0)==.5f);
	static_assert(SortBias(Kind::Pantry,8,0)>SortBias(Kind::Pantry,8,40));
	static_assert(Target(Kind::Pantry,8)==22 && Target(Kind::General,8)==0 && Target(Kind::Ore,-3)==8);
	// Only a pantry keeps food longer.
	for (int I=0; I<KindCount; ++I) assert((SpoilScale(Kind(I))<1.f)==(Kind(I)==Kind::Pantry) && SpoilScale(Kind(I))>0.f);

	// Every item of the game: no store may be without goods, and what the
	// rules leave to the general store is a short list one can read.
	std::ifstream File("Content/QuietRift/Data/DT_ItemStats.csv");
	int Count[KindCount]={}, Total=0;
	std::string Line, Loose;
	std::getline(File,Line);
	while (std::getline(File,Line))
	{
		const std::string Id=Line.substr(0,Line.find(','));
		if (Id.empty()) continue;
		const Kind Home=HomeOf(Id,0);
		++Count[int(Home)];
		++Total;
		if (Home==Kind::General && (Id.rfind("MAT_",0)==0 || Id.rfind("RAW_",0)==0)) Loose+=Id.substr(4)+" ";
	}
	if (Total)
	{
		for (int I=0; I<KindCount; ++I) { std::printf("%-14s %d\n",Kinds[I].Name,Count[I]); assert(Count[I]>=(I==int(Kind::Research) ? 10 : 5)); }
		std::printf("No store of their own: %s\n",Loose.c_str());
	}
	std::printf("depot rules ok, %d items sorted\n",Total);
}
