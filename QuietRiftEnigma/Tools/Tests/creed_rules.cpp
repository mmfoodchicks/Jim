// g++ -std=c++20 -Wall -Wextra -Wshadow Tools/Tests/creed_rules.cpp -o /tmp/creed && /tmp/creed
#include <cstddef>
#include "../../Source/QuietRiftEnigma/Private/QRCreedRules.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
using namespace QRCreed;

constexpr float Step=.05f;   // QRQuest::CompassStep
struct FCamp { float On[Axes]={}; };
static void Do(FCamp& C,EDeed What)
{
	for (const FMove& M : {Deeds[int(What)].First,Deeds[int(What)].Second}) C.On[M.Axis]=std::clamp(C.On[M.Axis]+M.Points*Step,-1.f,1.f);
}
static void Day(FCamp& C) { for (float& V : C.On) V*=KeptPerDay; }

int main()
{
	std::mt19937 Rng(5);
	std::vector<unsigned> Names(6000);
	for (unsigned& N : Names) N=Rng();
	int Of[Axes]={}, Hate[Axes]={};
	for (unsigned N : Names)
	{
		const FHeart H=HeartOf(N);
		assert(H.First!=H.Second && H.Not!=H.First && H.Not!=H.Second && H.First>=0 && H.First<Axes && H.Not>=0 && H.Not<Axes);
		const FHeart Again=HeartOf(N);
		assert(Again.First==H.First && Again.Second==H.Second && Again.Not==H.Not);
		++Of[H.First]; ++Of[H.Second]; ++Hate[H.Not];
	}
	for (int I=0; I<Axes; ++I) assert(Of[I]>300);
	assert(Hate[Infrastructure]==0);

	// Never took a side: nobody minds.
	const FCamp Plain;
	for (unsigned N : Names) assert(Fit(HeartOf(N),Plain.On)==0.f && Mood(0.f)==0.f);
	assert(KnownFor(Plain.On).First<0);

	const auto Share=[&Names](const FCamp& C,bool bAgainst)
	{
		int Many=0;
		for (unsigned N : Names) { const float F=Fit(HeartOf(N),C.On); Many+=bAgainst ? F<=Against : F>=AtHome; }
		return double(Many)/double(Names.size());
	};
	// Two months of an ordinary colony: people taken in every tenth day, trade, a raid beaten a week, walls, studies.
	FCamp Good, Hard;
	for (int D=0; D<60; ++D)
	{
		if (D%10==5) { Do(Good,EDeed::TookIn); Do(Hard,EDeed::SentAway); }
		if (D%7==3) { Do(Good,EDeed::RaidBeaten); Do(Hard,EDeed::RaidBeaten); }
		if (D%4==1) { Do(Good,EDeed::Traded); Do(Good,EDeed::Researched); }
		if (D%3==0) { Do(Good,EDeed::WallDone); Do(Hard,EDeed::WallDone); }
		if (D==30 || D==45) { Do(Hard,EDeed::Claimed); Do(Hard,EDeed::KilledGuest); }
		Day(Good); Day(Hard);
	}
	std::printf("ordinary camp: %.2f at home, %.2f against; hard camp: %.2f at home, %.2f against\n",Share(Good,false),Share(Good,true),Share(Hard,false),Share(Hard,true));
	std::fflush(stdout);
	assert(Share(Good,true)<.10 && Share(Good,false)>.5);
	assert(Share(Hard,true)>.15 && Share(Hard,true)<.6);
	assert(KnownFor(Good.On).First>=0 && KnownFor(Hard.On).First==Compassion && Hard.On[Compassion]<0.f);

	// Who comes: better than a draw, and never worse than the first.
	double Came=0, Drawn=0;
	for (size_t I=0; I+Candidates<=Names.size(); I+=Candidates)
	{
		const int W=WhoComes(&Names[I],Candidates,Hard.On);
		assert(W>=0 && W<Candidates);
		Came+=Fit(HeartOf(Names[I+size_t(W)]),Hard.On); Drawn+=Fit(HeartOf(Names[I]),Hard.On);
	}
	assert(Came>Drawn+200);
	assert(WhoComes(&Names[0],Candidates,Plain.On)==0);

	// Whoever is against a camp can say what they mind about it.
	for (size_t I=0; I<Names.size(); ++I)
	{
		const FQuarrel Mind=QuarrelOf(HeartOf(Names[I]),Hard.On);
		if (Fit(HeartOf(Names[I]),Hard.On)<0.f) assert(Mind.Axis>=0 && (Mind.bMore ? Hard.On[Mind.Axis]<0.f : Hard.On[Mind.Axis]>0.f));
		assert(QuarrelOf(HeartOf(Names[I]),Plain.On).Axis<0);
	}
	static_assert(Mood(1.f)==8.f && Mood(-1.f)==-10.f && Stays(-1.f)==-.15f);
	for (const FWords& W : Known) assert(std::strlen(W.For)<40 && std::strlen(W.Against)<40 && *W.For && *W.Against);
	assert(!*Words(-1,1.f) && !*Words(8,1.f));
	std::puts("creed_rules: ok");
}
