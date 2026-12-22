// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/workday.cpp -o /tmp/workday && /tmp/workday
#include "../../Source/QuietRiftEnigma/Private/QRWorkdayRules.h"
#include <cassert>
#include <cstdio>
using namespace QRWorkday;

namespace
{
	// One 24 h day as the colony lives it: 9.6 h of work (.05 to .45 of the
	// day), 2.4 h of leisure, 12 h of night. Returns the hours really worked.
	float Day(float& Tired,bool& bDown,int JobId,float Stamina,Rest Night)
	{
		float Worked=0.f;
		constexpr float Step=.1f;
		for (int I=0; I<240; ++I)
		{
			const float Hour=float(I)*Step;
			bDown=Spent(bDown,Tired);
			if (Hour>=12.f) Tired=Recover(Tired,Step,Night,Stamina);
			else if (bDown) Tired=Recover(Tired,Step,Night,Stamina);
			else if (Hour<1.2f || Hour>=10.8f) Tired=Recover(Tired,Step,Rest::Awake,Stamina);
			else { Tired=Tire(Tired,Step,Intensity(JobId,false),Stamina); Worked+=Step; }
			assert(Tired>=0.f && Tired<=100.f);
		}
		return Worked;
	}
	bool Near(float A,float B,float Eps=.001f) { return std::fabs(A-B)<Eps; }
}

