#pragma once

// Engine-free rules for the mission board. Tested by Tools/Tests/mission_rules.cpp.
namespace QRMissionRules
{
	// Family order matches EQRMissionFamily: FetchItem, KillTarget, ScoutPOI,
	// EscortNPC, ResearchItem. Game hours a procedural mission stays on the
	// board. Long enough for a real trek, short enough that three missions
	// the player can't or won't do clear themselves within a few days.
	constexpr float BoardHours(int Family)
	{
		return Family==0 ? 72.f : Family==1 ? 72.f : Family==2 ? 96.f : Family==3 ? 48.f : 120.f;
	}

	// A mission at least half done earns half as long again before it lapses.
	constexpr float LimitHours(int Family, int Progress, int Target)
	{
		const float Base=BoardHours(Family);
		return Target>0 && Progress*2>=Target ? Base*1.5f : Base;
	}

	// A leader's directive never lapses on the clock and can't be dropped by
	// the player: it ends when the colony's own state says the problem is over.
	constexpr bool Expired(bool Directive, float AgeHours, int Family, int Progress, int Target)
	{
		return !Directive && AgeHours>=LimitHours(Family,Progress,Target);
	}

	constexpr bool CanAbandon(bool Directive) { return !Directive; }

	constexpr float HoursLeft(bool Directive, float AgeHours, int Family, int Progress, int Target)
	{
		if (Directive) return -1.f;
		const float Left=LimitHours(Family,Progress,Target)-AgeHours;
		return Left>0.f ? Left : 0.f;
	}
}
