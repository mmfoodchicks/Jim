#pragma once
#include <string_view>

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

// Whom the dog fights, for how long, and what it costs it. A helper, not a
// weapon: it draws a hunter off its person and slows it, and one alone
// beats only the lightest of them.
namespace QRDogFight
{
	constexpr double GuardCm        = 2000.0;   // round its person, or the place it minds
	constexpr double LeashCm        = 3200.0;   // it goes no further after anybody
	constexpr double PostCm         = 1000.0;   // a hunter this near its post is one too many
	constexpr double BiteCm         = 120.0;    // from its middle to the other's side
	constexpr double BiteDamage     = 14.0;
	constexpr double BiteEvery      = 1.3;
	constexpr double GiveUpSeconds  = 9.0;      // without getting its teeth in
	constexpr double ShunSeconds    = 15.0;     // it catches its breath first
	constexpr double ShunLongest    = 120.0;    // and one behind a wall it leaves alone this long,
	constexpr double ShunMovedCm    = 500.0;    // unless that one has come out
	constexpr bool Shuns(double SecondsSince, double MovedCm)
	{
		return SecondsSince < ShunSeconds || (SecondsSince < ShunLongest && MovedCm < ShunMovedCm);
	}
	constexpr double HeelSeconds    = 20.0;     // called off, it leaves everybody alone
	constexpr double GrudgeSeconds  = 12.0;     // it knows who hurt its person
	constexpr double TooBigKg       = 420.0;    // it only growls at these
	constexpr double NeverKg        = 1200.0;   // even when they hurt its person
	constexpr double HangsOnKg      = 150.0;    // lighter ones can't shake it off
	constexpr double FallsBackAt    = 0.35;     // share of its health
	constexpr double FitAgainAt     = 0.55;
	constexpr double HealPerHour    = 4.0;      // game hours
	constexpr double DownHours      = 6.0;
	constexpr double UpAgainAt      = 0.30;
	constexpr double TreatHeals     = 15.0;
	constexpr double BandageHeals   = 35.0;
	constexpr double StrayBlowShare = 0.35;     // of a player's own weapon

	struct FFoe
	{
		double FromGround = 0.0;    // from its person, or the place it minds
		double FromDog = 0.0;
		double MassKg = 70.0;
		bool bRaider = false;       // a person, not an animal
		bool bHurtPerson = false;
		bool bHurtDog = false;
	};

	// 0: it leaves this one alone. Otherwise the highest first: whoever hurt
	// its person, raiders, whoever hurt the dog, then the nearest hunter.
	inline double Rank(const FFoe& F)
	{
		if (F.FromGround > (F.bHurtPerson ? LeashCm : GuardCm)) return 0.0;
		if (!F.bRaider && F.MassKg > (F.bHurtPerson ? NeverKg : TooBigKg)) return 0.0;
		const double Near = F.FromDog > 9000.0 ? 1000.0 : 10000.0 - F.FromDog;
		return Near + (F.bHurtPerson ? 300000.0 : F.bRaider ? 200000.0 : F.bHurtDog ? 100000.0 : 0.0);
	}
	// Whoever it has in its teeth is only left for a worse one.
	constexpr double HoldOn = 10000.0;

	inline bool FallsBack(bool bDidAlready, double Health)
	{
		return Health < (bDidAlready ? FitAgainAt : FallsBackAt);
	}

	inline bool LetsGo(double FromGround, double SecondsWithoutABite, bool bRunsAway, double FromDog)
	{
		return FromGround > LeashCm || SecondsWithoutABite > GiveUpSeconds || (bRunsAway && FromDog > 600.0);
	}

	constexpr bool IsTreat(std::string_view Item)
	{
		return Item.substr(0,4)=="FOD_" && (Item.find("_MEAT")!=std::string_view::npos
			|| Item=="FOD_CAMP_ROAST" || Item=="FOD_JERKY_STRIP");
	}

	// One name per world.
	inline const char* NameFor(unsigned Seed)
	{
		static const char* const Names[] = {"Biscuit","Bruno","Duke","Gus","Lola","Monty",
			"Nacho","Pepper","Pickle","Rita","Sausage","Tess"};
		return Names[(Seed*2654435761u >> 16) % (sizeof(Names)/sizeof(Names[0]))];
	}
}
