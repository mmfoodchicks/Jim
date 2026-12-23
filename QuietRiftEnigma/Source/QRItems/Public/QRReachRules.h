#pragma once

// Getting something out of the pack on your back, engine-free
// (Tools/Tests/reach_rules.cpp).
//
// Hands, pockets and chest rig are at once. The pack has to come off the
// shoulder: 2 to 3 seconds by its size (encyclopedia, DeepStorageAccessSeconds),
// and "combat and panic can interrupt access" (GDD 9): a blow ends it and the
// thing stays where it was.
//
// Ours: it only counts while there is a reason to hurry. With nobody near who
// means harm the pack is as quick as a pocket, so packing and cooking at home
// never wait.
namespace QRReach
{
	constexpr double SmallPackSeconds = 2.0, LargePackSeconds = 3.0;
	constexpr int SmallPackCells = 9, LargePackCells = 64;   // fibre sling, long-haul pack

	// Ours: how near is near, and how long a blow keeps you on edge.
	constexpr double RaiderCm = 6000.0;
	constexpr double BeastCm  = 4000.0;
	constexpr double BlowSeconds = 10.0;

	inline double Seconds(int Cells)
	{
		const double Share = double(Cells - SmallPackCells) / double(LargePackCells - SmallPackCells);
		const double Part = Share < 0.0 ? 0.0 : Share > 1.0 ? 1.0 : Share;
		return SmallPackSeconds + (LargePackSeconds - SmallPackSeconds) * Part;
	}

	// What somebody has to be wary of right now. Cm < 0 = nobody there.
	struct FNear { double SinceBlow = 1.0e9; double RaiderCm = -1.0; double BeastCm = -1.0; };
	inline bool Hurry(const FNear& N)
	{
		return N.SinceBlow <= BlowSeconds
			|| (N.RaiderCm >= 0.0 && N.RaiderCm <= RaiderCm)
			|| (N.BeastCm >= 0.0 && N.BeastCm <= BeastCm);
	}

	// How far along, for the bar: 0 to 1, or -1 when nothing is being got out.
	inline float Share(double Began, double Length, double Now)
	{
		if (Length <= 0.0) return -1.0f;
		const double S = (Now - Began) / Length;
		return S < 0.0 ? 0.0f : S > 1.0 ? 1.0f : float(S);
	}
}
