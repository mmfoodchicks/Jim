// g++ -std=c++20 -Wall -Wextra -Werror -I../../Source/QuietRiftEnigma/Private difficulty_rules.cpp -o /tmp/difficulty_rules && /tmp/difficulty_rules
#include "QRDifficultyRules.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

int main()
{
	using namespace QRDifficulty;
	assert(std::fabs(Threat(Easy) - .85f) < 1e-6f && Threat(Normal) == 1.0f && std::fabs(Threat(Hard) - 1.15f) < 1e-6f);
	// An old file, or nonsense, is Normal.
	assert(Clean(-3) == Normal && Clean(9) == Normal && FromName("") == Normal && FromName(nullptr) == Normal && FromName("x") == Normal);
	int L = Normal;
	for (int I = 0; I < 3; ++I) { assert(FromName(Name(L)) == L); L = Next(L); }
	assert(L == Normal);
	for (int I = 0; I < Levels; ++I)
	{
		// What is certain or impossible stays so, the rest keeps inside 0..1.
		assert(LootChance(1.0f, I) == 1.0f && LootChance(0.0f, I) == 0.0f);
		for (float C = .05f; C < 1.0f; C += .05f) assert(LootChance(C, I) > 0.0f && LootChance(C, I) < 1.0f);
		assert(std::strlen(Means(I)) > 0);
	}
	assert(LootChance(.5f, Easy) > .5f && LootChance(.5f, Normal) == .5f && LootChance(.5f, Hard) < .5f);
	assert(RaidGap(Hard) < 1.0f && RaidGap(Easy) > 1.0f);
	std::puts("difficulty_rules: ok");
}
