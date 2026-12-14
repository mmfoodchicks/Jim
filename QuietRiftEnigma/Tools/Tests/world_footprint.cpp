// Standalone policy test. Synthetic surface rings exercise sampling and
// spacing, not UE noise, navmesh or ground collision.
#include "../../Source/QuietRiftEnigma/Private/QRWorldFootprint.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

struct Point { double X, Y; };
static double Distance(Point A, Point B) { return std::hypot(A.X-B.X, A.Y-B.Y); }

int main()
{
	using namespace QRWorldFootprint;
	for (int V = 0; V <= 2; ++V)
	{
		assert(SizeKm(8, V, false) == 16 && SizeKm(64, V, false) == 64);
		assert(WreckKeepoutCm(V) == 30000);
	}
	assert(SizeKm(64,3,true,false) == 8 && SizeKm(8,3,false) == 8);
	assert(SizeKm(8,3,false,false) == 16 && SizeKm(64,3,false) == 64);
	assert(CellMeters(512,8) == 128 && CellMeters(512,16) == 512);
	assert(CellMeters(1,8) == 32 && SizeKm(300,3,false) == 256);
	assert(WreckKeepoutCm(3) > (384 * std::sqrt(2.0) + 30) * 100);
	int Draws = 0;
	auto Miss = [&](){ ++Draws; return 0; };
	auto OnlyLast = [](int Index){ return Index == 99; };
	assert(!PlaceWreck(2,100,Miss,OnlyLast) && Draws == 400);
	assert(PlaceWreck(3,100,Miss,OnlyLast) && Draws == 800);
	assert(!PlaceWreck(3,99,Miss,OnlyLast) && Draws == 1200);
	assert(!PlaceWreck(3,0,Miss,OnlyLast) && Draws == 1200);

	for (int Cell : {64,128})
	{
		const int N = 8000 / Cell;
		std::vector<Point> Cells;
		for (int I=0; I<N*N; ++I)
			Cells.push_back({(I%N+0.5-N*0.5)*Cell,(I/N+0.5-N*0.5)*Cell});
		for (unsigned Seed=0; Seed<2048; ++Seed)
		{
			std::mt19937 Rng(Seed);
			const double Az = Rng()*6.283185307/4294967296.0;
			const Point Start{3120*std::cos(Az),3120*std::sin(Az)};
			assert(std::abs(Start.X)+384 < 4000 && std::abs(Start.Y)+384 < 4000);
			std::vector<Point> Sites;
			for (int Site=0; Site<8; ++Site)
			{
				assert(PlaceWreck(3,N*N,[&](){return Rng()%(N*N);},[&](int Idx)
				{
					const Point P = Cells[Idx];
					const double R = Distance(P,{0,0});
					if (R <= 2800 || R >= 3400 || Distance(P,Start)*100 < WreckKeepoutCm(3)) return false;
					for (int J=0; J<Site; ++J)
						if (Distance(P,Sites[J]) < (Site<2 ? 2000 : J<2 ? 600 : 800)) return false;
					assert(std::abs(P.X)+30 < 4000 && std::abs(P.Y)+30 < 4000);
					Sites.push_back(P);
					return true;
				}));
			}
		}
	}
	std::puts("4096 synthetic surface layouts with both majors + six minors, version and fallback checks passed");
}
