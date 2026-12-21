#include "../../Source/QuietRiftEnigma/Private/QRRaidRules.h"
#include <cstdio>

using namespace QRRaidRules;

int main()
{
	static_assert(Close(0,0,0,0)==Outcome::Open && Close(3,2,0,0)==Outcome::Open && Close(3,1,1,0)==Outcome::Open);
	static_assert(Close(3,3,0,0)==Outcome::Defeated && Close(3,2,1,0)==Outcome::Withdrew && Close(3,0,3,0)==Outcome::Withdrew);
	// A load pulling the survivors is not a win or a loss to announce twice.
	static_assert(Close(3,0,0,3)==Outcome::Open && Accounted(3,0,0,3));
	static_assert(Close(3,2,0,1)==Outcome::Defeated && Close(3,1,1,1)==Outcome::Withdrew);
	static_assert(!Accounted(3,1,1,0) && Accounted(3,1,1,1) && !Accounted(0,0,0,0));
	// Every raider is counted once however the reports interleave.
	for (int lost=0; lost<=4; ++lost)
	for (int home=0; home+lost<=4; ++home)
	{
		const int pulled=4-lost-home;
		if (!Accounted(4,lost,home,pulled)) return 1;
		const Outcome O=Close(4,lost,home,pulled);
		if (home>0 && O!=Outcome::Withdrew) return 2;
		if (home==0 && lost>0 && O!=Outcome::Defeated) return 3;
	}
	static_assert(LeaderMarches(true,5,5) && !LeaderMarches(true,4,5) && !LeaderMarches(false,9,5) && !LeaderMarches(true,9,0));
	std::puts("raid_rules ok");
	return 0;
}
