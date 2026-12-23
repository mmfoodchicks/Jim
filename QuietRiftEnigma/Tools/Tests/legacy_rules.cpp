// g++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror Tools/Tests/legacy_rules.cpp -o /tmp/legacy && /tmp/legacy
// People who break away together, the camp they make, and a colony that ends:
// can it be prevented, does it always leave enough people behind, and does no
// state jump or stick, whatever the save says?
#include "../../Source/QuietRiftEnigma/Private/QRLegacyRules.h"
#include <cassert>
#include <cstdio>
#include <random>
#include <string_view>
using namespace QRLegacy;
namespace M=QRMorale;

struct Person
{
	int Id=0;
	FHead Head;
	double StayUntil=0.;
	double BackAt=0.;         // away until this hour
	bool bSpeaker=false;
};

// One colony over many days with somebody at the head who does more or less.
struct World
{
	std::vector<Person> Crew;
	FTrouble Trouble;
	double Hour=30.;
	double WarnedAt=-1., LastEnd=-1000.;
	int Went=0, Groups=0, Fades=0, Warnings=0, Stirs=0, Calls=0;

	std::vector<FHead> Heads() const
	{
		std::vector<FHead> Out;
		for (const Person& P : Crew)
		{
			FHead H=P.Head;
			H.bFree=P.BackAt<=Hour;
			H.bBound=P.StayUntil>Hour;
			Out.push_back(H);
		}
		return Out;
	}
	int Going() const { int N=0; for (const Person& P : Crew) N+=P.Head.bGoing; return N; }

	Step Tick(float Hours)
	{
		Hour+=Hours;
		// Those who feel better unpack, as the director does before each look.
		if (Trouble.GoAt>0.)
			for (Person& P : Crew)
				if (P.Head.bGoing && Eases(P.Head,Trouble.Cause))
				{
					P.Head.bGoing=P.bSpeaker=false;
					P.StayUntil=Hour+M::CuredHours;
				}
		const std::uint8_t Over=Trouble.Cause;
		const Step Now=Look(Trouble,Heads(),Hour,Hours);
		if (Now==Step::Stirs) ++Stirs;
		if (Now==Step::LastCall) ++Calls;
		if (Now==Step::Warns)
		{
			assert(Hour-LastEnd>=FadeRestHours);
			++Warnings;
			WarnedAt=Hour;
			assert(Trouble.GoAt-Hour>=WarnHours && Trouble.GoAt-Hour<WarnHours+24.+1e-6);
			assert(std::fmod(Trouble.GoAt,24.)==M::SlipAwayAt);
			const std::vector<int> Who=Pick(Heads(),Trouble.Cause);
			assert(int(Who.size())>=GroupLeast && int(Who.size())<=GroupMost);
			assert(int(Crew.size())-int(Who.size())>=StayLeast && int(Who.size())*2<=int(Crew.size()));
			assert(Crew[size_t(Who[0])].Head.Mood<SpeakerBelow);
			for (const int I : Who) Crew[size_t(I)].Head.bGoing=true;
			Crew[size_t(Who[0])].bSpeaker=true;
		}
		if (Now==Step::Fades)
		{
			++Fades;
			LastEnd=Hour;
			for (Person& P : Crew)
				if (P.Head.bGoing)
				{
					P.Head.bGoing=P.bSpeaker=false;
					P.StayUntil=Hour+M::CuredHours;
				}
		}
		if (Now==Step::Goes)
		{
			++Groups;
			LastEnd=Hour;
			assert(Hour-WarnedAt>=WarnHours && std::fmod(Hour,24.)>=M::SlipAwayAt-1e-6);
			const int All=int(Crew.size());
			int Leave=MayStillGo(Going(),All);
			assert(Leave>=GroupLeast);
			for (size_t I=Crew.size(); I-->0;)
				if (Crew[I].Head.bGoing)
				{
					assert(!Eases(Crew[I].Head,Over));
					if (Leave>0)
					{
						--Leave;
						++Went;
						Crew.erase(Crew.begin()+std::ptrdiff_t(I));
					}
					else
					{
						Crew[I].Head.bGoing=Crew[I].bSpeaker=false;
						Crew[I].StayUntil=Hour+M::CuredHours;
					}
				}
			for (Person& P : Crew) P.StayUntil=std::max(P.StayUntil,Hour+StayersHours);
			assert(int(Crew.size())>=StayLeast && Going()==0);
			assert(Trouble.GoAt==0.);
		}
		if (Trouble.GoAt==0.) assert(Going()==0);
		return Now;
	}
};

