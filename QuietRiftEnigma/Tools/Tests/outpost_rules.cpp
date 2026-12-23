// g++ -std=c++20 -Wall -Wextra -Werror -I ../../Source/QRCombatThreat/Public outpost_rules.cpp -o /tmp/outpost_rules && /tmp/outpost_rules
// The capital's ring of posts: where they stand, what their loss costs, the
// guards' relief and the job at the relay.
#include "QROutpostRules.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace QROutpost;

static float Away(float X, float Y, float X2, float Y2) { return std::sqrt((X - X2) * (X - X2) + (Y - Y2) * (Y - Y2)); }

int main()
{
	// The rings, and that each ring's posts stand inside it.
	assert(TierAt(0.f) == RingCount && TierAt(800.f) == int(Ring::Sanctum) && TierAt(1000.f) == int(Ring::Sanctum));
	assert(TierAt(2000.f) == int(Ring::Hardpoint) && TierAt(4000.f) == int(Ring::Forward) && TierAt(9000.f) == int(Ring::Listening));
	int All = 0;
	for (int T = 0; T < RingCount; ++T)
	{
		assert(TierAt(Posts[T].NearM) == T && TierAt(Posts[T].FarM) == T && Posts[T].NearM < Posts[T].FarM);
		assert(Posts[T].Guards > 0 && Posts[T].WorkSeconds >= 15.f && Posts[T].Posts > 0);
		// Closer in is harder: more guards and a longer job.
		if (T) assert(Posts[T].Guards > Posts[T - 1].Guards && Posts[T].WorkSeconds > Posts[T - 1].WorkSeconds);
		for (const char* Text : { Posts[T].Name, Posts[T].Do, Posts[T].Doing, Posts[T].Lost })
		{
			assert(Text && std::strlen(Text) > 5);
			for (const char* C = Text; *C; ++C) assert(*C >= 32 && *C < 127 && *C != '_');
		}
		All += Posts[T].Posts;
	}
	assert(All == MostPosts);

	// Where they stand: the 8 km plate, 16 km and the full 64 km world, with
	// the players' start on its ring and a few places in the way.
	int Worlds = 0;
	for (const float HalfM : { 4000.f, 8000.f, 32000.f })
	{
		const float Playable = HalfM - std::min(5000.f, HalfM * .15f);
		for (std::uint32_t Seed = 1; Seed <= 400; ++Seed)
		{
			const float Az = Unit(Mix(Seed, 7u)) * 6.2831853f;
			const float Sx = std::cos(Az) * HalfM * .78f, Sy = std::sin(Az) * HalfM * .78f;
			float Px[24], Py[24];
			for (int I = 0; I < 24; ++I)
			{
				const float R = Unit(Mix(Seed, 900u + std::uint32_t(I))) * Playable, A = Unit(Mix(Seed, 950u + std::uint32_t(I))) * 6.2831853f;
				Px[I] = std::cos(A) * R; Py[I] = std::sin(A) * R;
			}
			auto Free = [&](float X, float Y)
			{
				if (Away(X, Y, Sx, Sy) < 1500.f) return false;
				for (int I = 0; I < 24; ++I) if (Away(X, Y, Px[I], Py[I]) < ClearM) return false;
				return true;
			};
			Place Got[MostPosts], Again[MostPosts];
			const int N = Plan(Seed, Playable, Free, Got);
			assert(N == Plan(Seed, Playable, Free, Again));
			assert(N == (HalfM < 5000.f ? 5 : HalfM < 9000.f ? 8 : 8));
			int Count[RingCount] = {};
			for (int I = 0; I < N; ++I)
			{
				assert(Got[I].X == Again[I].X && Got[I].Y == Again[I].Y && Got[I].Tier == Again[I].Tier);
				const float R = Away(Got[I].X, Got[I].Y, 0.f, 0.f);
				assert(TierAt(R) == Got[I].Tier && R <= Playable && Free(Got[I].X, Got[I].Y));
				++Count[Got[I].Tier];
				for (int J = 0; J < I; ++J) assert(Away(Got[I].X, Got[I].Y, Got[J].X, Got[J].Y) >= ApartM);
			}
			// The story asks for two of them, so two must always exist.
			assert(Count[int(Ring::Sanctum)] == 1 && Count[int(Ring::Hardpoint)] == 2 && Count[int(Ring::Forward)] == 2);
			++Worlds;
		}
	}
	// A map with no room at all has none, and nowhere free gives none.
	Place None[MostPosts];
	assert(Plan(5u, 500.f, [](float, float) { return true; }, None) == 0);
	assert(Plan(5u, 30000.f, [](float, float) { return false; }, None) == 0);

	// What their loss costs: nothing, a share, everything.
	assert(Cost(0, 1, 0, 4).Gap == 1.f && Cost(0, 1, 0, 4).Size == 1.f && Cost(0, 0, 0, 0).Gap == 1.f && Cost(3, 0, 3, 0).Size == 1.f);
	for (int L = 1; L <= 4; ++L)
	{
		assert(Cost(L, 4, 0, 4).Gap > Cost(L - 1, 4, 0, 4).Gap && Cost(L, 4, 0, 4).Size == 1.f);
		assert(Cost(0, 4, L, 4).Size < Cost(0, 4, L - 1, 4).Size && Cost(0, 4, L, 4).Gap == 1.f);
	}
	assert(Cost(4, 4, 4, 4).Gap == GapAllLost && Cost(4, 4, 4, 4).Size == SizeAllLost && Cost(9, 4, 9, 4).Size == SizeAllLost);

	// Relief: one a day, never above full, never in front of a player.
	int Left = 1; float Waited = 0.f;
	Relieve(Left, Waited, 4, 23.f, true); assert(Left == 1);
	Relieve(Left, Waited, 4, 30.f, false); assert(Left == 1);
	Relieve(Left, Waited, 4, 1.f, true); assert(Left == 2 && Waited < .01f);
	Relieve(Left, Waited, 4, 240.f, true); assert(Left == 4 && Waited == 0.f);
	Left = 9; Relieve(Left, Waited, 4, 0.f, false); assert(Left == 4);

	// The guards' round stays outside the post: the straight walk between two
	// spots never comes nearer than nine tenths of the radius.
	for (int S = 0; S < 16; ++S)
	{
		float X, Y, X2, Y2;
		Beat(1, 4, S, 900.f, X, Y); Beat(1, 4, S + 1, 900.f, X2, Y2);
		assert(std::fabs(Away(X, Y, 0.f, 0.f) - 900.f) < 1.f && Away((X + X2) / 2, (Y + Y2) / 2, 0.f, 0.f) > 810.f);
	}
	assert(LeaveCm > SeeCm && AngryLeashCm > LeashCm && LeashCm < SeeCm);

	// The job: whole seconds add up to done, and stay done.
	for (int T = 0; T < RingCount; ++T)
	{
		float Done = 0.f; int Seconds = 0;
		while (Done < 1.f && Seconds < 100) { Done = Worked(Done, 1.f, T); ++Seconds; }
		assert(Seconds >= int(Posts[T].WorkSeconds) && Seconds <= int(Posts[T].WorkSeconds) + 1 && Worked(Done, 50.f, T) == 1.f);
	}
	// Empty at first: one post of every ring is held from the start, and the
	// sanctum always; which one changes with the world.
	int Differ = 0;
	for (std::uint32_t Seed = 1; Seed <= 200; ++Seed)
	{
		int Empty = 0, All = 0;
		for (int Tier = 0; Tier < RingCount; ++Tier)
		{
			int Held = 0;
			for (int I = 0; I < Posts[Tier].Posts; ++I) { const bool E = EmptyAtFirst(Seed, Tier, I); Held += !E; Empty += E; ++All; }
			assert(Held == 1);
		}
		assert(All == MostPosts && Empty == MostPosts / 2);
		Differ += EmptyAtFirst(Seed, 1, 0) != EmptyAtFirst(Seed + 1, 1, 0);
	}
	assert(Differ > 60);
	assert(Budget(1.f, 0.f) == 1.f && Budget(1.f, 100.f) == 2.f && Budget(2.f, 900.f) == 4.f);
	for (std::uint32_t Dice = 0; Dice < 300; ++Dice) assert(BackAfterHours(Dice) >= 240.f && BackAfterHours(Dice) <= 336.f);

	std::printf("outpost rules ok: %d worlds\n", Worlds);
}
