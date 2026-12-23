#pragma once
#include <algorithm>
#include <cmath>

// A villager's working day: tiredness and rest, the place they work in,
// mistakes, what the cook puts on the fire, what the lab earns and when a
// fire wants wood. No engine types: Tools/Tests/workday.cpp runs all of it.
//
// "GDD"  = Master GDD v1.5 chapter 7, Shared Work Model.
// "book" = JIM Final Encyclopedia, "Continuous Work Model" and the rest table.
// "ours" = in neither, and free to tune here.
//
// Hours are game hours (24 a day, 50 real seconds each). The trade level,
// the specialty, the leader and morale are already in WorkRate and in
// QRWork::Rate; this file must not count them again for output.
namespace QRWorkday
{
	// The numbers of EQRNPCRole, checked against it in QRWorkShift.cpp.
	namespace Job
	{
		constexpr int Gatherer=1, Hauler=2, Cook=3, Builder=4, Miner=5, Guard=6, Researcher=7,
			Medic=8, Scout=9, Farmer=10, Engineer=11, Leader=12, Hunter=13;
	}

	// The book gives everybody STA, PER and DEX. Nothing in the game rolls them
	// yet, so they are read from the name: the same person always has the same
	// three and no save has to carry them. 3..8 (ours).
	enum class Trait : unsigned { Stamina=1, Perception=2, Dexterity=3 };
	constexpr float Read(Trait Which,unsigned NameHash)
	{
		unsigned H=(NameHash+unsigned(Which)*0x9E3779B9u)*2654435761u;
		H^=H>>15; H*=0x85EBCA6Bu; H^=H>>13;
		return 3.f+float(H%6u);
	}

	// ── Tiredness, 0 rested .. 100 spent ───────────────────────────
	// Book: gain = BaseGain/(1+0.15*STA)*Intensity, recovery = Base*(1+0.08*STA),
	// output = Clamp(1-F/140, 0.35, 1). Its BaseGain (0.035 a second) fills the
	// bar in an hour of game time, so the hourly gain is ours: ordinary work
	// costs somebody of middling stamina about half the bar in one working day.
	constexpr float GainPerHour=9.6f;
	constexpr float SpentAt=90.f;    // ours: the output formula reaches its floor here
	constexpr float FreshAt=60.f;    // ours: rested enough to go back to work

	constexpr float Efficiency(float Tired) { return std::clamp(1.f-Tired/140.f,.35f,1.f); }

	// How hard a job is on the body (book: "Intensity", no table). Ours.
	constexpr float Intensity(int JobId,bool bStandingBy)
	{
		if (bStandingBy) return .4f;
		switch (JobId)
		{
		case Job::Gatherer: case Job::Miner: case Job::Builder: return 1.3f;
		case Job::Hauler: case Job::Hunter: return 1.2f;
		case Job::Cook: case Job::Researcher: return .8f;
		case Job::Leader: return .6f;    // behind a desk
		default: return 1.f;
		}
	}
	constexpr float Tire(float Tired,float Hours,float HowHard,float Stamina)
	{
		return std::clamp(Tired+std::max(0.f,Hours)*GainPerHour*HowHard/(1.f+.15f*Stamina),0.f,100.f);
	}

	// Book rest table: 12 an hour asleep in good shelter, 8 in poor shelter.
	// The other two are ours: lying in the open mends little, so somebody
	// without a bunk or a roof wears down over a few days.
	enum class Rest : unsigned char { Awake, Ground, Shelter, Bed };
	constexpr float RestPerHour(Rest Where)
	{
		return Where==Rest::Bed ? 12.f : Where==Rest::Shelter ? 8.f : 3.f;
	}
	constexpr float Recover(float Tired,float Hours,Rest Where,float Stamina)
	{
		return std::clamp(Tired-std::max(0.f,Hours)*RestPerHour(Where)*(1.f+.08f*Stamina)/1.44f,0.f,100.f);
	}
	// What the clock says a person does, for hours nobody saw (a time skip).
	// Hours since a dawn; the shift as in UQRNPCBrainComponent (.05 to .45 of
	// the day), sleep from sunset on.
	enum class Phase : unsigned char { Awake, Work, Sleep };
	inline Phase PhaseAt(double Hour)
	{
		const double Day=std::fmod(std::fmod(Hour,24.)+24.,24.)/24.;
		return Day>=.5 ? Phase::Sleep : Day>=.05 && Day<.45 ? Phase::Work : Phase::Awake;
	}
	// Stops at 90 and stays down until 60, so nobody flickers between the two.
	constexpr bool Spent(bool bWasSpent,float Tired) { return Tired>=SpentAt || (bWasSpent && Tired>FreshAt); }

