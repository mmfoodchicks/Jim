// g++ -std=c++20 -Wall -Wextra -Wshadow -I Source/QRCraftingResearch/Public Tools/Tests/study_rules.cpp -o /tmp/study && /tmp/study
#include "../../Source/QuietRiftEnigma/Private/QRStudyRules.h"
#include "../../Source/QuietRiftEnigma/Private/QRDirectiveRules.h"
#include <cassert>
#include <cstdio>
#include <random>
#include <set>
using namespace QRStudy;

int main()
{
	// Every study on sale has its row, every row its study, and what it asks can be read.
	assert(std::size(Fits)==std::size_t(Count));
	for (const auto& Def : QRMicro::Table) if (!FitOf(Def.Id)) { std::printf("no row for %s\n",Def.Id); return 1; }
	for (const FFit& One : Fits)
	{
		assert(QRMicro::Find(One.Id));
		for (const char* Text : {One.Lack,One.Built})
			if (*Text && !QRDirective::ParseList(Text," or ",false).Usable()) { std::printf("%s: %s\n",One.Id,Text); return 1; }
	}
	static_assert(QRMicro::Find("MR_BETTER_SHORTLISTS")->Factor==1.f);

	std::mt19937 Rng(5);
	std::uniform_real_distribution<float> Dice(0,1);
	const auto Rolls=[&] { return std::array<float,Three>{Dice(Rng),Dice(Rng),Dice(Rng)}; };
	std::array<FState,Count> All{};
	for (int I=0; I<Count; ++I) All[I]={.bOpen=true,.bLack=I%5==0,.bBuilt=I%3==0};
	std::set<int> Seen;
	for (int N=0; N<5000; ++N)
	{
		const FList Now=Draw(All,Rolls());
		assert(Now[0].Study!=Now[1].Study && Now[1].Study!=Now[2].Study && Now[0].Study!=Now[2].Study);
		assert(Now[0].Study%5==0 && Now[0].Why==EWhy::Lack && Now[1].Study%3==0 && Now[1].Why==EWhy::Built && Now[2].Why==EWhy::Rest);
		for (const FPick& P : Now) Seen.insert(P.Study);
	}
	assert(int(Seen.size())==Count);

	// Others are others.
	for (int N=0; N<2000; ++N)
	{
		auto Next=All;
		for (const FPick& P : Draw(All,Rolls())) Next[P.Study].bBefore=true;
		for (const FPick& P : Draw(Next,Rolls())) assert(!Next[P.Study].bBefore);
	}
	// Near the end: two left, one of them seen before.
	std::array<FState,Count> Few{};
	Few[4]={.bOpen=true,.bBefore=true};
	Few[9]={.bOpen=true};
	const FList Last=Draw(Few,Rolls());
	assert(Last[0].Study==9 && Last[1].Study==4 && Last[2].Study<0 && Last[0].Why==EWhy::Rest);
	const FList None=Draw(std::array<FState,Count>{},Rolls());
	assert(None[0].Study<0 && None[2].Study<0);
	std::puts("study_rules: ok");
}
