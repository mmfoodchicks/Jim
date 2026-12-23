#pragma once
#include <algorithm>

// What a person is like, and what they did before the crash. No engine types:
// Tools/Tests/trait_rules.cpp runs this file.
//
// The traits and most of their numbers are the Final Encyclopedia's table "NPC
// Personal Traits" (chapter 13). A row only has effects the game can show; where
// the book names something the colony does not have (sprint stamina, melee
// damage, clue yield) the nearest thing it does have stands in. Former trades
// are the Math Bible's background tags, spread over the twelve crafts.
//
// Both come from the hash of the name: the same person is always the same, older
// saves get them too, and nothing has to be saved.
namespace QRTrait
{
	// Two of one kind contradict each other and never meet in one person.
	enum class Kind : unsigned char { Work, Legs, Nerve, Eye, Hours, Bond, Mood, Hand, Body, Temper };

	struct FRow
	{
		const char* Name;
		const char* Says;            // what the player gets, in a few words
		Kind Sort;
		float Work=1.f;              // pace at any job
		float Morning=1.f, Evening=1.f;   // the two halves of the shift
		float Happy=1.f;             // pace on top while their mood is good
		float Led=1.f, Unled=1.f;    // with and without a head at the desk
		float Travel=1.f, Carry=1.f;
		float Tire=1.f, Rest=1.f;
		float Slips=1.f;             // mistakes
		float Yield=1.f;             // what a harvest gives in their hands
		float Heal=1.f;
		float Sight=1.f;             // on watch
		float Eats=1.f;
		float Ill=1.f;               // how easily they catch something
		float Nerve=0.f;             // points of courage when raiders come
		float Mood=0.f;              // points of their own morale
		float Camp=0.f;              // points of everybody else's
		float Stays=0.f;             // of 1, when asked to stay
	};

	constexpr FRow None={ .Name="", .Says="", .Sort=Kind::Work };
	constexpr FRow Rows[]={
		{ .Name="Industrious", .Says="works faster, tires sooner", .Sort=Kind::Work, .Work=1.10f, .Tire=1.10f },
		{ .Name="Methodical", .Says="a little slower, fewer mistakes", .Sort=Kind::Work, .Work=.95f, .Slips=.60f },
		{ .Name="Greedy", .Says="works hard while things go well, hard to keep when they do not", .Sort=Kind::Bond, .Happy=1.10f, .Stays=-.15f },
		{ .Name="Contrarian", .Says="better without a head over them", .Sort=Kind::Temper, .Led=.92f, .Unled=1.10f },
		{ .Name="Sprinter", .Says="quick on their feet, tires a little sooner", .Sort=Kind::Legs, .Travel=1.12f, .Tire=1.06f },
		{ .Name="Tireless", .Says="lasts longer, slow to recover", .Sort=Kind::Body, .Tire=.85f, .Rest=.95f },
		{ .Name="Heavy Lifter", .Says="carries more, walks slower", .Sort=Kind::Legs, .Travel=.96f, .Carry=1.30f },
		{ .Name="Scout's Instinct", .Says="finds the short way, carries less", .Sort=Kind::Legs, .Travel=1.10f, .Carry=.90f },
		{ .Name="Calm Under Pressure", .Says="keeps their head in a raid", .Sort=Kind::Nerve, .Nerve=12.f },
		{ .Name="Skittish", .Says="runs early in a raid, sees farther on watch", .Sort=Kind::Nerve, .Sight=1.15f, .Nerve=-12.f },
		{ .Name="Sharp-Eyed", .Says="sees farther on watch, sleeps badly", .Sort=Kind::Eye, .Rest=.94f, .Sight=1.20f },
		{ .Name="Careful Harvester", .Says="gets more out of a harvest, takes longer", .Sort=Kind::Hand, .Work=.95f, .Yield=1.15f },
		{ .Name="Tinkerer", .Says="takes care of tools and parts, a little slower", .Sort=Kind::Hand, .Work=.97f, .Slips=.70f },
		{ .Name="Medic's Touch", .Says="wounds heal faster in their hands", .Sort=Kind::Hand, .Heal=1.20f },
		{ .Name="Wasteful", .Says="quick, and breaks things", .Sort=Kind::Hand, .Work=1.04f, .Slips=1.35f },
		{ .Name="Night Owl", .Says="slow in the morning, good late in the day", .Sort=Kind::Hours, .Morning=.93f, .Evening=1.12f, .Sight=1.08f },
		{ .Name="Early Riser", .Says="good in the morning, slow late in the day", .Sort=Kind::Hours, .Morning=1.12f, .Evening=.95f },
		{ .Name="Loyal", .Says="easier to keep when they want to leave", .Sort=Kind::Bond, .Stays=.20f },
		{ .Name="Optimist", .Says="in better spirits, eats more", .Sort=Kind::Mood, .Eats=1.10f, .Mood=6.f },
		{ .Name="Pessimist", .Says="low spirits, fewer mistakes", .Sort=Kind::Mood, .Slips=.80f, .Mood=-3.f, .Camp=-.5f },
		{ .Name="Frugal", .Says="needs less food", .Sort=Kind::Body, .Eats=.80f },
		{ .Name="Hot-Tempered", .Says="fights, also in the camp", .Sort=Kind::Temper, .Nerve=10.f, .Camp=-.75f },
		{ .Name="Peacemaker", .Says="keeps the others in better spirits", .Sort=Kind::Temper, .Nerve=-4.f, .Camp=1.f },
		{ .Name="Frail", .Says="falls ill easily, makes fewer mistakes", .Sort=Kind::Body, .Slips=.85f, .Ill=1.40f },
		{ .Name="Hardened", .Says="hardly ever ill, not easily scared", .Sort=Kind::Body, .Ill=.60f, .Nerve=5.f },
	};
	constexpr int Count=int(sizeof(Rows)/sizeof(Rows[0]));

