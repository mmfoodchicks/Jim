#pragma once

// Others reach the wrecks too. What lies open at a wreck far from the colony
// goes a little at a time: 1 - exp(-rate * days), faster beside a camp that
// lives from salvage. Locked rooms, keys and parts nobody else can use stay.
// Engine-free; tested by Tools/Tests/scavenged_rules.cpp.

#include <cmath>
#include <cstring>

namespace QRScavenged
{
	constexpr double FreeHours    = 48.0;       // everybody has their own dead to see to first
	constexpr double OursCm       = 60000.0;    // round the colony nobody dares
	constexpr double SeenCm       = 25000.0;    // not under a player's eyes
	constexpr double CampCm       = 300000.0;   // a camp within 3 km walks there
	constexpr float  PerDay       = 0.035f;     // about half gone after 20 days
	constexpr float  PerDayByCamp = 0.09f;      // about half gone after 8 days
	constexpr double TellCm       = 3500.0;     // so close it shows

	// Chance that one thing is gone after so many hours more.
	inline float Gone(double Hours, bool bByCamp)
	{
		return Hours <= 0.0 ? 0.0f : 1.0f - std::exp(-(bByCamp ? PerDayByCamp : PerDay) * float(Hours / 24.0));
	}

	// Hours of the step From..To that count.
	inline double Counted(double From, double To)
	{
		const double Start = From > FreeHours ? From : FreeHours;
		return To > Start ? To - Start : 0.0;
	}

	inline bool Starts(const char* Id, const char* With) { return std::strncmp(Id, With, std::strlen(With)) == 0; }

	// Tools that open locked rooms elsewhere.
	inline bool Opens(const char* Id)
	{
		return Starts(Id, "TOL_MED_KEY") || Starts(Id, "TOL_CUTTING_TORCH") || Starts(Id, "TOL_DECRYPT_SPIKE") || Starts(Id, "TOL_POWER_COUPLER");
	}

	// Nobody else has a use for it, or the game needs it to be there.
	inline bool Left(const char* Id)
	{
		return Starts(Id, "REF_") || Starts(Id, "TEC_") || Starts(Id, "QST_") || Starts(Id, "ESC_") || Starts(Id, "REM_") || Opens(Id);
	}
}
