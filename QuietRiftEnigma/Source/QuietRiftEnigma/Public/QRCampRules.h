#pragma once

// The other camps as neighbours: what kind each one is, how it stands to the
// player's colony, when it raids and what it runs short of. No engine headers:
// tested by Tools/Tests/camp_rules.cpp.
//
// The kinds and their habits are Master GDD chapter 13 and the faction
// contracts sheet. Those give behaviour, not values, so every number here is
// ours. The stances (allied, friendly, neutral, hostile, at war) and their
// thresholds belong to UQRFactionComponent; this file never repeats them.

namespace QRCamp
{
	// Saved nowhere: a world deals the same kinds again from its seed. The
	// number travels between host and guest, so add new kinds before Count.
	enum class Kind : unsigned char { Commonwealth, Science, Engineers, Scavengers, Splinter, Concordat, Count };

	enum Store { Food, Water, Medicine, Stores };

	struct KindRow
	{
		const char* Name;        // reads inside a sentence, after "the"
		const char* Who;         // what they say about themselves
		const char* Hello;       // to a stranger they have nothing against
		const char* Friend;      // to somebody they know
		const char* Sour;        // to somebody they do not trust
		float Trust;             // where they start with you, -100 to 100
		bool bTalks;             // keeps a person at the gate
		bool bRaidsNeutral;      // may raid a colony it neither likes nor hates
		float Income[Stores];    // supplies found per head and day, 1 = just what they use
	};

	inline constexpr KindRow Kinds[] =
	{
		// The Commonwealth helps and is helped: water and filters, rarely a raid.
		{ "Commonwealth camp",
			"We put everything in one pot the first night, and then we voted to carry on. You work, you eat. And ask anybody here about water, we've got a whole book on it.",
			"Have you walked? Sit down, somebody will bring you something. You'll have to sign in, everybody does.",
			"Oh, it's you. Come in, and shut it behind you, there's a meeting on.",
			"You've got a nerve. You can say it from there, and I'm writing it down.",
			15.f, true, false, { 1.05f, 1.20f, .85f } },
		// The Science Directorate wants samples and has a real infirmary.
		{ "Science Directorate post",
			"Survey staff, mostly. Half of us do the soil and the other half do whatever's eating it. We test everything before it goes in the pot, so supper is late.",
			"Could you stay behind the marker line? It's the pollen on your boots. No, the other line.",
			"Ah, good, the one with handwriting I can read. What have you brought?",
			"I have the incident sheets here. There are several. What did you want?",
			5.f, true, false, { .90f, 1.f, 1.20f } },
		// The Engineer Compact has the tools and too few cooks and guards.
		{ "Engineer Compact yard",
			"Reactor crew and riggers. If it's got a bolt in it, we'll fix it. Nobody here can keep a bean alive.",
			"Don't touch that, it's live. Right. What's broken?",
			"There you are. Mind that cable. What have you done to it this time?",
			"Stop there. You know what you did. Say it and go.",
			10.f, true, true, { .80f, .95f, .95f } },
		// The Free Scavengers deal with anybody, from the first day.
		{ "Free Scavengers camp",
			"No bosses, no roll call. We go in the places you lot walk past. You wouldn't believe what people walk past. No, I'm not telling you where.",
			"Have a look, have a look. That's for sale. That's for sale. That's somebody's bed.",
			"You! I put something by for you. Where did I ... it was under the tarp yesterday.",
			"Goods on the table first. On the table. Then you go out the way you came in, where I can see you.",
			25.f, true, true, { .95f, .90f, .85f } },
		// Splinters take what they need. Nobody has got near one to ask.
		{ "raider hideout", "", "", "", "", -70.f, false, true, { .95f, .90f, .80f } },
		// The capital's own garrison. It does not bargain with a colony.
		{ "Concordat Garrison", "", "", "", "", -100.f, false, true, { 1.20f, 1.20f, 1.20f } },
	};
	static_assert(sizeof(Kinds)/sizeof(Kinds[0])==int(Kind::Count));

	constexpr const KindRow& Of(Kind K) { return Kinds[int(K)<int(Kind::Count) ? int(K) : int(Kind::Splinter)]; }
	constexpr bool Talks(Kind K) { return Of(K).bTalks; }

