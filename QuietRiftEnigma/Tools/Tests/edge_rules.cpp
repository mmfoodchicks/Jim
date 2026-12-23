// g++ -std=c++20 -Wall -Wextra -Werror edge_rules.cpp -o /tmp/edge_rules && /tmp/edge_rules
#include "../../Source/QuietRiftEnigma/Public/QREdgeRules.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

int main()
{
	using namespace QREdge;
	for (const double Km : {8.0, 16.0, 64.0, 96.0})
	{
		const FRim R = Rim(Km, 5000);
		const double Half = Km * 500;
		assert(R.Exists() && R.WallM < Half);                    // the wall is on solid ground, also on a square plate
		assert(R.InnerM > 0.78 * Half + AheadM);                 // a new game starts on the .78 ring, clear of the first gusts
		assert(R.WallM - R.InnerM >= 500 && R.WallM - R.InnerM <= 5000);
		assert(Depth(R, 0) == 0 && Depth(R, R.InnerM) == 0 && Depth(R, R.WallM) == 1 && Depth(R, Half + 900) == 1);
		assert(Dust(R, R.InnerM - AheadM) == 0 && std::fabs(Dust(R, R.InnerM) - 0.25) < 1e-9 && std::fabs(Dust(R, R.WallM) - 1) < 1e-9);
		// It only gets worse on the way out.
		double Before = -1, Blown = -1;
		for (double At = R.InnerM - 100; At < Half; At += 5)
		{
			const double D = Dust(R, At), P = Push(Depth(R, At));
			assert(D >= Before && P >= Blown && D <= 1 && P <= 1);
			Before = D; Blown = P;
		}
		assert(WordAt(R, R.InnerM - 61) == EWord::None && WordAt(R, R.InnerM - 59) == EWord::Ahead);
		assert(WordAt(R, R.InnerM + 0.5 * (R.WallM - R.InnerM)) == EWord::Deep && WordAt(R, R.WallM) == EWord::Wall);
		assert(Forgets(R, R.InnerM - 201) && !Forgets(R, R.InnerM - 100));
		assert(!Lost(R, R.InnerM - AheadM) && !Lost(R, R.InnerM) && Lost(R, R.InnerM + 1) && Lost(R, Half + 900));
	}
	assert(!Rim(0, 5000).Exists() && !Rim(8, 0).Exists() && Depth({}, 1e9) == 0 && Dust({}, 1e9) == 0);
	assert(WordAt({}, 1e9) == EWord::None && Forgets({}, 0) && !Lost({}, 1e9));
	// The dev map and the full one.
	assert(Rim(8, 5000).InnerM == 3400 && Rim(8, 5000).WallM == 3960 && Rim(64, 5000).InnerM == 27200);

	// Walking straight out at a steady wish: the wall holds, whatever the pace.
	assert(Push(0) == 0 && Push(1) == 1 && std::fabs(Push(0.9) - 0.7) < 1e-9);
	const FRim R = Rim(8, 5000);
	for (const double Pace : {3.5, 6.0, 14.0})                    // m/s: on foot, running, mounted
	{
		double X = 3300;
		int Seconds = 0;
		for (; Seconds < 3600 * 4 && X < R.WallM; ++Seconds)
			for (int T = 0; T < 20; ++T) X += Lean({1, 0}, X, 0, Depth(R, X)).X * Pace / 20;
		assert(X <= R.WallM + 1);
		std::printf("%.1f m/s: %.0f m out after %d s\n", Pace, X, Seconds);
	}
	// Along the rim and back in: no slower.
	FStep S = Lean({0, 1}, 3950, 0, 1);
	assert(S.X == 0 && S.Y == 1);
	S = Lean({-1, 0.2}, 3950, 0, 1);
	assert(S.X == -1 && S.Y == 0.2);
	S = Lean({1, 1}, 3960, 0, 1);
	assert(std::fabs(S.X) < 1e-12 && S.Y == 1);
	S = Lean({0, -1}, 0, -3960, 1);
	assert(std::fabs(S.Y) < 1e-12);
	S = Lean({1, 0}, 100, 0, 0);
	assert(S.X == 1);
	S = Lean({1, 0}, 0, 0, 1);
	assert(S.X == 1);

	// The air: a warning at the edge, three times as bad at the wall.
	assert(Air(0) == 1 && Air(0.01) < 0.7 && std::fabs(Air(1) - 1.8) < 1e-9 && Air(5) == Air(1));
	std::puts("edge rules: ok");
}
