// Run from QuietRiftEnigma: c++ -std=c++20 Tools/Tests/tile_rings.cpp -o /tmp/qr_rings && /tmp/qr_rings
#include "../../Source/QuietRiftEnigma/Public/QRTileRings.h"
#include <cassert>
#include <set>
#include <utility>

struct FTile { int X = 0; int Y = 0; };

int main()
{
	using namespace QRTileRings;
	const int R = 2;

	// Six players, two sharing a tile, one a duplicate of the host: four rings at most, host first.
	const FTile Players[] = { {0,0}, {0,0}, {40,0}, {40,0}, {0,40}, {40,40}, {80,80} };
	FTile Centers[MaxCenters];
	const int Num = DistinctCenters(Players, 7, Centers);
	assert(Num == 4 && Centers[0].X == 0 && Centers[0].Y == 0 && Centers[3].X == 40 && Centers[3].Y == 40);

	// The union holds each tile once and never exceeds the budget.
	std::set<std::pair<int,int>> Wanted;
	for (int c = 0; c < Num; ++c)
		for (int dx = -R; dx <= R; ++dx)
			for (int dy = -R; dy <= R; ++dy)
			{
				const FTile T{ Centers[c].X + dx, Centers[c].Y + dy };
				assert(IsWanted(T, Centers, Num, R));
				Wanted.insert({ T.X, T.Y });
			}
	assert(static_cast<int>(Wanted.size()) == MaxWanted(R));

	// Two players side by side share most of a ring.
	const FTile Near[] = { {0,0}, {1,0} };
	FTile NearC[MaxCenters];
	const int NearNum = DistinctCenters(Near, 2, NearC);
	int Count = 0;
	for (int x = -4; x <= 5; ++x)
		for (int y = -4; y <= 4; ++y)
			if (IsWanted(FTile{ x, y }, NearC, NearNum, R)) ++Count;
	assert(Count == 30);   // 6 x 5, not 2 x 25

	// Hysteresis: one tile past the ring stays, two go.
	assert(!IsWanted(FTile{ 3, 0 }, NearC, 1, R) && !ShouldDrop(FTile{ 3, 0 }, NearC, 1, R));
	assert(ShouldDrop(FTile{ 4, 0 }, NearC, 1, R));
	// A tile the host left is kept while a guest still stands near it.
	const FTile Split[] = { {10,0}, {0,0} };
	assert(!ShouldDrop(FTile{ -2, 0 }, Split, 2, R));
	assert(ShouldDrop(FTile{ 5, 0 }, Split, 2, R));
	// No pawns this frame: nothing is wanted, nothing is dropped.
	assert(!IsWanted(FTile{ 0, 0 }, Split, 0, R) && !ShouldDrop(FTile{ 99, 99 }, Split, 0, R));

	// Nearest first.
	assert(NearestSq(FTile{ 9, 0 }, Split, 2) == 1 && NearestSq(FTile{ 2, 2 }, Split, 2) == 8);
	return 0;
}
