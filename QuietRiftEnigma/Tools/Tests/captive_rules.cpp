// g++ -std=c++20 -Wall -Wextra -Werror -I ../../Source/QuietRiftEnigma/Public captive_rules.cpp -o /tmp/captive && /tmp/captive
#include "QRCaptiveRules.h"
#include <cassert>
#include <cstdio>
#include <string>

static void Words(const char* Text)
{
	const std::string S(Text);
	assert(S.size() > 6 && S.size() < 200);
	for (const char C : S) assert(static_cast<unsigned char>(C) < 128);
}

int main()
{
	using namespace QRCaptive;

	// Nobody gives up in company, unhurt, dead, or with nobody of ours near.
	for (int W = 0; W < int(Who::Count); ++W)
		for (int Tier = 0; Tier < 4; ++Tier)
		{
			assert(!Considers(Who(W), Tier, .1f, false, true) && !Considers(Who(W), Tier, .1f, true, false));
			assert(!Considers(Who(W), Tier, 1.f, true, true) && !Considers(Who(W), Tier, 0.f, true, true));
			assert(Chance(Who(W), Tier) >= 0.f && Chance(Who(W), Tier) <= 1.f);
			if (Tier) { assert(Line(Who(W), Tier) <= Line(Who(W), Tier - 1) && Chance(Who(W), Tier) <= Chance(Who(W), Tier - 1)); }
		}
	assert(!Considers(Who::Raider, 3, .01f, true, true));      // fanatics never
	assert(Considers(Who::Commander, 3, .3f, true, true));     // but who leads may
	assert(Considers(Who::Director, 3, .39f, true, true) && Chance(Who::Director, 3) == 1.f);

	// ── what can be said ──
	for (int W = 0; W < int(Who::Count); ++W)
	{
		assert(Offers(Who(W), State::Leaving, false, false) == 0);
		assert(Offers(Who(W), State::Beaten, false, false) != 0);
		for (int S = 0; S < int(State::Leaving); ++S)
			for (int A = Go; A <= Here; ++A) if (Offers(Who(W), State(S), false, false) & Bit(A)) Words(Label(A, Who(W)));
	}
	assert(Offers(Who::Director, State::Beaten, true, false) & Bit(Terms));
	assert(!(Offers(Who::Commander, State::Beaten, true, false) & Bit(Terms)) && !(Offers(Who::Raider, State::Held, true, true) & Bit(Question)));
	assert(!(Offers(Who::Director, State::Held, false, true) & Bit(Stay)));
	assert(Offers(Who::LockedUp, State::Beaten, false, false) == Bit(Free));

	// ── coming round: a raider in three days, a commander in a week, and he never does ──
	auto Days = [](Who W, bool bSpoken) { float T = StartTrust(W); int D = 0; while (T < WonAt(W) && D < 400) { T += PerDay(W, true, bSpoken); ++D; } return D; };
	assert(Days(Who::Raider, false) >= 2 && Days(Who::Raider, false) <= 4 && Days(Who::Raider, true) < Days(Who::Raider, false));
	assert(Days(Who::Commander, true) >= 4 && Days(Who::Commander, false) <= 9);
	assert(Days(Who::Leader, true) > Days(Who::Commander, true));
	assert(Days(Who::Director, true) == 400);
	assert(PerDay(Who::Raider, false, true) < 0.f);
	for (int W = 0; W < int(Who::Count); ++W)
	{
		assert(EscapeChance(Who(W), 0, 0.f) > EscapeChance(Who(W), 1, 0.f) && EscapeChance(Who(W), 1, 0.f) > EscapeChance(Who(W), 2, 0.f));
		assert(EscapeChance(Who(W), 0, 2000.f) == 0.f);
	}
	// Two guards keep a prisoner for as long as it takes, mostly.
	float Kept = 1.f;
	for (int D = 0; D < Days(Who::Commander, false); ++D) Kept *= 1.f - EscapeChance(Who::Commander, 2, 0.f);
	assert(Kept > .8f);

	assert(TalkChance(Who::Commander, 0.f) > TalkChance(Who::Guard, 0.f) && TalkChance(Who::Leader, 100.f) <= .95f);
	assert(KnowsTheWay(Who::Guard, true) && !KnowsTheWay(Who::Raider, false) && KnowsTheWay(Who::Leader, false));
	for (unsigned R = 0; R < 20; ++R) assert(Penned(R) >= 1 && Penned(R) <= 2);

	// ── words ──
	for (int W = 0; W < int(Who::Count); ++W)
	{
		Words(Name(Who(W)));
		for (int S = 0; S < 3; ++S) Words(Opening(Who(W), State(S)));
	}
	for (const char* Line : Nothing) Words(Line);
	for (const char* Line : Something) Words(Line);
	for (const char* Line : DirectorSays) Words(Line);
	static_assert(sizeof(Something) / sizeof(Something[0]) == MostLeads);
	std::puts("captive_rules: ok");
}
