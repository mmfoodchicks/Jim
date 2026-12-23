// g++ -std=c++20 -Wall -Wextra -Wshadow Tools/Tests/trait_rules.cpp -o /tmp/trait && /tmp/trait
#include "../../Source/QuietRiftEnigma/Private/QRTraitRules.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
using namespace QRTrait;

int main()
{
	static_assert(Count==25);
	std::set<std::string> Names;
	for (const FRow& Row : Rows)
	{
		assert(Row.Name[0] && Row.Says[0] && !std::strstr(Row.Says,"—"));
		assert(Names.insert(Row.Name).second);
		// Each does something, and nothing is so strong that it decides the game.
		const float Shares[]={Row.Work,Row.Morning,Row.Evening,Row.Happy,Row.Led,Row.Unled,Row.Travel,Row.Carry,Row.Tire,Row.Rest,
			Row.Slips,Row.Yield,Row.Heal,Row.Sight,Row.Eats,Row.Ill};
		float Off=std::fabs(Row.Nerve)+std::fabs(Row.Mood)+std::fabs(Row.Camp)+std::fabs(Row.Stays);
		for (const float S : Shares) { assert(S>=.6f && S<=1.4f); Off+=std::fabs(S-1.f); }
		assert(Off>.05f);
		assert(std::fabs(Row.Nerve)<=12.f && std::fabs(Row.Mood)<=6.f && std::fabs(Row.Camp)<=1.f && std::fabs(Row.Stays)<=.2f);
	}

	// Drawn from the name: always the same, evenly spread, never two that contradict each other.
	int Seen[Count]={}, Two=0;
	constexpr int Many=20000;
	double Work=0, Eats=0, Camp=0;
	for (unsigned Name=1; Name<=Many; ++Name)
	{
		const unsigned Hash=Name*2654435761u;
		const FPair Who=Of(Hash);
		assert(Of(Hash).First==Who.First && Of(Hash).Second==Who.Second);
		assert(Who.First>=0 && Who.First<Count && Who.Second<Count);
		++Seen[Who.First];
		if (Who.Second>=0) { ++Two; ++Seen[Who.Second]; assert(Rows[Who.First].Sort!=Rows[Who.Second].Sort); }
		const FRow All=Sum(Who);
		for (const float Day : {.1f,.4f})
			for (const float Mood : {30.f,80.f})
				for (const bool bLed : {false,true})
				{
					const float P=Pace(All,Day,Mood,bLed);
					assert(P>.8f && P<1.36f);
					Work+=P/8.;
				}
		Eats+=All.Eats; Camp+=All.Camp;
	}
	for (const int N : Seen) assert(N>Many*1.45/Count*.8 && N<Many*1.45/Count*1.25);
	assert(Two>Many*.42 && Two<Many*.48);
	// On average they are neither a gift nor a burden to the camp.
	std::printf("average pace %.3f, food %.3f, spirit %.3f\n",Work/Many,Eats/Many,Camp/Many);
	assert(std::fabs(Work/Many-1.)<.04 && std::fabs(Eats/Many-1.)<.02 && std::fabs(Camp/Many)<.05);
	// A big camp is not carried off by its characters.
	assert(Around(30.f,1.f)==CampMost && Around(-30.f,-1.f)==-CampMost && Around(1.f,1.f)==0.f);

	// Trades: a second craft that exists, is not their own, and has no desk for a job.
	for (int Craft=1; Craft<=13; ++Craft)
		for (unsigned Name=0; Name<50; ++Name)
		{
			const FTrade T=Trade(Craft,Name);
			assert(T.Was[0] && T.Also>=1 && T.Also<=13 && T.Also!=12 && T.Also!=Craft);
		}
	assert(Trade(0,5).Also==0 && Trade(99,5).Also==0 && Trade(-1,5).Also==0);
	std::puts("trait_rules: ok");
}
