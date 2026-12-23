// g++ -std=c++20 -Wall -Wextra -Wshadow Tools/Tests/find_rules.cpp -o /tmp/find && /tmp/find
#include "../../Source/QuietRiftEnigma/Private/QRFindRules.h"
#include <cassert>
#include <cstdio>
#include <random>
using namespace QRFind;

int main()
{
	float All=0;
	for (const FNeed& N : Needs) All+=N.Share;
	assert(All>.999f && All<1.001f);
	constexpr FCamp Good{.Heads=8,.Guards=1,.bFire=true,.bCook=true,.FoodDays=4,.WaterDays=3,.Morale=60};
	static_assert(Lacks(Good)==0u && Lacks(FCamp{})==63u && PerDay(FCamp{.Heads=8})==0.f);
	assert(PerDay(Good)>.18f && PerDay(Good)<.22f);
	// Whatever is missing or goes wrong makes it less.
	for (int I=0; I<8; ++I)
	{
		FCamp C=Good;
		(I==0 ? void(C.bFire=false) : I==1 ? void(C.bCook=false) : I==2 ? void(C.FoodDays=1) : I==3 ? void(C.WaterDays=0) :
			I==4 ? void(C.Guards=0) : I==5 ? void(C.Morale=30) : I==6 ? void(C.RaidsLately=2) : void(C.Heads=20));
		assert(PerDay(C)<PerDay(Good));
	}
	static_assert(Room(12)==1.f && Room(24)==0.f && Room(40)==0.f && Room(0)==1.f);
	static_assert(Starters(0)==8 && Starters(1)==8 && Starters(2)==7 && Starters(4)==5 && Starters(8)==5);

	// Sixty days of a camp that does well: some more people, not a crowd.
	std::mt19937 Rng(3);
	std::uniform_real_distribution<float> Dice(0,1);
	double Heads=0;
	constexpr int Runs=2000;
	int Most=0;
	for (int R=0; R<Runs; ++R)
	{
		FCamp C=Good;
		int Since=0;
		for (int D=0; D<60; ++D) if (++Since>3 && Dice(Rng)<PerDay(C)) { C.Heads+=Together; Since=0; }
		Heads+=double(C.Heads)/Runs;
		Most=std::max(Most,C.Heads);
	}
	std::printf("after sixty good days: %.1f heads of 8, %d at most\n",Heads,Most);
	assert(Heads>13 && Heads<21 && Most<=Full+1);

	int Many=0;
	for (unsigned S=0; S<10000; ++S) Many+=Somebody(S*7919u);
	assert(Many>3700 && Many<4300);
	std::puts("find_rules: ok");
}
