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

// The dog's warning. It smells a hunter well before a person sees one.
namespace QRDogWarn
{
	constexpr double HunterRange = 3500.0;   // a hunter on the move
	constexpr double LurkRange   = 1600.0;   // one lying still, or buried
	constexpr double RaiderRange = 4500.0;
	constexpr double RepeatSeconds = 14.0;

	inline bool Smells(double Distance, bool bHunting, bool bRaider)
	{
		return Distance <= (bRaider ? RaiderRange : bHunting ? HunterRange : LurkRange);
	}

	// Same danger: stay quiet for a while. A new one: speak at once.
	inline bool ShouldWarn(bool bSameAsLast, double Now, double LastWarnAt)
	{
		return !bSameAsLast || Now - LastWarnAt >= RepeatSeconds;
	}

	// Where the danger is from the player's facing: 0 ahead, 1 right,
	// 2 behind, 3 left. Unreal's Y axis points right.
	inline int Side(double FwdX, double FwdY, double ToX, double ToY)
	{
		const double Along = FwdX * ToX + FwdY * ToY;
		const double Across = FwdX * ToY - FwdY * ToX;
		const double A = Along < 0 ? -Along : Along, C = Across < 0 ? -Across : Across;
		if (A >= C) return Along >= 0 ? 0 : 2;
		return Across >= 0 ? 1 : 3;
	}
}
