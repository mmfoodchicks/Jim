#pragma once

#include <algorithm>
#include <cstddef>
#include "QRRemnantRules.h"

// The last undertaking of the Root Cause ending. One Remnant site alone only
// wakes or sleeps. The colony takes hold of several at once, through its relays,
// and keeps them in one state until the rest of the moon follows. Three ways to
// do it, each with its own price and its own page in the colony's record.
//
// From the design documents: the ending itself ("investigate Remnant sites
// deeply enough to understand, provoke or quiet the moon's system"), what it is
// made of (clearing sites, research, what other camps know, sites in a hostile
// state), that it may change who can come here later, and that the last hours
// before the end are a raid, waking sites, weather and strain at the same time,
// after which a failure leaves a way back. They name no numbers: every number
// here is ours. Who built the sites and what for stays open, here as there.
//
// No engine types: Tools/Tests/root_cause_rules.cpp runs this file as it is.
namespace QRRoot
{
	using QRRemnant::EWake;

	enum class EWay : unsigned char { None, Understand, Provoke, Quiet, Count };
	enum class EStage : unsigned char { Preparing, Running, Spent, Done, Count };

	// Storms by what they are, not by the engine's names.
	enum class ESky : unsigned char { None, Magnetic, Vents, IceFog };

	struct FWay
	{
		const char* Name="";        // on its card
		const char* Start="";       // "[F] <Start>", in the middle of a site
		const char* Answer="";      // "[F] <Answer> the Still Choir", when it pushes back
		const char* What="";        // the card: what is done
		const char* After="";       // the card: what will be different
		QRRemnant::FCost Part{"",0};// into the relay of every site that takes part
		EWake State=EWake::Warm;    // a site that is held is this
		EWake Loose=EWake::Warm;    // and this when it gets away
		float Hours=0.f;            // game hours that enough sites must hold together
		float Press=0.f;            // grip lost an hour, to begin with
		float Push=0.f;             // grip lost at once when nobody answers a push
		float Noise=0.f;            // grip per point of noise (a shot beside it is about 8 points)
		float Hurt=0.f;             // chance an hour that somebody who keeps a site gets hurt
		ESky Sky=ESky::None;        // the storm it brings
		float Storm=0.f;            // how strong, 0 to 1
	};
	constexpr FWay Ways[]=
	{
		{},
		{"Understand it","Begin: hold the sites awake and read them together","Read along with",
			"Hold the sites awake for five hours and read them side by side. The eyes over them stay open all that time. Every relay that takes part needs a Data Core.",
			"The sites will know your people, and every relay will tell you twice as much.",
			{"TEC_DATA_CORE",1},EWake::Active,EWake::Overclock, 5.f,12.f,22.f,-.05f,.03f, ESky::Magnetic,.6f},
		{"Provoke it","Begin: run the sites over, all at once","Feed",
			"Push the sites until all of them run away with themselves at once, and keep them there for three hours. Short, loud, and people will get hurt. Every relay that takes part needs two Capacitor Banks, and you need battery cells to feed the site you stand at.",
			"The garrisons will run. The sites will never sleep again.",
			{"CMP_CAPACITOR_BANK",2},EWake::Overclock,EWake::Warm, 3.f,15.f,26.f,.1f,.1f, ESky::Vents,.8f},
		{"Quiet it","Begin: talk the sites to sleep","Talk down",
			"Calm the sites and keep them calm for six hours, until they stay that way. Every shot near them wakes them. Every relay that takes part needs two Heatsink Blocks.",
			"Nothing will wake them again. What was shut in them stands open, nobody will want them, and your relays will have nothing left to hear.",
			{"CMP_HEATSINK_BLOCK",2},EWake::Dormant,EWake::Active, 6.f,10.f,18.f,-.2f,.015f, ESky::IceFog,.6f},
	};
	static_assert(sizeof(Ways)/sizeof(Ways[0])==std::size_t(EWay::Count),"one row per way");
	constexpr const FWay& Of(EWay W) { return Ways[W<EWay::Count ? int(W) : 0]; }
	constexpr bool Real(EWay W) { return W>EWay::None && W<EWay::Count; }

	// ─── Knowing enough ───────────────────────────────────────────────────