	// 0 rested, 1 tired, 2 worn, 3 spent: for one word on the screen.
	constexpr int Band(float Tired,bool bSpent) { return bSpent ? 3 : Tired>=65.f ? 2 : Tired>=35.f ? 1 : 0; }

	// ── Health ─────────────────────────────────────────────────────
	// People used to win back a full bar a day by themselves, so a medic had
	// nothing to do. Now a body mends slowly and faster in bed: nobody rots
	// without a medic, and a medic does in a minute what takes days. Ours.
	constexpr float MendPerDay(bool bInBed) { return bInBed ? 20.f : 8.f; }

	// ── The place they work in ─────────────────────────────────────
	// Both GDD formulas have an EnvironmentFactor and no figures for it. Ours.
	enum class Place : unsigned char { Harsh, Plain, Good };
	constexpr Place Judge(bool bDark,bool bLamp,bool bStorm,bool bRoof,bool bCold,bool bWarm)
	{
		if ((bDark && !bLamp) || (bStorm && !bRoof) || (bCold && !bWarm)) return Place::Harsh;
		return bWarm ? Place::Good : Place::Plain;   // lit, dry and by a fire or heater
	}
	constexpr float PlacePace(Place Where) { return Where==Place::Harsh ? .85f : Where==Place::Good ? 1.05f : 1.f; }
	constexpr float PlaceSlips(Place Where) { return Where==Place::Harsh ? 1.25f : Where==Place::Good ? .8f : 1.f; }

	// GDD ToolFactor: a tool works as well as ever until a third of it is left,
	// then it drags. Share = condition / full condition. Ours.
	constexpr float ToolPace(float Share) { return Share>=.34f ? 1.f : std::clamp(.75f+.735f*Share,.75f,1.f); }

	// ── Mistakes ───────────────────────────────────────────────────
	// GDD: MistakeChancePerMinute = BaseMistake * (1-0.06*RoleSkill) * Stress *
	// CrossRole * Environment, and a good leader has fewer of them. BaseMistake
	// is ours, per real minute of real work: about one slip in six working days
	// for a calm, untrained person in the open.
	constexpr float BaseMistake=.02f;

	// Book morale bands: 80 and up 10 % fewer, 20..49 20 % more; below 20 and
	// the share of tiredness are ours.
	constexpr float Stress(float Morale,float Tired)
	{
		const float Mood=Morale>=80.f ? .9f : Morale>=50.f ? 1.f : Morale>=20.f ? 1.2f : 1.5f;
		return Mood*(1.f+std::clamp(Tired,0.f,100.f)*.01f);
	}
	// Book: 1.00 own craft, 1.15 next to it, 1.35 to 1.60 a stranger to it.
	constexpr float CrossRole(bool bMatch,bool bAdjacent) { return bMatch ? 1.f : bAdjacent ? 1.15f : 1.5f; }
	// Pace is what the department head does to the team's pace (1 = no head).
	constexpr float LeaderSlips(float Pace) { return std::clamp(1.f/std::max(Pace,.1f),.7f,1.25f); }

	constexpr float SlipsPerMinute(int Skill,float StressNow,float Cross,Place Where,float Lead)
	{
		return BaseMistake*(1.f-.06f*float(std::clamp(Skill,0,10)))*StressNow*Cross*PlaceSlips(Where)*Lead;
	}
	inline float SlipChance(float PerMinute,float Seconds)
	{
		return 1.f-std::exp(-std::max(0.f,PerMinute)*std::max(0.f,Seconds)/60.f);
	}

	// What goes wrong. Each one can be seen and put right.
	enum class Slip : unsigned char
	{
		None,
		Craft,     // the running craft is spoiled: it starts over and takes one more unit
		Tool,      // the tool in hand takes a knock; an engineer or the player mends it
		Bed,       // a farm bed is trampled: hours of growth lost
		Load,      // the load lands on the ground
		Wound,     // a cut or a fall: the medic's business
		Setback,   // an hour of clearing up
	};
	constexpr Slip SlipFor(int JobId,bool bCraftRunning,bool bToolInHand,bool bLoaded,float Roll)
	{
		switch (JobId)
		{
		case Job::Farmer: return Roll<.65f ? Slip::Bed : Slip::Wound;
		case Job::Researcher: case Job::Medic: return Slip::Setback;
		case Job::Guard: case Job::Scout: case Job::Hunter: return Roll<.4f ? Slip::Wound : Slip::None;
		default: break;
		}
		if (bCraftRunning) return Roll<.7f ? Slip::Craft : Slip::Wound;
		if (bToolInHand) return Roll<.6f ? Slip::Tool : Slip::Wound;
		if (bLoaded) return Roll<.6f ? Slip::Load : Slip::Wound;
		return Roll<.5f ? Slip::Wound : Slip::Setback;
	}
	constexpr float WoundHealth(float Roll) { return 6.f+9.f*Roll; }     // ours: never enough to kill on its own
	constexpr float WoundFloor=25.f;       // ours: a slip never takes anybody below this
	constexpr float ToolKnock=.12f;        // ours: share of a full tool
	constexpr float TrampledHours=12.f;    // ours
	constexpr float SetbackHours=1.f;      // ours

