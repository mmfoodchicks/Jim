// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/well_rules.cpp -o /tmp/well && /tmp/well
#include "../../Source/QuietRiftEnigma/Private/QRWellRules.h"
#include <cassert>
#include <cstdio>
using namespace QRWell;

static bool Near(double A,double B) { return std::fabs(A-B)<1e-6; }

int main()
{
	// Clean first, then the tank, then raw, then the pool.
	{
		const FDay D=Drink({10,10,2,true},8,1);
		assert(Near(D.Clean,10) && Near(D.Tank,10) && Near(D.Raw,2) && Near(D.Pool,2) && D.Missing==0.0 && D.Dry==0.0);
		assert(D.Risky==2);                       // four raw litres are two people's day
		const FDay No=Drink({0,12,0,false},8,1);
		assert(Near(No.Missing,12) && Near(No.Dry,.5) && No.Risky==0);
		assert(Drink({0,0,0,true},8,3).Risky==8);  // never more people than there are
		assert(Drink({0,0,0,true},0,1).Risky==0 && Drink({5,5,5,true},8,0).Clean==0.0);
	}
	// Whatever there is: what was drunk and what was missing make up the need.
	for (int Heads=1; Heads<=40; Heads+=3)
		for (int Days=1; Days<=4; ++Days)
			for (double Have=0; Have<300; Have+=37)
			{
				const FDay D=Drink({Have*.5,Have,Have*.25,false},Heads,Days);
				assert(Near(D.Tank+D.Clean+D.Raw+D.Pool+D.Missing,PerHead*Heads*Days));
				assert(D.Tank<=Have*.5+1e-9 && D.Clean<=Have+1e-9 && D.Raw<=Have*.25+1e-9);
			}

	// An old save or a new world: nobody is dry on the first days, however many they are.
	for (int Heads=1; Heads<=40; ++Heads)
	{
		double Tank=TankFor(Heads), Dry=0.0;
		for (int Day=1; Day<=4; ++Day)
		{
			const FDay D=Drink({Tank,0,0,false},Heads,1);
			Tank-=D.Tank;
			Dry=DryAfter(Dry,D.Dry,1);
			assert(Dry==0.0);
		}
	}
	// Nobody dies of thirst, not after a month.
	{
		double Health=100.0, Dry=0.0;
		for (int Day=1; Day<=30; ++Day)
		{
			Dry=DryAfter(Dry,1.0,1);
			Health-=std::max(0.0,std::min(HealthPerDay(Dry),Health-HealthFloor));
			assert(Day!=1 || (Thirsty(Dry) && Health==100.0));   // the first dry day is a warning
		}
		assert(Near(Health,HealthFloor) && Pace(Dry)==.7);
		assert(DryAfter(Dry,0.0,1)==0.0 && Pace(0.0)==1.0);      // one good day and it is over
		assert(DryAfter(0.0,.15,1)==0.0);                         // a little short: nobody minds
	}

	// A camp that is thirsty and out of spirits still gets to the farthest
	// pool, a third of the way round a wall included.
	for (double Rate=.4; Rate<=1.5; Rate+=.05)
		for (double Cm=0; Cm<=PoolCm; Cm+=500)
			assert(LegSeconds(Cm,Rate)>=Cm*1.33/(130.0*Rate));
	assert(LegSeconds(PoolCm,0.0)<=720.0 && LegSeconds(0,1.0)>=45.0);

	// Two catchers carry a camp of eight in dry weather, one does not.
	{
		const double Need=PerHead*8, Dew=CatchPerHour(0.0,0.0)*24.0;
		assert(Dew*2>=Need && Dew<Need);
		assert(CatchPerHour(0.0,1.0)==0.0 && CatchPerHour(1.0,0.0)>CatchPerHour(0.0,0.0)*5.0);
	}
	// The porters: one or two trips a day in balance, and they stop when it is enough.
	for (int Heads=4; Heads<=24; Heads+=4)
	{
		double Clean=0.0, Raw=0.0;
		int Trips=0;
		const double Holds=CaskLitres*std::max(1,Heads/8);
		for (int Day=1; Day<=20; ++Day)
		{
			for (int Turn=0; Turn<8; ++Turn)
			{
				const FWish W=Wanted({0,Clean,Raw,true},Holds-Clean-Raw,Heads);
				if (W.Litres<=0.0) break;
				const double In=std::min(TripLitres,Holds-Clean-Raw);
				Raw+=In;
				++Trips;
			}
			// A cook gets some twenty kettles done a day beside the meals.
			const double Hot=std::min(Raw,20.0*BoilLitres);
			Raw-=Hot; Clean+=Hot;
			const FDay D=Drink({0,Clean,Raw,true},Heads,1);
			Clean-=D.Clean; Raw-=D.Raw;
			assert(Day<3 || (D.Risky==0 && D.Missing==0.0));
		}
		assert(Trips<=(20+WantDays)*Heads*PerHead/TripLitres+1);
	}
	assert(Wanted({0,0,0,false},100,8).Litres==0.0);              // no pool, no trips
	assert(Wanted({0,0,0,true},100,8).bNow && !Wanted({0,60,0,true},100,8).bNow);
	assert(Wanted({0,PerHead*WantDays*8,0,true},100,8).Litres==0.0);

	std::puts("well_rules: ok");
}
