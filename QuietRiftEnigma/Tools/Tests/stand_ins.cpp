// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/stand_ins.cpp -o /tmp/stand_ins && /tmp/stand_ins
// What stands in for what (QRStandInRules.h): the counting, and that no recipe
// of DT_Recipes.csv can count one part twice. Runs from QuietRiftEnigma and
// from Tools/Tests.
#include "../../Source/QRCraftingResearch/Public/QRStandInRules.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

static int Bad = 0;
static void Check(bool bOk, const std::string& What)
{
	if (!bOk) { ++Bad; std::printf("FAIL %s\n", What.c_str()); }
}

static std::ifstream Open(const char* Name)
{
	for (const char* Base : {"Content/QuietRift/Data/", "../../Content/QuietRift/Data/"})
	{
		std::ifstream In(std::string(Base) + Name);
		if (In) return In;
	}
	std::printf("FAIL %s not found\n", Name);
	std::exit(1);
}

// One CSV line into cells, quotes and all.
static std::vector<std::string> Cells(const std::string& Line)
{
	std::vector<std::string> Out(1);
	bool bQuoted = false;
	for (size_t I = 0; I < Line.size(); ++I)
	{
		const char C = Line[I];
		if (C == '"')
		{
			if (bQuoted && I + 1 < Line.size() && Line[I + 1] == '"') { Out.back() += '"'; ++I; }
			else bQuoted = !bQuoted;
		}
		else if (C == ',' && !bQuoted) Out.emplace_back();
		else if (C != '\r') Out.back() += C;
	}
	return Out;
}

int main()
{
	using namespace QRStandIn;
	std::map<std::string, float> Mass;
	{
		std::ifstream In = Open("DT_ItemStats.csv");
		for (std::string Line; std::getline(In, Line);)
		{
			const auto Row = Cells(Line);
			if (Row.size() > 1 && Row[0].rfind("_") != std::string::npos && Row[0] != "ItemId") Mass[Row[0]] = std::strtof(Row[1].c_str(), nullptr);
		}
	}
	std::map<std::string, std::string> ByName;   // recipes may use display names
	{
		std::ifstream In = Open("DT_Items_Master.csv");
		for (std::string Line; std::getline(In, Line);)
		{
			const auto Row = Cells(Line);
			if (Row.size() > 1) ByName[Row[1]] = Row[0];
		}
	}

	std::map<std::string, std::vector<const FRow*>> Of;
	std::set<std::string> Pairs;
	for (const FRow& R : Rows)
	{
		const std::string Name = std::string(R.Uses) + " for " + R.Wants;
		Check(Mass.count(R.Wants) && Mass.count(R.Uses), Name + ": both sides are items");
		Check(R.Take >= 1 && R.For >= 1 && (R.Take == 1 || R.For == 1), Name + ": a plain ratio");
		Check(Pairs.insert(Name).second, Name + ": listed once");
		Check(std::strcmp(R.Wants, R.Uses) != 0, Name + ": not itself");
		// About the same matter: a part never stands for much more than it weighs.
		const float Gives = Mass[R.Uses] * float(R.Take), For = Mass[R.Wants] * float(R.For);
		const bool bLight = std::string(R.Uses) == "MAT_VANE_QUILL";   // a vane needs no weight
		Check(bLight || Gives >= For * .3f, Name + ": weighs too little");
		Check(Gives <= For * 2.7f, Name + ": wastes most of it");
		Of[R.Wants].push_back(&R);
	}

	// Counting.
	const FRow Two{"A", "B", 1, 2}, Half{"A", "B", 2, 1};
	Check(Worth(Two, 3) == 6 && Worth(Half, 5) == 2 && Worth(Two, 0) == 0 && Worth(Two, -1) == 0, "worth");
	Check(Pieces(Two, 3, 9) == 2 && Pieces(Two, 1, 9) == 1 && Pieces(Two, 5, 1) == 1, "one piece for two");
	Check(Pieces(Half, 3, 9) == 6 && Pieces(Half, 3, 5) == 4 && Pieces(Half, 1, 1) == 0, "two pieces for one");
	Check(Pieces(Two, 0, 9) == 0 && Pieces(Two, -2, 9) == 0 && Pieces(Two, 2, 0) == 0, "nothing to take");
	// Whatever is counted as enough is enough when it is taken.
	for (const FRow& R : Rows)
		for (int Have = 0; Have <= 12; ++Have)
			for (int Need = 1; Need <= 12; ++Need)
			{
				const int Took = Pieces(R, Need, Have);
				Check(Took <= Have, "takes what is not there");
				Check((Worth(R, Have) >= Need) == (Worth(R, Took) >= Need), std::string(R.Uses) + ": counted but not taken");
				Check(Took == 0 || Worth(R, Took - R.Take) < Need, std::string(R.Uses) + ": takes one too many");
			}

	// No recipe counts one part twice.
	int Recipes = 0;
	std::ifstream In = Open("DT_Recipes.csv");
	for (std::string Line; std::getline(In, Line);)
	{
		const auto Row = Cells(Line);
		if (Row.size() < 3 || Row[0] == "RecipeId") continue;
		++Recipes;
		std::set<std::string> Named;
		size_t At = 0;
		while (At <= Row[2].size())
		{
			size_t End = Row[2].find(';', At);
			if (End == std::string::npos) End = Row[2].size();
			std::string Part = Row[2].substr(At, End - At);
			At = End + 1;
			while (!Part.empty() && Part.front() == ' ') Part.erase(0, 1);
			const size_t Cross = Part.find_last_of(" ");
			std::string Id = Cross == std::string::npos ? Part : Part.substr(0, Cross);
			const auto Known = ByName.find(Id);
			if (Known != ByName.end()) Id = Known->second;
			std::vector<std::string> Counts{Id};
			for (const FRow* R : Of[Id]) Counts.push_back(R->Uses);
			for (const std::string& One : Counts) Check(Named.insert(One).second, Row[0] + ": counts " + One + " twice");
		}
	}
	Check(Recipes > 250, "read the recipes");

	if (Bad) { std::printf("%d failed\n", Bad); return 1; }
	std::printf("stand-ins ok: %d rows, %d recipes\n", RowCount, Recipes);
	return 0;
}
