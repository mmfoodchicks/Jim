#pragma once
#include <algorithm>
#include <cmath>

// Water for the colony: what people drink, what the casks and catchers hold,
// what happens when it was not boiled and when there is none. No engine types:
// Tools/Tests/well_rules.cpp runs this file.
//
// The design wants a "Water routine" in the first days (story MQ_003) and gives
// a person 2.5 litres a day. Everything else here is ours. The rule behind the
// numbers: a camp of eight needs one trip to the creek a day, or two catchers.
// Nobody dies of it: a dry camp works badly, sulks and in the end leaves.
namespace QRWell
{
	constexpr double PerHead=3.0;            // litres a day, the cook's pot included
	constexpr double CaskLitres=160.0, CatcherLitres=60.0;
	constexpr double DewPerHour=0.6;         // a catcher under open sky
	constexpr double RainPerHour=12.0;       // in the thick of acid rain; that has to be boiled
	constexpr double PoolCm=20000.0;         // how far somebody goes for water
	constexpr double TripLitres=20.0;        // two buckets
	constexpr double BoilLitres=5.0;         // one go at the fire
	constexpr double BoilFuel=12.0;          // seconds of burning it takes
	constexpr double PouchLitres=40.0;       // one pouch of filter pellets in a cask
	constexpr double SipLitres=0.5;          // a player who drinks at the cask

	// What the wreck still had in its tanks. It is written into every world the
	// first time somebody of the colony drinks, older saves included: four days
	// before the first dry one.
	constexpr double GraceDays=4.0;
	constexpr double TankFor(int Heads) { return PerHead*GraceDays*double(std::max(8,Heads)); }

	struct FStock
	{
		double Tank=0.0;       // the wreck's, clean
		double Clean=0.0;      // casks and catchers
		double Raw=0.0;        // the same, not boiled
		bool bPool=false;      // a fresh pool near enough to drink from
	};
	struct FDay
	{
		double Tank=0.0, Clean=0.0, Raw=0.0;   // what was drunk of each
		double Pool=0.0;                       // straight from the creek
		double Missing=0.0;                    // litres nobody had
		// People who drank raw water, and the share of the camp's need that was missing.
		int Risky=0;
		double Dry=0.0;
	};
	// One look at a day (or some, after a long sleep). Clean first.
	inline FDay Drink(const FStock& Have,int Heads,int Days)
	{
		FDay Out;
		const double Need=PerHead*double(std::max(0,Heads))*double(std::max(0,Days));
		if (Need<=0.0) return Out;
		double Left=Need;
		const auto Take=[&Left](double From) { const double Got=std::min(std::max(0.0,From),Left); Left-=Got; return Got; };
		Out.Clean=Take(Have.Clean);
		Out.Tank=Take(Have.Tank);
		Out.Raw=Take(Have.Raw);
		if (Have.bPool) Out.Pool=Take(Left);
		Out.Missing=Left<1e-6 ? 0.0 : Left;
		Out.Dry=Out.Missing/Need;
		Out.Risky=std::min(std::max(0,Heads),int(std::ceil((Out.Raw+Out.Pool)/(PerHead*double(std::max(1,Days)))-1e-6)));
		return Out;
	}

	// Raw water, for one person and one day. The design's gulp is a quarter; they
	// know the creek and take it where it runs.
	constexpr double RawSickChance=0.08;

	// Days of clean water, for the screen and for the porters.
	constexpr double DaysOf(double Litres,int Heads) { return Heads>0 ? Litres/(PerHead*double(Heads)) : 0.0; }

	// ── Without water ─────────────────────────────────────────────
	// DryDays counts whole days, in shares, and falls to nothing with the first
	// day on which everybody drank enough.
	constexpr double EnoughShare=0.2;        // so much may be missing without anybody minding
	constexpr double DryAfter(double DryDays,double Share,int Days)
	{
		return Share<=EnoughShare ? 0.0 : std::min(5.0,DryDays+Share*double(std::max(1,Days)));
	}
	constexpr bool Thirsty(double DryDays) { return DryDays>=0.5; }
	// Pace of their work, and the health a dry day costs. Never below the floor.
	constexpr double Pace(double DryDays) { return DryDays<0.5 ? 1.0 : DryDays<1.5 ? 0.85 : 0.7; }
	constexpr double HealthPerDay(double DryDays) { return DryDays<1.5 ? 0.0 : 10.0; }
	constexpr double HealthFloor=35.0;
	constexpr double MoralePerDay=-8.0;

	// ── Who fetches ───────────────────────────────────────────────
	constexpr double WantDays=4.0;           // the porters stop there
	constexpr double UrgentDays=1.5;         // before everything else
	// How long somebody may take for one way before they count as stuck: the
	// thirsty walk slower (Rate), and there are walls to go round.
	constexpr double LegSeconds(double Cm,double Rate)
	{
		const double Pace=130.0*(Rate<0.3 ? 0.3 : Rate), Need=45.0+1.7*Cm/Pace;
		return Need>720.0 ? 720.0 : Need;
	}
	// Litres somebody would still fetch, and whether at once.
	struct FWish { double Litres=0.0; bool bNow=false; };
	inline FWish Wanted(const FStock& Have,double Room,int Heads)
	{
		FWish Out;
		if (!Have.bPool || Heads<=0 || Room<TripLitres*0.5) return Out;
		const double In=Have.Clean+Have.Raw, Goal=PerHead*WantDays*double(Heads);
		Out.Litres=std::min(Room,std::max(0.0,Goal-In));
		if (Out.Litres<TripLitres*0.5) Out.Litres=0.0;
		Out.bNow=Out.Litres>0.0 && DaysOf(In,Heads)<UrgentDays;
		return Out;
	}

	constexpr double CatchPerHour(double AcidRain,double Cover)
	{
		return (1.0-std::clamp(Cover,0.0,1.0))*(AcidRain>0.0 ? RainPerHour*std::min(1.0,AcidRain) : DewPerHour);
	}
}
