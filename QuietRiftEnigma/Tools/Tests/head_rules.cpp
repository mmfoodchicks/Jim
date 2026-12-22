// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/head_rules.cpp -o /tmp/head_rules && /tmp/head_rules
#include "../../Source/QuietRiftEnigma/Private/QRHeadRules.h"
#include <cassert>
#include <cstdio>

int main()
{
	using namespace QRHead;
	// An hour and a half of standing about, and one short errand does not reset it.
	float Stood=0;
	for (int I=0; I<75; ++I) Stood=Idle(Stood,.02f,true);
	assert(Stood>IdleHours-.01f && Stood<IdleHours+.01f);
	assert(Idle(Stood,.1f,false)>1.2f);
	assert(Idle(.1f,1.f,false)==0.f);

	// Counted work: none is no need, and it never passes the worst shortage of stock.
	assert(Waiting(0,.25f)==0.f && Waiting(1,.25f)==1.25f && Waiting(4,.25f)==2.f && Waiting(99,.25f)==3.f);

	// 11 of 16 logs is short, 12 is not.
	assert(Stock(16.f/11.f)>1.4f && Stock(16.f/12.f)==0.f);
	// A yard in order needs nobody; one that is a little short needs one pair of hands.
	assert(Worth(1.f,1,false)<WorthMoving);
	assert(Worth(.5f,0,true)<WorthMoving);
	assert(Worth(1.25f,0,false)>=WorthMoving && Worth(1.25f,1,true)<WorthMoving);
	// Badly short: three at most, four for people of the trade never.
	assert(Worth(3.f,2,false)>=WorthMoving && Worth(3.f,3,false)<WorthMoving && Worth(3.f,3,true)<WorthMoving);
	// Their own trade wins between two equal needs.
	assert(Worth(2.f,0,true)>Worth(2.f,0,false));

	assert(MaySend(true,true) && MaySend(false,false) && !MaySend(false,true));

	// The medic who was lent out: back at once for two wounded, not for nobody.
	assert(GoesHome(2.f,0,.1) && !GoesHome(0.f,0,99.));
	// A slightly short yard waits until the half day is over.
	assert(!GoesHome(1.3f,0,3.) && GoesHome(1.3f,0,12.));
	// Not when others already do it.
	assert(!GoesHome(1.3f,1,12.));
	// A pause between moves shorter than a stay: a head can place several in a day.
	static_assert(PauseHours<StayHours && IdleHours<PauseHours && BarrenHours>StayHours && LookHours<IdleHours);
	std::puts("head rules ok");
}
