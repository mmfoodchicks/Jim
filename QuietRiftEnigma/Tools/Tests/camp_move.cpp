// g++ -std=c++20 -Wall -Wextra Tools/Tests/camp_move.cpp -o /tmp/camp_move && /tmp/camp_move   (from QuietRiftEnigma)
#include "../../Source/QuietRiftEnigma/Private/QRCampMoveRules.h"
#include <cassert>
#include <cstdio>

using namespace QRCampMove;

int main()
{
	// Joining: the neighbour must have food to share and beds for all of them.
	static_assert(TakesIn(10, 30, 3.f, 5) && !TakesIn(10, 30, 1.f, 5) && !TakesIn(27, 30, 3.f, 5));

	// Only beaten raiders run, and only while enough are left to live somewhere.
	static_assert(Flees(true, true, true, 12, 2) && Flees(true, true, false, 5, 2) && !Flees(true, true, false, 12, 2));
	static_assert(!Flees(false, true, true, 5, 2) && !Flees(true, false, true, 5, 2) && !Flees(true, true, true, 2, 2));

	// A split leaves two camps that can both live, and the old one below the
	// size at which it would split again.
	for (int People = CrowdedAt; People <= 30; ++People)
	{
		assert(Leavers(People) > 2 && People - Leavers(People) >= 10);
	}
	static_assert(CrowdedAt - Leavers(CrowdedAt) < CrowdedAt);

	// Growing half a person a day from five, a camp is crowded after three weeks
	// and not before the second.
	static_assert((CrowdedAt - 5) / .5f + CrowdedHours / 24.f > 14.f && (CrowdedAt - 5) / .5f < 30.f);

	static_assert(Choose(true, true, true) == EWhat::Join && Choose(false, true, true) == EWhat::Flee && Choose(false, false, false) == EWhat::Nothing);
	static_assert(FarM > NearM && UnseenM < NearM && GapHours < RestHours);
	std::puts("Camps that join, move and split passed");
}
