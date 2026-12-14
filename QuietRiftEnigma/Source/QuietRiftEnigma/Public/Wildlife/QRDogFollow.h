#pragma once

// Distances in cm. Use a wider threshold to start following than to
// stop so the dog can settle while the player harvests or looks around.
struct FQRDogFollow
{
	bool Moving = false;
	bool Running = false;
	double StalledSince = -1;

	void Update(double Gap, double Speed, double Now)
	{
		Moving = Gap > (Moving ? 285.0 : 450.0);
		Running = Moving && Gap > (Running ? 450.0 : 750.0);
		if (Gap < 3500.0 || Speed > 20.0) StalledSince = -1;
		else if (StalledSince < 0) StalledSince = Now;
	}

	bool NeedsRecovery(double Gap, double Now) const
	{
		return Gap > 9000.0 || (Gap >= 3500.0 && StalledSince >= 0 && Now - StalledSince >= 10.0);
	}
};
