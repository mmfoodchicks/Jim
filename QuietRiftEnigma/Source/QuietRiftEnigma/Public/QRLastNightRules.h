#pragma once

#include "QRStoryRules.h"

// The night after the council's choice (MQ_028, Hold Until Dawn): "survive the
// final pressure event: raid, weather". Once, on the first night; when the dawn
// did not count and another night is needed, that one is a night like any other.
// Root Cause has its own last night (QRRootCauseRules.h). No engine types:
// Tools/Tests/last_night.cpp.
namespace QRLastNight
{
	// Kept in the save, so that coming back does not call it all down again.
	enum EPart : unsigned char { Told = 1, Storm = 2, Raid = 4, All = 7 };

	// Shares of the day: .5 is sunset, 1 is dawn.
	constexpr double Dusk = 0.50, StormAt = 0.54, StormEnds = 0.80, RaidAt = 0.62, TooLate = 0.90;
	constexpr double RestAgain = 0.72;       // from here on whoever has nobody at the wall may sleep
	constexpr float  StormStrength = 0.70f;
	constexpr int    Raiders = 2;            // a camp with fewer hands stays at home
	static_assert(Dusk < StormAt && StormAt < RaidAt && RaidAt < RestAgain && RestAgain < TooLate && StormEnds < 1.0);

	constexpr bool Happens(QRStory::Ending Path)
	{
		return Path == QRStory::Ending::Settlement || Path == QRStory::Ending::Rescue || Path == QRStory::Ending::Escape;
	}

	// A magnetic storm puts the lights out, and would put the beacon out with
	// them: whoever has to keep it on the air gets dust.
	constexpr bool Magnetic(QRStory::Ending Path) { return Path != QRStory::Ending::Rescue; }

	// The one thing to do next, or 0. Coming late (the hours before were slept
	// away) it all still comes, one after the other, until it is nearly morning.
	constexpr unsigned char Next(unsigned char Done, double Progress)
	{
		if (Progress < Dusk || Progress >= TooLate) return 0;
		if (!(Done & Told)) return Told;
		if (!(Done & Storm) && Progress >= StormAt) return Storm;
		if (!(Done & Raid) && Progress >= RaidAt) return Raid;
		return 0;
	}
	constexpr double StormHours(double Progress) { return Progress < StormEnds ? 24.0 * (StormEnds - Progress) : 0.0; }

	// Nobody sleeps through it.
	constexpr bool Awake(unsigned char Done, double Progress)
	{
		return Progress >= Dusk && Progress < TooLate && (!(Done & Raid) || Progress < RestAgain);
	}

	constexpr const char* Peace = "Every camp within reach leaves you in peace. Tonight there is only the sky, and it is closing in. Hold until dawn.";
	constexpr const char* Sleepless = "Nobody sleeps tonight. Not before the worst is over.";
}
