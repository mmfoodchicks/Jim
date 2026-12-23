#pragma once

// Other camps that take each other in, move away, or found a second place
// (Master GDD 13, addendum 4.2.3 and 4.2.4). They never raid one another (user,
// 2026-12-10). All numbers ours. Tools/Tests/camp_move.cpp.
namespace QRCampMove
{
	enum class EWhat : unsigned char { Nothing, Join, Flee, Split };

	constexpr float LookHours   = 6.f;     // how often the camps are looked at
	constexpr float GapHours    = 48.f;    // between two moves anywhere
	constexpr float RestHours   = 240.f;   // before the same camp moves again
	constexpr int   MostFounded = 5;       // camps of this kind in one world, ever

	// Hungry: next to nothing to eat for two days, and a neighbour who has food
	// and room within a day's walk.
	constexpr float HungryBelowDays = .5f, HungryHours = 48.f, TakesInAboveDays = 2.f, JoinM = 10000.f;
	constexpr bool TakesIn(int Theirs, int Cap, float FoodDays, int Coming)
	{
		return FoodDays >= TakesInAboveDays && Theirs + Coming <= Cap;
	}

	// Raiders who were beaten where they live, and are few or without a leader,
	// pack up once nobody is near.
	constexpr int   FewPeople = 6;
	constexpr float UnseenM = 900.f;
	constexpr bool Flees(bool bRaiders, bool bBeatenAtHome, bool bLeaderless, int People, int FallenAt)
	{
		return bRaiders && bBeatenAtHome && People > FallenAt && (bLeaderless || People <= FewPeople);
	}

	// Crowded for three days: a third of them found a second place.
	constexpr int   CrowdedAt = 15;
	constexpr float CrowdedHours = 72.f;
	constexpr int Leavers(int People) { return People / 3; }

	// Where the new place lies: from the old one, and never nearer than this to
	// the colony.
	constexpr double NearM = 1200., FarM = 3500., FromColonyM = 1400.;

	// The most pressing one first.
	constexpr EWhat Choose(bool bJoins, bool bFlees, bool bSplits)
	{
		return bJoins ? EWhat::Join : bFlees ? EWhat::Flee : bSplits ? EWhat::Split : EWhat::Nothing;
	}
}