	// What people did at all sites together (QRRemnant::ETally), never falling.
	struct FDepth { int Understood=0, Provoked=0, Quieted=0; };
	constexpr int Enough[]={0,4,3,4};
	static_assert(sizeof(Enough)/sizeof(Enough[0])==std::size_t(EWay::Count));
	constexpr int DoneOf(EWay W, const FDepth& D)
	{
		return W==EWay::Understand ? D.Understood : W==EWay::Provoke ? D.Provoked : W==EWay::Quiet ? D.Quieted : 0;
	}
	constexpr bool Knows(EWay W, const FDepth& D) { return Real(W) && DoneOf(W,D)>=Enough[int(W)]; }
	// The furthest of the three, in quarters: what the chapter before the council
	// asks for.
	constexpr int Steps=4;
	constexpr int StepsOf(const FDepth& D)
	{
		int Best=0;
		for (int I=1;I<int(EWay::Count);++I) Best=std::max(Best,std::min(Steps,std::max(0,DoneOf(EWay(I),D))*Steps/Enough[I]));
		return Best;
	}
	constexpr const char* HowToKnow[]={"","studies of sites that were awake","sites that ran away with themselves","sites calmed with words or a stabilizer"};
	static_assert(sizeof(HowToKnow)/sizeof(HowToKnow[0])==std::size_t(EWay::Count));

	// ─── What it takes ────────────────────────────────────────────────────

	// So many sites at once: no more than there are, and somebody has to be able
	// to stand at each. One person alone can do it with one.
	constexpr int MostSites=3;
	constexpr int NeedOf(int SitesLeft, int People) { return std::clamp(std::min(SitesLeft,1+std::max(People,0)),1,MostSites); }
	constexpr float Window=12.f;        // hours until the moon has found its way round it
	constexpr float ShortFor=1.5f;      // hours with too few sites left to hold, then it is over
	constexpr float SpentFor=36.f;      // hours until it can be tried again
	constexpr const char* FeedItem="CON_BATTERY_CELL";   // one for each answer when provoking

	// ─── People who keep a site ───────────────────────────────────────────

	enum class ETrade : unsigned char { Other, Scholar, Maker, Healer, Fighter, Count };
	constexpr float HandsOf[int(EWay::Count)][int(ETrade::Count)]=
	{
		{1.f,1.f, 1.f, 1.f, 1.f},
		{1.f,1.6f,1.2f,1.f, 1.f},
		{1.f,1.f, 1.6f,1.f, 1.2f},
		{1.f,1.2f,1.f, 1.6f,1.f},
	};
	constexpr float ArmsOf[int(ETrade::Count)]={1.f,1.f,1.f,1.f,2.f};
	constexpr int MostCrew=3;           // at one site
	// Mood: 0 to 100. Somebody hurt is worth half.
	constexpr float MoodShare(float Mood) { return std::clamp(.55f+Mood*.0075f,.6f,1.2f); }
	constexpr float HandsFor(EWay W, ETrade T, float Mood, bool bHurt)
	{
		return HandsOf[W<EWay::Count ? int(W) : 0][T<ETrade::Count ? int(T) : 0]*MoodShare(Mood)*(bHurt ? .5f : 1.f);
	}
	constexpr float ArmsFor(ETrade T, bool bHurt) { return ArmsOf[T<ETrade::Count ? int(T) : 0]*(bHurt ? .5f : 1.f); }
	// The way there on foot, with a load. 225 m are an hour.
	constexpr float WayHours(float Cm) { return std::clamp(Cm/22500.f,.5f,30.f); }

	// ─── Holding a site ───────────────────────────────────────────────────

	constexpr float StartGrip=60.f, BackGrip=40.f, FullGrip=100.f;
	constexpr float PerHand=10.f;       // grip an hour, a pair of hands
	constexpr float MostHands=4.f;      // more get in each other's way
	constexpr float PlayerHands=1.f;
	constexpr float Grows=.07f;         // the pressure, an hour
	constexpr float StormShare=.5f;     // with the worst storm half as much again
	constexpr float TheirShare=.12f;    // for each site a garrison holds: they know what calms one and what wakes it
	constexpr float Learned=.88f, LeastShare=.6f;   // after each time it went wrong
	constexpr float PartyPress=10.f;    // while others are there to take it
	constexpr float PushEvery=1.2f, PushFor=.5f;    // hours
	constexpr float AnswerGives=12.f;
	constexpr float SlipFor=1.f;        // hours until it can be taken hold of again
	constexpr float HelpPart=4.f;       // a stabilizer or a core that suits the way

