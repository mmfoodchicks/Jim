// g++ -std=c++20 -Wall -Wextra -Werror -I ../../Source/QuietRiftEnigma/Public trade_rules.cpp -o /tmp/trade && /tmp/trade
//
// What the numbers must hold on their own. Whether a recipe turns into money
// at one camp needs the data tables: test_trade_values.py asks this program
// for them ("--values" and "--goods") and walks every recipe.
#include "QRTradeRules.h"
#include <cassert>
#include <iostream>
#include <set>
#include <string>

using namespace QRTrade;

static int Values()
{
	// id <tab> grade, one item per line in; id <tab> worth <tab> appetite out
	std::string Line;
	while (std::getline(std::cin, Line))
	{
		const size_t Tab = Line.find('\t');
		const std::string Id = Line.substr(0, Tab), Grade = Tab == std::string::npos ? "" : Line.substr(Tab + 1);
		const int W = Worth(Id.c_str(), Grade.c_str());
		std::cout << Id << '\t' << W << '\t' << Appetite(W);
		for (bool bAllied : { false, true })
			std::cout << '\t' << FinalPrice(W, 1.f, Asks(bAllied)) << '\t' << FinalPrice(W, 1.f, Gives(bAllied));
		std::cout << '\n';
	}
	return 0;
}

static int List()
{
	for (const Good& G : Goods) std::cout << int(G.Who) << '\t' << G.Id << '\t' << G.Least << '\t' << G.Most << '\t' << int(G.Of) << '\n';
	return 0;
}

int main(int Count, char** Words)
{
	if (Count > 1 && std::string(Words[1]) == "--values") return Values();
	if (Count > 1 && std::string(Words[1]) == "--goods")  return List();

	// ── the documents' formula ──
	assert(FinalPrice(100, 1.f, 1.f) == 100 && FinalPrice(100, 0.f, 1.f) == 25 && FinalPrice(100, .5f, 1.f) == 63);
	assert(Condition(-1.f, 0.f) == 1.f && Condition(50.f, 200.f) == .25f && Condition(300.f, 200.f) == 1.f);

	// ── values ──
	assert(Worth("EQP_HATCHET_T1", "Tier 1   *   Common") == 65);              // documented
	assert(Worth("FOD_RATION_BAR", "") == 4);                                  // ours, by the meal
	assert(Worth("WPN_CARBINE", "Tier 3   *   Uncommon") == 219);              // class, tier and rarity
	assert(Worth("WPN_CARBINE", "Tier 3") == 190 && Worth("MED_BANDAGE", "Tier 0   *   Common") == 5);
	assert(Worth("ARM_BLACKGLASS_HELM", "") == 130 && Worth("ARM_FERRIC_HELM", "") == 70);
	assert(Worth("WPN_SPARKSTONE_AXE", "") == 110 && Worth("WPN_STONE_AXE", "") == 14);
	assert(Worth("EQP_HATCHET_T3", "") == 220 && Worth("MAT_REED_FIBER", "") == 2);
	assert(Worth("ATT_8X_SCOPE", "Tier 3   *   Epic") == 320 && Worth("AMO_SNIPER", "Tier 3   *   Epic") == 16);
	for (const char* Id : { "REF_FORGE_DIE_SET", "LDR_PROOF_TOKEN", "KIT_X", "PLACE_X", "TOL_MED_KEY", "", "NOPE" })
		assert(Worth(Id, "Tier 6   *   Remnant") == 0);
	std::set<std::string> Seen;
	for (const Known& K : Documented) assert(K.Worth > 0 && Seen.insert(K.Id).second);
	for (const Known& K : Ours)       assert(K.Worth > 0 && Seen.insert(K.Id).second);
	for (const ClassRow& C : Classes) for (int T = 1; T < 7; ++T) assert(C.Worth[T] > C.Worth[T - 1]);

	// ── prices ──
	for (int W = 1; W <= 1200; ++W)
		for (bool bAllied : { false, true })
			for (float C : { 0.f, .3f, .8f, 1.f })
				assert(FinalPrice(W, C, Gives(bAllied)) <= FinalPrice(W, C, Asks(bAllied)));   // never cheaper back
	assert(Asks(true) < Asks(false) && Gives(true) > Gives(false));
	assert(Fair(10, 10) && !Fair(9, 10) && !Fair(50, 0));
	assert(Appetite(1) == 40 && Appetite(4) == 15 && Appetite(60) == 1 && Appetite(900) == 1 && Appetite(0) == 0);
	assert(TradeTrust(40, 0.f) == 1.f && TradeTrust(4000, 0.f) == TradeTrustPerDay && TradeTrust(4000, 2.f) == 1.f && TradeTrust(9, 3.f) == 0.f);

	// ── the shelf ──
	for (int K = 0; K < int(QRCamp::Kind::Count); ++K)
	{
		int Rows = 0;
		for (const Good& G : Goods)
		{
			if (int(G.Who) != K) continue;
			++Rows;
			assert(G.Least >= 1 && G.Most >= G.Least && !Refused(G.Id));
			// what comes out of a store must also go back into it
			assert((QRCamp::Helps(G.Id, 400.f, 0).Days > 0.f && G.Of != QRCamp::Stores)
				== (G.Of != QRCamp::Stores) && (G.Of == QRCamp::Stores || QRCamp::Helps(G.Id, 400.f, 0).To == G.Of));
		}
		assert(QRCamp::Talks(QRCamp::Kind(K)) ? Rows >= 14 : Rows == 0);
		if (!Rows) continue;
		int Same = 0;
		for (unsigned Seed = 1; Seed < 30; ++Seed)
		{
			std::set<int> Yesterday;
			for (int Day = 1; Day < 60; ++Day)
			{
				std::set<int> Out;
				for (int R = 0; R < GoodsCount; ++R)
				{
					if (int(Goods[R].Who) != K) continue;
					const int N = OutToday(R, Seed * 7919u, Day);
					assert(N == 0 || (N >= Goods[R].Least && N <= Goods[R].Most));
					assert(N == OutToday(R, Seed * 7919u, Day));
					if (N) Out.insert(R);
				}
				assert(Out.size() >= 3);
				Same += Out == Yesterday;
				Yesterday = Out;
			}
		}
		assert(Same < 5);
	}
	std::cout << "trade rules ok\n";
}
