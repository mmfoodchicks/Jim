// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/stock_rules.cpp -o /tmp/stock && /tmp/stock
#include "../../Source/QuietRiftEnigma/Public/QRStockRules.h"
#include "../../Source/QuietRiftEnigma/Private/QRHuntRules.h"
#include "../../Source/QuietRiftEnigma/Private/QRWorkdayRules.h"
#include <cassert>
#include <cstdio>
using namespace QRStock;

int main()
{
	// Every good has its own id and somebody who brings it.
	for (int I=0; I<GoodCount; ++I)
	{
		assert(Find(Goods[I].Id)==I && Goods[I].Name[0] && Goods[I].Crew[0]);
		for (int J=I+1; J<GoodCount; ++J) assert(Goods[I].Id!=Goods[J].Id);
	}
	static_assert(OfStore(QRDepot::Kind::Timber)==int(Good::Timber) && OfStore(QRDepot::Kind::Ore)==int(Good::Ore));
	static_assert(OfStore(QRDepot::Kind::General)<0 && OfStore(QRDepot::Kind::Pantry)<0 && OfStore(QRDepot::Kind::Armory)<0);

	// The words an order carries.
	int G=0, W=0;
	assert(Parse("Timber 50",G,W) && G==int(Good::Timber) && W==50);
	assert(Parse("Meals -1",G,W) && G==int(Good::Meals) && W==NoWish);
	assert(Parse("Ore 0",G,W) && W==0);
	for (const char* Bad : {"Timber","Timber ","Timber 51","Timber -2","Gold 50","Timber 99999","Timber 5x"," 50","Timber -"})
		assert(!Parse(Bad,G,W));

	// Without a wish nothing changes; with one the whole kind counts.
	static_assert(Call(NoWish,16,9,40).Wanted==16 && Call(NoWish,16,9,40).Have==9);
	static_assert(Call(50,16,9,40).Wanted==50 && Call(50,16,9,40).Have==40);
	static_assert(Call(0,16,0,0).Have>=Call(0,16,0,0).Wanted);      // nobody goes
	static_assert(Want(NoWish,24)==24 && Want(0,24)==0 && Want(100,24)==100);

	// Hunters. As before without a wish and with a balanced head.
	using QRHunt::Wanted;
	for (int Meat=0; Meat<30; ++Meat)
		for (int Hides=0; Hides<6; ++Hides)
			assert(Wanted(Meat,Hides,6,NoWish,NoWish,0)==(Meat<6 || (Hides<3 && Meat<12)));
	assert(!Wanted(0,0,6,0,NoWish,0) && !Wanted(0,0,6,0,0,0));       // told not to
	assert(Wanted(49,9,6,50,NoWish,0) && !Wanted(50,9,6,50,NoWish,0));
	assert(Wanted(90,9,6,NoWish,10,0) && !Wanted(90,10,6,NoWish,10,0));
	assert(Wanted(8,3,6,NoWish,NoWish,1) && Wanted(6,4,6,NoWish,NoWish,2) && !Wanted(6,4,6,NoWish,NoWish,0));

	// A cook's priority: food that turns first, or the biggest dish.
	using QRWorkday::CookScore;
	static_assert(CookScore(2,4,.5f,30.f)==CookScore(2,4,.5f,30.f,0));
	static_assert(CookScore(2,2,.7f,30.f,1)>CookScore(2,5,.0f,30.f,1));
	static_assert(CookScore(2,2,.7f,30.f,2)<CookScore(2,5,.0f,30.f,2));
	static_assert(CookScore(3,2,.7f,30.f,1)<0.f);                    // never a waste of food
	std::puts("stock rules: ok");
}