	struct FRun
	{
		EWay Way=EWay::None;
		float Into=0.f;             // hours since it began
		float Held=0.f;             // of those, with enough sites held at once
		float Short=0.f;            // hours in which too few could hold at all
		int Need=1;
		int Tries=0;                // times it went wrong before
		// Read from the world every beat.
		float Storm=0.f;            // 0 to 1
		int TheirSites=0;           // sites a garrison holds
	};
	struct FSite
	{
		float Grip=0.f;             // 0 to 100
		float Slipped=0.f;          // hours until it can be taken hold of again
		float Door=100.f;           // what the people there can still take from others
		float Thinned=0.f;          // of the others, towards the next one less
		float Next=PushEvery;       // hours to the next push
		float Open=0.f;             // hours a push still waits for an answer, 0 = none
		// Read from the world every beat.
		bool bIn=false;             // our relay runs and the right part is in it
		float Hands=0.f, Arms=0.f;  // of the people who keep it
		int Players=0;              // beside it
		float Help=0.f;
		int Party=0;                // of another camp, there to take it
		bool bSeen=false;           // a player is near: that fight is a real one
	};

	constexpr float PressOf(const FRun& R)
	{
		float Share=1.f;
		for (int I=0;I<R.Tries && Share>LeastShare;++I) Share*=Learned;
		return Of(R.Way).Press*(1.f+Grows*std::max(0.f,R.Into))*(1.f+StormShare*std::clamp(R.Storm,0.f,1.f))
			*(1.f+TheirShare*float(std::max(0,R.TheirSites)))*std::max(Share,LeastShare);
	}
	// People see a push coming and answer it, the more of them the surer.
	constexpr float AnswerShare(float Hands) { return Hands<=0.f ? 0.f : std::clamp(.3f+.2f*Hands,0.f,.95f); }
	constexpr float CrewHands(const FSite& S) { return std::max(0.f,S.Hands)*(S.Party>0 ? .5f : 1.f); }
	// Grip an hour. While no player is there the pushes cost what they cost on
	// average; beside a player each one comes by itself (PassGrip).
	constexpr float RateOf(const FRun& R, const FSite& S)
	{
		const float Crew=CrewHands(S), Hands=std::min(Crew+PlayerHands*float(std::clamp(S.Players,0,2)),MostHands);
		float Rate=PerHand*Hands+S.Help-PressOf(R)-(S.Party>0 ? PartyPress : 0.f);
		if (S.Players<=0) Rate-=Of(R.Way).Push/PushEvery*(1.f-AnswerShare(Crew));
		return Rate;
	}

	struct FNews
	{
		bool bSlipped=false, bBack=false;     // it got away; it is held again
		bool bPush=false, bMissed=false;      // it pushes back; nobody answered
		bool bBeaten=false, bGaveUp=false;    // the others are gone; ours had to go
		int Fell=0;                           // of the others
	};
	constexpr void Take(FSite& S) { S.Grip=StartGrip; S.Slipped=0.f; S.Open=0.f; S.Next=PushEvery*.6f; }
	constexpr FNews PassGrip(FSite& S, const FRun& R, float Hours)
	{
		FNews N;
		if (!S.bIn) { S.Grip=0.f; S.Open=0.f; S.Next=PushEvery; S.Slipped=.01f; return N; }
		if (S.Slipped>0.f)
		{
			S.Slipped-=Hours;
			if (S.Slipped>0.f) return N;
			// Somebody has to be there for that.
			if (S.Hands<=0.f && S.Players<=0) { S.Slipped=.01f; return N; }
			S.Slipped=0.f; S.Grip=BackGrip; S.Open=0.f; S.Next=PushEvery; N.bBack=true;
			return N;
		}
		S.Grip=std::min(FullGrip,S.Grip+RateOf(R,S)*Hours);
		if (S.Players<=0) { S.Open=0.f; S.Next=std::max(S.Next,PushFor); }   // whoever comes gets a moment
		else if (S.Open>0.f)
		{
			S.Open-=Hours;
			if (S.Open<=0.f)
			{
				S.Open=0.f; S.Next=PushEvery; N.bMissed=true;
				S.Grip-=Of(R.Way).Push*(1.f-AnswerShare(CrewHands(S)));
			}
		}
		else if ((S.Next-=Hours)<=0.f) { S.Open=PushFor; N.bPush=true; }
		if (S.Grip>0.f) return N;
		S.Grip=0.f; S.Slipped=SlipFor; S.Open=0.f; S.Next=PushEvery; N.bSlipped=true;
		return N;
	}
	constexpr bool AnswerPush(FSite& S)
	{
		if (S.Open<=0.f || S.Slipped>0.f) return false;
		S.Open=0.f; S.Next=PushEvery; S.Grip=std::min(FullGrip,S.Grip+AnswerGives);
		return true;
	}
	// A shot, a tool, a machine: points as in QRRemnant::KickNoise.
	constexpr void Loud(FSite& S, EWay W, float Points)
	{
		if (S.bIn && S.Slipped<=0.f && S.Grip>0.f) S.Grip=std::clamp(S.Grip+Of(W).Noise*Points,.5f,FullGrip);
	}

