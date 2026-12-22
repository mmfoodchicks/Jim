// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/defence_rules.cpp -o /tmp/defence && /tmp/defence
#include "../../Source/QuietRiftEnigma/Public/QRDefenceRules.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
using namespace QRDefence;

int main()
{
	const Tier Tiers[] = {Tier::Inexperienced, Tier::Competent, Tier::Veteran, Tier::Fanatic};

	// Places: what goes in where, and it fits.
	static_assert(Takes(Place::Locker,Good::Rounds) && !Takes(Place::Locker,Good::Food));
	static_assert(Takes(Place::SafeRoom,Good::Medicine) && Takes(Place::SafeRoom,Good::Drink) && Takes(Place::SafeRoom,Good::Food));
	static_assert(Takes(Place::RallyPoint,Good::Food) && !Takes(Place::WatchPost,Good::Rounds) && !Takes(Place::None,Good::Food));
	assert(150*.04f<=HoldsKg(Place::Locker));                 // the heaviest round, 40 g
	assert(HoldsStacks(Place::Locker)*80>=Wants(Place::Locker,Good::Rounds));

	// A manned post sees further than people on the ground, by night too.
	static_assert(AlarmCm(false,false,false)==CallCm && AlarmCm(false,true,true)==CallCm);
	static_assert(AlarmCm(true,true,false)>CallCm && AlarmCm(true,true,true)>AlarmCm(true,true,false));
	assert(HitChance(.55f,true,false,false)>HitChance(.55f,false,false,false));
	assert(HitChance(.55f,false,true,true)>HitChance(.55f,false,true,false));
	assert(HitChance(5.f,true,false,true)<=.9f && HitChance(-1.f,false,true,false)>=.05f);
	static_assert(PostCover>0.f && PostCover<1.f && ShelterMorale(true)>ShelterMorale(false));

	// The night is covered as soon as there are two guards, and so is the day.
	static_assert(!StandsNights(0,1));
	for (int Guards=2; Guards<9; ++Guards)
	{
		int Nights=0;
		for (int I=0; I<Guards; ++I) Nights+=StandsNights(I,Guards);
		assert(Nights>=1 && Nights<Guards);
	}
	static_assert(PostFor(0,1)==0 && PostFor(1,1)==-1 && PostFor(-1,3)==-1 && PostFor(2,3)==2);

	// Goals. Nothing there, nothing wanted.
	const Look Bare;
	for (Tier T : Tiers) assert(PickGoal(Bare,T,true)==Goal::None);
	Look Full;
	Full.Food=60; Full.Medicine=10; Full.Rounds=200; Full.Kits=4; Full.Remnant=1;
	assert(PickGoal(Full,Tier::Inexperienced,false)==Goal::Food);
	assert(PickGoal(Full,Tier::Veteran,false)==Goal::Remnant && PickGoal(Full,Tier::Fanatic,false)==Goal::Remnant);
	// Beginners walk past a relic, even when there is nothing else.
	Look Relic;
	Relic.Remnant=2;
	assert(PickGoal(Relic,Tier::Inexperienced,false)==Goal::None && PickGoal(Relic,Tier::Veteran,false)==Goal::Remnant);
	// A scout takes what there is plenty of; a hungry camp takes bread.
	Look Mixed;
	Mixed.Food=10; Mixed.Medicine=8; Mixed.Kits=1;
	assert(PickGoal(Mixed,Tier::Competent,false)==Goal::Medicine && PickGoal(Mixed,Tier::Competent,true)==Goal::Food);
	// More of a thing never makes it worth less, except the veterans' last of it.
	for (Tier T : {Tier::Inexperienced,Tier::Competent,Tier::Fanatic})
		for (Goal G : Goals)
		{
			float Was=0.f;
			for (int N=0; N<200; N+=5)
			{
				Look L;
				L.Food=L.Medicine=L.Rounds=L.Kits=L.Remnant=N;
				const float Now=Worth(G,L,T,false);
				assert(Now>=Was);
				Was=Now;
			}
		}

	// Temptation: guards and lights put them off, weakness draws them.
	Look Calm;
	Calm.Guards=2;
	for (Tier T : Tiers)
	{
		Look Watched=Calm; Watched.Guards=4;
		Look Lit=Calm; Lit.Lights=4;
		Look Dark=Calm; Dark.bNight=true;
		Look Nobody=Calm; Nobody.Guards=0;
		assert(Temptation(Watched,T)<Temptation(Calm,T) && Temptation(Lit,T)<Temptation(Calm,T));
		assert(Temptation(Dark,T)>Temptation(Calm,T) && Temptation(Nobody,T)>Temptation(Calm,T));
		Look Worst=Full; Worst.Weak=20; Worst.Open=9; Worst.bNight=Worst.bStorm=Worst.bPowerFailing=true;
		Look Best=Bare; Best.Guards=30; Best.Lights=30;
		assert(Temptation(Worst,T)<=1.6f && Temptation(Best,T)>=.6f);
	}
	Look Worn=Calm; Worn.Weak=2;
	Look Failing=Calm; Failing.bPowerFailing=true;
	assert(Temptation(Worn,Tier::Inexperienced)==Temptation(Calm,Tier::Inexperienced));
	assert(Temptation(Worn,Tier::Competent)>Temptation(Calm,Tier::Competent));
	assert(Temptation(Failing,Tier::Competent)==Temptation(Calm,Tier::Competent));
	assert(Temptation(Failing,Tier::Veteran)>Temptation(Calm,Tier::Veteran));

	// Parts: always somebody to carry; beginners come as one crowd; the
	// competent do one side show; veterans do several things at once.
	for (Tier T : Tiers) for (int Size=1; Size<=16; ++Size) for (bool bDecoy : {false,true}) for (bool bLed : {false,true})
	{
		int Count[4]={};
		for (int I=0; I<Size; ++I) ++Count[int(PartOf(I,Size,T,bDecoy,bLed))];
		assert(Count[int(Part::Take)]>=1);
		assert((Count[int(Part::Take)]+Count[int(Part::Flank)])*3>=Size);
		if (T==Tier::Inexperienced) assert(Count[int(Part::Take)]==Size);
		if (T==Tier::Competent) assert(Count[int(Part::Flank)]==0 || Count[int(Part::Decoy)]==0);
		if (T==Tier::Veteran && Size>=5) assert(Count[int(Part::Decoy)]>0 && Count[int(Part::Flank)]>0 && Count[int(Part::Cover)]>0);
	}

	// Carrying: laden is slower, a ship part (34 kg) goes only with veterans up.
	assert(LadenPace(0,Tier::Veteran)==1.f && LadenPace(20,Tier::Veteran)<1.f && LadenPace(34,Tier::Veteran)<LadenPace(20,Tier::Veteran));
	static_assert(HeavyKg(Tier::Veteran)>=34.f && HeavyKg(Tier::Fanatic)>=34.f && HeavyKg(Tier::Competent)==0.f);
	// A party never empties a store, but the first piece may always go.
	for (Tier T : Tiers) for (int Had=0; Had<300; ++Had)
	{
		int Taken=0;
		for (int I=0; I<40; ++I) Taken+=MayTake(Had,Taken,T);
		assert(Taken==(Had ? std::max(1,int(std::floor(Share(T)*float(Had)))) : 0) && (Had<4 || Taken*2<=Had));
	}

	// Walls: the Field Manual's numbers, a gate stronger than a door, stone
	// stronger than timber, and a worn wall gives sooner.
	static_assert(Strength(Piece::Wall,false,false)==650.f && Strength(Piece::Frame,false,false)==600.f && Strength(Piece::Door,false,false)==450.f);
	static_assert(Strength(Piece::Gate,false,false)>Strength(Piece::Wall,false,false) && Strength(Piece::Wall,true,false)>650.f);
	auto Blows=[](float Condition, float Hp, Tier T)
	{
		int N=0;
		while (Condition>0.f && N<10000) { Condition=Battered(Condition,Hp,Blow(T)); ++N; }
		return N;
	};
	for (Tier T : Tiers)
	{
		assert(Blows(.5f,650.f,T)<Blows(1.f,650.f,T) && Blows(1.f,450.f,T)<Blows(1.f,1100.f,T));
		assert(Blows(1.f,650.f*1.7f,T)<200);
	}
	assert(Battered(.5f,0.f,50.f)==.5f);
	// One veteran cuts through a timber wall before losing heart; one beginner does not.
	assert(float(Blows(1.f,650.f,Tier::Veteran))*1.2f<BreakSeconds(Tier::Veteran));
	assert(float(Blows(1.f,650.f,Tier::Inexperienced))*1.9f>BreakSeconds(Tier::Inexperienced));

	// The end. Whatever happens, a raid is over within the two limits.
	for (Tier T : Tiers) for (bool bHungry : {false,true})
	{
		Party P;
		P.Size=6; P.Takers=4;
		assert(ShouldLeave(P,T,bHungry)==Leave::Stay);
		P.Seconds=PushSeconds;
		assert(ShouldLeave(P,T,bHungry)==Leave::TimeUp);
		P.Seconds=PushSeconds+HomeSeconds;
		assert(ShouldLeave(P,T,bHungry)==Leave::Gone);
		P.Seconds=10; P.Takers=0; P.Laden=2;
		assert(ShouldLeave(P,T,bHungry)==Leave::HaveIt);
	}
	// 20 to 35 % for the competent, more when they are starving; fanatics never.
	Party Hit;
	Hit.Size=10; Hit.Takers=5; Hit.Lost=4;
	assert(ShouldLeave(Hit,Tier::Inexperienced,false)==Leave::Beaten && ShouldLeave(Hit,Tier::Competent,false)==Leave::Beaten);
	assert(ShouldLeave(Hit,Tier::Competent,true)==Leave::Stay && ShouldLeave(Hit,Tier::Veteran,false)==Leave::Stay);
	Hit.Lost=9; Hit.Takers=1;
	assert(ShouldLeave(Hit,Tier::Fanatic,false)==Leave::Stay && ShouldLeave(Hit,Tier::Veteran,false)==Leave::Beaten);
	Party Led;
	Led.Size=6; Led.Takers=3; Led.bLeaderDown=true;
	assert(ShouldLeave(Led,Tier::Competent,false)==Leave::LeaderDown && ShouldLeave(Led,Tier::Veteran,false)==Leave::Stay);

	// Advice follows from what happened, at most two, never the same twice.
	Advice Out[2];
	Facts F;
	F.Guards=2; F.bPost=F.bPostManned=F.bSafeRoom=F.bRallyPoint=F.bLocker=true;
	assert(Advise(F,Out)==0 && Out[0]==Advice::None);
	F.Broken=1; F.bWasWorn=true; F.bDarkThere=true;
	assert(Advise(F,Out)==2 && Out[0]==Advice::MendWalls && Out[1]==Advice::LightThere);
	F=Facts();
	F.Guards=1; F.bPost=F.bPostManned=true; F.bArmoryRobbed=F.bArmoryFarOut=true; F.Stolen=1;
	assert(Advise(F,Out)>=1 && Out[0]==Advice::ArmoryInside);
	F=Facts();
	F.RanDry=2; F.HurtHiding=1; F.Guards=2;
	assert(Advise(F,Out)==2 && Out[0]==Advice::SafeRoom && Out[1]==Advice::Locker);
	F=Facts();
	assert(Advise(F,Out)==2 && Out[0]==Advice::Guards && Out[1]==Advice::WatchPost);
	F.bPost=true;
	assert(Advise(F,Out)==1 && Out[0]==Advice::Guards);
	F.Guards=1;
	assert(Advise(F,Out)==1 && Out[0]==Advice::Guards);   // one cannot stand day and night
	F.Guards=2;
	assert(Advise(F,Out)==0);

	// Morale: thrown back with nothing lost lifts it, a bad night lowers it.
	assert(OutcomeMorale(true,0,0,0)>OutcomeMorale(false,0,0,0) && OutcomeMorale(false,0,0,0)>0.f);
	assert(OutcomeMorale(false,3,2,2)<0.f && OutcomeMorale(false,99,99,99)>=-10.f);

	// The watch: as long as a working day, one half of the guards by day and
	// one by night, and both get their sleep.
	{
		int Day=0, Night=0, Both=0;
		for (int I=0; I<1000; ++I)
		{
			const float P=I/1000.f;
			const bool bD=OnShift(false,P), bN=OnShift(true,P);
			Day+=bD; Night+=bN; Both+=bD && bN;
			assert(!(bN && SleepsNow(true,P)));
			assert(!SleepsNow(false,P));
			if (bN) assert(P>.5f);
			if (bD) assert(P<.5f);
		}
		assert(Both==0 && std::abs(Day-Night)<=2 && Day>=390 && Day<=410);
		int Asleep=0;
		for (int I=0; I<1000; ++I) Asleep+=SleepsNow(true,I/1000.f);
		assert(Asleep>=390);
	}

	assert(ShelterHeal>0.f && AlarmReachCm>CallCm);

	std::puts("defence rules ok");
}