	// ── The cook ───────────────────────────────────────────────────
	// The colony eats rations (AQRGameMode::FoodRationPerColonistPerDay). A raw
	// food is one ration. A dish counts by what is in it, 230 kcal each: a
	// roast two, a stew three. So two tubers baked to one roast feed as many
	// people as before, and meat feeds twice as many cooked as raw. Ours.
	constexpr float RationKcal=230.f;
	constexpr int Rations(float RawKcal,float CookedKcal)
	{
		const bool bDish=CookedKcal>0.f && RawKcal>=CookedKcal-.5f;
		return bDish ? std::clamp(int(CookedKcal/RationKcal+.5f),1,5) : 1;
	}
	constexpr bool IsMeal(float RawKcal,float CookedKcal) { return Rations(RawKcal,CookedKcal)>=2; }

	// Dishes to keep in the stores, in rations: two days for everybody.
	inline int MealTarget(int Mouths,float RationsPerHead)
	{
		return std::max(4,int(std::ceil(2.f*std::max(0,Mouths)*RationsPerHead)));
	}
	// Below 0 = leave it raw: cooking it would feed fewer people. Food that is
	// about to turn goes first (0 fresh .. 0.75 spoiled).
	// The head's focus: 1 = what is about to turn, 2 = the biggest dish (ours).
	constexpr float CookScore(int RationsIn,int RationsOut,float Spoil,float Seconds,int Focus=0)
	{
		if (RationsIn<1 || RationsOut<RationsIn) return -1.f;
		const float More=Focus==2 ? 3.f : 1.f, Turns=Focus==1 ? 12.f : Focus==2 ? 1.f : 4.f;
		return 1.f+More*float(RationsOut-RationsIn)+Turns*std::clamp(Spoil,0.f,.75f)-Seconds/300.f;
	}
	constexpr int DishesAtOnce=3;   // ours: enough for one trip to the pantry
	// A day fed mostly on dishes lifts the colony (ours).
	constexpr float HotMealMorale=1.f;

	// ── The researcher ─────────────────────────────────────────────
	// Book: work = BaseLabRate * (1+0.12*Skill) * facility * power * leader.
	// The bench keeps its own one point a second; a person adds theirs on top.
	// Rate = QRWork::Rate(pace, technique, trade XP). BaseLabRate is ours.
	constexpr float LabPoints(float Rate) { return .6f*Rate; }
	constexpr float PointsPerCredit=90.f;   // ours: one step of trade experience

	// ── The engineer ───────────────────────────────────────────────
	// Below this many seconds of burning a fire is worth a trip, and this is
	// what one trip fills it to. A generator that is off or a cold forge with
	// nothing to do is left alone. Ours.
	enum class Burner : unsigned char { Generator, OpenFire, Closed };
	constexpr float RefuelBelow(Burner Kind,bool bInUse)
	{
		if (Kind==Burner::Generator) return bInUse ? 500.f : 0.f;
		if (Kind==Burner::OpenFire) return bInUse ? 240.f : 120.f;   // it is also the camp's light
		return bInUse ? 180.f : 0.f;
	}
	constexpr float RefuelTo(Burner Kind) { return Kind==Burner::Generator ? 900.f : Kind==Burner::OpenFire ? 420.f : 480.f; }
	inline int PiecesFor(float Have,float Want,float SecondsEach,int Most)
	{
		if (SecondsEach<=0.f || Have>=Want) return 0;
		return std::clamp(int(std::ceil((Want-Have)/SecondsEach)),1,std::max(1,Most));
	}
	constexpr float MendBelow=.5f;       // ours: tools and weapons in the stores under half
	constexpr float MendSeconds=9.f;     // ours: at a pace of 1
}
