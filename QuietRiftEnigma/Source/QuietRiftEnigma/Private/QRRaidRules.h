#pragma once

// Engine-free rules for how a raid party ends. Tested by Tools/Tests/raid_rules.cpp.
namespace QRRaidRules
{
	enum class Outcome { Open, Defeated, Withdrew };

	// A party is closed once every raider that took the field is accounted
	// for: dead, home, or pulled without a report (a load wiping the actors).
	// Nobody home and at least one dead = wiped out. A party pulled whole by
	// a load is neither: it closes with no outcome to announce.
	constexpr Outcome Close(int Fielded, int Lost, int Home, int Pulled)
	{
		if (Fielded<=0 || Lost+Home+Pulled<Fielded) return Outcome::Open;
		if (Home>0) return Outcome::Withdrew;
		return Lost>0 ? Outcome::Defeated : Outcome::Open;
	}

	constexpr bool Accounted(int Fielded, int Lost, int Home, int Pulled)
	{
		return Fielded>0 && Lost+Home+Pulled>=Fielded;
	}

	// The camp's leader walks with the party only on a raid big enough to be
	// worth their neck, and only once: a dead leader leads nothing.
	constexpr bool LeaderMarches(bool bLeaderAlive, int PartySize, int MinParty)
	{
		return bLeaderAlive && MinParty>0 && PartySize>=MinParty;
	}
}
