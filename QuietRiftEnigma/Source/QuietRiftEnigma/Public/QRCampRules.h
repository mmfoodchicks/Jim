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
			"We pooled what we had on the first night and never stopped. Whoever works, eats. We know water better than most.",
			"You look like you walked a long way. Sit down, if you mean no harm.",
			"Good to see you. Come in out of the wind.",
			"You have hurt people here. Say what you came to say.",
			15.f, true, false, { 1.05f, 1.20f, .85f } },
		// The Science Directorate wants samples and has a real infirmary.
		{ "Science Directorate post",
			"Survey staff, most of us. We measure, we write it down, and we do not eat anything we have not tested.",
			"Stay outside the marker line, please. We can talk from here.",
			"Your last notes were useful. What have you brought this time?",
			"We have a file on you now. It is not a good one.",
			5.f, true, false, { .90f, 1.f, 1.20f } },
		// The Engineer Compact has the tools and too few cooks and guards.
		{ "Engineer Compact yard",
			"Reactor crew and riggers. We can fix nearly anything here. What we cannot do is grow it.",
			"Hands where I can see them. What do you need, and what can you carry?",
			"There you are. Mind the cables, they are live today.",
			"You broke something here that we cannot fix. Keep your distance.",
			10.f, true, true, { .80f, .95f, .95f } },
		// The Free Scavengers deal with anybody, from the first day.
		{ "Free Scavengers camp",
			"No bosses and no roll call. We find things, and you would be surprised what people walk past.",
			"Everything here is for sale, except whoever is asleep.",
			"I kept something back for you. Probably. Let me look.",
			"Pay up front, and then walk away slowly.",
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
	// sends those two).
	enum class Why : unsigned char { Fallen, Leader, Hunger, Home, Empty, Count };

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
		{ "We have nowhere else to go. Will you let us in?",
			"There is no camp any more. We are what is left of it." },
		{ "We saw your fire. We are not here to fight. Will you let us in?",
			"Our leader is dead, and the ones who are left fight over what there is. We walked out at night." },
		{ "Please. We have not eaten in two days. Will you let us in?",
			"There was nothing left to eat. Nobody stopped us when we went." },
		{ "You know us. We hear it is different here now. Will you have us back?",
			"We said we were better off without you. We were not. What drove us out is put right, people say, and out there every night is long." },
		{ "There was no smoke over this place for days. Does anybody still live here? We would light the fire again, if you let us.",
			"We were looking for a roof. Walls, beds, a hearth, and nobody in it. It would be a shame to leave that to the wind." },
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

	// First names for the colony's lists, any of them for anybody. None of the
	// people the world starts with is called one of these.
	inline constexpr const char* FirstNames[] = { "Ari", "Blair", "Casey", "Dana", "Eden", "Finley", "Gray", "Harper",
		"Indy", "Jules", "Kai", "Lane", "Morgan", "Noor", "Oakley", "Perry", "Quinn", "Robin", "Sasha", "Toby", "Uli",
		"Wren", "Yael", "Zion" };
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
