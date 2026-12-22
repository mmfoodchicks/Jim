// g++ -std=c++20 -Wall -Wextra -Werror herd_rules.cpp -o /tmp/herd_rules && /tmp/herd_rules
#include "../../Source/QuietRiftEnigma/Public/Wildlife/QRHerdRules.h"
#include <cassert>
#include <cstdio>

int main()
{
	using namespace QRHerd;
	assert(Of("ANI_SHARDBACK_GRAZER") && Of("ANI_RIDGE_COURSER") && !Of("ANI_ASHBACK_BOAR") && !Of(""));

	// Walking speeds in cm/s, as the species classes have them (45 % of the bible's).
	const double Walks[] = {135, 166, 94, 81, 220};
	int I = 0;
	for (const FHabit& H : Habits)
	{
		const double StopDays = 1.0 / (H.PerDay * Stops), Grazing = StopDays * (1 - WalkShare);
		assert(Grazing >= H.MinDays - 1e-9 && Grazing <= H.MaxDays);   // the bible's days at one pasture
		const double Needs = H.LegCm / (StopDays * WalkShare * 1200.0);  // a day is 1200 s
		assert(Needs < 0.85 * Walks[I++]);                               // at a walk, with time to spare
		for (int R = 0; R < 3; ++R) assert(H.Pool[R] < RouteCount && (R < H.Routes || H.Pool[R] == H.Pool[R - H.Routes]));
		assert(H.Routes >= 2 && H.Routes <= 3);
	}

	// Legs are about as long as they say, and nothing lies beyond the reach.
	for (int R = 0; R < RouteCount; ++R)
		for (int S = 0; S < Stops; ++S)
		{
			const FSpot A = Pasture(ERoute(R), S, 65000, 0.3, S & 1), B = Pasture(ERoute(R), S, 65000, 0.3, false);
			assert(std::fabs(std::hypot(A.X, A.Y) - std::hypot(B.X, B.Y)) < 1.0);
			assert(std::hypot(B.X, B.Y) + 15000 < ReachCm);
			const double Leg = Gap(Shape[R][S], Shape[R][(S + 1) % Stops]);
			assert(Leg > 0.9 && Leg < 1.1);
		}

	// A round: from grazing to walking to the next pasture, and home again.
	const FHabit& H = Habits[0];
	FWhere W = At(0, H.PerDay, 0);
	assert(W.Stop == 0 && W.Along == 0 && std::fabs(W.DaysLeft - 2.0) < 1e-9);
	W = At(0, H.PerDay, 2.25);
	assert(W.Stop == 0 && std::fabs(W.Along - 0.5) < 1e-9 && std::fabs(W.DaysLeft - 0.25) < 1e-9);
	assert(At(0, H.PerDay, 2.51).Stop == 1 && At(0, H.PerDay, 2.51).Along == 0);
	assert(At(0, H.PerDay, 10.01).Stop == 0 && At(0.75, H.PerDay, 0.01).Stop == 3);
	assert(At(0.999999999999, H.PerDay, 0).Stop == 3);

	// Nothing jumps: a minute's walk apart wherever one looks.
	const FSpot Camp{3000, 2000};
	for (const FSpot* Keep : {static_cast<const FSpot*>(nullptr), &Camp})
	{
		FSpot Before{};
		for (int Step = 0; Step <= 40000; ++Step)
		{
			const FWhere N = At(0.1, H.PerDay, Step * 0.0005);
			FSpot A = Pasture(FenArc_C, N.Stop, H.LegCm, 0.6, true), B = Pasture(FenArc_C, (N.Stop + 1) % Stops, H.LegCm, 0.6, true);
			if (Keep) { A = Clear(A, *Keep); B = Clear(B, *Keep); }
			const FSpot P = Walk(A, B, N.Along, Keep);
			if (Step) assert(Gap(P, Before) < 200.0);
			if (Keep) assert(Gap(P, *Keep) > 0.6 * ClearOfCampCm);
			Before = P;
		}
	}
	// Straight through the camp: round it, never through.
	const FSpot Mid{0, 0}, L{-40000, 0}, R{40000, 0};
	for (int Step = 0; Step <= 100; ++Step) assert(Gap(Walk(L, R, Step / 100.0, &Mid), Mid) > 0.8 * ClearOfCampCm);
	assert(Gap(Walk(L, R, 0, &Mid), L) < 1 && Gap(Walk(L, R, 1, &Mid), R) < 1);
	assert(Gap(Clear(Mid, Mid), Mid) >= ClearOfCampCm - 1);

	// The bible's pace: hungry herds move on sooner, watched ones later.
	assert(Pace(0, 0) == 1.0 && Pace(1, 0) > 1.149 && Pace(1, 0) < 1.151 && Pace(0, 1) < 0.901);
	assert(std::string_view(Until(0.1)) == "a few hours" && std::string_view(Until(5)) == "a few days");
	std::puts("herd rules ok");
}
