// g++ -std=c++20 -Wall -Wextra -Wshadow -Werror -I Source/QuietRiftEnigma/Public Tools/Tests/root_cause_rules.cpp -o /tmp/root && /tmp/root
// The last undertaking of the Root Cause ending: can it be won with what a
// colony has, can it go wrong, and does every attempt come to an end?
#include "QRRootCauseRules.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
using namespace QRRoot;

namespace
{
	const EWay All[]={EWay::Understand,EWay::Provoke,EWay::Quiet};
	constexpr float Beat=.02f;   // a second of real time is a fiftieth of a game hour

	std::string ReadData(const char* Name)
	{
		for (const char* Folder : {"Content/QuietRift/Data/","../../Content/QuietRift/Data/","QuietRiftEnigma/Content/QuietRift/Data/"})
		{
			std::ifstream In(std::string(Folder)+Name);
			if (In) return std::string(std::istreambuf_iterator<char>(In),{});
		}
		std::printf("cannot find %s\n",Name);
		assert(false);
		return {};
	}

	struct FPlayed { EEnd End=EEnd::Goes; float Hours=0.f; int Slips=0; int Lost=0; };
	// People posted at every site but the first, a player at the first who
	// answers this share of the pushes, one or two parties, a storm.
	FPlayed Play(EWay W, int Need, const std::vector<float>& Hands, float Answers, int PartyOf, int Tries=0, int Their=1, bool bGuards=false)
	{
		FRun R; R.Way=W; R.Need=Need; R.Tries=Tries; R.TheirSites=Their;
		std::vector<FSite> S(Hands.size());
		for (std::size_t I=0;I<S.size();++I)
		{
			Take(S[I]);
			S[I].bIn=true; S[I].Hands=Hands[I]; S[I].Arms=Hands[I]*(bGuards ? 2.f : 1.f);
		}
		if (Answers>=0.f) { S[0].Players=1; S[0].bSeen=true; }
		float Asked=0.f, Wait=0.f;
		int Came=0;
		FPlayed Out;
		while (Out.End==EEnd::Goes)
		{
			R.Storm=R.Into>=StormAt ? Of(W).Storm : 0.f;
			if (PartyOf>0 && Came<PartiesFor(Their,1) && R.Into>=PartyAt(W,Came))
			{
				// The first to where the player is, the second to the others.
				const std::size_t At=Came==0 || S.size()<2 ? 0 : 1;
				S[At].Party=PartyOf;
				++Came;
				Wait=R.Into;
			}
			// A player drives a party off in two hours.
			if (S[0].Party>0 && S[0].bSeen && R.Into-Wait>2.f) S[0].Party=0;
			for (std::size_t I=0;I<S.size();++I)
			{
				const FNews Door=PassDoor(S[I],Beat);
				if (Door.bGaveUp) { S[I].bIn=false; S[I].Hands=S[I].Arms=0.f; S[I].Party=0; ++Out.Lost; }
				const FNews N=PassGrip(S[I],R,Beat);
				if (N.bSlipped) ++Out.Slips;
				if (N.bPush && I==0) { Asked+=Answers; if (Asked>=1.f) { Asked-=1.f; AnswerPush(S[I]); } }
				assert(S[I].Grip>=0.f && S[I].Grip<=FullGrip && std::isfinite(S[I].Grip));
				assert(!(N.bSlipped && Holds(S[I])) && !(N.bBack && !Holds(S[I])));
			}
			Out.End=PassRun(R,S.data(),int(S.size()),Beat);
			assert(R.Into<=Window+2.f*Beat);
		}
		Out.Hours=R.Into;
		return Out;
	}
}

