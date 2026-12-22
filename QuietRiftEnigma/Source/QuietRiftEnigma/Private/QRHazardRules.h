#pragma once

#include <algorithm>

// Bad air, contamination, cold and radiation: what a second in it costs, and
// what the right clothing keeps off. The locked rooms in the wrecks
// (QRWreckRules.h) use it, and the weather.
//
// The design documents name the dangers and the gear, not the numbers: every
// number here is ours. A danger is a price, never a lock: somebody without
// the gear can hold their breath and go twice.
//
// No engine types: Tools/Tests/hazard_rules.cpp runs this file as it is.
namespace QRHazard
{
	struct FGear
	{
		bool bMask=false;   // a respirator whose filter still works
		bool bSuit=false;   // the sealed suit
		bool bWarm=false;   // a thermal underlayer, or a fire or heater close by
	};

	// Foul or missing air, share of 100 oxygen per second. A full breath lasts
	// 15 seconds; clean air fills it again in 12.
	constexpr float FoulAir=6.5f;
	constexpr float Breath(const FGear& G) { return G.bMask ? 0.f : 1.f; }

	// Contamination gathers on somebody up to 100: poisoned. It is felt at
	// half, and fades by itself, but slowly: a second trip straight after the
	// first counts on top of it.
	constexpr float DosePerSecond=9.f, DoseFadePerSecond=1.f;
	constexpr float DoseFelt=50.f, DoseFull=100.f, DoseAfterSickness=40.f;
	constexpr float Dose(const FGear& G)
	{
		return G.bMask && G.bSuit ? 0.f : G.bMask ? .4f : G.bSuit ? .5f : 1.f;
	}
	constexpr float DoseAfter(float Now, float Gained, float Seconds)
	{
		return Gained>0.f ? std::min(DoseFull,Now+Gained) : std::max(0.f,Now-DoseFadePerSecond*Seconds);
	}

	// Health per second.
	constexpr float ColdHealth=1.6f, RadHealth=3.f;
	constexpr float Cold(const FGear& G) { return G.bWarm ? 0.f : 1.f; }
	constexpr float Rad(const FGear& G) { return G.bSuit ? .25f : 1.f; }

	// A filter has 120 points (DT_ItemStats) and is made new with a filter
	// insert. In bad air it lasts ten minutes: half a day in the hazard belt.
	constexpr float FilterPerSecond=.2f;
	constexpr float FilterWarnAt=.2f;
}
