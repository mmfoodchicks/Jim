// g++ -std=c++20 -Wall -Wextra Tools/Tests/plant_rules.cpp -o /tmp/plant_rules && /tmp/plant_rules   (from QuietRiftEnigma)
#include "../../Source/QuietRiftEnigma/Private/QRPlantRules.h"
#include <cassert>
#include <cstdio>

using namespace QRPlant;

int main()
{
	// Dusk, and nothing else, opens a meltpod; it is worth the wait.
	static_assert(!SeamsOpen(.44) && SeamsOpen(.45) && SeamsOpen(.5) && SeamsOpen(.59) && !SeamsOpen(.6) && !SeamsOpen(0.) && !SeamsOpen(.95));
	static_assert(Gel(1, false) == 1 && Gel(1, true) == 2 && Gel(2, true) == 4);

	// Running through cuts; walking, distance and covered legs do not. One cut
	// is a nuisance, a patch run through is not.
	static_assert(Cuts(60, 600, false) && !Cuts(60, 350, false) && !Cuts(130, 600, false) && !Cuts(60, 600, true));
	static_assert(CutHealth * 5 < 50.f && CutHealth * 17 > 100.f);

	// A chimney rests long enough to cut resin (a stroke is about a second),
	// and two of them do not blow in step.
	int Blows = 0, Both = 0, Longest = 0, Run = 0;
	for (int T = 0; T < 2400; ++T)
	{
		const bool A = Vents(T, 11), B = Vents(T, 420);
		Blows += A; Both += A && B;
		Run = A ? 0 : Run + 1;
		Longest = Run > Longest ? Run : Longest;
	}
	assert(Blows > 500 && Blows < 700 && Both < Blows && Longest >= 17 && Longest <= 19);

	// A rare plant is one of several, in seven places, each once.
	for (const FStand& One : Stands)
	{
		int Same = 0;
		for (const FStand& Other : Stands) Same += Other.Biome == One.Biome;
		assert(Same == 1 && One.Share > .05f && One.Share <= .4f && StandIn(One.Biome) == &One);
	}
	static_assert(!StandIn("BasaltShelf") && !StandIn(""));
	std::puts("Plants: dusk pods, chimneys, blades and where the rare ones stand passed");
}