int main()
{
	// Traits: always the same for a name, always 3..8, not all alike.
	bool bSeen[3][9]={};
	for (unsigned H=0; H<5000; ++H)
		for (unsigned T=1; T<=3; ++T)
		{
			const float V=Read(Trait(T),H*7919u);
			assert(V>=3.f && V<=8.f && V==Read(Trait(T),H*7919u));
			bSeen[T-1][int(V)]=true;
		}
	for (auto& Row : bSeen) for (int V=3; V<=8; ++V) assert(Row[V]);

	// Output by the book: 1 rested, .35 at the bottom, never rising.
	assert(Efficiency(0)==1.f && Near(Efficiency(70),.5f) && Efficiency(100)==.35f);
	for (int F=0; F<100; ++F) assert(Efficiency(float(F))>=Efficiency(float(F+1)));

	// A day of ordinary work costs about half the bar, heavy work more.
	float Tired=0.f;
	bool bDown=false;
	Tired=Tire(0.f,9.6f,Intensity(Job::Farmer,false),5.5f);
	assert(Tired>45.f && Tired<55.f);
	assert(Tire(0.f,9.6f,Intensity(Job::Miner,false),5.5f)>Tired);
	assert(Tire(0.f,9.6f,Intensity(Job::Cook,false),5.5f)<Tired);
	assert(Tire(0.f,9.6f,Intensity(Job::Miner,true),5.5f)<25.f);
	assert(Tire(50.f,-3.f,1.f,5.f)==50.f && Recover(50.f,-3.f,Rest::Bed,5.f)==50.f);
	assert(PhaseAt(0)==Phase::Awake && PhaseAt(1.3)==Phase::Work && PhaseAt(10.7)==Phase::Work && PhaseAt(11)==Phase::Awake);
	assert(PhaseAt(12)==Phase::Sleep && PhaseAt(23.9)==Phase::Sleep && PhaseAt(24*400+5.)==Phase::Work && PhaseAt(-1)==Phase::Sleep);
	// Split time adds up to the same.
	assert(Near(Tire(Tire(0,2,1.3f,4),3,1.3f,4),Tire(0,5,1.3f,4)));

	// With a bunk nobody of any build loses a working hour, in any job.
	for (int Id : {Job::Gatherer,Job::Hauler,Job::Cook,Job::Farmer,Job::Engineer,Job::Hunter})
		for (float Sta=3.f; Sta<=8.f; ++Sta)
		{
			Tired=0.f; bDown=false;
			for (int D=0; D<20; ++D) assert(Day(Tired,bDown,Id,Sta,Rest::Bed)>9.4f);
			assert(Tired<1.f);
		}
	// On the bare ground a middling miner is worn out within a few days; a
	// roof mends that.
	Tired=0.f; bDown=false;
	int FirstShort=0;
	for (int D=1; D<=12 && !FirstShort; ++D) if (Day(Tired,bDown,Job::Miner,5.f,Rest::Ground)<9.f) FirstShort=D;
	assert(FirstShort>=2 && FirstShort<=5);
	Tired=0.f; bDown=false;
	for (int D=0; D<12; ++D) assert(Day(Tired,bDown,Job::Miner,5.f,Rest::Shelter)>9.4f);
	// Even then they still get most of a day's work done, every day.
	Tired=0.f; bDown=false;
	float Sum=0.f;
	for (int D=0; D<30; ++D) Sum+=Day(Tired,bDown,Job::Miner,3.f,Rest::Ground);
	assert(Sum/30.f>4.f && Sum/30.f<9.f);

	// Down at 90, up at 60, and no flicker in between.
	static_assert(!Spent(false,89.f) && Spent(false,90.f) && Spent(true,75.f) && !Spent(true,60.f));
	static_assert(Band(0,false)==0 && Band(40,false)==1 && Band(70,false)==2 && Band(80,true)==3);
	static_assert(MendPerDay(true)>MendPerDay(false) && MendPerDay(false)>0.f && MendPerDay(true)<=25.f);

	// The place: dark, wet and cold each spoil it; fire and light make it good.
	static_assert(Judge(false,false,false,false,false,false)==Place::Plain);
	static_assert(Judge(false,false,false,false,false,true)==Place::Good);
	static_assert(Judge(true,false,false,true,false,true)==Place::Harsh);
	static_assert(Judge(true,true,false,true,false,true)==Place::Good);
	static_assert(Judge(false,false,true,false,false,true)==Place::Harsh);
	static_assert(Judge(false,false,true,true,false,false)==Place::Plain);
	static_assert(Judge(false,false,false,false,true,false)==Place::Harsh);
	static_assert(PlacePace(Place::Good)>PlacePace(Place::Harsh) && PlaceSlips(Place::Good)<PlaceSlips(Place::Harsh));
	assert(ToolPace(1.f)==1.f && ToolPace(.34f)==1.f && ToolPace(0.f)==.75f && ToolPace(.2f)<1.f);

	// Mistakes: the GDD formula, term by term.
	assert(Near(SlipsPerMinute(0,1.f,1.f,Place::Plain,1.f),BaseMistake));
	assert(Near(SlipsPerMinute(10,1.f,1.f,Place::Plain,1.f),BaseMistake*.4f));
	const float Calm=SlipsPerMinute(5,Stress(85,20),CrossRole(true,true),Place::Good,LeaderSlips(1.25f));
	const float Stranger=SlipsPerMinute(0,Stress(15,80),CrossRole(false,false),Place::Harsh,LeaderSlips(.9f));
	assert(Stranger>8.f*Calm);
	// Eight real minutes of work a day.
	assert(SlipChance(Calm,480.f)<.08f);
	assert(SlipChance(Stranger,480.f)>.4f && SlipChance(Stranger,480.f)<.8f);
	assert(SlipChance(BaseMistake,0.f)==0.f && SlipChance(BaseMistake,-5.f)==0.f);
	// Rolling every second or every five gives the same chance.
	assert(Near(1.f-std::pow(1.f-SlipChance(.05f,1.f),5.f),SlipChance(.05f,5.f),.0001f));
	static_assert(LeaderSlips(10.f)==.7f && LeaderSlips(.01f)==1.25f && LeaderSlips(1.f)==1.f);

	static_assert(SlipFor(Job::Farmer,false,false,false,.1f)==Slip::Bed);
	static_assert(SlipFor(Job::Cook,true,false,false,.1f)==Slip::Craft);
	static_assert(SlipFor(Job::Miner,false,true,false,.1f)==Slip::Tool);
	static_assert(SlipFor(Job::Hauler,false,false,true,.1f)==Slip::Load);
	static_assert(SlipFor(Job::Researcher,false,false,false,.9f)==Slip::Setback);
	static_assert(SlipFor(Job::Guard,false,false,false,.9f)==Slip::None);
	static_assert(SlipFor(Job::Miner,false,true,false,.99f)==Slip::Wound);
	assert(WoundHealth(1.f)<=15.f);

	// Cooking never feeds fewer people.
	static_assert(Rations(220,300)==1 && Rations(460,460)==2 && Rations(700,700)==3 && Rations(1200,1200)==5);
	static_assert(Rations(80,80)==1 && Rations(0,0)==1 && !IsMeal(260,460) && IsMeal(480,480));
	assert(CookScore(5,2,0,6)<0.f);                                  // five berries for one roast: no
	assert(CookScore(2,2,0,6)>0.f && CookScore(1,2,0,6)>CookScore(2,2,0,6));
	assert(CookScore(2,2,.6f,6)>CookScore(2,2,.1f,6));               // what turns first
	assert(CookScore(0,2,0,6)<0.f);
	assert(MealTarget(0,.5f)==4 && MealTarget(8,.5f)==8 && MealTarget(20,.5f)==20);

	// The lab: nobody there is the bench's own point; people add to it.
	assert(LabPoints(1.f)>.5f && LabPoints(4.f)<2.5f);

	static_assert(RefuelBelow(Burner::Generator,false)==0.f && RefuelBelow(Burner::OpenFire,false)>0.f);
	for (Burner B : {Burner::Generator,Burner::OpenFire,Burner::Closed}) assert(RefuelTo(B)>RefuelBelow(B,true));
	assert(PiecesFor(0,420,30,10)==10 && PiecesFor(100,420,300,10)==2 && PiecesFor(500,420,30,10)==0);
	assert(PiecesFor(0,420,0,10)==0 && PiecesFor(419,420,300,4)==1);
	puts("Workday: 20-day shifts for six jobs and six builds, rest, places, slips, rations, lab and fires passed");
}
