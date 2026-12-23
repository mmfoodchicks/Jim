// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/reach_rules.cpp -o /tmp/reach_rules && /tmp/reach_rules
#include "../../Source/QRItems/Public/QRReachRules.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
using namespace QRReach;

int main()
{
	// Every pack in the game takes 2 to 3 seconds, a bigger one longer.
	std::ifstream In("Content/QuietRift/Data/DT_ItemStats.csv");
	if (!In) In.open("../../Content/QuietRift/Data/DT_ItemStats.csv");
	assert(In);
	std::string Line;
	std::getline(In, Line);
	int Packs = 0, Smallest = 1000, Largest = 0;
	while (std::getline(In, Line))
	{
		std::vector<std::string> C;
		std::stringstream Row(Line);
		for (std::string Cell; std::getline(Row, Cell, ',');) C.push_back(Cell);
		if (C.size() < 11 || C[8] != "Backpack") continue;
		const int Cells = std::stoi(C[9]) * std::stoi(C[10]);
		assert(Seconds(Cells) >= 2.0 && Seconds(Cells) <= 3.0);
		Smallest = std::min(Smallest, Cells);
		Largest = std::max(Largest, Cells);
		++Packs;
	}
	assert(Packs >= 8 && Smallest == SmallPackCells && Largest == LargePackCells);
	assert(Seconds(0) == 2.0 && Seconds(500) == 3.0 && Seconds(36) > Seconds(16));

	// Nothing near: no wait at all.
	assert(!Hurry(FNear{}));
	FNear N;
	N.SinceBlow = 3.0;       assert(Hurry(N));
	N.SinceBlow = 11.0;      assert(!Hurry(N));
	N.RaiderCm = 5000.0;     assert(Hurry(N));
	N.RaiderCm = 9000.0;     assert(!Hurry(N));
	N.BeastCm = 0.0;         assert(Hurry(N));
	N.BeastCm = 4100.0;      assert(!Hurry(N));

	assert(Share(0.0, 0.0, 5.0) < 0.0f && Share(10.0, 2.0, 9.0) == 0.0f && Share(10.0, 2.0, 13.0) == 1.0f);
	assert(std::fabs(Share(10.0, 2.0, 11.0) - 0.5f) < 1e-6f);
	std::puts("reach rules ok");
}
