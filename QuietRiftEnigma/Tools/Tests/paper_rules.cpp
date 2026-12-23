// g++ -std=c++20 -Wall -Wextra -Werror -ISource/QuietRiftEnigma/Public Tools/Tests/paper_rules.cpp -o /tmp/paper_rules && /tmp/paper_rules
#include "QRPaperRules.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
using namespace QRPaper;

int main()
{
	std::set<std::string> Ids, Titles;
	int Kinds[16] = {};
	for (int I = 0; I < Count; ++I)
	{
		const FPaper& One = Table[I];
		const std::string Words = One.Words;
		assert(std::string(One.Id).rfind("PAPER_", 0) == 0);
		assert(Ids.insert(One.Id).second && Titles.insert(One.Title).second);
		assert(Find(One.Id) == I);
		assert(*One.By && Words.size() > 60 && Words.size() < 900);
		assert(Words.front() != '|' && Words.back() != '|' && Words.find("||") == std::string::npos);
		// The font and the console take plain letters only.
		for (const char* Text : {One.Title, One.By, One.Words})
			for (const char* C = Text; *C; ++C) assert(static_cast<unsigned char>(*C) >= 32 && static_cast<unsigned char>(*C) < 127);
		// Never where the capital is, and never the Final Clan.
		for (const char* No : {"Obscura", "Final Clan", "Finalclan"}) assert(!Mentions(One.Words, No) && !Mentions(One.Title, No));
		++Kinds[int(One.Place)];
	}
	for (int Kind = 0; Kind < 16; ++Kind) assert(Kinds[Kind] > 0);

	// Every paper lies somewhere as long as its kind of place exists.
	for (int Places = 1; Places < 12; ++Places)
		for (int I = 0; I < Count; ++I) { const int At = DealtTo(I, Places); assert(At >= 0 && At < Places); }
	assert(DealtTo(0, 0) == -1);
	assert(NumberOf(Find("PAPER_LETTER")) == 0 && NumberOf(Find("PAPER_LINA")) == 1);
	assert(DealtTo(Find("PAPER_LINA"), 1) == 0 && DealtTo(Find("PAPER_LINA"), 2) == 1);
	assert(TakenInBeyondCm > LaidWithinCm * 1.3);

	std::set<std::string> Pages;
	for (const FFact& One : Facts)
	{
		assert(Pages.insert(One.Id).second && std::strlen(One.Words) > 80);
		for (const char* C = One.Words; *C; ++C) assert(static_cast<unsigned char>(*C) >= 32 && static_cast<unsigned char>(*C) < 127);
	}
	assert(FindFact(DirectorPage) >= 0 && FindFact("CDX_LORE_MERIDIAN") == 0 && FindFact("PAPER_LINA") == -1);
	assert(IsFromDirector(Find("PAPER_ORDER_RING")) && !IsFromDirector(Find("PAPER_MANIFEST")) && !IsFromDirector(Find("PAPER_GUARD")));
	std::printf("paper rules ok (%d papers, %d pages)\n", Count, FactCount);
}