int main()
{
	// ── The words ─────────────────────────────────────────────
	const auto Plain=[](const char* Text)
	{
		assert(Text && *Text && Text[std::strlen(Text)-1]=='.');
		for (const char* Not : {"Final Clan","alien","Alien","race","civilisation","civilization","Builders","ancient"})
			assert(!std::strstr(Text,Not));   // the design names nobody
	};
	for (EWay W : All)
	{
		const FWay& Row=Of(W);
		assert(*Row.Name && *Row.Start && *Row.Answer);
		Plain(Row.What); Plain(Row.After); Plain(Marks[int(W)]);
		assert(Row.Part.Count>0 && Row.Hours>0.f && Row.Hours<=Window/2.f && Row.Storm>0.f && Row.Sky!=ESky::None);
		assert(Row.State!=Row.Loose && Row.Loose!=EWake::Dead && Row.State!=EWake::Dead);
		assert(*HowToKnow[int(W)] && Enough[int(W)]>0);
		for (const char* Line : Closing[int(W)]) Plain(Line);
		assert(PartyAt(W,0)<PartyAt(W,1) && PartyAt(W,1)<Row.Hours);   // both come while it can still go wrong
		assert(StormAt<PartyAt(W,0));
	}
	Plain(Closing[0][0]);
	Plain(WhyOver(EEnd::TimeUp)); Plain(WhyOver(EEnd::TooFew));
	assert(!Real(EWay::None) && Real(EWay::Quiet) && !Real(EWay::Count) && !*Of(EWay(9)).Name);

	// ── The parts are real, and can be had again ─────────────────
	const std::string Items=ReadData("DT_ItemStats.csv"), Recipes=ReadData("DT_Recipes.csv");
	for (EWay W : All) assert(Items.find("\n"+std::string(Of(W).Part.Item)+",")!=std::string::npos);
	assert(Items.find("\n"+std::string(FeedItem)+",")!=std::string::npos);
	for (const char* Made : {"RC_CMP_CAPACITOR_BANK,","RC_CMP_HEATSINK_BLOCK,","RC_CON_BATTERY_CELL,"}) assert(Recipes.find(Made)!=std::string::npos);
	// Data Cores are not made. Each study of a waking site lets go of one
	// (AQRRemnantSite::Study), so this must stay the part of that way.
	assert(!std::strcmp(Of(EWay::Understand).Part.Item,"TEC_DATA_CORE"));

	// ── Knowing enough ────────────────────────────────────────
	int Was=0;
	for (int N=0;N<=6;++N)
	{
		const int Now=StepsOf({N,0,0});
		assert(Now>=Was && Now<=Steps);
		Was=Now;
		for (EWay W : All)
		{
			const FDepth D{W==EWay::Understand ? N : 0,W==EWay::Provoke ? N : 0,W==EWay::Quiet ? N : 0};
			assert(Knows(W,D)==(N>=Enough[int(W)]));
			assert((StepsOf(D)==Steps)==Knows(W,D));   // the chapter ends exactly when one way is open
			assert(!Knows(EWay::None,D));
		}
	}
	assert(StepsOf({-3,0,0})==0 && StepsOf({3,2,3})<Steps);

	// ── How many sites ────────────────────────────────────────
	for (int Sites=0;Sites<=5;++Sites)
		for (int People=0;People<=9;++People)
		{
			const int N=NeedOf(Sites,People);
			assert(N>=1 && N<=MostSites && N<=1+People && (Sites<1 || N<=Sites));
		}
	assert(NeedOf(4,2)==3 && NeedOf(4,0)==1 && NeedOf(2,8)==2);

	// ── What presses and what helps ───────────────────────────
	for (EWay W : All)
	{
		FRun R; R.Way=W;
		const float Bare=PressOf(R);
		assert(Bare==Of(W).Press);
		R.Into=6.f; const float Late=PressOf(R); assert(Late>Bare);
		R.Storm=1.f; const float Storm=PressOf(R); assert(Storm>Late);
		R.TheirSites=2; const float Theirs=PressOf(R); assert(Theirs>Storm);
		float Before=Theirs;
		for (int T=1;T<12;++T) { R.Tries=T; const float Now=PressOf(R); assert(Now<=Before && Now>=Theirs*LeastShare*.999f); Before=Now; }
		assert(Before<Theirs*.61f);   // it gets easier, up to a point

		// Two ordinary people keep a site the whole time it takes; one alone is
		// a gamble, nobody at all is no use. A party makes it worse.
		FRun Plan; Plan.Way=W; Plan.TheirSites=1;
		const auto Keep=[&](float Hands,int Party) { FSite S; S.Hands=Hands; S.Arms=Hands; return Lasts(Plan,S,Party); };
		const float None=Keep(0.f,0), One=Keep(1.f,0), Two=Keep(2.f,0), Three=Keep(3.f,0);
		std::printf("%-14s nobody %.1f h, one %.1f, two %.1f, three %.1f; attacked: one %.1f, two %.1f, three %.1f (needs %.0f)\n",
			Of(W).Name,None,One,Two,Three,Keep(1.f,4),Keep(2.f,4),Keep(3.f,4),Of(W).Hours);
		assert(None<Of(W).Hours && One>None && Two>=Of(W).Hours && Three>=Two);
		for (float H : {1.f,2.f,3.f}) assert(Keep(H,4)<=Keep(H,0));
		assert(Keep(3.f,4)>Keep(1.f,4));
	}

	// People: the right trade, a good mood and whole bones count.
	for (EWay W : All)
		for (int T=0;T<int(ETrade::Count);++T)
		{
			assert(HandsFor(W,ETrade(T),50.f,false)>0.f && HandsFor(W,ETrade(T),90.f,false)>HandsFor(W,ETrade(T),30.f,false));
			assert(HandsFor(W,ETrade(T),50.f,true)<HandsFor(W,ETrade(T),50.f,false) && ArmsFor(ETrade(T),true)<ArmsFor(ETrade(T),false));
		}
	assert(HandsFor(EWay::Understand,ETrade::Scholar,60.f,false)>HandsFor(EWay::Understand,ETrade::Other,60.f,false));
	assert(HandsFor(EWay::Provoke,ETrade::Maker,60.f,false)>HandsFor(EWay::Provoke,ETrade::Healer,60.f,false));
	assert(HandsFor(EWay::Quiet,ETrade::Healer,60.f,false)>HandsFor(EWay::Quiet,ETrade::Maker,60.f,false));
	assert(std::fabs(HandsFor(EWay::Quiet,ETrade::Other,60.f,false)-1.f)<.01f);
	assert(WayHours(0.f)>0.f && WayHours(225000.f)==10.f && WayHours(1e9f)==30.f);

	// ── Whole attempts ────────────────────────────────────────
	for (EWay W : All)
	{
		// A colony that sends two people to each of two sites and stands at the
		// third, answering what comes, gets it done, parties and all.
		const FPlayed Good=Play(W,3,{0.f,2.2f,2.2f},1.f,4);
		std::printf("%-14s three sites, two people each: %s after %.1f h, %d slips, %d lost\n",Of(W).Name,Good.End==EEnd::Done ? "done" : "failed",Good.Hours,Good.Slips,Good.Lost);
		assert(Good.End==EEnd::Done);
		// With guards at the doors nobody is thrown out.
		assert(Play(W,3,{0.f,2.2f,2.2f},1.f,4,0,1,true).Lost==0);
		// Nobody sent, or nobody answering anywhere: it fails, and says so.
		assert(Play(W,3,{0.f,0.f,0.f},1.f,4).End!=EEnd::Done);
		assert(Play(W,3,{0.f,.7f,.7f},0.f,6).End!=EEnd::Done);
		// Somebody all alone, with one site to hold, can do it by hand...
		const FPlayed Alone=Play(W,1,{0.f},1.f,3);
		std::printf("%-14s one player, one site: %s after %.1f h, %d slips\n",Of(W).Name,Alone.End==EEnd::Done ? "done" : "failed",Alone.Hours,Alone.Slips);
		assert(Alone.End==EEnd::Done);
		// ...and not by standing there.
		const FPlayed Idle=Play(W,1,{0.f},0.f,3);
		assert(Idle.Slips>0 && Idle.Hours>Alone.Hours);
	}

	// Everything ends, whatever the people do, and after enough attempts even a
	// thin crew has learned how.
	std::uint32_t Dice=12345u;
	const auto Roll=[&Dice](float A,float B) { Dice^=Dice<<13; Dice^=Dice>>17; Dice^=Dice<<5; return A+(B-A)*float(Dice%10000u)/10000.f; };
	int Won=0, Played=0;
	for (int I=0;I<3000;++I)
	{
		const EWay W=All[I%3];
		const int Sites=1+int(Roll(0.f,3.99f));
		std::vector<float> Hands;
		for (int S=0;S<Sites;++S) Hands.push_back(Roll(0.f,3.f));
		const FPlayed P=Play(W,std::min(Sites,1+int(Roll(0.f,2.99f))),Hands,Roll(-1.f,1.f),int(Roll(0.f,6.9f)),int(Roll(0.f,5.f)),int(Roll(0.f,3.f)));
		assert(P.End!=EEnd::Goes);
		++Played; Won+=P.End==EEnd::Done;
	}
	std::printf("%d of %d random attempts were done\n",Won,Played);
	assert(Won>Played/5 && Won<Played*9/10);   // neither hopeless nor certain
	for (EWay W : All) assert(Play(W,2,{0.f,1.f},1.f,3,8,0).End==EEnd::Done);

	// ── Pushes, noise, doors ──────────────────────────────────
	{
		FRun R; R.Way=EWay::Understand;
		FSite S; S.bIn=true; S.Players=1; Take(S);
		assert(!AnswerPush(S));   // nothing to answer yet
		int Pushes=0; float T=0.f;
		while (!Pushes && T<Window) { Pushes+=PassGrip(S,R,Beat).bPush; T+=Beat; }
		assert(Pushes==1 && S.Open>0.f);
		const float G=S.Grip;
		assert(AnswerPush(S) && S.Grip>=std::min(FullGrip,G+AnswerGives-.01f) && !AnswerPush(S));
		// One nobody answers costs.
		while (S.Open<=0.f) PassGrip(S,R,Beat);
		const float Before=S.Grip;
		while (!PassGrip(S,R,Beat).bMissed) {}
		assert(S.Grip<Before-Of(R.Way).Push*.9f);
		// Taken away and given back: it can be held again, but not by nobody.
		S.bIn=false; PassGrip(S,R,Beat); assert(!Holds(S));
		S.bIn=true; S.Players=0; PassGrip(S,R,Beat); assert(!Holds(S));
		S.Hands=1.f; bool bBack=false;
		for (int I=0;I<5 && !bBack;++I) bBack=PassGrip(S,R,Beat).bBack;
		assert(bBack && Holds(S) && S.Grip==BackGrip);
	}
	for (EWay W : All)
	{
		FSite S; S.bIn=true; Take(S);
		Loud(S,W,8.f);
		assert(W==EWay::Provoke ? S.Grip>StartGrip : S.Grip<StartGrip);
		for (int I=0;I<500;++I) Loud(S,W,8.f);
		assert(S.Grip>0.f && S.Grip<=FullGrip);   // noise alone never ends it: the next beat does
	}
	{
		// Nobody there: PassDoor leaves it to the site (45 seconds, as ever).
		FSite S; S.Party=4; assert(!PassDoor(S,50.f).bGaveUp && S.Party==4);
		// A fight somebody watches is a real one.
		S.Arms=2.f; S.bSeen=true; assert(!PassDoor(S,50.f).bGaveUp && S.Party==4 && S.Door==100.f);
		S.bSeen=false;
		float Hours=0.f; bool bOut=false;
		while (!bOut) { bOut=PassDoor(S,Beat).bGaveUp; Hours+=Beat; assert(Hours<8.f); }
		std::printf("two ordinary people keep a party of four out for %.1f h\n",Hours);
		assert(Hours>2.f);
		FSite Armed; Armed.Party=4; Armed.Arms=4.f; bool bWon=false; int Fell=0;
		for (Hours=0.f;Hours<8.f && !bWon;Hours+=Beat) { const FNews N=PassDoor(Armed,Beat); Fell+=N.Fell; assert(!N.bGaveUp); bWon=N.bBeaten; }
		assert(bWon && Fell==4);
		PassDoor(Armed,20.f); assert(Armed.Door==100.f);
	}

	// ── Afterwards ────────────────────────────────────────────
	for (int I=0;I<int(QRRemnant::EDesign::Count);++I)
	{
		const QRRemnant::FDesign& D=QRRemnant::Of(QRRemnant::EDesign(I));
		assert(RestAfter(EWay::Quiet,D,30.f)==0.f && RestAfter(EWay::Understand,D,5.f)==5.f && RestAfter(EWay::None,D,5.f)==5.f);
		assert(RestAfter(EWay::Provoke,D,5.f)>D.Warm && RestAfter(EWay::Provoke,D,5.f)<D.Active);
	}
	assert(StirShare(EWay::Quiet)==0.f && RelayShare(EWay::Quiet)==0.f && RelayShare(EWay::None)==1.f && StirShare(EWay::None)==1.f);
	assert(NobodyComes(EWay::Quiet) && !NobodyComes(EWay::Understand) && EyesRest(EWay::Understand) && !EyesRest(EWay::Provoke) && !EyesRest(EWay::None));
	// What lies behind a door that only a waking site opens is never lost for good.
	for (EWay W : All) assert(StirShare(W)>0.f || StandsOpen(W));
	assert(!StandsOpen(EWay::None));
	// In a fight that somebody sees: a guard hits more often than anybody else,
	// and nobody always.
	assert(HitChance(ETrade::Fighter)>HitChance(ETrade::Other) && HitChance(ETrade::Other)>0.f && HitChance(ETrade::Fighter)<1.f);
	std::puts("root cause rules: all checks passed");
	return 0;
}
