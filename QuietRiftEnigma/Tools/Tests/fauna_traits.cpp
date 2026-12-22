// g++ -std=c++20 -Wall -Wextra -Werror fauna_traits.cpp -o /tmp/fauna_traits && /tmp/fauna_traits
#include "../../Source/QuietRiftEnigma/Public/Wildlife/QRFaunaTraits.h"
#include <cassert>
#include <cmath>
#include <cstdio>

int main()
{
	using namespace QRFaunaTraits;

	// Speeds: the bible's top speed is the flee speed.
	assert(FleeCm(4.2) == 420.0 && WalkCm(4.2) < FleeCm(4.2) / 2.0);

	// Pebble Skitter: still at a distance, scatters underfoot, when hurt, or with the swarm.
	assert(Skitter(1200, false, false) == ESkitter::Freeze);
	assert(Skitter(SkitterScatterCm - 1, false, false) == ESkitter::Scatter);
	assert(Skitter(1200, true, false) == ESkitter::Scatter);
	assert(Skitter(1200, false, true) == ESkitter::Scatter);

	// Gleam Larver: stays down its time, and longer while someone stands over it.
	assert(!LarverSurfaces(10, 0, 5000));
	assert(!LarverSurfaces(LarverBurrowSec + 1, 0, LarverClearCm - 1));
	assert(LarverSurfaces(LarverBurrowSec, 0, LarverClearCm + 1));

	// Basin Treader: always on the circuit, 8% of it a day, herds start apart.
	double X = 0, Y = 0, X2 = 0, Y2 = 0;
	TrekOffset(123456, 0, X, Y);
	assert(std::fabs(std::hypot(X, Y) - TrekRadiusCm) < 1.0);
	TrekOffset(123456, 24.0 / TrekPerDay, X2, Y2);          // one whole circuit later
	assert(std::fabs(X - X2) < 1.0 && std::fabs(Y - Y2) < 1.0);
	TrekOffset(123456, 24.0, X2, Y2);                        // one day
	const double DayCm = std::hypot(X - X2, Y - Y2);
	assert(DayCm > 10000.0 && DayCm < 16000.0);              // about 150 m
	TrekOffset(123457, 0, X2, Y2);
	assert(std::hypot(X - X2, Y - Y2) > 100.0);

	// Milk: 0.9 a day is one every 26.7 hours; the first is free.
	assert(MilkReady(5, -1));
	assert(!MilkReady(30, 10));
	assert(MilkReady(10 + MilkEveryHours(), 10));
	assert(MilkHoursLeft(30, 10) == 7 && MilkHoursLeft(100, 10) == 0);

	// Mites: six stress an hour is a panic (95) in about 16 hours of riding one host.
	assert(std::fabs(MiteStress(1.0 / GameHoursPerSecond) - MiteStressPerHour) < 1e-9);

	// Crackrunner: quicker downhill, slower up, bounded.
	assert(RollScale(0) == 1.0 && RollScale(0.2) > 1.2 && RollScale(-0.2) < 0.8);
	assert(RollScale(1) == 1.4 && RollScale(-1) == 0.75);

	// Tether: waits beside the leader, has slack, hurries when left, stops when lost.
	assert(Tether(300, false) == ETether::Wait && Tether(500, false) == ETether::Wait);
	assert(Tether(600, false) == ETether::Walk && Tether(400, true) == ETether::Walk);
	assert(Tether(300, true) == ETether::Wait);
	assert(Tether(2000, true) == ETether::Hurry && Tether(TetherSnapCm + 1, true) == ETether::Snap);

	// Drift Stalker: builds on a straight run, loses it on a turn or when the chase ends.
	double G = 1.0;
	for (int I = 0; I < 8; ++I) G = Gust(G, 5, 0.25, true);
	assert(std::fabs(G - 1.3) < 1e-9);
	for (int I = 0; I < 40; ++I) G = Gust(G, 0, 0.25, true);
	assert(G == GustMax);
	assert(Gust(G, 40, 0.25, true) == 1.0 && Gust(G, 0, 0.25, false) == 1.0);
	assert(FleeCm(4.2) * GustMax > 600.0);                   // catches a sprinting person

	// Glassjaw: bites harder in company, breaks under 55% of the pack it knew.
	assert(Overwhelm(6, 0) == 6 && Overwhelm(6, 2) == 12 && Overwhelm(6, 9) == 18);
	assert(!PackBreaks(3, 5) && PackBreaks(2, 5));
	assert(!PackBreaks(1, 2));                               // a pair is no pack to break

	// Silt Hounds: one rises to a close step, the rest to its call.
	assert(HoundRises(600, false) && !HoundRises(900, false));
	assert(HoundRises(2500, true) && !HoundRises(3500, true));

	std::puts("fauna traits: ok");
	return 0;
}