	constexpr unsigned Mix(unsigned Name,unsigned Salt)
	{
		unsigned H=(Name^(Salt*0x9E3779B9u))*2654435761u;
		H^=H>>15; H*=0x85EBCA6Bu; H^=H>>13; H*=0xC2B2AE35u; H^=H>>16;
		return H;
	}

	struct FPair
	{
		int First=0, Second=-1;      // Second < 0: only one
	};
	constexpr int TwoOfHundred=45;   // so many have a second trait
	constexpr FPair Of(unsigned Name)
	{
		FPair Out;
		Out.First=int(Mix(Name,11)%unsigned(Count));
		if (int(Mix(Name,12)%100u)>=TwoOfHundred) return Out;
		// The next one that does not contradict the first.
		const int From=int(Mix(Name,13)%unsigned(Count));
		for (int I=0; I<Count; ++I)
			if (const int Row=(From+I)%Count; Rows[Row].Sort!=Rows[Out.First].Sort) { Out.Second=Row; break; }
		return Out;
	}

	// Both of them in one: shares multiply, points add up.
	constexpr FRow Sum(FPair Who)
	{
		FRow A=Rows[Who.First];
		if (Who.Second<0) return A;
		const FRow& B=Rows[Who.Second];
		A.Work*=B.Work; A.Morning*=B.Morning; A.Evening*=B.Evening; A.Happy*=B.Happy; A.Led*=B.Led; A.Unled*=B.Unled;
		A.Travel*=B.Travel; A.Carry*=B.Carry; A.Tire*=B.Tire; A.Rest*=B.Rest; A.Slips*=B.Slips; A.Yield*=B.Yield;
		A.Heal*=B.Heal; A.Sight*=B.Sight; A.Eats*=B.Eats; A.Ill*=B.Ill;
		A.Nerve+=B.Nerve; A.Mood+=B.Mood; A.Camp+=B.Camp; A.Stays+=B.Stays;
		return A;
	}

	constexpr float HappyFrom=65.f;
	// Progress: of the day, 0 = sunrise. The shift runs from .05 to .45.
	constexpr float Pace(const FRow& Who,float Progress,float Mood,bool bLed)
	{
		return Who.Work*(Progress<.25f ? Who.Morning : Who.Evening)*(Mood>=HappyFrom ? Who.Happy : 1.f)*(bLed ? Who.Led : Who.Unled);
	}
	// What they all do to each other's mood; nobody counts for themselves.
	constexpr float CampMost=5.f;
	constexpr float Around(float SumOfAll,float Own) { return std::clamp(SumOfAll-Own,-CampMost,CampMost); }

	// ── Before the crash ─────────────────────────────────────────
	// Also: a second craft they are no stranger to (a role number, QRWorkday::Job).
	struct FTrade { const char* Was; int Also; };
	constexpr int Trades=3;
	constexpr FTrade Before[14][Trades]={
		/* none       */ { {"traveller",0}, {"traveller",0}, {"traveller",0} },
		/* Gatherer   */ { {"lumberjack",4}, {"park ranger",9}, {"mushroom picker",3} },
		/* Hauler     */ { {"warehouse hand",1}, {"bus driver",11}, {"dock worker",5} },
		/* Cook       */ { {"canteen cook",10}, {"baker",2}, {"ship's steward",8} },
		/* Builder    */ { {"carpenter",1}, {"bricklayer",5}, {"stage hand",2} },
		/* Miner      */ { {"quarry worker",4}, {"tunnel digger",11}, {"geology student",7} },
		/* Guard      */ { {"security guard",9}, {"soldier",8}, {"doorman",2} },
		/* Researcher */ { {"lab assistant",8}, {"school teacher",3}, {"botanist",10} },
		/* Medic      */ { {"nurse",3}, {"vet",10}, {"pharmacist",7} },
		/* Scout      */ { {"mountain guide",1}, {"courier",2}, {"surveyor",7} },
		/* Farmer     */ { {"farmhand",2}, {"gardener",1}, {"sheep farmer",13} },
		/* Engineer   */ { {"car mechanic",2}, {"electrician",7}, {"plumber",5} },
		/* Leader     */ { {"foreman",2}, {"foreman",2}, {"foreman",2} },
		/* Hunter     */ { {"gamekeeper",1}, {"butcher",3}, {"sport shooter",6} },
	};
	constexpr FTrade Trade(int Craft,unsigned Name)
	{
		return Before[Craft<0 || Craft>13 ? 0 : Craft][Mix(Name,21)%unsigned(Trades)];
	}
}
