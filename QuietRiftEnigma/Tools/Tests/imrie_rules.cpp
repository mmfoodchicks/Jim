// g++ -std=c++20 -Wall -Wextra -Werror -I../../Source/QuietRiftEnigma/Private imrie_rules.cpp -o /tmp/imrie_rules && /tmp/imrie_rules
#include "QRImrieRules.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>

int main()
{
	using namespace QRImrie;
	// A colony that keeps to itself never hears from him.
	Mood M;
	for (int H = 0; H < 2000; ++H) { M.Since += 1; assert(Tick(M, 1, true) == Beat::None); }

	// Post after post: warned, told, and only then do they come.
	M = {};
	M.Since = 500;
	M.Anger = 45;
	assert(Tick(M, 1, true) == Beat::Warn);
	assert(Tick(M, 1, true) == Beat::None);
	M.Anger = 80;
	assert(Tick(M, 1, true) == Beat::Last);
	int Hours = 0;
	while (Tick(M, 1, true) != Beat::Come) { ++Hours; assert(Hours < 30); }
	assert(Hours >= int(NoticeHours) - 1);
	assert(M.Anger < ComesAt && M.Since == 0.0f);
	// Not again before the cooldown, however angry.
	M.Anger = 100;
	for (int H = 0; H < int(CooldownHours) - 1; ++H) { M.Since += 1; M.Anger = 100; assert(Tick(M, 1, true) != Beat::Come); }

	// Nobody to send: he warns, says nothing of a guard he does not have, and
	// the anger is not spent.
	M = {}; M.Since = 500; M.Anger = 90;
	assert(Tick(M, 1, false) == Beat::Warn);
	for (int H = 0; H < 40; ++H) assert(Tick(M, 1, false) == Beat::None);
	assert(M.Anger >= ComesAt);
	assert(Tick(M, 1, true) == Beat::Last);
	Hours = 0;
	while (Tick(M, 1, true) != Beat::Come) { ++Hours; assert(Hours < 30); }

	// Keeping quiet after the last word can still turn it away.
	M = {}; M.Since = 0; M.Anger = 80;
	bool bForgotten = false, bCame = false;
	for (int H = 0; H < 400; ++H)
	{
		const Beat B = Tick(M, 1, true);   // Since stays 0: just raided
		bCame |= B == Beat::Come;
		bForgotten |= B == Beat::Forgotten;
	}
	assert(bForgotten && !bCame && M.Told == 0 && M.Anger < ForgottenAt);
	// A night slept away at once cools no more than it should.
	M = {}; M.Anger = 60; M.Before = 60; M.Told = 1; M.Quiet = 44;
	Tick(M, 8, true);
	assert(M.Anger > 57.9f && M.Anger < 58.1f);

	assert(Guard(75, 1.0f) == GuardLeast && Guard(100, 1.15f) == GuardMost && Guard(75, .85f) == GuardLeast);

	// The studies he counts are real rows.
	std::ifstream File("../../Content/QuietRift/Data/DT_TechNodes.csv");
	std::stringstream All; All << File.rdbuf();
	assert(!All.str().empty());
	for (const char* Id : Studies) assert(All.str().find(std::string(",") + Id + ",") != std::string::npos || All.str().find(std::string("\n") + Id + ",") != std::string::npos);
	std::puts("imrie_rules: ok");
}
