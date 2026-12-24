// g++ -std=c++20 -Wall -Wextra -Werror Tools/Tests/stair_rules.cpp -o /tmp/stairs && /tmp/stairs
#include "../../Source/QuietRiftEnigma/Public/QRStairRules.h"
#include "../../Source/QuietRiftEnigma/Private/QRFrameRules.h"
#include <cassert>
#include <cstdio>
#include <random>
using namespace QRStairs;

// The house of the test: an upper floor everywhere but over the flight, walls at
// the low and the high end of the tile where asked for.
struct House { bool bWallLow, bWallHigh; };
static double Ground(double X, double Y, double Z)
{
	const bool bTile = Off(X) < Half && Off(Y) < Half;
	if (Z > 250 && !(bTile && Y < 0)) return Rise;
	if (bTile && Y < 0 && X > LowX && Z > SlopeAt(X) - 60) return SlopeAt(X);
	return 0;
}
static bool Solid(House H, FAt From, FAt To)
{
	// The walls keep the middle of a body 44 cm away.
	if (H.bWallLow && From.Z < 160 && Off(From.Y) < Half && From.X >= -156 && To.X < -156) return true;
	if (H.bWallHigh && Off(From.Y) < Half && From.X <= 156 && To.X > 156) return true;
	if (Ground(To.X, To.Y, From.Z) - From.Z > 45) return true;
	// The slope from below.
	return Off(To.X) < Half && To.Y > -Half && To.Y < 0 && To.X > LowX
		&& SlopeAt(To.X) > From.Z + 45 && SlopeAt(To.X) - Thick < From.Z + 185;
}
static bool Walk(House H, FAt Me, FAt Goal, int& Steps)
{
	for (Steps = 0; Steps < 4000; ++Steps)
	{
		FAt Aim = Goal;
		bool bStraight = false;
		if (Lead(Me, Goal)) Aim = Next(Me, Goal, bStraight);
		else if (std::hypot(Goal.X - Me.X, Goal.Y - Me.Y) < 30) return Off(Goal.Z - Me.Z) < 60;
		const double L = std::hypot(Aim.X - Me.X, Aim.Y - Me.Y);
		if (L < 1) return false;
		FAt To = { Me.X + (Aim.X - Me.X) / L * 5, Me.Y + (Aim.Y - Me.Y) / L * 5, Me.Z };
		if (Solid(H, Me, To))
		{
			// Along the wall, as the real step slides.
			const FAt A = { To.X, Me.Y, Me.Z }, B = { Me.X, To.Y, Me.Z };
			if (Off(A.X - Me.X) > 0.05 && !Solid(H, Me, A)) To = A;
			else if (Off(B.Y - Me.Y) > 0.05 && !Solid(H, Me, B)) To = B;
			else return false;
		}
		To.Z = Ground(To.X, To.Y, Me.Z);
		Me = To;
	}
	return false;
}

