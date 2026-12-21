#include "../../Source/QuietRiftEnigma/Private/QRMissionRules.h"
#include <cstdio>

using namespace QRMissionRules;

int main()
{
	// Every family has a positive limit; escort is the shortest.
	for (int f=0; f<5; ++f) { static_assert(BoardHours(0)>0); if (!(BoardHours(f)>=BoardHours(3))) return 1; }
	static_assert(!Expired(false,71.9f,0,0,6) && Expired(false,72.f,0,0,6));
	// Half done: half as long again.
	static_assert(!Expired(false,100.f,0,3,6) && Expired(false,108.f,0,3,6));
	static_assert(!Expired(false,100.f,0,2,6) == false);
	// Directives never lapse and cannot be dropped.
	static_assert(!Expired(true,100000.f,0,0,6) && !CanAbandon(true) && CanAbandon(false));
	static_assert(HoursLeft(true,5.f,0,0,6)<0.f && HoursLeft(false,70.f,0,0,6)==2.f && HoursLeft(false,500.f,2,0,1)==0.f);
	// A zero target can't earn the grace period.
	static_assert(LimitHours(1,0,0)==BoardHours(1));
	std::puts("mission_rules ok");
	return 0;
}