	// Which kind stands at the Nth faction place of a world. Every second
	// place talks, starting with the first, so the smallest map with one camp
	// still has somebody to deal with. The four that talk are dealt in an
	// order the seed turns; the sixth place is a second scavenger camp.
	constexpr Kind Deal(int Place, unsigned Seed)
	{
		if (Place<0) return Kind::Splinter;
		if (Place%2==0) return Kind((unsigned(Place/2)+Seed)%4u);
		return Place==5 ? Kind::Scavengers : Kind::Splinter;
	}

	// ── Trust ────────────────────────────────────────────────────

	constexpr float WoundTrust   = -15.f;   // one of theirs hurt by a player, once an hour
	constexpr float KillTrust    = -40.f;   // the person at their gate killed
	constexpr double BlameSeconds = 300.;  // ours: a death is on whoever hurt them this shortly before, bleeding out included
	constexpr float GateShutHours = 72.f;   // and nobody stands there for three days
	constexpr float DriftPerDay  = 1.f;     // forgetting, good and bad
	constexpr float QuietHours   = 48.f;    // two days without a word, then it starts

	// Ignored neighbours go back to where they began: friends cool off and a
	// grudge fades. It never goes past the kind's own starting point.
	constexpr float Drift(float Trust, float Start, float Days)
	{
		const float Step = DriftPerDay*(Days>0.f ? Days : 0.f);
		if (Trust>Start) return Trust-Step>Start ? Trust-Step : Start;
		return Trust+Step<Start ? Trust+Step : Start;
	}

	// Somebody is at the gate unless the camp never talks, is at open war with
	// you, has just lost the last one, or stands empty.
	constexpr bool KeepsGate(Kind K, bool bAtWar, float ShutHours, int People)
	{
		return Talks(K) && !bAtWar && ShutHours<=0.f && People>0;
	}

	// ── Stores ───────────────────────────────────────────────────
	// In person-days: what one person gets through in a day. The measure is
	// the colony's own, where a colonist eats half a cooked meal a day.

	constexpr float ShortDays  = 2.f;    // less than this for everybody: they are short of it
	constexpr float EnoughDays = 4.f;    // from here nobody worries, and the rest can be sold
	constexpr float CapDays    = 10.f;   // no camp keeps more
	constexpr int   SmallCamp  = 6;      // so few can live off the land, badly

	constexpr unsigned Mix(unsigned H)
	{
		H ^= H>>16; H *= 0x7feb352du; H ^= H>>15; H *= 0x846ca68bu; return H^(H>>16);
	}
	// 0 to 1, the same on every load of the same world.
	constexpr float Roll(unsigned Seed) { return float(Mix(Seed)%1001u)/1000.f; }

	// What one item adds to which store. Water also comes as a filter for
	// their own butt, and as safe water poured from a canteen (SafeML).
	struct Supply { Store To; float Days; };
	constexpr bool Begins(const char* Text, const char* With)
	{
		while (*With && *Text==*With) { ++Text; ++With; }
		return !*With;
	}
	constexpr Supply Helps(const char* Id, float Kcal, int SafeML)
	{
		struct Filter { const char* Id; float Days; };
		constexpr Filter Filters[] = { { "CON_FILTER_PELLETS_POUCH", 8.f }, { "CON_FILTER_INSERT", 10.f },
			{ "CON_FILTER_MEMBRANE", 40.f }, { "CMP_CERAMIC_FILTER_CORE", 40.f }, { "EQP_WATER_FILTER", 90.f } };
		if (Begins(Id,"FOD_")) return { Food, Kcal/210.f };
		if (Begins(Id,"MED_")) return { Medicine, 5.f };
		for (const Filter& F : Filters) if (Begins(Id,F.Id)) return { Water, F.Days };
		if (Begins(Id,"EQP_CANTEEN")) return { Water, float(SafeML)/250.f };
		return { Stores, 0.f };
	}

	constexpr float DaysLeft(float Stored, int People) { return People>0 ? Stored/float(People) : CapDays; }
	constexpr bool Short(float Stored, int People) { return DaysLeft(Stored,People)<ShortDays; }

	// Each store of a new world's camp: one to six days.
	constexpr float FirstDays(unsigned Seed, int What) { return 1.f+5.f*Roll(Seed+unsigned(What)*7919u); }

