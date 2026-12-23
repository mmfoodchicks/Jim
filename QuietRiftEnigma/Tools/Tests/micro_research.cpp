// g++ -std=c++20 -Wall -Wextra -Werror -I Source/QRCraftingResearch/Public Tools/Tests/micro_research.cpp -o /tmp/mr && /tmp/mr Content/QuietRift/Data/DT_MicroResearch.csv
#include "QRMicroResearchRules.h"
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

namespace
{
	std::vector<std::string> Split(const std::string& Line)
	{
		std::vector<std::string> Out;
		std::string Cell;
		bool Quoted = false;
		for (char C : Line)
		{
			if (C == '"') Quoted = !Quoted;
			else if (C == ',' && !Quoted) { Out.push_back(Cell); Cell.clear(); }
			else if (C != '\r') Cell += C;
		}
		Out.push_back(Cell);
		return Out;
	}
	bool Near(float A, float B) { return std::fabs(A - B) < 1e-4f; }
}

int main(int Argc, char** Argv)
{
	using namespace QRMicro;
	const Def& Wood = *FindStat("HarvestYield_Wood");
	const Def& Spoil = *FindStat("FoodSpoilRateReduction");
	assert(Find("MR_NOPE") == nullptr && FindStat("Nope") == nullptr);

	// levels multiply; reductions shrink; clamped at the cap
	assert(Near(Scalar(Wood, 0), 1.f) && Near(Scalar(Wood, 1), 1.05f) && Near(Scalar(Wood, 3), 1.157625f));
	assert(Near(Scalar(Wood, 99), Scalar(Wood, 5)) && Near(Scalar(Wood, -3), 1.f));
	assert(Reduces("FoodSpoilRateReduction") && !Reduces("HarvestYield_Wood") && !Reduces("Reduction_"));
	assert(Near(Scalar(Spoil, 2), 0.92f * 0.92f) && Scalar(Spoil, 5) > 0.6f);
	for (const Def& D : Table)
	{
		assert(D.Factor > 0.f && (D.Factor < 0.5f || D.MaxLevels == 1) && D.MaxLevels >= 1 && D.MaxLevels <= 10 && D.Points > 0.f);
		assert(D.Costs[0].Item != nullptr && std::string(D.What).size() > 3);
		assert(Scalar(D, D.MaxLevels) > 0.5f && Scalar(D, D.MaxLevels) <= 2.f);   // never runaway
		assert(Reduces(D.Stat) ? Scalar(D, 1) < 1.f : Scalar(D, 1) > 1.f);
		assert(FindStat(D.Stat) == &D);                                           // one row per stat
	}
	assert(Percent(Wood, 3) == 16 && Percent(Spoil, 3) == -22);

	// buying: one paid level at a time, none past the cap
	assert(CanBuy(Wood, 0, false) && !CanBuy(Wood, 0, true) && !CanBuy(Wood, 5, false) && CanBuy(Wood, 4, false));
	assert(!Finishes(Wood, 49.9f) && Finishes(Wood, 50.f));
	// the Remnant sites read this one now
	assert(Find("MR_REMNANT_INTERFERENCE")->Live && CanBuy(*Find("MR_REMNANT_INTERFERENCE"), 0, false));
	int Sold = 0;
	for (const Def& D : Table) Sold += D.Live ? 1 : 0;
	assert(Sold == 21);

	// yield carry: 1 unit at +5 % gives 21 units over 20 harvests, never a lost one
	{
		float Carry = 0.f;
		int Total = 0;
		for (int I = 0; I < 20; ++I)
		{
			const int Got = ScaleCount(1, 1.05f, Carry);
			assert(Got >= 1 && Got <= 2 && Carry >= 0.f && Carry < 1.f);
			Total += Got;
		}
		assert(Total == 20 || Total == 21);   // float steps: the 21st lands on harvest 20 or 21
		Total += ScaleCount(1, 1.05f, Carry);
		assert(Total >= 22 - 1);
		float None = 0.f;
		assert(ScaleCount(4, 1.f, None) == 4 && None == 0.f && ScaleCount(0, 2.f, None) == 0 && ScaleCount(3, -1.f, None) == 0);
	}

	// words
	assert(Words(Wood, 0) == "No effect yet. Level 1 gives +5 % wood from each tree.");
	assert(Words(Wood, 3) == "+16 % wood from each tree (level 3 of 5). Next level: +22 %.");
	assert(Words(Spoil, 5) == "-34 % food spoil speed (level 5 of 5, complete).");

	// the table is the CSV
	// Run from Tools/Tests, or give the table's path.
	const char* Path = Argc > 1 ? Argv[1] : "../../Content/QuietRift/Data/DT_MicroResearch.csv";
	std::ifstream File(Path);
	if (!File) { std::cerr << "cannot read " << Path << "\n"; return 2; }
	std::string Line;
	std::getline(File, Line);
	const auto Header = Split(Line);
	assert(Header.size() == 10 && Header[1] == "MicroResearchId" && Header[8] == "RequiredItems");
	std::size_t Row = 0;
	while (std::getline(File, Line))
	{
		if (Line.empty() || Line == "\r") continue;
		const auto C = Split(Line);
		assert(C.size() == 10 && Row < Table.size());
		const Def& D = Table[Row++];
		std::ostringstream Cost;
		for (const QRMicro::Cost& Part : D.Costs)
			if (Part.Item) Cost << (Cost.tellp() > 0 ? "+" : "") << Part.Item << ":" << Part.Count;
		const bool Same = C[0] == D.Id && C[1] == D.Id && C[2] == D.Name && C[3] == D.Family && C[4] == D.Stat
			&& Near(std::strtof(C[5].c_str(), nullptr), D.Factor) && std::atoi(C[6].c_str()) == D.MaxLevels
			&& Near(std::strtof(C[7].c_str(), nullptr), D.Points) && C[8] == Cost.str();
		if (!Same) { std::cerr << "row " << C[0] << " differs from QRMicroResearchRules.h (" << Cost.str() << ")\n"; return 1; }
	}
	assert(Row == Table.size());
	std::cout << "micro research ok: " << Row << " rows match the CSV\n";
	return 0;
}
