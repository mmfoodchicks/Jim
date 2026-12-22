#pragma once
#include <algorithm>
#include <cmath>

namespace QRFirstNight
{
	enum class Task { Fire, Meal, Water, Shelter, Dawn, Done };
	struct Progress
	{
		bool Fire, Meal, Water, Shelter, Dawn;
	};
	inline constexpr Task Next(Progress p)
	{
		return !p.Fire ? Task::Fire : !p.Meal ? Task::Meal : !p.Water ? Task::Water :
			!p.Shelter ? Task::Shelter : !p.Dawn ? Task::Dawn : Task::Done;
	}

	// The colony clock starts at sunrise. A daylight nap ends before dusk.
	inline double SleepHours(double phase)
	{
		phase=std::clamp(phase,0.,1.);
		return phase>=.5 ? (1.-phase)*24. : std::min(2.,(.5-phase)*24.);
	}

	struct RestCost
	{
		double Seconds, Food, Water;
	};
	inline RestCost Cost(double hours, double daySeconds, double hungerRate, double thirstRate)
	{
		const double seconds=std::max(0.,hours)*std::max(1.,daySeconds)/24.;
		return {seconds,seconds*std::max(0.,hungerRate),seconds*std::max(0.,thirstRate)};
	}

	// The weather component supplies a signed severity, not a per-frame
	// change in core temperature. Approach a bounded equilibrium gradually.
	// Warm clothes keep out half of the cold and do nothing about heat.
	inline double Target(bool night,double weather,bool cover,bool fire,bool warm=false)
	{
		double shift=(night ? -2.25 : 0.)+weather;
		if (cover) shift*=.25;
		if (warm && shift<0.) shift*=.5;
		if (fire && shift<0.) shift=std::min(0.,shift+2.8);
		return 37.+std::clamp(shift,-3.5,3.5);
	}
	inline double Adapt(double temp,double target,double seconds)
	{
		const double tau=std::abs(target-37.)<1. ? 38. : 115.;
		return target+(temp-target)*std::exp(-std::max(0.,seconds)/tau);
	}
}
