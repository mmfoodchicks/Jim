// g++ -std=c++20 -Wall -Wextra -I../../Source/QRItems/Public magazine_rules.cpp -o /tmp/magazine_rules && /tmp/magazine_rules
#include "QRMagazineRules.h"
#include <cassert>
#include <cstdio>

using namespace QRMag;

static_assert(Find("MAG_RIFLE") && Find("MAG_RIFLE")->Holds == 30 && !Find("ATT_EXT_MAG"));
static_assert(ForRound("AMO_DMR") == Find("MAG_DMR") && !ForRound("AMO_SHOTGUN") && !ForRound("AMO_SNIPER") && !ForRound(""));

int main()
{
	const FKind& R = *Find("MAG_RIFLE");
	assert(In(R, -1) == 0 && In(R, 0) == 0 && In(R, 17) == 17 && In(R, 99) == 30);

	// A fuller one goes in, an emptier one never does.
	assert(Helps(R, 30, 12, true) && Helps(R, 15, 12, true) && !Helps(R, 12, 12, false) && !Helps(R, 0, 0, false));
	// Five rounds are better than none, but not than thirty loose ones.
	assert(Helps(R, 5, 0, false) && !Helps(R, 5, 0, true));

	// The fullest; in reach before deep; deep and full before close and nearly empty.
	assert(Worth(R, 30, true, false) > Worth(R, 20, true, true));
	assert(Worth(R, 20, true, false) > Worth(R, 30, false, true));
	assert(Worth(R, 30, false, false) > Worth(R, 10, true, true));
	assert(Worth(R, 30, true, true) > Worth(R, 30, true, false));

	// Every swap is under two seconds, thirty loose rounds take far longer.
	for (const double Bare : {1.7, 2.1, 2.4, 2.8}) assert(SwapSeconds(Bare) < 2.0 && SwapSeconds(Bare) >= 1.1);
	assert(LooseSeconds(2.4, 30) > 3.5 * SwapSeconds(2.4) && LooseSeconds(2.4, 2) < 3.0);
	assert(LooseSeconds(2.4, 100) <= 2.4 + 6.0 + 1e-9 && LooseSeconds(2.4, -3) == 2.4);
	// Filling a magazine beforehand and swapping costs more time than loading
	// loose rounds once: what it buys is time in a fight.
	assert(SecondsARound * 30 + SwapSeconds(2.4) > LooseSeconds(2.4, 30));
	std::puts("magazine_rules ok");
}
