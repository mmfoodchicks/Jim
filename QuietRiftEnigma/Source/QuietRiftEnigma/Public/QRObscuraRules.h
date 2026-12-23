#pragma once

// The trail to the capital, which its own people call Obscura. Every thing the
// colony finds out counts once, nothing is ever unlearned, and three of them
// draw a search area on the map that shrinks with each one after. The design
// (MQ_021, "Capital Breadcrumbs") asks for several kinds of source, a region
// instead of a spot, and nothing before the third lead. The numbers are ours.
//
// Who built the old sites, and what the capital wants with them, is nowhere
// answered in the design, so no line here answers it.
//
// Engine-free. Tested by Tools/Tests/obscura_rules.cpp.

#include <algorithm>
#include <cmath>
#include "QRRemnantRules.h"

namespace QRObscura
{
	enum class EClue : int { Fragments, Cores, Words, Sites, Papers, Relay, Camps, Posts, Prisoners, Count };
	constexpr int Kinds=int(EClue::Count);
	constexpr int MostLines=4;

	struct FClue
	{
		int Most;                        // how many of them say something new
		bool bNames;                     // they use the name
		const char* Thing;               // for the list in the journal
		const char* Where;               // how to come by one
		const char* Learned[MostLines];  // what the first, second... tells
	};
	inline constexpr FClue Clues[Kinds]=
	{
		{4,true,"Intel Fragments",
			"Intel Fragments lie in the locked rooms of wrecks and in the chests of garrisons. Bring them home in a pack or put them in a depot.",
			{"An order on a torn sheet: not a word about Obscura over the radio. Nobody here has heard that name.",
			 "A supply list. Full sleds go to Obscura, empty ones come back.",
			 "Half a duty roster. Every post on it reports to one place, and the place is Obscura.",
			 "A sketch of a road with the end torn off. Beside it somebody wrote: never the same way twice."}},
		{2,false,"Data Cores",
			"Data Cores lie in the wrecks and deep inside Remnant sites.",
			{"The core holds hours of radio. One voice never gives its name, and the others always say yes to it.",
			 "More radio. That voice always comes in clearest from the same side."}},
		{2,true,"Language Fragments",
			"Language Fragments lie deep inside Remnant sites. Read them at a site.",
			{"Somebody has written small notes in pencil between the marks. Each one ends with the same two words: for Obscura.",
			 "The pencil notes go on: what wakes the sites, what calms them, and who is not to be told."}},
		{3,false,"Remnant sites",
			"Study a Remnant site you have not studied yet.",
			{"There are boot prints at the site, older than yours. They all go off the same way.",
			 "The same boots at a second site. Both trails lead to the same stretch of country.",
			 "Put on one sheet, the sites you know stand round something. None of your maps shows what."}},
		{2,true,"A garrison's papers",
			"The garrison of a Remnant site keeps its orders in a chest beside the middle.",
			{"The garrison's orders: when others come, half of them walk home to Obscura. They are given less than a day for it.",
			 "A second set of orders. Beside the first, the hours they are given leave only one part of the country."}},
		{1,false,"A relay of your own",
			"A relay at a Remnant site hears a good deal. Set one up.",
			{"Your relay picks up their radio. Every evening all of them report to one strong signal, always the same."}},
		{2,true,"Friends in other camps",
			"A camp that has dealt with you and trusts you will say what it knows.",
			{"A camp that trusts you has heard of Obscura. People who went to look for it did not come back.",
			 "Another camp saw which way those people went."}},
		{3,false,"Posts of the capital",
			"Look at the capital's posts from close by. You need not fight there.",
			{"One of the capital's posts. Its guards look outwards. What they guard lies behind them.",
			 "A second post. Its guards have their backs to the same stretch of country.",
			 "A third post. Draw a line back from each of them and the lines nearly meet."}},
		{2,false,"Prisoners",
			"One of the capital's people who gave up may talk, if you hold them and ask.",
			{"A prisoner pulled a sled for the capital, out loaded and back empty, through the same gap every time. They drew us the gap.",
			 "Another prisoner was sent back at the second ridge, where one can smell the fuel. It is the same direction."}},
	};
	constexpr int AllOfThem()
	{
		int N=0;
		for (const FClue& C : Clues) N+=C.Most;
		return N;
	}

	// Leads held: Have[kind] is how many of each were ever held.
	template<typename T>
	constexpr int Leads(const T& Have)
	{
		int N=0;
		for (int K=0; K<Kinds; ++K) N+=std::clamp(int(Have[K]),0,Clues[K].Most);
		return N;
	}
	// Somebody here has read or heard what its people call it.
	template<typename T>
	constexpr bool NameKnown(const T& Have)
	{
		for (int K=0; K<Kinds; ++K) if (Clues[K].bNames && Have[K]>0) return true;
		return false;
	}

	// ─── The search area ──────────────────────────────────────

	constexpr int FirstRing=3;             // MQ_021: three of them draw it
	constexpr int LastRing=12;             // after that it cannot get smaller
	constexpr int Rings=LastRing-FirstRing+1;
	constexpr double Widest=.55;           // radius of the first, as a share of the land
	constexpr double Closest=.07;          // and of the last
	constexpr double LeastM=350.;          // which is never smaller than this
	constexpr double FoundM=300.;          // somebody this near sees it for what it is
	constexpr int MarkId=6;                // on the sheets; 2 and 4 are our camp and the cradle

	// 0 is the widest, -1 none yet.
	constexpr int RingOf(int LeadsHeld) { return LeadsHeld<FirstRing ? -1 : std::min(LeadsHeld,LastRing)-FirstRing; }

	inline double RadiusM(int Ring, double LandM)
	{
		const double First=LandM*Widest, Last=std::min(std::max(LandM*Closest,LeastM),First);
		return First*std::pow(Last/First,double(std::clamp(Ring,0,Rings-1))/double(Rings-1));
	}

	struct FRing { double X=0., Y=0., R=0.; };

	// Each ring lies inside the one before and holds the capital, which is never
	// in the middle of it. The way from one middle to the next bends, so two
	// rings do not simply point at it.
	inline FRing RingAt(std::uint32_t Seed, int Ring, double LandM, double CapitalX, double CapitalY)
	{
		QRRemnant::FRng Rng(QRRemnant::Mix(Seed,0x0B5C04Au));
		double Turn=double(Rng.Range(0.f,6.2831853f)), Off=double(Rng.Range(.35f,.5f));
		FRing Now;
		for (int K=0; K<=std::clamp(Ring,0,Rings-1); ++K)
		{
			const FRing Was=Now;
			Now.R=RadiusM(K,LandM);
			const auto Place=[&](double T, double O) { Now.X=CapitalX+std::cos(T)*O*Now.R; Now.Y=CapitalY+std::sin(T)*O*Now.R; };
			if (K==0) { Place(Turn,Off); continue; }
			bool bBent=false;
			for (int Try=0; Try<24 && !bBent; ++Try)
			{
				const double T=Turn+double(Rng.Range(-.9f,.9f)), O=double(Rng.Range(.2f,.55f));
				Place(T,O);
				bBent=std::hypot(Now.X-Was.X,Now.Y-Was.Y)+Now.R<=Was.R;
				if (bBent) { Turn=T; Off=O; }
			}
			if (!bBent) Place(Turn,Off);   // straight on always fits
		}
		return Now;
	}
}
