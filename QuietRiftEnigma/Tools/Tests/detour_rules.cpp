// g++ -std=c++20 -Wall -Wextra -Werror detour_rules.cpp -o /tmp/detour_rules && /tmp/detour_rules
#include "../../Source/QuietRiftEnigma/Private/QRDetourRules.h"
#include <cassert>
#include <chrono>
#include <cstdio>

using namespace QRDetour;
using QRWays::EFound;

// A drawing of walls seen from above, and a person 76 cm wide who slides along
// whatever is in the way: what FQRNPCMovement does in the game.
struct FBox { double X, Y, HalfX, HalfY, Yaw; };
static std::vector<FBox> Walls;
static std::vector<std::pair<FPoint, FPoint>> Doorways;   // the middle, and which way through
constexpr double Body = 38.0;

static bool Push(FPoint& P)
{
	for (const FBox& B : Walls)
	{
		const double C = std::cos(B.Yaw * 0.017453292519943295), S = std::sin(B.Yaw * 0.017453292519943295);
		const double Dx = P.X - B.X, Dy = P.Y - B.Y;
		const double Lx = Dx * C + Dy * S, Ly = -Dx * S + Dy * C;
		const double Nx = Lx - std::clamp(Lx, -B.HalfX, B.HalfX), Ny = Ly - std::clamp(Ly, -B.HalfY, B.HalfY);
		const double Away = std::hypot(Nx, Ny);
		if (Away >= Body) continue;
		if (Away < 1.0e-6) return false;
		const double By = (Body + 0.1 - Away) / Away;
		P.X += (Nx * C - Ny * S) * By;
		P.Y += (Nx * S + Ny * C) * By;
	}
	return true;
}
static bool Free(FPoint P)
{
	const FPoint Was = P;
	return Push(P) && Gap(P, Was) < 1.0;
}
static bool Move(FPoint& P, const FPoint& To, double Cm)
{
	const double Left = Gap(P, To);
	if (Left < 0.01) return true;
	FPoint Next = P;
	Next.X += (To.X - P.X) / Left * std::min(Cm, Left);
	Next.Y += (To.Y - P.Y) / Left * std::min(Cm, Left);
	if (!Push(Next) || !Push(Next)) return false;
	P = Next;
	return true;
}
static bool Step(const FPoint& From, const FPoint& To, FPoint& Out)
{
	Out = From;
	for (int I = 0; I < int(Gap(From, To) / 10.0) + 2; ++I) if (!Move(Out, To, 10.0)) return false;
	return true;
}
static const auto Never = [] { return false; };

// A wall tile of 4 m, or one with a doorway of 1.2 m in its middle.
static void Tile(double Hx, double Hy, double Yaw, double Lx, double Ly, double Turn, bool bDoorway)
{
	const double C = std::cos(Yaw * 0.017453292519943295), S = std::sin(Yaw * 0.017453292519943295);
	const auto Put = [&](double Ax, double Ay, double HalfY)
	{
		const double Tc = std::cos(Turn * 0.017453292519943295), Ts = std::sin(Turn * 0.017453292519943295);
		const double Px = Lx + Ax * Tc - Ay * Ts, Py = Ly + Ax * Ts + Ay * Tc;
		Walls.push_back({Hx + Px * C - Py * S, Hy + Px * S + Py * C, 10.0, HalfY, Yaw + Turn});
	};
	if (bDoorway)
	{
		Put(0, -130, 70);
		Put(0, 130, 70);
		const double Through = (Yaw + Turn) * 0.017453292519943295;
		Doorways.push_back({{Hx + Lx * C - Ly * S, Hy + Lx * S + Ly * C, 0.0}, {std::cos(Through), std::sin(Through), 0.0}});
	}
	else Put(0, 0, 200);
}
// The same walls as the game tells the search about them.
static void Tell(FLook& Look)
{
	for (const FBox& B : Walls)
	{
		const double C = -std::sin(B.Yaw * 0.017453292519943295) * B.HalfY, S = std::cos(B.Yaw * 0.017453292519943295) * B.HalfY;
		Look.Wall({B.X - C, B.Y - S, 0.0}, {B.X + C, B.Y + S, 0.0});
	}
}
static void Cabin(double Hx, double Hy, double Yaw, int Door)
{
	Tile(Hx, Hy, Yaw, 200, 0, 0, Door == 0);
	Tile(Hx, Hy, Yaw, 0, 200, 90, Door == 1);
	Tile(Hx, Hy, Yaw, -200, 0, 180, Door == 2);
	Tile(Hx, Hy, Yaw, 0, -200, 270, Door == 3);
}

// Walks the points one after the other, as somebody in the game would.
static double Walked(FPoint Me, const std::vector<FPoint>& Way)
{
	double Sum = 0.0;
	for (const FPoint& P : Way)
	{
		for (int I = 0; I < 400 && Gap(Me, P) > PassedCm; ++I)
		{
			const FPoint Was = Me;
			assert(Move(Me, P, 3.0));
			Sum += Gap(Was, Me);
		}
		assert(Gap(Me, P) <= PassedCm);
	}
	return Sum;
}

