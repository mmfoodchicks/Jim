#pragma once

#include "QRDepotRules.h"
#include <algorithm>
#include <cstdint>

// Rounds between two depots: who goes, with what, how fast, and what can
// happen on the way. No engine types; tested by Tools/Tests/route_rules.cpp.
// All numbers are ours: the design only says that distant hauling follows a
// route, as a job like any other.
namespace QRRoute
{
	constexpr double MinM = 80.0;       // nearer than this the porters do it anyway
	constexpr double MaxM = 3000.0;
	constexpr int    Most = 6;

	enum class EWith : std::uint8_t { Foot, Sled, Beast, Team };
	inline constexpr int WithCount = 4;
	constexpr const char* WithWords(EWith With)
	{
		return With==EWith::Sled ? "pulls a sled or cart" : With==EWith::Beast ? "leads a pack animal"
			: With==EWith::Team ? "drives an animal that pulls a sled or cart" : "carries it on their back";
	}
	constexpr bool UsesSled(EWith With)  { return With==EWith::Sled || With==EWith::Team; }
	constexpr bool UsesBeast(EWith With) { return With==EWith::Beast || With==EWith::Team; }

	// Home = at the first depot, getting ready or waiting. Saved as a number.
	enum class EStep : std::uint8_t { Home, Hitch, Load, Out, Back };
	constexpr bool Underway(EStep Step) { return Step==EStep::Out || Step==EStep::Back; }

	constexpr std::uint8_t Nothing = 255;   // what a leg carries: a QRDepot::Kind, or this
	constexpr bool IsGood(int Kind) { return Kind>=0 && Kind<QRDepot::KindCount; }

	// ── The walk ──
	// Somebody near sees them walk. Out of sight a leg is a clock, quicker than
	// a walk, as a scout's trip is.
	constexpr double SeenM = 120.0, HiddenM = 150.0;
	constexpr bool Shown(bool bNow, double PlayerM) { return PlayerM<(bNow ? HiddenM : SeenM); }
	constexpr float  WalkScale = 1.4f;     // on the villagers' 1.3 m/s
	constexpr double ClockMps = 2.6;
	constexpr float  Slow(EWith With, float Load)
	{
		const float Full = With==EWith::Sled ? .38f : With==EWith::Foot ? .2f : .15f;
		return 1.f-Full*std::clamp(Load,0.f,1.f);
	}
	constexpr double LegHours(double LegM, EWith With, float Load) { return LegM/(ClockMps*Slow(With,Load))/50.0; }   // 1 h = 50 s
	constexpr double RestHours = 2.0;      // between two rounds
	constexpr double LongM = 400.0;        // from here on they set out in the morning, like scouts
	constexpr double StuckSeconds = 40.0;  // in sight and no nearer: put a few steps on
	constexpr double StepM = 12.0;

	// ── What they take ──
	// Half the food and medicine stays where it is. The rest may all go.
	constexpr int MayTake(int Kind, int Here)
	{
		return Kind==int(QRDepot::Kind::Pantry) || Kind==int(QRDepot::Kind::Medical) ? Here/2 : Here;
	}

	// ── Robbers ──
	constexpr double SafeM = 300.0;        // a leg this short stays in sight of the camp
	constexpr double NearCampM = 1500.0;   // a hostile camp this near the way watches it
	constexpr double Chance(double LegM, bool bHostileNear, double Hostility, int Level)
	{
		if (LegM<SafeM) return 0.0;
		const double Km = std::min(LegM,MaxM)/1000.0;
		const double Wild = .02*Km;
		const double Theirs = bHostileNear ? .04+.10*std::clamp(Hostility,0.0,1.0) : 0.0;
		return std::min(.25,Wild+Theirs)*(1.0-.06*double(std::clamp(Level,0,8)));
	}
	constexpr double TroubleAt(double Unit) { return .25+.5*std::clamp(Unit,0.0,1.0); }   // of the leg
	constexpr double Loses(double Unit)     { return .4+.3*std::clamp(Unit,0.0,1.0); }    // of the load
	constexpr int    Lost(int Count, double Share) { return Count<=0 ? 0 : std::min(Count,int(double(Count)*Share+.999)); }
	constexpr double GuardedM = 200.0;     // with a player this near nobody tries it
	constexpr double EscortM = 200.0;
	// A leg somebody walked beside them: long enough to need it, most of the way.
	constexpr bool Escorted(double LegM, double Guarded, double Walked) { return LegM>=EscortM && Walked>0.0 && Guarded>=.6*Walked; }
	// What a camp makes of it, in its own resources (it earns about 4 a day).
	constexpr double Worth(double Kg) { return std::min(8.0,std::max(0.0,Kg)*.05); }

	// The load that lies on a porter who can carry this many pieces.
	constexpr bool Worthwhile(double Kg) { return Kg>=1.0; }
}
