// g++ -std=c++20 -Wall -Wextra -Werror -I ../../Source/QuietRiftEnigma/Public camp_rules.cpp -o /tmp/camp && /tmp/camp
#include "QRCampRules.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <set>
#include <string>

int main()
{
	using namespace QRCamp;

	// ── kinds ──
	for (int I = 0; I < int(Kind::Count); ++I)
	{
		const KindRow& R = Kinds[I];
		assert(std::string(R.Name).size() > 5 && R.Trust >= -100.f && R.Trust <= 100.f);
		assert(R.bTalks == (std::string(R.Hello).size() > 0));
		for (const char* Words : { R.Who, R.Hello, R.Friend, R.Sour }) assert(R.bTalks == (std::string(Words).size() > 10));
		// never on good terms at the start, except the scavengers who trade at once
		assert(R.bTalks || R.Trust <= -60.f);
	}
	assert(!Talks(Kind::Splinter) && !Talks(Kind::Concordat));

	// ── the deal ──
	for (unsigned Seed = 0; Seed < 40; ++Seed)
	{
		std::set<Kind> Four;
		int Talking = 0;
		for (int Place = 0; Place < 8; ++Place)
		{
			const Kind K = Deal(Place, Seed);
			assert(K != Kind::Concordat && int(K) < int(Kind::Count));
			if (Place % 2 == 0) Four.insert(K);
			Talking += Talks(K);
		}
		assert(Four.size() == 4 && Talking == 5);
		assert(Talks(Deal(0, Seed)));                    // a one-camp map can still be dealt with
	}
	assert(Deal(0, 0) != Deal(0, 1) && Deal(5, 9) == Kind::Scavengers && Deal(-1, 3) == Kind::Splinter);

	// ── trust drifts home from both sides and stops there ──
	assert(Drift(40.f, 15.f, 1.f) == 39.f && Drift(15.5f, 15.f, 1.f) == 15.f);
	assert(Drift(-50.f, 15.f, 10.f) == -40.f && Drift(14.5f, 15.f, 1.f) == 15.f && Drift(20.f, 15.f, -4.f) == 20.f);

	// ── the gate ──
	assert(KeepsGate(Kind::Science, false, 0.f, 5) && !KeepsGate(Kind::Science, true, 0.f, 5));
	assert(!KeepsGate(Kind::Science, false, GateShutHours, 5) && !KeepsGate(Kind::Science, false, 0.f, 0));
	assert(!KeepsGate(Kind::Splinter, false, 0.f, 5) && !KeepsGate(Kind::Concordat, false, 0.f, 50));

	// ── raids ──
	for (int I = 0; I < int(Kind::Count); ++I)
	{
		assert(!MayRaid(Kind(I), false, true));          // friends never
		assert(MayRaid(Kind(I), true, false));           // enemies always may
	}
	assert(!MayRaid(Kind::Commonwealth, false, false) && !MayRaid(Kind::Science, false, false));
	assert(MayRaid(Kind::Engineers, false, false) && MayRaid(Kind::Splinter, false, false));

	// ── stores ──
	assert(Short(9.f, 5) && !Short(10.f, 5) && DaysLeft(3.f, 0) == CapDays);
	assert(Helps("FOD_RATION_BAR", 420.f, 0).To == Food && Helps("FOD_RATION_BAR", 420.f, 0).Days == 2.f);
	assert(Helps("MED_SPLINT", 0.f, 0).To == Medicine && Helps("EQP_CANTEEN", 0.f, 1000).Days == 4.f);
	assert(Helps("CON_FILTER_INSERT", 0.f, 0).To == Water && Helps("EQP_HATCHET_T1", 0.f, 0).To == Stores);
	assert(Pass(5.f, 0.f, 5, 3.f) == 0.f && Pass(49.f, 2.f, 5, 3.f) == CapDays * 5.f);
	for (int People : { 1, 5, 30 })
	{
		const int Packed = Larder(2.9f * People, 0.f, 10.f * People, People);
		assert(DaysIn(Packed, Food) == 2 && DaysIn(Packed, Water) == 0 && DaysIn(Packed, Medicine) == 10 && PeopleIn(Packed) == People);
	}
	// trust pays for need that was covered, no more than so much a day
	assert(AidTrust(0.f, 8.f, 8, 0.f) == 5.f && AidTrust(0.f, 80.f, 8, 0.f) == 10.f && AidTrust(0.f, 80.f, 8, 7.f) == 3.f);
	assert(AidTrust(40.f, 80.f, 8, 0.f) == 0.f && AidTrust(0.f, 80.f, 8, 10.f) == 0.f);

	// Half a year in every kind of camp, a day at a time, growing as the sim
	// lets them (QRCampSimComponent): nobody dies out, and every camp that
	// talks is short of something often enough to be worth helping.
	for (int K = 0; K < int(Kind::Count); ++K)
	{
		int ShortDaysSeen = 0, Days = 0, Largest = 0;
		for (unsigned Seed = 1; Seed <= 40; ++Seed)
		{
			int People = 5;
			float Grown = 0.f, In[Stores], Hunger = 0.f;
			for (int S = 0; S < Stores; ++S) In[S] = FirstDays(Seed * 977u, S) * People;
			for (int Day = 1; Day <= 180; ++Day)
			{
				bool bShort = false;
				for (int S = 0; S < Stores; ++S)
				{
					In[S] = Pass(In[S], Found(Kind(K), S, Seed * 977u, Day, People, Short(In[S], People)), People, 1.f);
					bShort |= Short(In[S], People);
				}
				if (!Short(In[Food], People) && People < 30 && (Grown += .5f) >= 1.f) { ++People; Grown = 0.f; }
				if (In[Food] <= 0.f && People > SmallCamp && (Hunger += 1.f) >= 1.f) { --People; Hunger = 0.f; }
				ShortDaysSeen += bShort; ++Days; Largest = std::max(Largest, People);
				assert(People >= 5);
			}
		}
		const float Part = float(ShortDaysSeen) / float(Days);
		std::cout << Kinds[K].Name << ": short of something on " << int(100 * Part) << " % of days, at most " << Largest << " people" << std::endl;
		if (Talks(Kind(K))) assert(Part > .3f && Part < .98f);
	}

	// ── people who leave ──
	for (unsigned Seed = 0; Seed < 50; ++Seed)
	{
		assert(GroupSize(Seed, 20) == 2 || GroupSize(Seed, 20) == 3);
		assert(GroupSize(Seed, 1) == 1 && GroupSize(Seed, 0) == 0 && GroupSize(Seed, -2) == 0);
		for (int K = 0; K < int(Kind::Count); ++K) assert(JobOf(Kind(K), Seed) >= Gatherer && JobOf(Kind(K), Seed) <= Engineer);
	}
	for (int W = 0; W < int(Why::Count); ++W) assert(std::string(Of(Why(W)).Ask).size() > 20 && std::string(Of(Why(W)).Tell).size() > 20);
	{
		std::set<std::string> Names(std::begin(FirstNames), std::end(FirstNames));
		assert(int(Names.size()) == NameCount);
		for (const char* Taken : { "Agnieszka", "Craig", "Wanjiru", "Bogdan", "Siobhan", "Hyun-woo", "Rhiannon", "Edson", "Oksana", "Pritam",
			"Paulette", "Ramon", "Ingunn", "Theo", "Nazli", "Duc", "Khadija", "Farid", "Gintaras", "Desmond" })
			assert(!Names.count(Taken));
	}
	{
		// a year in which every camp always has a reason: one group at a time,
		// never closer together than the rule, and nobody waits for ever
		Group G;
		double Clock = 0., LastSet = -1000., Came = 0.;
		int Groups = 0, GaveUp = 0;
		for (; Clock < 24. * 365.; Clock += .02)
			switch (Tick(G, .02f, false, false))
			{
			case Beat::MayGo:
				assert(Clock - LastSet >= GroupEveryHours - .1f && G.Count == 0);
				G.Count = 2; G.ToArrive = WalkHours; G.Waiting = 0.f; G.Since = 0.f;
				LastSet = Clock; ++Groups; break;
			case Beat::Arrive: Came = Clock; assert(Clock - LastSet > WalkHours - .1f && Clock - LastSet < WalkHours + .2f); break;
			case Beat::GiveUp: assert(Clock - Came > WaitHours - .2f); G.Count = 0; ++GaveUp; break;
			default: break;
			}
		assert(Groups > 100 && GaveUp >= Groups - 1);
		// a raid keeps them in the trees; the story does not wait three days
		G = Group{ 2, .1f, 0.f, 0.f };
		for (int I = 0; I < 200; ++I) assert(Tick(G, .02f, false, true) == Beat::Nothing);
		while (Tick(G, .02f, false, false) != Beat::Arrive) assert(G.ToArrive > 0.f);
		G = Group{ 0, 0.f, 0.f, StoryHours + 1.f };
		assert(Tick(G, .02f, false, false) == Beat::Nothing && Tick(G, .02f, true, false) == Beat::StoryGo);
	}
	// a camp that starves down to the few the land feeds has not fallen
	assert(SmallCamp > FallenAt && WaitHours + WalkHours < GroupEveryHours);

	std::cout << "camp rules ok\n";
}
