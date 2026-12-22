#pragma once

// The shared world clock, engine-free (Tools/Tests/world_clock.cpp).
//
// The server owns the clock. It replicates a start point and a rate, not
// the time itself: every machine then advances the clock locally from the
// synchronised server time, so nothing replicates per tick. The server
// sends a new start point only when its real clock has moved away from
// what the clients are predicting (a load, a sleep skip, a cheat).
//
// Seconds are doubles: a float clock can no longer add one fast frame once
// it passes day 109, and the world would stand still there for good.
namespace QRWorldClock
{
	struct FSync
	{
		double BaseWorldSeconds  = 0.0;    // world clock at the start point
		double BaseServerSeconds = 0.0;    // server time at the start point
		float  Rate              = 1.0f;   // world seconds per server second
		float  DayLengthSeconds  = 1200.0f;
	};

	inline double WorldSeconds(const FSync& Sync, double ServerNowSeconds)
	{
		const double Elapsed = ServerNowSeconds - Sync.BaseServerSeconds;
		// A client's server-time estimate can briefly sit before the start
		// point right after a resync: hold at the start instead of rewinding.
		return Sync.BaseWorldSeconds + (Elapsed > 0.0 ? Elapsed * Sync.Rate : 0.0);
	}

	inline float DayProgress(double WorldSecondsNow, float DayLengthSeconds)
	{
		if (DayLengthSeconds <= 0.0f || WorldSecondsNow <= 0.0) return 0.0f;
		const double Days = WorldSecondsNow / DayLengthSeconds;
		return static_cast<float>(Days - static_cast<double>(static_cast<long long>(Days)));
	}

	inline int DayNumber(double WorldSecondsNow, float DayLengthSeconds)
	{
		if (DayLengthSeconds <= 0.0f || WorldSecondsNow <= 0.0) return 1;
		return static_cast<int>(static_cast<long long>(WorldSecondsNow / DayLengthSeconds)) + 1;
	}

	// The clock starts at dawn: progress 0 is sunrise, .25 noon, .5 sunset and
	// .75 midnight, and the day number turns at dawn (AQRSkyManager::Tick).
	// Anything that thinks in o'clock goes through here; progress * 24 is six
	// hours out.
	constexpr float DawnHour = 6.0f;
	inline float HourOfDay(float Progress)
	{
		const float Hour = Progress * 24.0f + DawnHour;
		return Hour >= 24.0f ? Hour - 24.0f : Hour;
	}

	// Same rule as the server's wildlife and NPC schedules.
	inline bool IsNight(float Progress) { return Progress > 0.5f; }

	// True when the clients' prediction is wrong enough to send a new
	// start point. The server's own clock moves in coarse steps (its tick
	// interval), so the tolerance must be larger than one step.
	inline bool NeedsResync(const FSync& Sync, double ActualWorldSeconds, double ServerNowSeconds,
		float ActualDayLengthSeconds, float ToleranceSeconds)
	{
		if (Sync.DayLengthSeconds != ActualDayLengthSeconds) return true;
		const double Drift = WorldSeconds(Sync, ServerNowSeconds) - ActualWorldSeconds;
		return Drift > ToleranceSeconds || Drift < -ToleranceSeconds;
	}
}
