#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

// What smoke, EMP and cryo arrows do. No engine types; tested by
// Tools/Tests/arrow_fields.cpp. The design has the arrows' names and nothing
// more, so every number here is ours. Lengths in cm, times in seconds.
namespace QRField
{
	struct FPoint { double X = 0.0, Y = 0.0, Z = 0.0; };

	inline double Dist(const FPoint& A, const FPoint& B)
	{
		const double X = A.X - B.X, Y = A.Y - B.Y, Z = A.Z - B.Z;
		return std::sqrt(X * X + Y * Y + Z * Z);
	}

	// ── Smoke ────────────────────────────────────────────────────────
	// It takes two seconds to fill out, and nobody loses anybody before it
	// stands. Bad weather tears it (Life below 1).
	constexpr float SmokeGrow = 2.0f, SmokeStand = 16.0f, SmokeThin = 6.0f;
	constexpr float SmokeCm = 450.0f;
	// This much smoke in the way hides somebody. At arm's length nothing does.
	constexpr float SmokeHidesCm = 150.0f, SmokeTouchCm = 250.0f;
	// Whoever is after you keeps at it this long with smoke between you.
	constexpr float SmokeLose = 2.0f;
	// Clouds at a time in the whole world. One more puts out the oldest.
	constexpr int   MostClouds = 4;

	constexpr float SmokeSeconds(float Life) { return SmokeGrow + SmokeStand * Life + SmokeThin * Life; }

	constexpr float SmokeRadius(float Age)
	{
		return Age <= 0.0f ? 0.0f : Age >= SmokeGrow ? SmokeCm : SmokeCm * (0.35f + 0.65f * Age / SmokeGrow);
	}

	constexpr bool SmokeThick(float Age, float Life)
	{
		return Age >= SmokeGrow && Age < SmokeGrow + SmokeStand * Life;
	}

	// How much of the way from A to B lies inside the ball.
	inline double Inside(const FPoint& A, const FPoint& B, const FPoint& Centre, double Radius)
	{
		const FPoint D{B.X - A.X, B.Y - A.Y, B.Z - A.Z};
		const FPoint O{A.X - Centre.X, A.Y - Centre.Y, A.Z - Centre.Z};
		const double Long = D.X * D.X + D.Y * D.Y + D.Z * D.Z;
		if (Long < 1.0) return 0.0;
		const double Half = D.X * O.X + D.Y * O.Y + D.Z * O.Z;
		const double Root = Half * Half - Long * (O.X * O.X + O.Y * O.Y + O.Z * O.Z - Radius * Radius);
		if (Root <= 0.0) return 0.0;
		const double S = std::sqrt(Root);
		const double In = std::clamp((-Half - S) / Long, 0.0, 1.0);
		const double Out = std::clamp((-Half + S) / Long, 0.0, 1.0);
		return (Out - In) * std::sqrt(Long);
	}

	// ── EMP ──────────────────────────────────────────────────────────
	// What runs on power within reach is dark for a while. Then its breakers
	// hold: nothing can shock it again until it has rested. Nothing breaks.
	constexpr float SurgeCm = 600.0f, SurgeDark = 15.0f, SurgeRest = 45.0f;
	// An Ironstag's chest plate carries a charge. The arrow lets it go, and the
	// animal stands locked for a moment.
	constexpr float SurgeLock = 4.0f;

	struct FSurge { FPoint At; double Start = 0.0; };

	// Until when a thing at P is dark. Surges in the order they came. Ends in
	// the past when it is not.
	inline double DarkUntil(const std::vector<FSurge>& Surges, const FPoint& P)
	{
		double Until = -1.0e9;
		for (const FSurge& S : Surges)
			if (Dist(S.At, P) <= SurgeCm && S.Start >= Until + SurgeRest) Until = S.Start + SurgeDark;
		return Until;
	}
	inline bool Spent(const FSurge& S, double Now) { return Now > S.Start + SurgeDark + SurgeRest; }

	// Forgets the surges that no longer matter. A spent one stays for as long
	// as a later one near it was judged against it: a pulse that was wasted on
	// breakers that held would otherwise count once the real one is gone.
	inline void Prune(std::vector<FSurge>& Surges, double Now)
	{
		std::vector<bool> Keep(Surges.size(), false);
		for (std::size_t I = Surges.size(); I-- > 0;)
		{
			Keep[I] = !Spent(Surges[I], Now);
			for (std::size_t Later = I + 1; Later < Surges.size() && !Keep[I]; ++Later)
				Keep[I] = Keep[Later] && !Spent(Surges[I], Surges[Later].Start) && Dist(Surges[I].At, Surges[Later].At) <= 2.0 * SurgeCm;
		}
		std::size_t Kept = 0;
		for (std::size_t I = 0; I < Surges.size(); ++I) if (Keep[I]) Surges[Kept++] = Surges[I];
		Surges.resize(Kept);
	}

	// ── Cryo ─────────────────────────────────────────────────────────
	// Slower for eight seconds, and then it does not take again for twelve.
	// So nothing can be held off for good with a full quiver.
	constexpr float ChillSeconds = 8.0f, ChillRest = 12.0f, ChillPace = 0.5f;
	constexpr float ChillFullKg = 150.0f, ChillLeast = 0.2f;

	// The pace that is left: half for anything up to 150 kg, 88 % for a 600 kg
	// stag, 90 % for a giant.
	constexpr float PaceChilled(float MassKg)
	{
		const float Share = MassKg <= ChillFullKg ? 1.0f : std::max(ChillLeast, ChillFullKg / MassKg);
		return 1.0f - (1.0f - ChillPace) * Share;
	}
	// ThawAt: when the last chill ends or ended.
	constexpr bool ChillTakes(double Now, double ThawAt) { return Now >= ThawAt + ChillRest; }
	// Not an arrow, but the same question: how much of the usual distance
	// somebody in a Wisp Cloak is seen from. Ears do not mind it.
	constexpr float CloakShows = .6f;

	// A cryo arrow puts out a fire this near to where it lands.
	constexpr float QuenchCm = 160.0f;
}