int main()
{
	using namespace QRFrame;
	// The box really lies under the slope, and one can walk on it.
	const double S = std::sin(PitchDegrees() / 57.29577951308232), C = std::cos(PitchDegrees() / 57.29577951308232);
	const FAt M = Middle();
	assert(std::abs(M.X - S * Thick / 2 - (LowX + HighX) / 2) < 1e-6 && std::abs(M.Z + C * Thick / 2 - (LowZ + Rise) / 2) < 1e-6);
	assert(std::abs(M.X - S * Thick / 2 - C * Length() / 2 - LowX) < 1e-6 && std::abs(M.Z + C * Thick / 2 + S * Length() / 2 - Rise) < 1e-6);
	assert(PitchDegrees() < 44.0);
	assert(std::abs(SlopeAt(0) - (LowZ + 170 * 300.0 / 347)) < 1e-6);

	// The landing is level with the floor above, and the tile takes walls and a roof.
	assert(Dimensions(Kind::Stairs).Z == Rise && Carries(Kind::Stairs) && !Deck(Kind::Stairs) && !Lid(Kind::Stairs) && !Edge(Kind::Ladder));
	assert(!Furniture(Kind::Stairs) && !Furniture(Kind::Ladder));
	const Pose Step{ Kind::Stairs, 0, 0, 40, 90 }, Floor{ Kind::Floor, 0, 0, 340, 90 };
	for (int I = 0; I < 4; ++I) assert(std::abs(Side(Step, I, Kind::Wall).Z - Side(Floor, I, Kind::Wall).Z) < 1e-9);
	// The top of a ladder shows over the floor it leads to, and stands clear of the wall.
	assert(Dimensions(Kind::Ladder).Z + Shift(Kind::Ladder).Z > Rise + 60 && LadderOutCm - Dimensions(Kind::Ladder).X / 2 > Dimensions(Kind::Wall).X / 2);
	assert(ClimbsUp(0) && ClimbsUp(-60) && !ClimbsUp(Rise));

	// Everybody arrives, up and down, whatever walls stand about.
	std::mt19937 Rng(7);
	std::uniform_real_distribution<double> Far(-700, 700), Part(0, 1);
	int Went = 0, Slowest = 0;
	for (int Try = 0; Try < 40000; ++Try)
	{
		const House H{ (Try & 1) != 0, (Try & 2) != 0 };
		FAt Low{ Far(Rng), Far(Rng), 0 }, High{ Far(Rng), Far(Rng), Rise };
		// With a wall on that side the way there is the wayfinder's business: they
		// set out in the tile. So is a way round the stairs or round the hole.
		if (H.bWallLow) Low = { -100 + Part(Rng) * 200, 60 + Part(Rng) * 120, 0 };
		else if (Low.X > -200) continue;
		if (H.bWallHigh) High = { -140 + Part(Rng) * 280, 60 + Part(Rng) * 500, Rise };
		if (High.Y < 60 && High.X < 210) continue;
		int Steps = 0;
		if (!Walk(H, Low, High, Steps)) { std::printf("up: %d %d from %.0f %.0f to %.0f %.0f\n", H.bWallLow, H.bWallHigh, Low.X, Low.Y, High.X, High.Y); return 1; }
		Slowest = std::max(Slowest, Steps);
		if (!Walk(H, High, Low, Steps)) { std::printf("down: %d %d from %.0f %.0f to %.0f %.0f\n", H.bWallLow, H.bWallHigh, High.X, High.Y, Low.X, Low.Y); return 1; }
		Slowest = std::max(Slowest, Steps);
		++Went;
	}
	assert(Went > 5000);
	// Nobody on the same floor as their goal is sent up or down.
	for (int I = 0; I < 2000; ++I)
	{
		const FAt A{ Far(Rng), Far(Rng), 0 }, B{ Far(Rng), Far(Rng), 0 };
		assert(!Lead(A, B) || Aside(A, B));
		const FAt U{ -400, Far(Rng), Rise }, V{ 400, Far(Rng), Rise };
		assert(!Lead(U, V) && !Lead(V, U));
	}
	// A store is in reach from its own floor: not through a ceiling, not down through the boards.
	static_assert(SameFloor(0, 0, 150) && !SameFloor(0, Rise, Rise + 150) && !SameFloor(-20, Rise, Rise + 150));
	static_assert(!SameFloor(Rise, 0, 150) && !SameFloor(Rise, 0, 300) && SameFloor(Rise, Rise, Rise + 240));
	static_assert(SameFloor(-180, 0, 150) && SameFloor(180, 0, 150) && SameFloor(240, 0, 260));   // a big one on a slope
	// The way in lies on the lowest floor of the house, the ground right under it counts as that floor.
	static_assert(Lower(Rise * 2, Rise) == Rise && Lower(Rise, 20) == 20 && Lower(20, -60) == 20 && Lower(0, 0) == 0);
	std::printf("stair_rules: ok (%d up and down, %d steps at most)\n", Went, Slowest);
}