	// ─── Others at the door ───────────────────────────────────────────────

	// When no player is near, the people we posted there keep them out for as
	// long as they can. Also before it begins.
	constexpr float DoorLoss=14.f, DoorHold=10.f, DoorRests=10.f, Thins=.25f;
	constexpr float GaveUpHurt=.5f;     // chance, for each of those who had to go
	constexpr FNews PassDoor(FSite& S, float Hours)
	{
		FNews N;
		if (S.Party<=0) { S.Door=std::min(100.f,S.Door+DoorRests*Hours); S.Thinned=0.f; return N; }
		if (S.bSeen || S.Arms<=0.f) return N;
		S.Door-=std::max(0.f,DoorLoss*float(S.Party)-DoorHold*S.Arms)*Hours;
		S.Thinned+=Thins*S.Arms*Hours;
		while (S.Thinned>=1.f && S.Party>0) { S.Thinned-=1.f; --S.Party; ++N.Fell; }
		if (S.Party<=0) { N.bBeaten=true; S.Thinned=0.f; }
		else if (S.Door<=0.f) { N.bGaveUp=true; S.Door=0.f; }
		return N;
	}

	// While a player is near it is a real fight: whoever keeps the site stands
	// there and shoots back, about every other second.
	constexpr float ShootsCm=4500.f, ShootsShare=.5f, ShotHarm=12.f;
	constexpr float HitChance(ETrade T) { return .2f*ArmsFor(T,false); }

	// ─── All of them together ─────────────────────────────────────────────

	enum class EEnd : unsigned char { Goes, Done, TimeUp, TooFew };
	constexpr bool Holds(const FSite& S) { return S.bIn && S.Slipped<=0.f && S.Grip>0.f; }
	constexpr int HeldNow(const FSite* Sites, int N)
	{
		int Out=0;
		for (int I=0;I<N;++I) if (Holds(Sites[I])) ++Out;
		return Out;
	}
	constexpr EEnd PassRun(FRun& R, const FSite* Sites, int N, float Hours)
	{
		int In=0;
		for (int I=0;I<N;++I) if (Sites[I].bIn) ++In;
		R.Into+=Hours;
		if (HeldNow(Sites,N)>=R.Need) R.Held+=Hours;
		if (R.Held>=Of(R.Way).Hours) return EEnd::Done;
		R.Short=In<R.Need ? R.Short+Hours : 0.f;
		return R.Short>=ShortFor ? EEnd::TooFew : R.Into>=Window ? EEnd::TimeUp : EEnd::Goes;
	}
	constexpr const char* WhyOver(EEnd E)
	{
		return E==EEnd::TooFew ? "Too few sites were left to hold." :
			E==EEnd::TimeUp ? "Twelve hours were not enough: the sites were never held together for long enough." : "";
	}

	// How long the people posted at a site should keep it, in hours, as they are
	// told before it begins. Party: how many come for it in the first hour.
	constexpr float Lasts(FRun R, FSite S, int Party)
	{
		R.Into=0.f; R.Storm=Of(R.Way).Storm;
		Take(S);
		S.bIn=true; S.Door=100.f; S.Thinned=0.f; S.Players=0; S.bSeen=false; S.Party=0;
		constexpr float Step=.1f;
		bool bCame=false;
		while (R.Into<Window)
		{
			if (!bCame && Party>0 && R.Into>=1.f) { S.Party=Party; bCame=true; }
			if (PassDoor(S,Step).bGaveUp || PassGrip(S,R,Step).bSlipped) break;
			R.Into+=Step;
		}
		return R.Into;
	}

	// ─── Who comes ────────────────────────────────────────────────────────

