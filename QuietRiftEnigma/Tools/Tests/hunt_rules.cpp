// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/hunt_rules.cpp -o /tmp/hunt && /tmp/hunt
#include "../../Source/QuietRiftEnigma/Private/QRHuntRules.h"
#include <cassert>
#include <cstdio>
#include <random>
using namespace QRHunt;

int main()
{
	// Every weapon id in the game, and what a hunter makes of it.
	static_assert(ArmFor("WPN_RECURVE_BOW")->Fit==90 && ArmFor("WPN_SHORTBOW")->Fit==90);
	static_assert(ArmFor("WPN_CROSSBOW")->Token=="CROSSBOW");
	static_assert(ArmFor("WPN_BOLT_SNIPER")->Token=="SNIPER" && ArmFor("WPN_LONGRANGE_SNIPER")==nullptr);
	static_assert(ArmFor("WPN_PUMP_SHOTGUN")->bLoud && !ArmFor("WPN_STONE_SPEAR")->bLoud);
	static_assert(ArmFor("WPN_REMNANT_SPEAR")==nullptr && ArmFor("WPN_BONE_KNIFE")==nullptr && ArmFor("WPN_SLING")==nullptr);
	static_assert(ArmFor("WPN_IRON_AXE")==nullptr && ArmFor("")==nullptr);
	static_assert(!NeedsRounds(*ArmFor("WPN_STONE_SPEAR")) && NeedsRounds(*ArmFor("WPN_SERVICE_PISTOL")));
	for (const FArm& A : Arms)
	{
		assert(A.RangeCm>100.f && A.Pause>.5f && A.Gear>=0.f && A.Gear<=1.f && A.Overkill<.5f);
		assert(A.Carry==0 || A.Carry>=LeastRounds);
	}

	static_assert(Wanted(0,0,8) && Wanted(7,9,8) && !Wanted(8,3,8) && Wanted(8,0,8) && !Wanted(16,0,8) && Wanted(3,9,0));
	static_assert(!LightEnough(.02f) && LightEnough(.1f) && !LightEnough(.3f) && !LightEnough(.7f));
	// Even the longest trip is home by dusk.
	assert(.27f*24.f+TripHours(1.f)<=.5f*24.f);

	// The book's own bounds.
	const FHunter Green{3,3,0}, Middling{5,5,2}, Master{8,8,10};
	assert(Spot(Green,1,0)>=.10f && Spot(Master,1,0)<=.92f && Spot(Master,1,0)>Spot(Green,1,0));
	assert(Miss(Master,1)==.08f && Miss(Green,0)<=.85f && Miss(Green,0)>Miss(Middling,0));
	assert(Spotted(Master,false)==.05f && Spotted(Green,true)>Spotted(Green,false));
	assert(Waste(0)==.12f && Waste(10)>=0.f && Waste(20)==0.f);
	assert(Hide(Master)==.95f && Hide(Green)>=.2f);
	assert(MeatShare(0,0)>.84f && MeatShare(10,.2f)<MeatShare(10,0));
	assert(Units(3.4f,.3f)==4 && Units(3.4f,.5f)==3 && Units(-1.f,0.f)==0);

	// A thousand trips each. Better hunters bring more and spend less; a
	// spear hurts more often; nobody brings more than one person can carry.
	std::mt19937 Gen(614);
	std::uniform_real_distribution<float> U(0.f,1.f);
	struct FSum { double Meat=0, Rounds=0, Wounds=0, Kills=0; };
	auto Run=[&](const FHunter& H,const char* Weapon,int Rounds)
	{
		FSum S;
		for (int I=0; I<1000; ++I)
		{
			const FHaul R=Trip(H,*ArmFor(Weapon),Rounds,TripHours(U(Gen)),1.f,[&]{ return U(Gen); });
			assert(R.Rounds>=0 && R.Rounds<=Rounds && R.Hours>=1 && R.Hours<=5);
			assert(R.Meat<=9 && R.Hides<=2 && R.Bones<=2 && R.Sinew<=2 && R.Wound>=0.f && R.Wound<=30.f);
			assert(R.bKill ? R.Meat>=1 && R.Bones>=1 && R.bSeen : R.Meat+R.Hides+R.Bones+R.Sinew==0);
			S.Meat+=R.Meat; S.Rounds+=R.Rounds; S.Wounds+=R.Wound>0; S.Kills+=R.bKill;
		}
		return S;
	};
	const FSum G=Run(Green,"WPN_SHORTBOW",10), M=Run(Middling,"WPN_SHORTBOW",10), X=Run(Master,"WPN_SHORTBOW",10);
	assert(G.Kills>500 && M.Kills>G.Kills && X.Kills>=M.Kills);
	assert(M.Meat>G.Meat && X.Meat>M.Meat);
	assert(G.Rounds/G.Kills>X.Rounds/X.Kills);
	assert(G.Wounds>X.Wounds && G.Wounds<300);
	assert(Run(Green,"WPN_STONE_SPEAR",0).Wounds>G.Wounds);
	// A fog bank halves the sightings.
	int Foggy=0;
	for (int I=0; I<1000; ++I) Foggy+=Trip(Middling,*ArmFor("WPN_SHORTBOW"),10,4.f,.4f,[&]{ return U(Gen); }).bKill;
	assert(Foggy<M.Kills);
	// No rounds, no shots.
	assert(!Trip(Master,*ArmFor("WPN_SHORTBOW"),0,5.f,1.f,[&]{ return .99f; }).bKill);
	printf("Hunt: weapons, odds and 6000 trips passed (middling bow hunter: %.1f kg meat, %.1f arrows a trip, hurt %.0f%%)\n",
		M.Meat/1000,M.Rounds/1000,M.Wounds/10);
}
