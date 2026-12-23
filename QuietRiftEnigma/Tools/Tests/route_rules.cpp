// g++ -std=c++20 -Wall -Wextra -Wshadow Tools/Tests/route_rules.cpp -o /tmp/route && /tmp/route
#include "../../Source/QuietRiftEnigma/Public/QRRouteRules.h"
#include <cassert>
#include <cstdio>
#include <random>
using namespace QRRoute;

int main()
{
	// Seen and unseen don't flicker at one distance.
	static_assert(Shown(false,119.0) && !Shown(false,130.0) && Shown(true,130.0) && !Shown(true,150.0));

	// A kilometre there and back is home again the same day, and three are not.
	const double One = LegHours(1000.0,EWith::Sled,1.f)+LegHours(1000.0,EWith::Sled,0.f);
	const double Three = LegHours(3000.0,EWith::Sled,1.f)+LegHours(3000.0,EWith::Sled,0.f);
	assert(One>10.0 && One<24.0 && Three>24.0 && Three<72.0);
	for (int W=0; W<WithCount; ++W)
	{
		const EWith With = EWith(W);
		assert(Slow(With,0.f)==1.f && Slow(With,1.f)<1.f && Slow(With,1.f)>=.6f && Slow(With,9.f)==Slow(With,1.f));
		assert(WithWords(With)[0]);
	}
	// An animal in harness is quicker than a person at the rope.
	static_assert(Slow(EWith::Team,1.f)>Slow(EWith::Sled,1.f));

	// Near home nobody is robbed. A hostile camp by the way is what makes it
	// dangerous; practice helps; it never gets worse than one leg in four.
	static_assert(Chance(299.0,true,1.0,0)==0.0);
	assert(Chance(1000.0,false,0.0,0)<=.03 && Chance(1000.0,true,1.0,0)>.12);
	assert(Chance(1000.0,true,.6,8)<Chance(1000.0,true,.6,0));
	double Was=0.0;
	for (double M=0.0; M<=5000.0; M+=100.0)
	{
		const double Now=Chance(M,true,1.0,0);
		assert(Now>=Was && Now<=.25);
		Was=Now;
	}

	// Some of it is always lost and some always gets home.
	std::mt19937 Dice(5);
	std::uniform_real_distribution<double> Unit(0.0,1.0);
	for (int I=0; I<2000; ++I)
	{
		const double U=Unit(Dice);
		assert(TroubleAt(U)>0.0 && TroubleAt(U)<1.0 && Loses(U)>=.4 && Loses(U)<=.7);
		assert(Lost(10,Loses(U))>=4 && Lost(10,Loses(U))<=7 && Lost(1,Loses(U))==1 && Lost(0,Loses(U))==0);
	}
	assert(Worth(500.0)<=8.0 && Worth(-1.0)==0.0 && Worth(40.0)==2.0);

	// The pantry at home is never emptied for the outpost.
	// A leg with somebody beside them: 200 m at least, and most of the way.
	assert(Escorted(200.0,60.0,100.0) && !Escorted(199.0,100.0,100.0) && !Escorted(900.0,50.0,100.0) && !Escorted(900.0,0.0,0.0));
	assert(MayTake(int(QRDepot::Kind::Pantry),21)==10 && MayTake(int(QRDepot::Kind::Medical),1)==0 && MayTake(int(QRDepot::Kind::Ore),21)==21);
	static_assert(!IsGood(Nothing) && IsGood(0) && !IsGood(-1));

	// Thirty days, a kilometre, a hostile camp by the way, one round a day.
	int Robbed=0;
	for (int I=0; I<60; ++I) Robbed+=Unit(Dice)<Chance(1000.0,true,.7,3);
	std::printf("routes ok: %.1f h for 1 km and back with a sled, %.1f h for 3 km, robbed %d times in 30 days by a hostile camp\n",One,Three,Robbed);
	return 0;
}
