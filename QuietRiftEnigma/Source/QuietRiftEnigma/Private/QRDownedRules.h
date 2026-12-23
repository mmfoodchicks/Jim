#pragma once

// Going down in co-op, and what it costs when nobody is left standing.
// Math Bible 24: bleed-out 180 s, help 12 s (medicine makes it quicker), and
// after a wipe one or two days go by with the camp at 55 % and spirits 8 lower
// a day. Engine-free; tested by Tools/Tests/downed_rules.cpp.

#include "QRDifficultyRules.h"

namespace QRDowned
{
	constexpr double BleedSeconds    = 180.0;
	constexpr double HelpSeconds     = 12.0;
	constexpr double PerSupport      = 0.08;
	constexpr double ReachCm         = 260.0;
	constexpr double StillCmPerSec   = 90.0;    // whoever helps stays with them
	constexpr double CampOutput      = 0.55;
	constexpr double SpiritsPerDay   = 8.0;
	constexpr double AloneHours      = 12.0;    // no camp to come back to

	// "Tune per difficulty."
	constexpr double Bleed(int Level)
	{
		return Level == QRDifficulty::Easy ? BleedSeconds * 1.25 : Level == QRDifficulty::Hard ? BleedSeconds * 0.75 : BleedSeconds;
	}

	// Taken from the helper's pack, the plainest first.
	struct FAid { const char* Item; double Support; };
	inline constexpr FAid Aids[] = { { "MED_BANDAGE", 3.0 }, { "MED_SUTURE_KIT", 5.0 }, { "MED_BLOOD_BAG", 8.0 } };

	constexpr double Help(double Support) { return HelpSeconds / (1.0 + PerSupport * Support); }
	// Up on their feet, not well.
	constexpr double HealthAfter(double Support) { return 0.25 + 0.04 * Support; }

	// Hours that go by when everybody has fallen.
	constexpr double WipeHours(int Level, bool bCamp)
	{
		if (!bCamp) return AloneHours;
		return Level == QRDifficulty::Easy ? 24.0 : Level == QRDifficulty::Hard ? 48.0 : 36.0;
	}
	constexpr double SpiritsLost(double Hours) { return SpiritsPerDay * Hours / 24.0; }
	// The camp brings in 55 % of what it needs meanwhile; the stores give the rest.
	constexpr double FromStores = 1.0 - CampOutput;

	// The person who helps lets go when...
	constexpr bool Holds(bool bAlive, double DistanceCm, double Speed, double SinceHurt)
	{
		return bAlive && DistanceCm <= ReachCm && Speed <= StillCmPerSec && SinceHurt > 1.0;
	}
	// The others hear of it at these seconds left.
	constexpr bool TellsAt(double Before, double Now)
	{
		constexpr double Marks[] = { 120.0, 60.0, 30.0, 10.0 };
		for (const double Mark : Marks) if (Before > Mark && Now <= Mark) return true;
		return false;
	}
}
