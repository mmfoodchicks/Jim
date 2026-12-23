#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// What low morale does to a person: saying no to dangerous work, and
// leaving. No engine types: Tools/Tests/morale_rules.cpp runs this file.
//
// Master GDD 8, morale bands (work pace and mistakes by band are in
// QRDepartment.cpp and QRWorkdayRules.h):
//   80-100  volunteers
//   50-79   routine work goes on, risky tasks need leadership
//   20-49   high-risk refusals
//    0-19   frequent refusal, desertion checks
// The design gives no chances and no waiting times. Every share, hour and
// point below is ours.
namespace QRMorale
{
	enum class Band : std::uint8_t { Broken, Low, Steady, High };
	constexpr Band BandOf(float Mood) { return Mood>=80.f ? Band::High : Mood>=50.f ? Band::Steady : Mood>=20.f ? Band::Low : Band::Broken; }

	// ── Saying no ─────────────────────────────────────────────────────────

	// Rough = work far from the stores, or outside with raiders or a storm
	// about. Wild = a trip: scouting, hunting, walking out with a player.
	enum class Danger : std::uint8_t { Rough, Wild };

	// The share of days on which somebody in this mood refuses.
	constexpr float RefuseShare(Band Mood,Danger What,bool bLed)
	{
		const bool bWild=What==Danger::Wild;
		const float Share=Mood==Band::Broken ? (bWild ? .9f : .6f) :
			Mood==Band::Low ? (bWild ? .3f : .1f) :
			Mood==Band::Steady && bWild ? .1f : 0.f;
		// With a head of their own department behind them they go more often.
		return !bLed ? Share : Mood==Band::Steady ? 0.f : Share*.5f;
	}

	// 0..1, the same for a person all day: nobody changes their mind every second.
	constexpr float Roll(std::uint32_t Name,int Day,std::uint32_t Salt=0)
	{
		std::uint32_t H=Name^(std::uint32_t(Day)*0x9E3779B9u)^(Salt*0x85EBCA6Bu);
		H^=H>>16; H*=0x7FEB352Du; H^=H>>15; H*=0x846CA68Bu; H^=H>>16;
		return float(H>>8)/float(1u<<24);
	}
	constexpr bool Refuses(std::uint32_t Name,int Day,float Mood,Danger What,bool bLed)
	{
		return Roll(Name,Day)<RefuseShare(BandOf(Mood),What,bLed);
	}

	// Work this near a store is not dangerous work.
	inline constexpr float NearCampCm=4000.f;

	// ── Leaving ───────────────────────────────────────────────────────────

	// What a person holds against the camp, the heaviest first. A warning
	// names the first; putting that right is enough to make them stay.
	enum Cause : std::uint8_t { NoCause=0, Hungry=1, Hurt=2, Worn=4, NoBed=8, Disorder=16, Raids=32, Thirsty=64, Beliefs=128 };
	inline constexpr Cause ByWeight[]={ Hungry, Thirsty, Raids, Hurt, Worn, NoBed, Beliefs, Disorder };
	constexpr Cause Heaviest(std::uint8_t All)
	{
		for (const Cause One : ByWeight) if (All&One) return One;
		return NoCause;
	}
	constexpr const char* Words(std::uint8_t Named)
	{
		switch (Named)
		{
		case Hungry:   return "there is nothing to eat";
		case Hurt:     return "nobody looks after the wounded";
		case Worn:     return "nobody can work like this and go on";
		case NoBed:    return "there is no bed for me";
		case Disorder: return "the heads change every other day";
		case Raids:    return "I run from every raid, and there is always another one";
		case Thirsty:  return "there is nothing to drink";
		case Beliefs:  return "I can't live with how things are run here";
		default:       return "I have stopped believing in this place";
		}
	}
	// What the players can do about it.
	constexpr const char* Remedy(std::uint8_t Named)
	{
		switch (Named)
		{
		case Hungry:   return "Bring food to the stores";
		case Hurt:     return "Treat their wounds";
		case Worn:     return "Let them rest";
		case NoBed:    return "Give them a bunk";
		case Disorder: return "Leave the heads in their offices";
		case Raids:    return "Beat a raid off, and give them a safe room to sit it out in";
		case Thirsty:  return "Fill a Water Cask or build a Rain Catcher";
		case Beliefs:  return "Run the camp more the way they'd like";
		default:       return "Raise the mood of the camp";
		}
	}

