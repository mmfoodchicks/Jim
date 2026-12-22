// Run from QuietRiftEnigma: c++ -std=c++20 Tools/Tests/world_clock.cpp -o /tmp/qr_clock && /tmp/qr_clock
#include "../../Source/QuietRiftEnigma/Public/QRWorldClock.h"
#include <cassert>
#include <cmath>

int main()
{
	using namespace QRWorldClock;
	FSync Sync;
	Sync.BaseWorldSeconds = 300.0f;
	Sync.BaseServerSeconds = 10.0f;
	Sync.DayLengthSeconds = 1200.0f;

	assert(WorldSeconds(Sync, 10.0f) == 300.0f);
	assert(WorldSeconds(Sync, 70.0f) == 360.0f);
	assert(WorldSeconds(Sync, 4.0f) == 300.0f);            // never rewinds before the start point
	Sync.Rate = 2.0f;
	assert(WorldSeconds(Sync, 70.0f) == 420.0f);
	Sync.Rate = 1.0f;

	assert(std::fabs(DayProgress(300.0f, 1200.0f) - 0.25f) < 1e-5f);   // noon
	assert(std::fabs(DayProgress(1500.0f, 1200.0f) - 0.25f) < 1e-5f);  // noon, day 2
	assert(DayProgress(100.0f, 0.0f) == 0.0f);
	assert(DayNumber(0.0f, 1200.0f) == 1);
	assert(DayNumber(1199.0f, 1200.0f) == 1);
	assert(DayNumber(1200.0f, 1200.0f) == 2);
	assert(!IsNight(0.5f) && IsNight(0.51f));
	// The clock starts at dawn, so o'clock is six hours on from progress.
	assert(HourOfDay(0.0f) == 6.0f && HourOfDay(0.25f) == 12.0f && HourOfDay(0.5f) == 18.0f);
	assert(HourOfDay(0.75f) == 0.0f && std::fabs(HourOfDay(0.99f) - 5.76f) < 1e-4f);

	// The server ticks its clock once a second: a one-step lag is no resync.
	assert(!NeedsResync(Sync, 359.2f, 70.0f, 1200.0f, 2.0f));
	// A sleep skip or a load is.
	assert(NeedsResync(Sync, 960.0f, 70.0f, 1200.0f, 2.0f));
	assert(NeedsResync(Sync, 100.0f, 70.0f, 1200.0f, 2.0f));
	// So is a changed day length.
	assert(NeedsResync(Sync, 360.0f, 70.0f, 600.0f, 2.0f));

	// A long game: the clock still takes one fast frame on day 5000, for the
	// owner and for whoever predicts it.
	const double Late = 5000.0*1200.0+300.0, Frame = 1.0/240.0;
	double Clock = Late;
	for (int I = 0; I < 240; ++I) Clock += Frame;
	assert(std::fabs(Clock-Late-1.0) < 1e-6);
	assert(DayNumber(Late, 1200.0f) == 5001 && std::fabs(DayProgress(Late, 1200.0f)-0.25f) < 1e-6f);
	Sync.BaseWorldSeconds = Late;
	assert(WorldSeconds(Sync, 10.0+Frame) > Late);
	return 0;
}