	// What comes in per head and day, against the 1 they use. Luck runs in
	// spells of three days. A camp that runs short of something goes out for
	// it, and where only a few are left the land feeds them.
	constexpr float Found(Kind K, int What, unsigned Seed, int Day, int People, bool bShort)
	{
		const float Luck=.55f+.9f*Roll(Seed+unsigned(What)*7919u+unsigned(Day/3+1)*104729u);
		return Of(K).Income[What]*Luck*(bShort ? 1.3f : 1.f)*(What==Food && People<=SmallCamp ? 1.35f : 1.f);
	}
	constexpr float Pass(float Stored, float PerHead, int People, float Days)
	{
		const float Now=Stored+(PerHead-1.f)*float(People)*Days, Most=CapDays*float(People);
		return Now<0.f ? 0.f : Now>Most ? Most : Now;
	}

	// Trust for help, by the days of need it covered for the whole camp. Only
	// what lies under EnoughDays counts: a full larder earns thanks, not trust.
	constexpr float AidTrustPerNeed = 5.f;
	constexpr float AidTrustPerDay  = 10.f;
	constexpr float AidTrust(float Before, float After, int People, float Today)
	{
		const float B=DaysLeft(Before,People), A=DaysLeft(After,People);
		const float Won=((A<EnoughDays ? A : EnoughDays)-(B<EnoughDays ? B : EnoughDays))*AidTrustPerNeed;
		const float Room=AidTrustPerDay-Today;
		return Won<=0.f || Room<=0.f ? 0.f : Won<Room ? Won : Room;
	}

	// Whole days left of each store and the head count, in one number for the
	// guests' panel: four bits a store, then the people.
	constexpr int Larder(float InFood, float InWater, float InMedicine, int People)
	{
		const float In[Stores]={ InFood, InWater, InMedicine };
		int Out=(People<0 ? 0 : People>255 ? 255 : People)<<12;
		for (int I=0; I<Stores; ++I)
		{
			const int Days=int(DaysLeft(In[I],People));
			Out|=(Days>15 ? 15 : Days)<<(4*I);
		}
		return Out;
	}
	constexpr int DaysIn(int Packed, int What) { return (Packed>>(4*What))&15; }
	constexpr int PeopleIn(int Packed) { return (Packed>>12)&255; }

	// ── People who leave ─────────────────────────────────────────

	// A camp loses people when its leader dies, when hunger drives them out,
	// and when so few are left that it cannot be held. They walk to the
	// player's camp and ask to be let in (UQRNeighbourDirector).
	// The most pressing reason first: one camp's people go at a time.
	// Home: they once left this colony and want to come back. Empty: nobody
	// lives in the colony any more, and they would like to (UQRLegacyDirector
	// sends those two). Word: strangers out of no camp who heard of this one
	// (QRFindRules.h).
	enum class Why : unsigned char { Fallen, Leader, Hunger, Home, Empty, Word, Count };

	constexpr int   FallenAt     = 2;      // this few left: the camp is given up
	constexpr int   HungryLeavers = 3;     // this many gone from hunger make a group
	constexpr float GroupEveryHours = 72.f; // one group at a time, and not every day
	constexpr float WalkHours    = 4.f;    // on the way, not seen
	constexpr float WaitHours    = 36.f;   // at the edge of the camp before they give up
	constexpr float StoryHours   = 10.f;   // the story waits this long before it sends a group

	// A group's own dice: the camp's number and how many groups came before.
	constexpr unsigned GroupSeed(unsigned Camp, int Group) { return Mix(Camp^Mix(unsigned(Group)*2654435761u+17u)); }

	// Two or three, never more than there are.
	constexpr int GroupSize(unsigned Seed, int People)
	{
		const int Want=2+int(Mix(Seed)&1u);
		return People<Want ? (People<0 ? 0 : People) : Want;
	}

	// The one group there may be, as a clock. The game side
	// (UQRNeighbourDirector) picks the camp and moves the people.
	struct Group
	{
		int Count = 0;            // 0 = nobody is on the way or waiting
		float ToArrive = 0.f;     // hours left on foot
		float Waiting = 0.f;      // hours at the edge of the camp
		float Since = 9999.f;     // hours since the last group set out
	};
	enum class Beat : unsigned char { Nothing, MayGo, StoryGo, Arrive, GiveUp };

	// bStory: the story is waiting for one. bRaid: raiders are out.
	constexpr Beat Tick(Group& G, float Hours, bool bStory, bool bRaid)
	{
		G.Since=G.Since+Hours<9999.f ? G.Since+Hours : 9999.f;
		if (G.Count<=0)
			return G.Since>=GroupEveryHours ? Beat::MayGo : bStory && G.Since>=StoryHours ? Beat::StoryGo : Beat::Nothing;
		if (G.ToArrive>0.f)
		{
			G.ToArrive-=Hours;
			if (G.ToArrive>0.f) return Beat::Nothing;
			// They wait in the trees while there is fighting.
			G.ToArrive=bRaid ? .25f : 0.f;
			return bRaid ? Beat::Nothing : Beat::Arrive;
		}
		G.Waiting+=Hours;
		return G.Waiting>=WaitHours ? Beat::GiveUp : Beat::Nothing;
	}