	// Running from raids. One who runs from raid after raid stops believing that
	// it will ever be safe here. A raid counts once; one that costs nothing, a raid
	// sat out in hiding or fought, and quiet days each take one back.
	inline constexpr int RunsTooMany=3, RunsKept=5;
	inline constexpr double RunGapHours=6., ForgetHours=72.;
	struct FRuns
	{
		int Count=0;
		double At=0.;      // the hour of the last one, or of the last one forgotten
	};
	inline bool Ran(FRuns& Runs,double Now)
	{
		if (Runs.Count>0 && Now-Runs.At<RunGapHours) return false;
		Runs.Count=Runs.Count<RunsKept ? Runs.Count+1 : RunsKept;
		Runs.At=Now;
		return true;
	}
	inline void Stood(FRuns& Runs) { if (Runs.Count>0) --Runs.Count; }
	inline void Forget(FRuns& Runs,double Now)
	{
		if (Runs.Count<=0 || Now-Runs.At<ForgetHours) return;
		--Runs.Count;
		Runs.At=Now;
	}

	inline constexpr float LeaveBelow=20.f;     // the design's lowest band
	inline constexpr float StayAbove=25.f;      // a little higher, or the mind would change every hour
	inline constexpr double NoticeHours=24.;    // a full day between the warning and the night they go
	inline constexpr double SlipAwayAt=15.;     // hours after dawn: nine in the evening
	inline constexpr double CuredHours=48.;     // no second warning so soon after the cause was put right
	inline constexpr double PromiseHours=72.;   // how long somebody who was talked round waits to see
	inline constexpr float TalkMorale=6.f, LossMorale=-2.f;

	// Hours since the dawn of day 1: the first evening a full day away.
	inline double EveningAfter(double Hour)
	{
		const double At=std::floor(Hour/24.)*24.+SlipAwayAt;
		return At>=Hour ? At : At+24.;
	}

	struct FMind
	{
		double LeaveAt=0.;      // 0 = no thought of it, below 0 = on the way out
		double StayUntil=0.;
		std::uint8_t Named=0;   // the cause the warning gave
	};
	enum class Turn : std::uint8_t { None, Warns, Settles, Leaves };

	// One look at one person. Only one of the crew gives notice at a time, so
	// no two ever go in the same night.
	inline Turn Look(FMind& Mind,float Mood,std::uint8_t Causes,double Now,bool bOtherGaveNotice,bool bCanGo)
	{
		if (Mind.LeaveAt<0.) return Turn::None;
		if (Mind.LeaveAt>0.)
		{
			if (Mood>=StayAbove || (Mind.Named && !(Causes&Mind.Named)))
			{
				Mind=FMind{0.,Now+CuredHours,0};
				return Turn::Settles;
			}
			if (Now<Mind.LeaveAt) return Turn::None;
			if (!bCanGo) { Mind.LeaveAt=EveningAfter(Now+1.); return Turn::None; }
			Mind.LeaveAt=-1.;
			return Turn::Leaves;
		}
		if (Mood>=LeaveBelow || Now<Mind.StayUntil || bOtherGaveNotice) return Turn::None;
		Mind.LeaveAt=EveningAfter(Now+NoticeHours);
		Mind.Named=Heaviest(Causes);
		return Turn::Warns;
	}

	// Asked to stay, once a day. Trust decides (0..100), what is wrong weighs
	// against it, and a head who speaks up for the camp helps.
	constexpr float StayShare(float Trust,std::uint8_t Causes,bool bLed)
	{
		int Wrong=0;
		for (const Cause One : ByWeight) Wrong+=(Causes&One) ? 1 : 0;
		return std::clamp(.35f+.006f*Trust-.1f*float(Wrong)+(bLed ? .1f : 0.f),.1f,.95f);
	}
	inline void TalkedRound(FMind& Mind,double Now) { Mind=FMind{0.,Now+PromiseHours,0}; }
}
