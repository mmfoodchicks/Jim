#include "../../Source/QuietRiftEnigma/Public/Wildlife/QRButcherRules.h"
#include <cassert>
#include <cstdio>
using namespace QRButcher;

struct FItem { const char* Id; int Qty; double Kg; };

// Works a whole body the way AQRCarcassBody does and returns what came off.
static double Work(const FItem* Items, int Count, double MassKg, bool bKnife, int& OutStrokes, int& OutFine)
{
	int Left[8];
	for (int I = 0; I < Count; ++I) Left[I] = Items[I].Qty;
	double Kg = 0.0;
	OutStrokes = 0;
	OutFine = 0;
	for (int CutsLeft = Cuts(MassKg); CutsLeft > 0; --CutsLeft, ++OutStrokes)
	{
		for (int I = 0; I < Count; ++I)
		{
			const EPart P = PartOf(Items[I].Id);
			const int Take = Share(Left[I], CutsLeft, P == EPart::Bone);
			Left[I] -= Take;                       // a rough cut wastes the fine share
			if (P == EPart::Fine && !bKnife) continue;
			if (P == EPart::Fine) OutFine += Take;
			Kg += Take * Items[I].Kg;
		}
	}
	for (int I = 0; I < Count; ++I) assert(Left[I] == 0);   // nothing is stranded on the body
	return Kg;
}

int main()
{
	assert(PartOf("FOD_BOAR_MEAT") == EPart::Meat && PartOf("FOD_GRAZER_MEAT_LARGE") == EPart::Meat);
	assert(PartOf("MAT_BOAR_HIDE") == EPart::Fine && PartOf("MAT_SINEW_STRAND") == EPart::Fine);
	assert(PartOf("MAT_PREDATOR_GLAND") == EPart::Fine && PartOf("MAT_THORN_QUILL") == EPart::Fine);
	assert(PartOf("MAT_BONE_LARGE") == EPart::Bone && PartOf("MAT_PILLAR_BONE") == EPart::Bone);
	assert(PartOf("MAT_FERRIC_ANTLER") == EPart::Bone && PartOf("MAT_BOAR_TUSK") == EPart::Bone);
	assert(PartOf("MAT_CERAMIC_PLATE") == EPart::Bone && PartOf(nullptr) == EPart::Fine);

	assert(Cuts(20) == 2 && Cuts(90) == 4 && Cuts(400) == 10 && Cuts(5000) == 12 && Cuts(-3) == 2);
	assert(HandTears(60) == 1 && HandTears(400) == 2);

	// Shares always add up to the whole, early parts first, bone last.
	for (int Total = 0; Total <= 40; ++Total)
		for (int N = 1; N <= 12; ++N)
			for (int Late = 0; Late < 2; ++Late)
			{
				int Left = Total, First = -1, Last = 0;
				for (int C = N; C > 0; --C)
				{
					const int T = Share(Left, C, Late != 0);
					assert(T >= 0 && T <= Left);
					if (First < 0) First = T;
					Last = T;
					Left -= T;
				}
				assert(Left == 0);
				if (Total > 0 && !Late) assert(First > 0);
				if (Total > 0 && Late) assert(Last > 0);
			}
	assert(Share(1, 5, false) == 1 && Share(1, 5, true) == 0 && Share(7, 1, true) == 7);
	assert(Spoil(6, 2) == 4 && Spoil(6, 9) == 0 && Spoil(6, -1) == 6);

	// Weights from Content/QuietRift/Data/DT_ItemStats.csv, top of each
	// species' death table. Carry limit 38 kg.
	const FItem Boar[] = { {"FOD_BOAR_MEAT", 6, 1.0}, {"MAT_BOAR_HIDE", 2, 2.0}, {"MAT_RAW_HIDE", 2, 1.8},
		{"MAT_BOAR_TUSK", 2, 0.3}, {"FOD_RAW_MEAT", 2, 1.0}, {"MAT_SINEW_STRAND", 2, 0.1}, {"MAT_BONE_MEDIUM", 2, 0.5} };
	const FItem Hauler[] = { {"FOD_HAULER_MEAT_LARGE", 16, 2.0}, {"MAT_PILLAR_BONE", 8, 2.5}, {"MAT_HAULER_HIDE_HEAVY", 4, 5.0} };
	const FItem Runner[] = { {"FOD_RUNNER_MEAT", 2, 1.0}, {"MAT_RUNNER_HIDE", 1, 1.2}, {"FOD_RAW_MEAT", 1, 1.0} };

	int Strokes = 0, Fine = 0;
	const double BoarKg = Work(Boar, 7, 90.0, true, Strokes, Fine);
	assert(Strokes == 4 && BoarKg < 38.0 && Fine == 6);           // one trip
	const double BoarAxe = Work(Boar, 7, 90.0, false, Strokes, Fine);
	assert(Fine == 0 && BoarAxe < BoarKg && BoarAxe >= 8.0);      // meat and bone, no hide

	const double HaulerKg = Work(Hauler, 3, 900.0, true, Strokes, Fine);
	assert(Strokes == 12 && HaulerKg > 38.0 && HaulerKg < 3 * 38.0);   // two or three loads
	const double RunnerKg = Work(Runner, 3, 25.0, true, Strokes, Fine);
	assert(Strokes == 2 && RunnerKg >= 3.0 && RunnerKg < 6.0);         // a first meal off a flake

	std::printf("boar %.1f kg (axe %.1f), hauler %.1f kg, runner %.1f kg\n", BoarKg, BoarAxe, HaulerKg, RunnerKg);
	std::puts("butcher_rules passed");
	return 0;
}
