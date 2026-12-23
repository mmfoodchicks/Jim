// g++ -std=c++20 -O2 -Wall -Wextra -Werror cave_rules.cpp -o /tmp/cave_rules && /tmp/cave_rules
#include "../../Source/QuietRiftEnigma/Private/QRCaveRules.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>

using namespace QRCave;

static FPoint Minus(const FPoint& A, const FPoint& B) { return {A.X - B.X, A.Y - B.Y, A.Z - B.Z}; }

// Somebody 84 cm wide and 1.92 m tall, a hand's breadth over the floor.
static bool Stands(const FSkin& Skin, const FPoint& Foot)
{
	for (double Up = 0.55; Up <= 1.95; Up += 0.35)
		for (int Turn = 0; Turn < 8; ++Turn)
			if (Skin.At({Foot.X + 0.42 * std::cos(Turn * 0.7853981633974483), Foot.Y + 0.42 * std::sin(Turn * 0.7853981633974483), Foot.Z + Up}) < 0.0) return false;
	return true;
}
static double Floor(const FSkin& Skin, double X, double Y, double From)
{
	double Z = From + 0.9;
	if (Skin.At({X, Y, Z}) < 0.0) return -99.0;
	while (Z > -0.2 && Skin.At({X, Y, Z}) > 0.0) Z -= 0.05;
	return std::max(0.0, Z);                 // the ground lies under it
}