	struct WhyRow
	{
		const char* Ask;     // to whoever walks up to them
		const char* Tell;    // when asked what happened
	};
	inline constexpr WhyRow Reasons[] =
	{
		{ "Have you got room? We've asked at two places already.",
			"The camp's gone. It was one night. There were a lot more of us than this." },
		{ "We saw your fire. We don't want trouble, you can look in the bags. Can we come in?",
			"The boss got killed, and then it was who gets the food and who gets the rifle. We went out the back while they were shouting." },
		{ "Please, we haven't eaten for two days. Can we come in?",
			"There was nothing left. We said we were going, and nobody even got up." },
		{ "It's us. We heard it's better here now. Can we come back?",
			"I said we'd do better on our own. It was me who said it. Then we heard that you'd put it right, and we had a vote, and it was a short one." },
		{ "Hello? There hasn't been any smoke for days. Does anybody still live here? We could get the fire going, if you don't mind.",
			"We were after a roof, that's all, and here was a whole camp with nobody in it. We did knock." },
		// Comes alone (QRFind::Together).
		{ "I can work. Have you got room for one more?",
			"I went the wrong way for a week. Then somebody with a sled told me where you are." },
	};
	static_assert(sizeof(Reasons)/sizeof(Reasons[0])==int(Why::Count));
	constexpr const WhyRow& Of(Why W) { return Reasons[int(W)<int(Why::Count) ? int(W) : 0]; }

	// Either answer costs something, and neither pays in goods. Taken in, they
	// eat and need beds like everybody else, and raiders want their people
	// back. Sent away, some of the colony think less of it, and they join
	// the raiders, who take anybody.
	constexpr float TakenInMorale   = 2.f;
	constexpr float SentAwayMorale  = -3.f;
	constexpr float TakenInHeat     = .08f;  // hostility of a camp that raids: it wants them back
	constexpr float TakenInTrust    = 3.f;   // of a camp that talks: it could not feed them
	constexpr float KilledMorale    = -5.f;  // a player killed somebody who came to ask
	constexpr float NewcomerMorale  = 42.f;
	constexpr float NewcomerHealth  = .6f;   // of full: the medic has work

	// The jobs they knew: EQRNPCRole values, checked in QRNeighbourDirector.cpp.
	enum Job { Gatherer=1, Hauler, Cook, Builder, Miner, Guard, Researcher, Medic, Scout, Farmer, Engineer };
	constexpr int JobOf(Kind K, unsigned Seed)
	{
		constexpr int Jobs[int(Kind::Count)][3]={ { Farmer, Cook, Gatherer }, { Medic, Researcher, Cook },
			{ Builder, Engineer, Miner }, { Scout, Hauler, Gatherer }, { Guard, Hauler, Gatherer }, { Guard, Engineer, Medic } };
		return Jobs[int(K)<int(Kind::Count) ? int(K) : int(Kind::Splinter)][Mix(Seed)%3u];
	}

	// First names for people who turn up later. Each is given to women and to men
	// where it comes from, because the game never says which. None of the
	// people the world starts with is called one of these.
	inline constexpr const char* FirstNames[] = { "Andrea", "Camille", "Deniz", "Dominique", "Guadalupe", "Harpreet", "Jiwon", "Jona",
		"Kagiso", "Kelechi", "Kerry", "Kiran", "Makoto", "Manaia", "Merle", "Minh",
		"Rosario", "Temitope", "Tenzin", "Toni", "Tumelo", "Umut", "Yuval", "Zhenya" };
	constexpr int NameCount=int(sizeof(FirstNames)/sizeof(FirstNames[0]));

	// ── Raids ────────────────────────────────────────────────────

	// A camp on good terms never comes for you. A hostile one may, whatever
	// its kind. In between it depends on who they are.
	constexpr bool MayRaid(Kind K, bool bHostile, bool bFriendly)
	{
		if (bFriendly) return false;
		return bHostile || !Talks(K) || Of(K).bRaidsNeutral;
	}
}