int main()
{
	std::vector<FPoint> Way;
	// The grid turns with the house: every doorway is the middle of a square.
	{
		for (const FScale& Scale : {Close, Wide})
		{
			const FGrid G = FGrid::On({1234.0, -987.0, 0.0}, {300.0, 400.0, 0.0}, 27.0, Scale);
			assert(Gap(G.At(G.Across * G.Across / 2), {1234.0, -987.0, 0.0}) < Scale.SquareCm * 0.71);
			for (int I = 0; I < G.Across * G.Across; ++I) assert(G.Of(G.At(I)) == I);
			assert(G.Of({90000.0, 0.0, 0.0}) == -1);
			const int Mark = G.Of({300.0, 400.0, 0.0});
			assert(Mark >= 0 && Gap(G.At(Mark), {300.0, 400.0, 0.0}) < 0.01);
		}
	}
	// How far apart two stretches are.
	assert(Apart({0, 0, 0}, {10, 0, 0}, {5, -5, 0}, {5, 5, 0}) == 0.0);
	assert(std::abs(Apart({0, 0, 0}, {10, 0, 0}, {5, 3, 0}, {5, 9, 0}) - 3.0) < 1.0e-9);
	assert(std::abs(Apart({0, 0, 0}, {10, 0, 0}, {13, 4, 0}, {20, 4, 0}) - 5.0) < 1.0e-9);
	assert(std::abs(Apart({0, 0, 0}, {10, 0, 0}, {2, 2, 0}, {8, 2, 0}) - 2.0) < 1.0e-9);

	// Into a cabin and out of it again, whichever way it stands and wherever
	// the door is. Out in front of the wrong wall the straight way ends there.
	for (int Turn = 0; Turn < 360; Turn += 27)
		for (int Door = 0; Door < 4; ++Door)
		{
			Walls.clear();
			const FPoint House{520.0, -310.0, 0.0};
			Cabin(House.X, House.Y, Turn, Door);
			const FPoint Out{-410.0, 260.0, 0.0}, In{560.0, -280.0, 0.0};
			for (const bool bIn : {true, false})
				for (const bool bTold : {true, false})
					for (const FScale& Scale : {Close, Wide})
					{
						const FPoint From = bIn ? Out : In, To = bIn ? In : Out;
						const FGrid G = FGrid::On(From, House, Turn, Scale);
						FLook Look(G, From, G.Of(To));
						if (bTold) Tell(Look);
						assert(Look.Find(Step, Never, Way) == EFound::Yes);
						for (const FPoint& P : Way) assert(Free(P));
						assert(Gap(Way.back(), To) < Scale.SquareCm * 0.75);
						assert(Walked(From, Way) < 2600.0);
						assert(Look.Asked() < 250);
						// Knowing the walls it finds the door at once.
						if (bTold) assert(Look.Blocked() == 0 && Look.Asked() < 30);
					}
		}

	// From one house into another that stands at any angle to it, on the squares
	// of the first or of the second. Without being told of the doorways one in
	// twenty found no way (of two metre squares one in two).
	for (const FScale& Scale : {Close, Wide})
		for (int Turn = 0; Turn < 360; Turn += 90)
			for (int Door = 0; Door < 4; ++Door)
				for (int Other = 3; Other < 90; Other += 9)
					for (int Shift = 0; Shift < 2; ++Shift)
					{
						Walls.clear();
						Doorways.clear();
						const FPoint A{0.0, 0.0, 0.0}, B{900.0 + 53.0 * Shift, 350.0 - 31.0 * Shift, 0.0};
						Cabin(A.X, A.Y, Turn + 7.0, Door);
						Cabin(B.X, B.Y, Other, (Door + Shift + 1) % 4);
						for (const bool bFirst : {true, false})
						{
							const FGrid G = bFirst ? FGrid::On(A, A, Turn + 7.0, Scale) : FGrid::On(A, B, Other, Scale);
							FLook Look(G, A, G.Of(B));
							Tell(Look);
							for (const auto& One : Doorways) Look.Doorway(One.first, One.second);
							assert(Look.Find(Step, Never, Way) == EFound::Yes);
							for (const FPoint& P : Way) assert(Free(P));
							assert(Walked(A, Way) < 5000.0);
						}
					}

	// A long palisade with one gate, 18 m along it.
	{
		Walls.clear();
		for (int I = -8; I < 8; ++I) if (I != 4) Tile(0, 0, 0, 0, I * 400.0, 0, false);
		const auto Same = [](const FPoint& A, const FPoint& B) { return Gap(A, B) < 0.01; };
		const FPoint From{-300.0, -200.0, 0.0}, To{500.0, -300.0, 0.0};
		const FGrid G = FGrid::On(From, {0.0, 0.0, 0.0}, 0.0);
		FLook Look(G, From, G.Of(To));
		const auto T0 = std::chrono::steady_clock::now();
		// In slices, a little of it in every frame.
		int Slices = 0;
		EFound Found = EFound::OutOfTime;
		while (Found == EFound::OutOfTime)
		{
			int Left = 60;
			Found = Look.Find(Step, [&] { return --Left < 0; }, Way);
			assert(++Slices < 200);
		}
		const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - T0).count();
		assert(Found == EFound::Yes && Slices > 1);
		const double Cm = Walked(From, Way);
		std::printf("palisade: %.0f m on foot, %d steps asked, %d slices, %.1f ms\n", Cm / 100.0, Look.Asked(), Slices, Ms);
		assert(Cm > 3200.0 && Cm < 4800.0);
		// The same answer all in one go.
		FLook Whole(G, From, G.Of(To));
		std::vector<FPoint> Again;
		assert(Whole.Find(Step, Never, Again) == EFound::Yes && Whole.Asked() == Look.Asked());
		assert(std::equal(Way.begin(), Way.end(), Again.begin(), Again.end(), Same));
	}

	// A camp of 60 by 60 m behind a palisade with one gate at the far end, and a
	// field outside. Metre by metre there is no way within reach; the wide look
	// finds the gate, out and back in.
	for (const double Yaw : {0.0, 33.0})
	{
		Walls.clear();
		constexpr int Tiles = 15;
		for (int I = 0; I < Tiles; ++I)
		{
			const double At = (I - Tiles / 2) * 400.0, Edge = Tiles * 200.0;
			Tile(0, 0, Yaw, Edge, At, 0, false);
			Tile(0, 0, Yaw, -Edge, At, 180, false);
			Tile(0, 0, Yaw, At, Edge, 90, false);
			if (I != Tiles / 2) Tile(0, 0, Yaw, At, -Edge, 270, false);
		}
		const FPoint In{120.0, 2400.0, 0.0}, Out{-200.0, 3700.0, 0.0};
		for (const bool bOut : {true, false})
		{
			const FPoint From = bOut ? In : Out, To = bOut ? Out : In;
			const FPoint Mark{Walls[0].X, Walls[0].Y, 0.0};
			const FGrid Small = FGrid::On(From, Mark, Yaw), Big = FGrid::On(From, Mark, Yaw, Wide);
			FLook Short(Small, From, Small.Of(To)), Long(Big, From, Big.Of(To));
			Tell(Short);
			Tell(Long);
			const auto T0 = std::chrono::steady_clock::now();
			const EFound First = Short.Find(Step, [&] { return Short.Asked() > 600; }, Way);
			const auto T1 = std::chrono::steady_clock::now();
			assert(First != EFound::Yes);
			assert(Long.Find(Step, Never, Way) == EFound::Yes);
			const auto T2 = std::chrono::steady_clock::now();
			const double Cm = Walked(From, Way);
			std::printf("camp: near %d steps asked %.1f ms, wide %d steps asked %.1f ms, %.0f m on foot\n", Short.Asked(),
				std::chrono::duration<double, std::milli>(T1 - T0).count(), Long.Asked(), std::chrono::duration<double, std::milli>(T2 - T1).count(), Cm / 100.0);
			assert(Cm > 12000.0 && Cm < 20000.0 && Long.Asked() < 1000);
		}
	}

	// Walled in: no, and soon.
	{
		Walls.clear();
		Cabin(0.0, 0.0, 12.0, -1);
		const FPoint From{-700.0, 0.0, 0.0};
		const FGrid G = FGrid::On(From, {0.0, 0.0, 0.0}, 12.0);
		FLook Look(G, From, G.Of({0.0, 0.0, 0.0}));
		assert(Look.Find(Step, Never, Way) == EFound::No && Way.empty());
		std::printf("walled in: %d steps asked\n", Look.Asked());
		assert(Look.Asked() < 400);
	}

	// Squares near a point, the nearest first.
	{
		const FGrid G = FGrid::On({0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, 0.0);
		const std::vector<int> Close = Around(G, {120.0, 10.0, 0.0}, 150.0);
		assert(Close.size() >= 5 && Gap(G.At(Close[0]), {100.0, 0.0, 0.0}) < 0.01);
		for (size_t I = 1; I < Close.size(); ++I) assert(Gap(G.At(Close[I - 1]), {120.0, 10.0, 0.0}) <= Gap(G.At(Close[I]), {120.0, 10.0, 0.0}));
	}

	// Stuck: only while they try to walk and get nowhere.
	{
		FHeadway H;
		FPoint Me;
		bool bStuck = false;
		double Now = 10.0;
		for (int I = 0; I < 60; ++I, Now += 1.0 / 30.0) { Me.X += 130.0 / 30.0; bStuck |= H.Stuck(Now, Me, 130.0); }
		assert(!bStuck);
		int Frames = 0;
		while (!H.Stuck(Now, Me, 130.0)) { Now += 1.0 / 30.0; ++Frames; }
		assert(Frames < 50);
		// They stood there for a while with nowhere to go, then set off again.
		Now += 20.0;
		assert(!H.Stuck(Now, Me, 130.0));
	}
	std::puts("detour rules: ok");
}
