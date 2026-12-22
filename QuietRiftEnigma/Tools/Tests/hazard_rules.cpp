// g++ -std=c++20 -Wall -Wextra -Werror hazard_rules.cpp -o /tmp/hazard_rules && /tmp/hazard_rules
//
// Bad air, contamination, cold and radiation: is a danger a price somebody
// can pay, and does the right clothing pay it for them?
#include "../../Source/QuietRiftEnigma/Private/QRHazardRules.h"
#include "../../Source/QuietRiftEnigma/Private/QRWreckRules.h"
#include <cassert>
#include <cstdio>

int main()
{
	using namespace QRHazard;
	const FGear Bare, Mask{true,false,false}, Suited{true,true,false}, Warm{false,false,true};
	const float Work=QRWreck::EmptyDangerousSeconds;

	// Air: one breath is enough to clear a room out in one go, but not by much;
	// a mask makes it nothing.
	const float Breath1=100.f/FoulAir;
	assert(Breath1>Work+1.f && Breath1<Work*1.5f);
	assert(Breath(Mask)==0.f && Breath(Bare)==1.f);

	// Contamination: one go without gear makes you ill. In two goes, with a
	// real pause between them, it does not. A mask alone is enough for one go.
	assert(DoseAfter(0.f,DosePerSecond*Dose(Bare)*Work,Work)>=DoseFull);
	float Held=DoseAfter(0.f,DosePerSecond*Dose(Bare)*Work*.5f,Work*.5f);
	assert(Held>=DoseFelt && Held<DoseFull);
	Held=DoseAfter(Held,0.f,60.f);
	assert(DoseAfter(Held,DosePerSecond*Dose(Bare)*Work*.5f,Work*.5f)<DoseFull);
	assert(DosePerSecond*Dose(Mask)*Work<DoseFelt);
	assert(Dose(Suited)==0.f);
	assert(DoseAfter(10.f,0.f,60.f)==0.f && DoseAfter(99.f,50.f,1.f)==DoseFull);
	// Being poisoned leaves some of it: walking straight back in poisons again
	// sooner, waiting a minute does not.
	assert(DoseAfterSickness<DoseFull && DoseAfterSickness>0.f);

	// Cold and radiation cost health somebody can spare, and gear takes most
	// or all of it. Nobody dies of one room at full health.
	assert(ColdHealth*Work<25.f && RadHealth*Work<40.f && RadHealth>ColdHealth);
	assert(Cold(Warm)==0.f && Cold(Bare)==1.f);
	assert(Rad(Suited)*RadHealth*Work<10.f && Rad(Bare)==1.f);

	// A filter lasts long enough to matter and not for ever.
	const float Minutes=120.f/FilterPerSecond/60.f;
	assert(Minutes>=8.f && Minutes<=15.f);
	std::printf("hazard rules: a breath lasts %.0f s, a room takes %.0f s, a filter %.0f min\n",Breath1,Work,Minutes);
}