int main()
{
	std::mt19937 Dice(20261223);
	auto Roll=[&Dice](double To) { return std::uniform_real_distribution<double>(0.,To)(Dice); };
	auto Pip=[&Dice](int To) { return int(Dice()%unsigned(To)); };

	// How many may go: never more than half, three always stay.
	static_assert(MostToGo(0)==0 && MostToGo(5)==0 && MostToGo(6)==3 && MostToGo(7)==3 && MostToGo(8)==4 && MostToGo(40)==GroupMost);
	for (int Crew=0; Crew<80; ++Crew)
	{
		const int Go=MostToGo(Crew);
		assert(Go==0 || (Go>=GroupLeast && Go<=GroupMost && Crew-Go>=StayLeast && Go*2<=Crew));
		if (Crew) assert(Go>=MostToGo(Crew-1));
	}

	// A hungry camp of eight and nobody does anything: a first sign after a day,
	// the word a day later, then three full days, and half of them go.
	{
		World W;
		for (int I=0; I<8; ++I) W.Crew.push_back({I,{I<2 ? 12.f : 26.f,M::Hungry}});
		double Sign=0., Said=0., Gone=0.;
		const double From=W.Hour;
		for (int I=0; I<24*40*10 && !W.Groups; ++I)
			switch (W.Tick(.1f))
			{
			case Step::Stirs: Sign=W.Hour; break;
			case Step::Warns: Said=W.Hour; break;
			case Step::Goes: Gone=W.Hour; break;
			default: break;
			}
		assert(Sign-From>=24.-1e-3 && Sign-From<24.3 && Said-From>=48.-1e-3 && Said-From<48.3);
		assert(Gone-Said>=72. && Gone-Said<96.3 && W.Went==4 && W.Crew.size()==4 && W.Calls==1);
		// Four are not enough for another group, however bad it stays.
		for (int I=0; I<24*60*10; ++I) assert(W.Tick(.1f)==Step::Nothing);
	}
	// Food in the stores before the evening: they all unpack, and the matter rests.
	{
		World W;
		for (int I=0; I<9; ++I) W.Crew.push_back({I,{15.f,M::Hungry}});
		while (!W.Warnings) W.Tick(.1f);
		for (int I=0; I<600; ++I) assert(W.Tick(.1f)!=Step::Goes);
		for (Person& P : W.Crew) P.Head.Causes=0;
		assert(W.Tick(.1f)==Step::Fades && W.Crew.size()==9 && W.Trouble.GoAt==0.);
		for (Person& P : W.Crew) P.Head.Mood=40.f;
		for (int I=0; I<24*30*10; ++I) assert(W.Tick(.1f)==Step::Nothing);
	}
	// A better mood does it as well, whatever they hold against the place.
	{
		World W;
		for (int I=0; I<9; ++I) W.Crew.push_back({I,{15.f,M::Raids}});
		while (!W.Warnings) W.Tick(.1f);
		for (Person& P : W.Crew) P.Head.Mood=EaseAbove;
		assert(W.Tick(.1f)==Step::Fades);
	}
	// Three of nine unhappy over three different things: nobody has a common cause,
	// unless all of them have lost heart altogether.
	{
		std::vector<FHead> Crew(9);
		Crew[0]={25.f,M::Hungry};
		Crew[1]={25.f,M::Hurt};
		Crew[2]={18.f,M::NoBed};
		assert(Shared(Crew).Count<GroupLeast);
		for (int I=0; I<3; ++I) Crew[size_t(I)].Mood=10.f;
		assert(Shared(Crew).Count==3 && Shared(Crew).Cause==0);
		Crew[1].Causes|=M::NoBed;
		Crew[0].Causes|=M::NoBed;
		assert(Shared(Crew).Cause==M::NoBed);
		// Followers without anybody to speak for them grumble and stay.
		for (int I=0; I<3; ++I) Crew[size_t(I)].Mood=25.f;
		assert(Shared(Crew).Count==0);
		// Somebody who gave their word keeps it.
		for (int I=0; I<3; ++I) Crew[size_t(I)].Mood=10.f;
		Crew[1].bBound=true;
		assert(Shared(Crew).Count<GroupLeast);
	}

	// 4000 colonies, 200 days each, with everything changing under them: moods,
	// causes, people who die, join, go scouting, are talked to, and clocks that
	// jump when somebody sleeps. The asserts in Tick hold in all of them.
	int Prevented=0, Broke=0, Quiet=0;
	for (int Run=0; Run<4000; ++Run)
	{
		World W;
		const int Start=2+Pip(12);
		const double Care=Roll(1.);           // how much the player does about things
		for (int I=0; I<Start; ++I) W.Crew.push_back({I,{float(20.+Roll(40.)),0}});
		int Next=Start;
		// A save from any moment, and a broken one now and then.
		if (Run%5==0)
		{
			W.Trouble.Cause=std::uint8_t(Pip(64));
			W.Trouble.Brewing=float(Roll(90.));
			W.Trouble.Told=Pip(3);
			if (Run%10==0) W.Trouble.GoAt=W.Hour+Roll(100.)-50.;      // and nobody who says so
			if (Run%15==0) W.Trouble.QuietUntil=W.Hour+Roll(300.);
		}
		double Bad=0., Held=0.;
		std::uint8_t Trend=0;
		for (int Look=0; Look<200*6; ++Look)
		{
			const float Hours=Pip(40)==0 ? 9.f : 4.f;
			if (Pip(30)==0) Trend=std::uint8_t(1<<Pip(6));
			if (Pip(60)==0) Trend=0;
			Bad=std::clamp(Bad+(Trend ? 1.2 : -1.)*Roll(2.)-Care*Roll(.8),0.,60.);
			for (Person& P : W.Crew)
			{
				P.Head.Mood=float(std::clamp(62.-Bad+double(P.Id%7)*2.-6.+Roll(3.),0.,100.));
				P.Head.Causes=std::uint8_t(Trend|(Pip(9)==0 ? 1<<Pip(6) : 0));
				if (Pip(50)==0) P.BackAt=W.Hour+Roll(40.);
			}
			if (Pip(120)==0 && !W.Crew.empty()) W.Crew.erase(W.Crew.begin()+Pip(int(W.Crew.size())));
			if (Pip(40)==0 && W.Crew.size()<14) W.Crew.push_back({Next++,{45.f,0}});
			// Asked one by one, once a day each.
			if (W.Trouble.GoAt>0. && Look%6==0)
			{
				bool bLed=false;
				for (const Person& P : W.Crew) bLed|=P.bSpeaker;
				for (Person& P : W.Crew)
					if (P.Head.bGoing && Roll(1.)<Care && Roll(1.)<InGroup(M::StayShare(50.f,P.Head.Causes,true),bLed))
					{
						P.Head.bGoing=P.bSpeaker=false;
						P.StayUntil=W.Hour+M::PromiseHours;
					}
			}
			const bool bWas=W.Trouble.GoAt>0.;
			W.Tick(Hours);
			Held=bWas && W.Trouble.GoAt>0. ? Held+Hours : 0.;
			assert(Held<24.*14.);              // a warning is never left hanging
		}
		(Care>.6 ? Prevented : Broke)+=W.Fades;
		Quiet+=W.Groups==0;
	}
	assert(Quiet>400 && Prevented>0 && Broke>0);

	// The same trouble with somebody who cares and somebody who does not.
	{
		int Lost[2]={};
		for (int Cares=0; Cares<2; ++Cares)
			for (int Run=0; Run<500; ++Run)
			{
				World W;
				for (int I=0; I<9; ++I) W.Crew.push_back({I,{14.f,M::NoBed}});
				for (int I=0; I<24*8 && !W.Groups; ++I)
				{
					W.Tick(1.f);
					if (!Cares || W.Trouble.GoAt<=0. || I%24) continue;
					bool bLed=false;
					for (const Person& P : W.Crew) bLed|=P.bSpeaker;
					for (Person& P : W.Crew)
						if (P.Head.bGoing && Roll(1.)<InGroup(M::StayShare(50.f,P.Head.Causes,true),bLed))
						{
							P.Head.bGoing=P.bSpeaker=false;
							P.StayUntil=W.Hour+M::PromiseHours;
						}
				}
				Lost[Cares]+=W.Groups;
			}
		assert(Lost[0]==500 && Lost[1]<100);   // talking alone nearly always buys the time
	}
	static_assert(InGroup(.5f,true)<.5f && InGroup(.5f,false)>.5f && InGroup(0.f,true)==.05f && InGroup(1.f,false)==.95f);

	// Words.
	assert(When(3.)=="tonight" && When(20.)=="tomorrow night" && When(39.)=="in 2 days" && When(72.)=="in 3 days" && When(95.)=="in 4 days");
	for (int I=0; I<6; ++I)
		for (int J=0; J<I; ++J)
		{
			const auto A=std::uint8_t(1<<I), B=std::uint8_t(1<<J);
			assert(std::string_view(Matter(A))!=Matter(B) && std::string_view(WasMatter(A))!=WasMatter(B) && std::string_view(Wanted(A))!=Wanted(B));
		}

	// How they part decides what the camp is: nobody asked = enemies who may
	// come, two asked = people one can talk with. A grudge fades within a month.
	static_assert(PartingTrust(0)<-20.f && PartingTrust(1)<-20.f && PartingTrust(2)>=-20.f && PartingTrust(6)==PartingTrust(3));
	static_assert(RestingTrust(-40.f,0.)==-40.f && RestingTrust(-40.f,20.)==-20.f && RestingTrust(-40.f,500.)==MendsTo && RestingTrust(30.f,5.)==30.f);

	// Coming home: only when what drove them out has been right for two days.
	for (int C=0; C<=6; ++C)
	{
		const std::uint8_t Cause=C==6 ? std::uint8_t(0) : std::uint8_t(1<<C);
		const FHome Good{8,60.f,5.f,0,0,0,0,0.f};
		assert(PutRight(Cause,Good));
		FHome Bad=Good;
		Bad.Mood=30.f;
		assert(!PutRight(Cause,Bad));
		assert(!PutRight(Cause,FHome{0,60.f,5.f,0,0,0,0,0.f}));
		const FHome Same{8,45.f,.5f,5,5,3,2,60.f};
		assert(!PutRight(Cause,Same));
		float Right=0.f;
		double Hour=0.;
		while (!WantsHome(Right,true,1.f,Hour,0.,-10.f)) Hour+=1.;
		assert(Hour>=AwayLeastHours);
		assert(!WantsHome(Right,true,1.f,Hour,5.,0.f));      // sent away not long ago
		assert(!WantsHome(Right,true,1.f,Hour,0.,-30.f));    // enemies do not ask
		assert(!WantsHome(Right,false,1.f,Hour,0.,0.f) && Right==0.f);
		assert(!WantsHome(Right,true,1.f,Hour,0.,0.f));      // and it starts again
	}

	// ── The end ──
	// A save from before all this, whatever it holds, ends nothing by itself.
	for (int Crew=0; Crew<20; ++Crew)
	{
		FLife L;
		for (int I=0; I<5000; ++I) assert(Live(L,Crew,I/24+1,1.f,false)==Turn::Nothing);
		assert(L.Ends==0 && L.Most==Crew);
	}
	// Two people were a camp, never a colony.
	{
		FLife L;
		Live(L,2,1,1.f,false);
		for (int I=0; I<5000; ++I) assert(Live(L,0,9,1.f,false)==Turn::Nothing);
	}
	// Nine, then nobody: the word at once, the page a day later, somebody after
	// three more, and another every five days until one stays.
	{
		FLife L;
		Live(L,9,1,1.f,false);
		assert(Live(L,0,30,.5f,false)==Turn::LastGone);
		double Hours=.5;
		int Day=30;
		while (Live(L,0,Day,.5f,false)!=Turn::Ends) Hours+=.5;
		assert(Hours>=EmptyLeastHours-1. && Hours<=EmptyLeastHours+1. && L.bOver && L.EndDay==30 && L.Ends==1);
		Hours=0.;
		while (Live(L,0,Day,.5f,false)!=Turn::SomebodyComes) Hours+=.5;
		assert(Hours>=ComeHours-1. && Hours<=ComeHours+1.);
		for (int I=0; I<200; ++I) assert(Live(L,0,Day,1.f,true)==Turn::Nothing);   // they stand there: the clock waits
		Hours=0.;
		while (Live(L,0,Day,.5f,false)!=Turn::SomebodyComes) Hours+=.5;
		assert(Hours>=ComeAgainHours-1. && Hours<=ComeAgainHours+1.);
		assert(Live(L,2,40,1.f,false)==Turn::BeginsAgain && !L.bOver && L.EndDay==30 && L.Most==2);
		assert(Live(L,2,40,1.f,false)==Turn::Nothing);
		// Two of them are gone again: that was not a colony yet. Five are.
		for (int I=0; I<300; ++I) assert(Live(L,0,50,1.f,false)==Turn::Nothing);
		Live(L,5,60,1.f,false);
		int Ends=0;
		for (int I=0; I<60; ++I) Ends+=Live(L,0,61,1.f,false)==Turn::Ends;
		assert(Ends==1 && L.Ends==2 && L.EndDay==61);
	}
	// One look counts for two hours at most: sleeping through the night, or a
	// clock set by a load, does not end a colony that was empty for a minute.
	{
		FLife L;
		Live(L,6,1,1.f,false);
		Live(L,0,20,500.f,false);
		assert(L.Empty==MostHours && !L.bOver);
		assert(Live(L,3,20,1.f,false)==Turn::Nothing && L.Empty==0.f);
	}
	// Any life at all: crews that come and go, waiting groups, broken saves.
	for (int Run=0; Run<4000; ++Run)
	{
		FLife L;
		if (Run%4==0) L=FLife{Pip(12),float(Roll(40.)),Pip(2)==1,Pip(50),Pip(4),float(Roll(200.)-60.)};
		int Crew=Pip(8), Since=0;
		for (int I=0; I<3000; ++I)
		{
			if (Pip(30)==0) Crew=std::max(0,Crew+Pip(3)-1);
			if (Pip(400)==0) Crew=0;
			const bool bWaits=Pip(8)==0;
			const bool bOver=L.bOver;
			const int Ends=L.Ends;
			const Turn T=Live(L,Crew,I/12+1,2.f,bWaits);
			assert((T==Turn::Ends)==(!bOver && L.bOver) && (T==Turn::BeginsAgain)==(bOver && !L.bOver));
			assert(L.Ends==Ends+(T==Turn::Ends) && (Crew==0 || (!L.bOver && L.Empty==0.f)));
			assert(T!=Turn::SomebodyComes || (L.bOver && Crew==0 && !bWaits));
			Since=L.bOver && T!=Turn::SomebodyComes ? Since+(bWaits ? 0 : 2) : 0;
			assert(Since<=int(ComeAgainHours)+70);        // an empty camp is never forgotten
		}
	}

	// The page: whatever is true is said, whatever is not is left out.
	{
		FRemains R;
		R.Day=31;
		R.Most=9;
		R.Dead={"Ari","Blair"};
		R.Gone={"Mara","Dana","Kai","Noor"};
		R.Camps.push_back({"Mara's camp in the north-east",M::Hungry,true,false});
		R.Walls=14;
		R.Beds=1;
		R.Meals=12.4f;
		R.Relays=2;
		R.Projects=12;
		R.Friends="The Commonwealth camp in the north";
		const std::vector<std::string> Page=Remains(R);
		assert(Page[0]=="The colony lasted until day 31. At its best 9 people lived here.");
		assert(Page[1]=="2 died here: Ari and Blair." && Page[2]=="4 left: Mara, Dana, Kai and Noor.");
		assert(Page[3]=="Some of those who left live in Mara's camp in the north-east. They still speak of this place.");
		assert(Page[4]=="What still stands: 14 pieces of wall, floor and roof, 1 bed.");
		assert(Page[5]=="The stores would feed one person for 12 more days.");
		assert(Page.back()=="More of them left than died.");
		const std::vector<std::string> Bare=Remains(FRemains{});
		assert(Bare.size()==4 && Bare[1]=="Nothing that was built here still stands." && Bare[2]=="The stores are empty.");
		for (const std::string& Line : Page) assert(Line.back()=='.' && Line.find("  ")==std::string::npos);
		R.GoneMore=2;
		R.Ends=2;
		assert(Remains(R)[0]=="On day 31 the camp was empty again. At its best 9 people lived here.");
		assert(Remains(R)[2]=="6 left: Mara, Dana, Kai and Noor, and some before anybody kept a list.");
		assert(List({"A","B","C","D","E"},3)=="A, B, C and 2 more" && List({"A"})=="A" && List({}).empty());
		assert(FireAgain(43,{"Dana","Kai","Mara"})=="On day 43 Dana, Kai and Mara lit the fire again.");
	}
	std::printf("legacy rules ok: %d of 4000 colonies never saw a group go\n",Quiet);
}