	// The capital hears it as soon as it begins: once, and a second time if it
	// still has posts or sites. Hours after the beginning.
	constexpr int PartiesFor(int TheirSites, int Posts) { return TheirSites+Posts>0 ? 2 : 1; }
	constexpr float PartyAt(EWay W, int Number) { return Of(W).Hours*(Number<=0 ? .3f : .75f); }
	constexpr float StormAt=.6f;        // hours after the beginning
	constexpr const char* SkyWords[]={"","a magnetic storm","the vents break open","an ice fog"};

	// ─── Afterwards ───────────────────────────────────────────────────────

	// What stays different at every site, for good. Settled: the way it was done.
	constexpr float StirShare(EWay Settled) { return Settled==EWay::Understand ? .5f : Settled==EWay::Quiet ? 0.f : 1.f; }
	constexpr float RelayShare(EWay Settled) { return Settled==EWay::Understand ? 2.f : Settled==EWay::Provoke ? 1.5f : Settled==EWay::Quiet ? 0.f : 1.f; }
	constexpr bool EyesRest(EWay Settled) { return Settled==EWay::Understand || Settled==EWay::Quiet; }
	constexpr bool NobodyComes(EWay Settled) { return Settled==EWay::Quiet; }
	// Or what waits for a site to wake could never be had again.
	constexpr bool StandsOpen(EWay Settled) { return Settled==EWay::Quiet; }
	constexpr float RestAfter(EWay Settled, const QRRemnant::FDesign& D, float Rest)
	{
		return Settled==EWay::Quiet ? 0.f : Settled==EWay::Provoke ? std::max(Rest,D.Warm+10.f) : Rest;
	}
	constexpr const char* Marks[]={"",
		"Since the reading it knows your people: its eye stays shut for them, and less wakes it.",
		"Since that night it does not sleep any more.",
		"Since that night nothing wakes it. It stands open, there is nothing left to hear in it, and nobody comes for it."};
	static_assert(sizeof(Marks)/sizeof(Marks[0])==std::size_t(EWay::Count));

	constexpr float ResearchFor[]={0.f,400.f,120.f,80.f};
	constexpr float FailMorale=-8.f;
	// Trust of the camps that talk, as in QRRemnant::TrustFor: a commonwealth,
	// scientists, engineers, scavengers. And the capital's temper (0 to 100).
	constexpr float TrustFor[int(EWay::Count)][QRRemnant::TalkingKinds]=
	{
		{ 0.f,  0.f, 0.f, 0.f },
		{ 4.f, 12.f, 6.f, 0.f },
		{-4.f, -8.f, 2.f, 5.f },
		{10.f,-10.f, 0.f,-5.f },
	};
	constexpr float CapitalMinds[]={0.f,8.f,15.f,-20.f};
	static_assert(sizeof(CapitalMinds)/sizeof(CapitalMinds[0])==std::size_t(EWay::Count));

	// ─── The closing page ─────────────────────────────────────────────────

	// What was seen, never what it means. The design leaves that open.
	constexpr int Sentences=4;
	constexpr const char* Closing[int(EWay::Count)][Sentences]=
	{
		{"Every site on this moon is burned out or dead. Whatever it was that answered does not answer any more, and nobody will ask it again.",
			"","",""},
		{"For five hours the sites lay open side by side and people read what they could. All of them keep the same count. It was running long before the first ship came down.",
			"It answers to weight, to power, to noise and to blood, and always in the same way. Nobody could say what it is waiting for, or whether it waits.",
			"There are gaps in the count, hours in which nothing on this moon looks up. A ship could come down in one of them, or leave.",
			"The sites know your people now. The eyes over them no longer open when you come."},
		{"For three hours every site you held ran at once, and the light stood over half the moon. Then they stopped, all of them in the same moment, as if something had been said.",
			"An hour later something in the ground took up the beat again, lower and slower. Nobody can say whether that was an answer or an echo.",
			"The garrisons left the sites that night and would not say what they had seen.",
			"The sites do not sleep any more. Whoever comes to this moon after you will see it awake from a long way off, and will have to think about landing."},
		{"In the sixth hour the sites went out, one after the other, like lamps in a house. They have not stirred since.",
			"The static that lay under every frequency since the crash is gone. Until that night nobody had known it was not just static.",
			"The garrisons stood about in the dark for a while and then went home.",
			"If a ship calls now, it will be heard clearly. Nobody knows what else was turned off, or who will miss it."},
	};
}
