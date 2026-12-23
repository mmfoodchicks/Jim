#pragma once
#include <algorithm>

// Camp fever: the illness that comes from dirt and crowding and goes from one
// person to the next. What it does to a body is in QRSicknessRules.h (kind
// Fever); this file says when it starts and how it travels. No engine types:
// Tools/Tests/fever_rules.cpp runs it.
//
// The design has the causes (failed sanitation, close contact, closed rooms)
// and the counts, "one man with worms becomes four in a week"; the numbers are
// ours. Everything that raises the risk can be put right with wood and rope.
namespace QRFever
{
	constexpr int PerLatrine=8;            // people one latrine serves
	constexpr int SmallCamp=4;             // up to so many people it does not start by itself
	constexpr double TooCloseCm=500.0;     // a latrine this near to a bed, a table or a fire is not used
	constexpr double CampCm=6000.0;        // carcasses this near to the middle of the camp count

	struct FCamp
	{
		int Heads=0, Latrines=0, WashStands=0;
		int Rotten=0;                      // stacks of food gone off in the stores
		int Carcasses=0;
		int Crammed=0;                     // people in a dormitory or without a bed
		bool bMedic=false;
	};
	// Share of the people without a latrine.
	constexpr double Unserved(const FCamp& C)
	{
		return C.Heads<=0 ? 0.0 : double(std::max(0,C.Heads-PerLatrine*C.Latrines))/double(C.Heads);
	}
	// Chance that somebody falls ill today, out of nothing.
	constexpr double MostADay=.35;
	constexpr double PerDay(const FCamp& C)
	{
		if (C.Heads<=SmallCamp) return 0.0;
		const double Dirt=.012*double(C.Heads)*Unserved(C)+.03*double(std::min(C.Rotten,3))+.03*double(std::min(C.Carcasses,3))
			+.004*double(std::min(C.Crammed,20));
		return std::min(MostADay,Dirt*(C.WashStands>0 ? .5 : 1.0)*(C.bMedic ? .8 : 1.0));
	}
	// 0 none, 1 low, 2 some, 3 high: for one word on the screen.
	constexpr int Risk(double Chance) { return Chance<=.001 ? 0 : Chance<.05 ? 1 : Chance<.12 ? 2 : 3; }
	constexpr const char* RiskWord(int Risk) { return Risk<=0 ? "none" : Risk==1 ? "low" : Risk==2 ? "some" : "high"; }

	// ── From one to the next ────────────────────────────────────
	// For one healthy person within reach of one ill person, an hour. A wall
	// between them keeps it out, and so does a sickbed.
	constexpr double NearCm=600.0;
	constexpr double PerHour(bool bRoof,bool bWash) { return (bRoof ? .010 : .004)*(bWash ? .6 : 1.0); }
	constexpr double SafeHours=240.0;      // who had it does not get it again for ten days
	constexpr double QuietHours=72.0;      // between two outbreaks, and from the first look at a camp

	// ── In the sickbed ──────────────────────────────────────────
	// Hours of an illness that pass on top of every hour there.
	constexpr double BedHastens=1.5;
	constexpr float  BedHeals=1.5f;        // healing against an ordinary bed
	constexpr float  BedFirst=.3f;         // the medic comes there first (QRMedic::Urgency)
	constexpr float  BedBelow=.35f;        // badly hurt people lie down as well
	// A raider who hears somebody cough finds them from twice as far.
	constexpr double CoughDraw=.5;
}
