#include "../../Source/QuietRiftEnigma/Public/Wildlife/QRFaunaCells.h"
#include <cassert>
#include <cstdio>
using namespace QRFaunaCells;

int main()
{
	const FEntry Plains[] = { {5.0, 3, 8, false}, {4.0, 2, 6, false}, {2.0, 1, 3, false}, {0.8, 1, 1, true} };
	const int N = 4;

	// Same seed and cell: same herd, whenever you come back.
	for (int X = -40; X < 40; ++X)
		for (int Y = -40; Y < 40; ++Y)
			for (int S = 0; S < Slots; ++S)
			{
				const FGroup A = Roll(1337, X, Y, S, Plains, N, 0.7, 0.2, false);
				const FGroup B = Roll(1337, X, Y, S, Plains, N, 0.7, 0.2, false);
				assert(A.Entry == B.Entry && A.Size == B.Size && A.U == B.U && A.V == B.V && A.HerdId == B.HerdId);
				if (A.Entry >= 0)
				{
					assert(A.Size >= Plains[A.Entry].MinGroup && A.Size <= Plains[A.Entry].MaxGroup);
					assert(A.U >= 0.15 && A.U <= 0.85 && A.V >= 0.15 && A.V <= 0.85);
					assert(A.HerdId >= 100000);
				}
				// Prey does not depend on the hour.
				const FGroup Night = Roll(1337, X, Y, S, Plains, N, 0.7, 0.2, true);
				if (A.Entry >= 0 && !Plains[A.Entry].bPredator) assert(Night.Entry == A.Entry && Night.Size == A.Size);
				// A hunter out by day is out at night too.
				if (A.Entry >= 0 && Plains[A.Entry].bPredator) assert(Night.Entry == A.Entry);
			}

	// Density lands near the target, whatever the herd size; hunters are a minority.
	long Animals = 0, Hunters = 0, HuntersNight = 0, Cells = 0;
	for (int X = 0; X < 300; ++X)
		for (int Y = 0; Y < 300; ++Y, ++Cells)
			for (int S = 0; S < Slots; ++S)
			{
				const FGroup G = Roll(77, X, Y, S, Plains, N, 0.7, 0.2, false);
				if (G.Entry >= 0) { if (Plains[G.Entry].bPredator) Hunters += G.Size; else Animals += G.Size; }
				const FGroup Nt = Roll(77, X, Y, S, Plains, N, 0.7, 0.2, true);
				if (Nt.Entry >= 0 && Plains[Nt.Entry].bPredator) HuntersNight += Nt.Size;
			}
	const double PerCell = double(Animals) / Cells;
	assert(PerCell > 1.6 && PerCell < 2.3);            // 3 slots x 0.7, less the hunter share
	assert(Hunters > 0 && Hunters * 20 < Animals);
	assert(HuntersNight > Hunters);
	std::printf("prey per cell %.2f, hunters day %ld night %ld over %ld cells\n", PerCell, Hunters, HuntersNight, Cells);

	// A different seed gives a different map.
	int Same = 0;
	for (int X = 0; X < 100; ++X)
		Same += Roll(1, X, 0, 0, Plains, N, 0.7, 0.2, false).Entry == Roll(2, X, 0, 0, Plains, N, 0.7, 0.2, false).Entry
			&& Roll(1, X, 0, 0, Plains, N, 0.7, 0.2, false).Size == Roll(2, X, 0, 0, Plains, N, 0.7, 0.2, false).Size;
	assert(Same < 95);

	// No rules or no budget: nothing.
	assert(Roll(1, 0, 0, 0, Plains, 0, 0.7, 0.2, false).Entry == -1);
	assert(Roll(1, 0, 0, 0, Plains, N, 0.0, 0.2, false).Entry == -1);

	// Offsets stay inside the spread and differ per member and per try.
	double Ax, Ay, Bx, By, Cx, Cy;
	Offset(5, 1, 2, 0, 0, 0, 400.0, Ax, Ay);
	Offset(5, 1, 2, 0, 1, 0, 400.0, Bx, By);
	Offset(5, 1, 2, 0, 0, 1, 400.0, Cx, Cy);
	assert(Ax >= -400 && Ax <= 400 && Ay >= -400 && Ay <= 400);
	assert((Ax != Bx || Ay != By) && (Ax != Cx || Ay != Cy));

	// The day's round.
	assert(PlaceAt(2) == EPlace::Shelter && PlaceAt(6) == EPlace::Water && PlaceAt(12) == EPlace::Feed);
	assert(PlaceAt(19) == EPlace::Water && PlaceAt(22) == EPlace::Shelter);

	// Hunting is remembered and heals: one head per 36 game hours.
	FCellMemory M;
	Lose(M, 10.0, 36.0); Lose(M, 10.0, 36.0); Lose(M, 11.0, 36.0);
	assert(M.Lost == 3 && Alive(5, M.Lost) == 2);
	Settle(M, 40.0, 36.0);  assert(M.Lost == 3);            // 30 h: nobody back yet
	Settle(M, 47.0, 36.0);  assert(M.Lost == 2);            // 37 h
	Settle(M, 60.0, 36.0);  assert(M.Lost == 2);            // checking often loses no time
	Settle(M, 82.5, 36.0);  assert(M.Lost == 1);            // 72 h since the first loss
	Settle(M, 500.0, 36.0); assert(M.Lost == 0 && Alive(5, M.Lost) == 5);
	assert(Alive(3, 9) == 0 && Alive(3, -2) == 3);
	// A kill after a long quiet spell starts a fresh clock.
	Lose(M, 900.0, 36.0); assert(M.Lost == 1 && M.AtHour == 900.0);
	// A clock that ran backwards (older save) changes nothing.
	Settle(M, 100.0, 36.0); assert(M.Lost == 1);

	// An elite that was taken stays gone, whatever the clock says, and its
	// territory is remembered for that alone.
	FCellMemory E;
	assert(E.Empty());
	E.Taken = 2; Lose(E, 10.0, 36.0);
	Settle(E, 5000.0, 36.0);
	assert(E.Lost == 0 && E.Taken == 2 && !E.Empty());

	// Arrivals: never on top of a player, never in plain view up close.
	assert(!CanAppear(5000, false, true, 12000, 26000));
	assert(CanAppear(15000, true, true, 12000, 26000));     // loading screen hides it
	assert(!CanAppear(15000, true, false, 12000, 26000));
	assert(CanAppear(15000, false, false, 12000, 26000));   // behind a ridge or the player's back
	assert(CanAppear(30000, true, false, 12000, 26000));

	// Departures.
	assert(!CanLeave(true, false, false, 99999, false, 70000, 100000));   // mount, dog
	assert(!CanLeave(false, true, false, 99999, false, 70000, 100000));   // wounded
	assert(!CanLeave(false, false, true, 99999, false, 70000, 100000));   // fighting or fleeing
	assert(!CanLeave(false, false, false, 60000, false, 70000, 100000));
	assert(!CanLeave(false, false, false, 80000, true, 70000, 100000));   // watched
	assert(CanLeave(false, false, false, 80000, false, 70000, 100000));
	assert(CanLeave(false, false, false, 120000, true, 70000, 100000));

	assert(Pull(0.0, 100.0, 0.35) == 35.0);

	// A trap 300 m off its herd is brought to 20 m from it, on its own side.
	const double X = Beside(30000.0, 0.0, BesideHerdCm, 50000.0), Y = Beside(-40000.0, 0.0, BesideHerdCm, 50000.0);
	assert(X == 1200.0 && Y == -1600.0);
	assert(Beside(900.0, 0.0, BesideHerdCm, 900.0) == 900.0);        // near enough already
	assert(Beside(500.0, 500.0, BesideHerdCm, 1.0e30) == 500.0);     // no herd: its own spot

	// Depth runs from the rim to the middle, whatever the map size.
	assert(Depth(32.0, 64.0) == 0.0 && Depth(0.0, 64.0) == 1.0 && Depth(24.0, 64.0) == 0.25);
	assert(Depth(3.0, 8.0) == 0.25 && Depth(40.0, 64.0) == 0.0 && Depth(1.0, 0.0) == 0.0);
	std::puts("fauna_cells passed");
	return 0;
}
