// g++ -std=c++20 -Wall -Wextra -Werror -I Source/QRLogistics/Public Tools/Tests/upkeep_rules.cpp -o /tmp/up && /tmp/up
#include "QRUpkeepRules.h"
#include <cassert>
#include <iostream>
#include <random>

int main()
{
	using namespace QRUpkeep;
	auto Near = [](float A, float B, float E = 1e-3f) { return std::fabs(A - B) < E; };

	// Every piece of the grid wears, and every bench that can run on power.
	for (const QRPower::Piece& P : QRPower::Pieces) assert(PieceADay(P.What) > 0.f);
	for (const char* Tag : {"Station.Grinder", "Station.MachineBench", "Station.ArmoryBench", "Station.ElectronicsBench",
		"Station.ChemBench", "Station.PolymerVat", "Station.RemnantPrinter", "Station.Workbench", "Station.Sawbench",
		"Station.Cookfire", "Station.Kiln", "Station.AnvilForge", "Station.ResearchBench"})
		assert((BenchADay(Tag) > 0.f) == (QRPower::StationNeed(Tag) != QRPower::Need::None));
	assert(Near(BenchADay("Station.RemnantPrinter") / BenchADay("Station.MachineBench"), .35f / .15f));

	// Wear: a full day, a day at rest, a storm, the ends of the scale.
	assert(Near(After(0.f, 5.f, 24.f, true), 5.f) && Near(After(0.f, 5.f, 24.f, false), 1.f));
	assert(Near(After(10.f, 3.f, 12.f, true, StormTimes), 14.5f));
	assert(After(99.f, 6.f, 48.f, true) == 100.f && After(5.f, 5.f, -3.f, true) == 5.f);

	// The chance: none while it is fresh, the book's slope, the book's ceiling.
	assert(ADayChance(0.f) == 0.f && ADayChance(Harmless) == 0.f);
	assert(Near(ADayChance(75.f), .2f) && Near(ADayChance(100.f), .3f) && ADayChance(100.f) <= WorstChance);
	// Cut into pieces it stays the same day.
	float Holds = 1.f;
	for (int I = 0; I < 600; ++I) Holds *= 1.f - ChanceIn(75.f, 24.f / 600.f);
	assert(Near(1.f - Holds, .2f, 2e-3f));

	// Sources: full until half worn, half at the end.
	assert(Gives(0.f) == 1.f && Gives(TiredAt) == 1.f && Near(Gives(75.f), .75f) && Near(Gives(100.f), .5f));

	// A service brings a worn one back under the harmless line, whatever it was.
	for (int W = 0; W <= 100; ++W) assert(AfterRepair(float(W)) < Harmless);
	assert(Parts(false, true) == 1 && Parts(true, false) == 2 && Parts(true, true) == 3);

	// Days until the first stop of a generator that always runs and is never
	// looked after; and how often one stops that is serviced when it is due.
	std::mt19937 Rand(7);
	std::uniform_real_distribution<float> Dice(0.f, 1.f);
	double Sum = 0.;
	int Early = 0, Kept = 0;
	const int Runs = 4000;
	for (int R = 0; R < Runs; ++R)
	{
		float Wear = 0.f;
		int Day = 0;
		for (;; ++Day)
		{
			if (Dice(Rand) < ADayChance(Wear)) break;
			Wear = After(Wear, 5.f, 24.f, true);
		}
		Sum += Day;
		Early += Day < 6;
		Wear = 0.f;
		for (int D = 0; D < 30; ++D)
		{
			if (Dice(Rand) < ADayChance(Wear)) { ++Kept; Wear = AfterRepair(Wear); }
			Wear = After(Wear, 5.f, 24.f, true);
			if (Wear >= CrewServiceAt) Wear = AfterRepair(Wear);
		}
	}
	const double Mean = Sum / Runs, PerMonth = double(Kept) / Runs;
	assert(Early == 0 && Mean > 8. && Mean < 16.);
	assert(PerMonth < .7);
	std::cout << "upkeep ok: a generator left alone stops after " << Mean << " days, one an engineer looks after "
		<< PerMonth << " times in 30 days\n";
}
