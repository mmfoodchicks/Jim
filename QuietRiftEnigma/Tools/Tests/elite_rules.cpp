// g++ -std=c++20 -O2 -Wall -Wextra -Werror Tools/Tests/elite_rules.cpp -o /tmp/elite_rules && /tmp/elite_rules
#include "../../Source/QuietRiftEnigma/Public/Wildlife/QREliteRules.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
using namespace QRElites;

int main()
{
	// Encyclopedia 7.4: names and depths.
	const struct { const char* Id; double Depth; } Bible[] = {
		{ "ANI_PILLARBACK_TITAN", .75 }, { "PRD_SUTURE_WISP_PRIME", .70 }, { "PRD_VANE_RIPPERS_GALEPACK", .65 },
		{ "PRD_TRENCH_DIGGERS_SAPPER", .80 }, { "ANI_RIDGE_COURSER_STORMLINE", .75 }, { "ANI_VAULTBACK_DRAY_BASTION", .80 } };
	assert(Count == 6);
	std::set<std::string> Parents;
	for (int I = 0; I < Count; ++I)
	{
		assert(std::strcmp(Kinds[I].Elite, Bible[I].Id) == 0 && Kinds[I].MinDepth == Bible[I].Depth);
		// The elite is named after its parent (Pillarback Titan breaks the rule).
		assert(I == 0 || std::strncmp(Kinds[I].Elite, Kinds[I].Parent, std::strlen(Kinds[I].Parent)) == 0);
		assert(Parents.insert(Kinds[I].Parent).second && Kinds[I].MinGroup >= 1 && Kinds[I].MaxGroup >= Kinds[I].MinGroup);
	}

	// None outside its depth, an eighth where it begins, more further in.
	assert(Share(.64, .65) == 0 && Share(0, .7) == 0);
	assert(Share(.65, .65) == .12 && Share(1, .65) > .299 && Share(1.5, .65) <= .3001 && Share(.9, .65) > Share(.7, .65));

	// The dice agree with the share, are the same on every visit, and a group
	// has a size the bible allows.
	for (const FKind& K : Kinds)
	{
		int Seen = 0, All = 0;
		std::set<int> Sizes;
		for (int X = -60; X < 60; ++X)
			for (int Y = -60; Y < 60; ++Y)
				for (int S = 0; S < QRFaunaCells::Slots; ++S, ++All)
				{
					const bool bIs = Rolls(41, X, Y, S, .95, K.MinDepth);
					assert(bIs == Rolls(41, X, Y, S, .95, K.MinDepth) && !Rolls(41, X, Y, S, K.MinDepth - .01, K.MinDepth));
					Seen += bIs;
					const int N = Size(41, X, Y, S, K);
					assert(N >= K.MinGroup && N <= K.MaxGroup);
					Sizes.insert(N);
				}
		assert(std::fabs(double(Seen) / All - Share(.95, K.MinDepth)) < .01);
		assert(int(Sizes.size()) == K.MaxGroup - K.MinGroup + 1);
	}

	// The stamp: full underfoot, a quarter at the edge, nothing beyond.
	assert(StompShare(0, 700) == 1 && StompShare(-50, 700) == 1 && StompShare(700, 700) == 0 && StompShare(5, 0) == 0);
	assert(StompShare(699, 700) > .24 && StompShare(699, 700) < .26 && StompShare(350, 700) > StompShare(500, 700));

	// The Gale Pack splits in two equal wings; an ordinary pack keeps a third in front.
	int Left = 0, Right = 0, Front = 0;
	for (int M = 0; M < 12; ++M) { const int W = Wing(M, true); Left += W < 0; Right += W > 0; assert(W != 0); }
	assert(Left == 6 && Right == 6);
	Left = Right = 0;
	for (int M = 0; M < 9; ++M) { const int W = Wing(M, false); Left += W < 0; Right += W > 0; Front += W == 0; }
	assert(Left == 3 && Right == 3 && Front == 3);

	// The two wings end on opposite sides of the prey, both beside it.
	double LX, LY, RX, RY;
	FlankPoint(2000, 0, 0, 0, -1, LX, LY);
	FlankPoint(2000, 0, 0, 0, 1, RX, RY);
	assert(LY < -650 && RY > 650 && std::fabs(LX - RX) < 1 && LX > 0 && LX < 200);
	FlankPoint(2000, 0, 50, 60, 0, LX, LY);
	assert(LX == 50 && LY == 60);
	FlankPoint(50, 60, 50, 60, 1, LX, LY);   // standing on it: no direction to go round
	assert(LX == 50 && LY == 60);

	// Beside and behind count, in front does not.
	assert(!FromBehind(1, 0, 5, 0) && FromBehind(1, 0, 0, 3) && FromBehind(1, 0, -9, 1) && !FromBehind(0, 0, 1, 0));

	assert(PrimeBind.RangeCm > Bind.RangeCm && PrimeBind.Seconds < PrimeBind.EverySec && Bind.Seconds < Bind.EverySec);

	// One encounter, one chance, however many there are.
	for (int N : { 1, 2, 3, 6, 12 })
	{
		const double All = 1.0 - std::pow(1.0 - TokenChance(N), N);
		assert(std::fabs(All - .14) < 1e-9);
	}
	std::printf("elite rules ok: %d kinds, %.0f%% to %.0f%% of their parents' groups\n", Count,
		100 * Share(Kinds[0].MinDepth, Kinds[0].MinDepth), 100 * Share(1, Kinds[0].MinDepth));
}