int main(int Count, char** Given)
{
	const bool bPrint = Count > 1 && !std::strcmp(Given[1], "obj");
	int Most = 0;
	double Slowest = 0.0;
	for (std::uint32_t Seed = 1; Seed <= 40; ++Seed)
	{
		const ESize Size = Seed % 4 == 0 ? ESize::Den : Seed % 4 == 1 ? ESize::Working : ESize::Vein;
		const FPlan C = Make(Seed * 7919u, Size);
		assert(C.Rooms.size() == (Size == ESize::Den ? 2u : Size == ESize::Working ? 4u : 5u) && C.Ways.size() == C.Rooms.size());

		// Rock between rooms that have no way between them, and none sticks out.
		for (size_t A = 0; A < C.Rooms.size(); ++A)
		{
			assert(Flat(C.Rooms[A].At, {}) + C.Rooms[A].Round + RockM + 1.2 < ReachM);
			for (size_t B = A + 1; B < C.Rooms.size(); ++B)
				if (Flat(C.Rooms[A].At, C.Rooms[B].At) - C.Rooms[A].Round - C.Rooms[B].Round < 1.3)
				{
					std::printf("seed %u: rooms %zu and %zu too close\n", Seed, A, B);
					return 1;
				}
		}

		FSkin Skin(C);
		const auto T0 = std::chrono::steady_clock::now();
		int Slices = 1;
		while (!Skin.Work([] { return true; })) ++Slices;
		Slowest = std::max(Slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - T0).count());
		Most = std::max(Most, int(Skin.Triangles.size() / 3));
		assert(Slices > 100 && Skin.Points.size() == Skin.Out.size());

		// A closed skin: every edge has two sides, except at the bottom under the
		// ground, and every triangle looks out of the rock (Unreal's front: the
		// corners run clockwise).
		std::map<std::pair<int, int>, int> Edges;
		int Wrong = 0;
		for (size_t I = 0; I < Skin.Triangles.size(); I += 3)
		{
			const int T[3] = {Skin.Triangles[I], Skin.Triangles[I + 1], Skin.Triangles[I + 2]};
			for (int N = 0; N < 3; ++N) ++Edges[{T[N], T[(N + 1) % 3]}];
			const FPoint U = Minus(Skin.Points[size_t(T[1])], Skin.Points[size_t(T[0])]), V = Minus(Skin.Points[size_t(T[2])], Skin.Points[size_t(T[0])]);
			const FPoint N{U.Y * V.Z - U.Z * V.Y, U.Z * V.X - U.X * V.Z, U.X * V.Y - U.Y * V.X};
			const FPoint& O = Skin.Out[size_t(T[0])];
			Wrong += N.X * O.X + N.Y * O.Y + N.Z * O.Z > 0.0;
		}
		for (const auto& [Edge, Times] : Edges)
		{
			const auto Back = Edges.find({Edge.second, Edge.first});
			if (Back == Edges.end() || Back->second != Times)
				assert(Skin.Points[size_t(Edge.first)].Z < -0.1 && Skin.Points[size_t(Edge.second)].Z < -0.1);
		}
		if (Wrong * 50 >= int(Skin.Triangles.size() / 3)) std::printf("%d of %zu the wrong way round\n", Wrong, Skin.Triangles.size() / 3);
		assert(Wrong * 50 < int(Skin.Triangles.size() / 3));

		// One piece: nothing floats before the mouth.
		{
			std::map<int, std::vector<int>> Beside;
			for (const auto& One : Edges) Beside[One.first.first].push_back(One.first.second);
			std::vector<int> Next{Skin.Triangles[0]};
			std::map<int, bool> Been{{Next[0], true}};
			for (size_t I = 0; I < Next.size(); ++I)
				for (const int N : Beside[Next[I]]) if (!Been[N]) { Been[N] = true; Next.push_back(N); }
			assert(Next.size() == Beside.size());
		}

		// On foot from outside into every room and back, a quarter of a metre at
		// a time, never a step higher than 40 cm.
		{
			constexpr double Pace = 0.25;
			std::map<std::pair<int, int>, double> Been;
			std::vector<std::pair<int, int>> Next;
			const auto Key = [&](const FPoint& P) { return std::pair<int, int>{int(std::round(P.X / Pace)), int(std::round(P.Y / Pace))}; };
			const std::pair<int, int> Start = Key(C.Mouth);
			assert(Stands(Skin, {C.Mouth.X, C.Mouth.Y, 0.0}));
			Been[Start] = 0.0;
			Next.push_back(Start);
			for (size_t I = 0; I < Next.size(); ++I)
			{
				const double From = Been[Next[I]];
				for (const auto& [Dx, Dy] : {std::pair<int, int>{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
				{
					const std::pair<int, int> To{Next[I].first + Dx, Next[I].second + Dy};
					const FPoint P{To.first * Pace, To.second * Pace, 0.0};
					// Outside is only looked at close to the mouth.
					if (Been.count(To) || (P.X < C.Sill.X && Flat(P, C.Mouth) > 5.0)) continue;
					const double Z = Floor(Skin, P.X, P.Y, From);
					if (Z < -1.0 || std::abs(Z - From) > 0.4 || !Stands(Skin, {P.X, P.Y, Z})) continue;
					Been[To] = Z;
					Next.push_back(To);
				}
			}
			for (const FRoom& R : C.Rooms)
				if (!Been.count(Key(R.At))) { std::printf("seed %u: nobody gets into room %d\n", Seed, int(R.What)); return 1; }
			// Nobody walks out of it but by the mouth.
			for (const auto& [At, Z] : Been) assert(At.first * Pace < C.Sill.X + 1.0 || Rock(C, {At.first * Pace, At.second * Pace, Z + 1.0}) < 0.9);

			// Ore stands inside, in reach of somebody, and in nobody's way.
			const std::vector<FSpot> Ores = Ore(C);
			size_t Want = 0;
			for (const FRoom& R : C.Rooms) Want += size_t(OreIn(R.What));
			assert(Ores.size() == Want && Want < 20);
			// Mold and lichen: on the floor of a back room, clear of the ore.
			const std::vector<FGrowth> Dark = Growth(C, true);
			assert(Dark.size() >= 2 && Dark.size() <= 10 && Growth(C, false).size() < Dark.size());
			for (const FGrowth& G : Dark)
			{
				const FPoint& P = G.Spot.At;
				assert(G.Spot.Room > 0 && Air(C, {P.X, P.Y, P.Z + 0.6}) < 0.0);
				if (!G.bLichen) for (const FSpot& O : Ores) assert(std::hypot(O.At.X - P.X, O.At.Y - P.Y) > 0.9);
			}
			for (const FSpot& S : Ores)
			{
				assert(Air(C, {S.At.X, S.At.Y, S.At.Z + 0.6}) < 0.0);
				double Near = 1.0e9;
				for (const auto& [At, Z] : Been) Near = std::min(Near, std::hypot(At.first * Pace - S.At.X, At.second * Pace - S.At.Y));
				assert(Near < 1.2 && RoomAt(C, {S.At.X, S.At.Y, S.At.Z + 0.6}) == S.Room);
			}
		}

		// Two metres of roof over every head: from the floor up one meets rock,
		// and it is thick.
		for (const FRoom& R : C.Rooms)
			for (int Turn = 0; Turn < 12; ++Turn)
				for (const double Far : {0.0, 0.45, 0.85})
				{
					const double X = R.At.X + R.Round * Far * std::cos(Turn * 0.5236), Y = R.At.Y + R.Round * Far * std::sin(Turn * 0.5236);
					double Z = R.At.Z + 0.6, Thick = 0.0;
					while (Z < 16.0 && Skin.At({X, Y, Z}) > 0.0) Z += 0.05;
					assert(Z < 16.0);
					while (Z < 16.0 && Skin.At({X, Y, Z}) < 0.0) { Z += 0.05; Thick += 0.05; }
					assert(Thick > 0.9);
				}

		// Dark at the back, daylight at the mouth and outside.
		assert(Dark(C, {C.Mouth.X, C.Mouth.Y, 1.6}) < 0.01 && Dark(C, {C.Mouth.X - 6.0, C.Mouth.Y, 1.6}) == 0.0);
		for (const FRoom& R : C.Rooms)
		{
			assert(Dark(C, {R.At.X, R.At.Y, R.At.Z + 1.6}) > 0.95);
			assert(Dark(C, {R.At.X, R.At.Y, R.At.Z + R.High + 6.0}) == 0.0);    // on top of it
			assert(RoomAt(C, {R.At.X, R.At.Y, R.At.Z + 1.0}) == int(&R - C.Rooms.data()));
		}

		// Frames fit under the roof, in no way, and there are as many as wanted.
		const std::vector<FFrame> Up = FramesOf(C);
		size_t Want = 0;
		for (const FRoom& R : C.Rooms) Want += size_t(Frames(R.What));
		assert(Up.size() == Want);
		for (const FFrame& F : Up) assert(F.High > 1.9 && F.High < 6.5);

		// A fall closes the way into its own room and no other's.
		for (size_t R = 0; R < C.Rooms.size(); ++R)
		{
			const FSpot S = Rubble(C, int(R));
			assert(Air(C, {S.At.X, S.At.Y, S.At.Z + 1.0}) < -0.5 && Flat(S.At, C.Rooms[R].At) > C.Rooms[R].Round);
			for (size_t O = 0; O < C.Rooms.size(); ++O) if (O != R) assert(Flat(S.At, C.Rooms[O].At) > C.Rooms[O].Round - 0.6);
		}

		if (bPrint && Seed == 2)
		{
			for (const FPoint& P : Skin.Points) std::printf("v %.3f %.3f %.3f\n", P.X, P.Y, P.Z);
			for (size_t I = 0; I < Skin.Triangles.size(); I += 3) std::printf("f %d %d %d\n", Skin.Triangles[I] + 1, Skin.Triangles[I + 1] + 1, Skin.Triangles[I + 2] + 1);
			return 0;
		}
	}

	// The roof: quiet at first, then it creaks, cracks, comes down.
	{
		double Strain = 0.0;
		int Blows = 0, Said = 0;
		while (Says(Strain) < 3)
		{
			Strain = Blow(Strain, 0, 3, 1.0);
			++Blows;
			assert(Says(Strain) >= Said);
			Said = Says(Strain);
		}
		assert(Blows == 10);
		assert(Blow(60.0, 3, 3, 1.0) == 60.0 && Blow(60.0, 1, 1, 1.0) == 60.0);      // all frames up: nothing more
		assert(Blow(0.0, 1, 2, 1.0) == PerBlow / 2.0 && Blow(0.0, 0, 2, 0.5) == PerBlow / 2.0);
		assert(Settled(50.0, 3.0) == 38.0 && Settled(5.0, 100.0) == 0.0);
		// The first room warns and holds (at most 4 + 5 pieces in it), the deep
		// one (at least 4 times 3) comes down.
		assert(PerBlow * 9 >= CracksAt && PerBlow * 9 < FallsAt && PerBlow * 3 * OreIn(ERoom::Deep) > FallsAt);
	}

	// Eight caves: the first one small and near, everyone with room to lie in.
	{
		assert(QRCave::Count == 8 && Wanted[0].Size == ESize::Den && Wanted[0].Far <= 1500.0);
		int Deepest = 0;
		for (int N = 0; N < QRCave::Count; ++N)
		{
			assert(Wanted[N].Near >= 600.0 && Wanted[N].Far > Wanted[N].Near * 1.8);
			if (N) assert(Wanted[N].Near > Wanted[N - 1].Near);
			Deepest += Wanted[N].Size == ESize::Vein;
		}
		assert(Deepest >= 3 && ApartM > 2.0 * ReachM && ClearM > 2.0 * ReachM);
		// Every kind of ore turns up in some cave, the rare ones only deep in.
		bool Met[8] = {};
		for (std::uint32_t Seed = 1; Seed < 200; ++Seed)
			for (const ERoom R : {ERoom::Hall, ERoom::Side, ERoom::Ledge, ERoom::Deep, ERoom::Pocket})
				for (int Nth = 0; Nth < OreIn(R); ++Nth)
				{
					const EFind What = Find(Seed, R, Nth, Seed % 2 == 0);
					Met[int(What)] = true;
					if (R == ERoom::Hall || R == ERoom::Side) assert(What != EFind::Darkglass && What != EFind::Sunwire && What != EFind::Magnet);
				}
		for (const bool B : Met) assert(B);
		for (const FLeft& Thing : Crew) assert(Thing.Low >= 1 && Thing.High >= Thing.Low && Thing.Chance > 0.0 && Thing.Chance <= 1.0);
	}
	std::printf("cave rules: ok (up to %d triangles, %.0f ms of work for one cave)\n", Most, Slowest);
	return 0;
}
