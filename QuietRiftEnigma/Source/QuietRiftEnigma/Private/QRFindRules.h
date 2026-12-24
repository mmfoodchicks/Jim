#pragma once
#include <algorithm>

// Where new people come from when no other camp sends them: somebody still alive
// at a wreck far out, and strangers who heard that there is a camp with a fire
// and food. Also how many the crew starts with when several play together.
// The design names the things that draw people; the numbers are ours.
// No engine types: Tools/Tests/find_rules.cpp.
namespace QRFind
{
	constexpr unsigned Mix(unsigned Seed,unsigned Salt)
	{
		unsigned H=(Seed^(Salt*0x9E3779B9u))*2654435761u;
		H^=H>>15; H*=0x85EBCA6Bu; H^=H>>13;
		return H;
	}

	// ── At the wrecks ───────────────────────────────────────────
	constexpr double FarCm=35000.0;            // from the start; nearer wrecks are known ground
	constexpr double ComesCm=18000.0;          // a player this near, and they are there
	constexpr double SeenCm=3500.0;            // near enough to be told
	constexpr int AtMost=5;                    // in one world
	constexpr bool Somebody(unsigned Site) { return Mix(Site,3)%100u<40u; }
	constexpr float Health=.5f;                // of full
	constexpr double HomeCm=4000.0;            // brought this near to the middle of the camp, they live there

	// ── Those who hear of the camp ──────────────────────────────
	struct FCamp
	{
		int Heads=0, Guards=0, RaidsLately=0;   // raids of the last five days
		bool bFire=false, bCook=false;
		double FoodDays=0, WaterDays=0;
		float Morale=0;
	};
	enum ELack : unsigned { Fire=1, Food=2, Water=4, Cook=8, Guard=16, Mood=32 };
	struct FNeed { unsigned Bit; float Share; const char* Name; };
	inline constexpr FNeed Needs[]={
		{Fire,.20f,"a burning fire"},{Food,.20f,"food for three days"},{Water,.10f,"water for two days"},
		{Cook,.15f,"a cook"},{Guard,.15f,"a guard"},{Mood,.20f,"a crew in better spirits"}
	};
	constexpr unsigned Lacks(const FCamp& C)
	{
		return (C.bFire ? 0u : unsigned(Fire))|(C.FoodDays>=3 ? 0u : unsigned(Food))|(C.WaterDays>=2 ? 0u : unsigned(Water))|
			(C.bCook ? 0u : unsigned(Cook))|(C.Guards>0 ? 0u : unsigned(Guard))|(C.Morale>=55 ? 0u : unsigned(Mood));
	}
	constexpr float Score(const FCamp& C)
	{
		const unsigned Missing=Lacks(C);
		float Sum=0;
		for (const FNeed& One : Needs) if (!(Missing&One.Bit)) Sum+=One.Share;
		return Sum-.1f*float(std::clamp(C.RaidsLately,0,3));
	}
	// A big camp draws fewer, and 16 heads nobody. Beyond that people come the way
	// the design wants them to: rescued, won over, taken in from other camps.
	constexpr int Plenty=12, Full=16;
	constexpr float Room(int Heads) { return std::clamp(float(Full-Heads)/float(Full-Plenty),0.f,1.f); }
	// Chance a day, once three days have passed since the last group.
	constexpr float PerDay(const FCamp& C)
	{
		return C.Heads<=0 ? 0.f : .2f*std::max(0.f,Score(C)-.5f)*Room(C.Heads);
	}
	constexpr int Together=1;                  // one at a time

	// ── Several players ─────────────────────────────────────────
	// The design scales the crew down with the number of players. One less for
	// every guest, five at least; those nobody has spoken with go their own way
	// at the end of the first day.
	constexpr int Starters(int Players) { return std::max(5,9-std::max(1,Players)); }
}
