// g++ -std=c++20 -Wall -Wextra -Wshadow Tools/Tests/fever_rules.cpp -ISource/QRSurvival/Public -ISource/QRItems/Public -ISource/QRCore/Public -o /tmp/fever && /tmp/fever
#include "../../Source/QuietRiftEnigma/Public/QRFeverRules.h"
#include "QRSicknessRules.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>
using namespace QRFever;

// A camp of so many people for so many days: how many person-days of illness, and the worst day.
struct FRun { double IllDays=0; int Worst=0, Cases=0; };
static FRun Live(const FCamp& Camp,int Days,int Sickbeds,int RoomSize,std::mt19937& Rng)
{
	std::uniform_real_distribution<double> Dice(0.,1.);
	struct FBody { double Ill=0,Coming=0,SafeUntil=-1; };
	std::vector<FBody> All(size_t(Camp.Heads));
	const float Lasts=QRSick::SymptomOf(QRSick::EKind::Fever,0).Hours;
	FRun Out;
	double QuietUntil=QuietHours;
	for (int Hour=0; Hour<Days*24; ++Hour)
	{
		int Ill=0, InBed=0;
		for (const FBody& B : All) Ill+=B.Ill>0;
		if (Hour%24==0 && Ill==0 && Hour>=QuietUntil && Dice(Rng)<PerDay(Camp))
		{
			All[size_t(Dice(Rng)*Camp.Heads)].Coming=QRSick::FeltAfter(QRSick::EKind::Fever);
			QuietUntil=Hour+QuietHours;
		}
		const bool bNight=Hour%24>=12;
		for (size_t I=0; I<All.size(); ++I)
		{
			FBody& B=All[I];
			if (B.Coming>0 && (B.Coming-=1)<=0) { B.Ill=Lasts; ++Out.Cases; }
			if (B.Ill<=0) continue;
			const bool bBed=InBed<Sickbeds;
			InBed+=bBed;
			B.Ill-=1+(bBed ? BedHastens : 0);
			if (B.Ill<=0) B.SafeUntil=Hour+SafeHours;
			Out.IllDays+=1/24.;
			if (bBed) continue;
			for (size_t J=0; J<All.size(); ++J)
				if (J!=I && All[J].Ill<=0 && All[J].Coming<=0 && Hour>All[J].SafeUntil &&
					(bNight ? J/size_t(RoomSize)==I/size_t(RoomSize) : Dice(Rng)<.25) && Dice(Rng)<PerHour(bNight,Camp.WashStands>0))
					All[J].Coming=QRSick::FeltAfter(QRSick::EKind::Fever);
		}
		Out.Worst=std::max(Out.Worst,Ill);
	}
	return Out;
}

int main()
{
	// Nothing in a small camp or a clean one, and every cure is one.
	static_assert(PerDay({.Heads=4,.Rotten=9,.Carcasses=9})==0.0 && PerDay({.Heads=8,.Latrines=1})==0.0);
	static_assert(PerDay({.Heads=8})>.05 && PerDay({.Heads=8})<.12);
	static_assert(PerDay({.Heads=60,.Rotten=9,.Carcasses=9,.Crammed=60})==MostADay);
	for (int Heads=5; Heads<40; Heads+=5)
	{
		const FCamp Bad{.Heads=Heads,.Rotten=2,.Carcasses=2,.Crammed=Heads};
		const auto Better=[&Bad](auto Change) { FCamp To=Bad; Change(To); assert(PerDay(To)<=PerDay(Bad)); };
		Better([](FCamp& C) { C.Latrines=1; });
		Better([](FCamp& C) { C.WashStands=1; });
		Better([](FCamp& C) { C.bMedic=true; });
		Better([](FCamp& C) { C.Rotten=0; });
		Better([](FCamp& C) { C.Carcasses=0; });
		Better([](FCamp& C) { C.Crammed=0; });
	}
	static_assert(Risk(0.0)==0 && Risk(.01)==1 && Risk(.09)==2 && Risk(.3)==3);
	static_assert(PerHour(true,false)>PerHour(false,false) && PerHour(true,true)<PerHour(true,false));

	// Two months in a camp of eight that does nothing at all about it: a wave now
	// and then that costs work, not the camp. With a latrine and a sickbed: hardly any.
	std::mt19937 Rng(7);
	constexpr int Runs=400, Days=60;
	const auto Mean=[&Rng](const FCamp& Camp,int Beds,int Room)
	{
		FRun Sum;
		for (int I=0; I<Runs; ++I) { const FRun R=Live(Camp,Days,Beds,Room,Rng); Sum.IllDays+=R.IllDays/Runs; Sum.Worst+=R.Worst; Sum.Cases+=R.Cases; }
		return Sum;
	};
	const FRun Filthy=Mean({.Heads=8,.Rotten=1,.Crammed=8},0,8);
	const FRun Rooms=Mean({.Heads=8,.Rotten=1},0,2);
	const FRun Bedded=Mean({.Heads=8,.Rotten=1,.Crammed=8},2,8);
	const FRun Sane=Mean({.Heads=8,.Latrines=1,.WashStands=1,.Rotten=1,.bMedic=true},1,4);
	const double All=8.*Days;
	std::printf("ill share of all days: filthy %.3f (worst day %.1f), rooms of two %.3f, sickbeds %.3f, sensible %.3f\n",
		Filthy.IllDays/All,double(Filthy.Worst)/Runs,Rooms.IllDays/All,Bedded.IllDays/All,Sane.IllDays/All);
	std::fflush(stdout);
	assert(Filthy.IllDays/All>.02 && Filthy.IllDays/All<.12);
	assert(Rooms.IllDays<Filthy.IllDays*.8 && Bedded.IllDays<Filthy.IllDays*.5);
	assert(Sane.IllDays/All<.01);
	std::puts("fever_rules: ok");
}
