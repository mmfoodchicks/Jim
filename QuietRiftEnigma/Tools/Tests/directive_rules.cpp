#include "../../Source/QuietRiftEnigma/Private/QRDirectiveRules.h"
#include <cassert>
#include <cstdio>
#include <string_view>
using namespace QRDirective;
using std::string_view;
int main()
{
	// Clauses.
	constexpr Clause Logs=Parse("Stock:MAT_*_LOG < 8",false);
	static_assert(Logs.Valid() && string_view(Logs.Measure)=="Stock" && string_view(Logs.Param)=="MAT_*_LOG");
	static_assert(Logs.Compare==Op::Less && Logs.Value==8 && !Logs.Rising());
	constexpr Clause Peak=Parse("  Peak Stock:MAT_STONE_CHUNK,MAT_SCRAP_METAL >= 12 ",true);
	static_assert(Peak.Valid() && Peak.How==Mode::Peak && Peak.Rising() && Peak.Value==12);
	static_assert(string_view(Peak.Param)=="MAT_STONE_CHUNK,MAT_SCRAP_METAL");
	static_assert(Parse("Level Unhoused <= 0",true).Valid() && Parse("Morale<55",false).Valid());
	// Anything the game can't measure, or can't read, is not a clause.
	static_assert(!Parse("PredatorPressure > 3",false).Valid());
	static_assert(!Parse("Stock:X >= ",false).Valid() && !Parse("Stock:X >= -1",false).Valid());
	static_assert(!Parse("Stock:X >= 1.5",false).Valid() && !Parse("Stock:X",false).Valid());
	static_assert(!Parse("Sometimes Morale < 5",true).Valid() && !Parse("Morale < 5",true).Valid());
	static_assert(!Parse("Count WallsDone <= 2",true).Valid() && Parse("Count WallsDone >= 2",true).Valid());
	static_assert(!Parse("Morale < 9999999",false).Valid());

	// Lists.
	constexpr List Timber=ParseList("Peak Stock:MAT_*_LOG >= 8 and Count WallsDone >= 2"," and ",true);
	static_assert(Timber.Usable() && Timber.Num==2 && Timber.Items[1].How==Mode::Count);
	static_assert(ParseList(""," and ",false).bValid && !ParseList(""," and ",false).Usable());
	static_assert(!ParseList("Morale < 5 or Ghosts > 1"," or ",false).Usable());
	static_assert(!ParseList("Morale<1 or Morale<2 or Morale<3 or Morale<4 or Morale<5"," or ",false).bValid);
	static_assert(ParseList("Morale < 55 or FoodDays < 2"," or ",false).Num==2);

	// Progress: stock that peaked stays counted, and the bar is full only when met.
	constexpr Clause P=Timber.Items[0];
	static_assert(Done(P,3,0,0)==3 && Target(P,0)==8 && !Met(P,3,0));
	static_assert(Done(P,0,6,0)==6 && Met(P,2,8) && Done(P,2,8,0)==8 && Done(P,500,0,0)==8);
	constexpr Clause Walls=Timber.Items[1];
	static_assert(Done(Walls,99,1,0)==1 && !Met(Walls,99,1) && Met(Walls,0,2));   // only counted events
	// Bringing a number down: from 5 unhoused to none.
	constexpr Clause Housed=Parse("Level Unhoused <= 0",true);
	static_assert(Target(Housed,5)==5 && Done(Housed,5,0,5)==0 && Done(Housed,2,0,5)==3 && Met(Housed,0,0));
	static_assert(Done(Housed,7,0,5)==0 && Done(Housed,0,0,5)==5);
	// A level that recovers and slips again is not kept.
	static_assert(!Met(Housed,1,0) && Reading(Housed,1,99)==1);
	for (int Start=0; Start<12; ++Start)
		for (int Now=0; Now<20; ++Now)
			for (int Best=0; Best<20; ++Best)
				for (const Clause& C : {P,Walls,Housed,Parse("Level Tech:TN_X >= 1",true),Parse("Level Morale > 60",true),Parse("Level WallsWorn < 1",true)})
				{
					const int T=Target(C,Start), D=Done(C,Now,Best,Start);
					assert(T>=1 && D>=0 && D<=T);
					assert((D==T)==Met(C,Now,Best));
				}

	// Gain: only what came on top of the reading at issue counts.
	constexpr Clause Sorted=Parse("Gain Kept:Ore >= 6",true);
	static_assert(Sorted.Valid() && Sorted.How==Mode::Gain && std::string_view(Sorted.Param)=="Ore");
	static_assert(!Met(Sorted,30,30,30) && !Met(Sorted,35,0,30) && Met(Sorted,36,0,30) && Met(Sorted,2,36,30));
	static_assert(Target(Sorted,30)==6 && Done(Sorted,33,33,30)==3 && Done(Sorted,10,10,30)==0 && Done(Sorted,99,99,30)==6);
	static_assert(!Parse("Gain Kept:Ore <= 6",true).Valid());

	// Held Days: Best is the hours for which everything else held.
	constexpr Clause Calm=Parse("Held Days >= 3",true);
	static_assert(Calm.Valid() && Target(Calm,0)==72 && !Met(Calm,0,71) && Met(Calm,0,72) && Done(Calm,0,30,0)==30);
	static_assert(!Parse("Level Days >= 3",true).Valid() && !Parse("Held Wounded >= 3",true).Valid() && !Parse("Held Days <= 3",true).Valid());

	static_assert(HeldHours(40,1,true)==41 && HeldHours(40,1,false)==37 && HeldHours(1,1,false)==0);

	// Events are counted and nothing else is; a trigger cannot ask for one.
	static_assert(Parse("Count Talked >= 3",true).Valid() && !Parse("Level Talked >= 3",true).Valid());
	static_assert(!Parse("Count Stock:MAT_X >= 3",true).Valid() && !Parse("Talked >= 3",false).Valid() && !Parse("WallsDone < 2",false).Valid());

	// Item selectors.
	static_assert(Match("MAT_*_LOG","MAT_GLASSBARK_LOG") && !Match("MAT_*_LOG","MAT_LOG") && !Match("MAT_*_LOG","MAT_GLASSBARK_PLANK"));
	static_assert(Match("MAT_STONE_CHUNK, MAT_SCRAP_METAL","MAT_SCRAP_METAL") && !Match("MAT_STONE_CHUNK","MAT_STONE_CHUNKS"));
	static_assert(Match("CMP_*","CMP_X") && Match("*","ANY") && Match("A*B*C","AxxByyC") && !Match("A*B*C","AxxByy"));
	static_assert(!Match("","X") && !Match("FOD_A,FOD_B","FOD_C"));

	// Board order and pressure.
	static_assert(Rank(7,2)>Rank(6,0) && Rank(5,0)>Rank(5,1) && MaxActive==2);
	static_assert(RoomFor(1,3) && !RoomFor(2,7) && RoomFor(2,8) && !RoomFor(3,8));
	static_assert(BlockerSeverity(7)==12.f && BlockerSeverity(8)==36.f);
	static_assert(DefaultEscalateHours(0)==72.f && DefaultEscalateHours(9)==192.f);
	static_assert(PressureMorale(0)==2.f && PressureMorale(5)==6.f);
	static_assert(!Withdrawn(2) && Withdrawn(3));
	// Every act that is counted is a measure too, or its row would never be offered.
	for (const auto Name : Events) assert(Known(Name) && IsEvent(Name));
	static_assert(IsEvent("Serviced") && !IsEvent("Machines") && Known("Machines") && Known("Crops") && Known("Prisoners") && Known("Runs"));
	static_assert(Known("Stock") && Known("FoodDays") && !Known("stock") && !Known(""));
	std::puts("Directives: clauses, lists, progress bars, selectors, board order and pressure passed");
}
