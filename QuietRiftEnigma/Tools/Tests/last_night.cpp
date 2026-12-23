// g++ -std=c++20 -Wall -Wextra -Werror -ISource/QuietRiftEnigma/Public Tools/Tests/last_night.cpp -o /tmp/last_night && /tmp/last_night
#include "QRLastNightRules.h"
#include <cassert>
#include <cstdio>
#include <vector>

int main()
{
	using namespace QRLastNight;
	using QRStory::Ending;
	assert(Happens(Ending::Rescue) && Happens(Ending::Escape) && Happens(Ending::Settlement));
	assert(!Happens(Ending::None) && !Happens(Ending::RootCause));      // that one has a night of its own
	assert(!Magnetic(Ending::Rescue) && Magnetic(Ending::Escape));      // no storm puts out the beacon the night hangs on

	// Look by look through a night (0.0008 of a day = a second).
	const auto Night = [](double From, unsigned char Done)
	{
		std::vector<std::pair<int,double>> Came;
		for (double P = From; P < 1.0; P += 0.0008)
			if (const unsigned char Part = Next(Done, P)) { assert(!(Done & Part)); Done |= Part; Came.push_back({Part, P}); }
		return Came;
	};
	auto Came = Night(0.3, 0);
	assert(Came.size() == 3 && Came[0].first == Told && Came[1].first == Storm && Came[2].first == Raid);
	assert(Came[0].second >= Dusk && Came[1].second >= StormAt && Came[2].second >= RaidAt && Came[2].second < RaidAt + 0.002);
	// The storm is there before the raid and over before the dawn.
	assert(StormHours(Came[1].second) > 5 && StormAt + StormHours(StormAt) / 24 < 1.0 && StormAt + StormHours(StormAt) / 24 > RaidAt);

	// Chosen in the middle of the night: all of it, in a row. Too late: nothing.
	Came = Night(0.75, 0);
	assert(Came.size() == 3 && Came[2].second < 0.76);
	assert(Night(0.91, 0).empty() && Night(0.3, All).empty());
	// A save from the storm goes on with the raid only.
	Came = Night(0.58, Told | Storm);
	assert(Came.size() == 1 && Came[0].first == Raid);

	// Awake from dusk until the raid has come and time has passed, never for ever.
	assert(!Awake(0, 0.49) && Awake(0, 0.5) && Awake(All, 0.65) && !Awake(All, RestAgain) && Awake(Told, 0.8) && !Awake(0, 0.95));
	std::puts("last night: ok");
}
