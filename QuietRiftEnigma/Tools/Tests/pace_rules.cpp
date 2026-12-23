// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/pace_rules.cpp -o /tmp/pace_rules && /tmp/pace_rules
#include "../../Source/QRSurvival/Public/QRPaceRules.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <deque>
using namespace QRPace;

namespace
{
	const std::uint8_t Full = Pack(1.0f);

	struct FResult { double Apart = 0.0, Overruled = 0.0; int Told = 0; bool bRunsAtEnd = false; };

	// A guest and a host with Lag seconds one way. Facts change on the host first
	// and reach the guest Lag later. WantsRun, MayRun and Share are functions of
	// time. Moves carry the pace they were made at, and arrive in order.
	template <typename FWant, typename FMay, typename FShareAt>
	FResult Play(double Seconds, double Lag, FWant Wants, FMay MayRun, FShareAt ShareAt, bool bGuestIgnoresFacts = false)
	{
		struct FMail { double At; FPace What; };
		std::deque<FMail> Up, Down;
		FJudge Host;
		FWalker Guest;
		std::deque<FMail> Moves;      // the pace each of the guest's moves was made at
		FResult Out;
		const double Step = 1.0 / 60.0;
		for (double T = 0.0; T < Seconds; T += Step)
		{
			while (!Down.empty() && Down.front().At <= T) { Guest.Overruled(Down.front().What, T); Down.pop_front(); }
			const bool bMay = bGuestIgnoresFacts || MayRun(T - Lag);
			FPace Mine{Wants(T) && bMay && Guest.MayRun(T), Pack(bGuestIgnoresFacts ? 1.0f : ShareAt(T - Lag))};
			bool bSay = false;
			Mine = Guest.Settle(Mine, T, bSay);
			if (bSay) Up.push_back({T + Lag, Mine});
			Moves.push_back({T + Lag, Mine});
			while (!Up.empty() && Up.front().At <= T) { Host.Hear(Up.front().What); Up.pop_front(); }
			bool bTell = false;
			const FPace There = Host.Settle({MayRun(T), Pack(ShareAt(T))}, T, bTell);
			if (bTell) { Down.push_back({T + Lag, There}); ++Out.Told; }
			while (!Moves.empty() && Moves.front().At <= T)
			{
				if (!(Moves.front().What == There)) Out.Apart += Step;
				Moves.pop_front();
			}
			Out.bRunsAtEnd = There.bRuns;
		}
		return Out;
	}
}

int main()
{
	assert(Full == 200 && Unpack(Full) == 1.0f && Pack(-3.0f) == 0 && Pack(9.0f) == 250);
	for (int S = 0; S <= 250; ++S) assert(Pack(Unpack(std::uint8_t(S))) == S);

	const auto Always = [](double) { return true; };
	const auto Whole = [](double) { return 1.0f; };
	for (const double Lag : {0.02, 0.08, 0.2})
	{
		// Shift down and up again: never apart.
		FResult R = Play(20.0, Lag, [](double T) { return std::fmod(T, 3.0) < 1.7; }, Always, Whole);
		assert(R.Apart < 1e-6 && R.Told == 0);

		// A heavy thing goes into the pack at 5 s: the host knows first. Nobody is
		// pulled back, and nobody has to be told.
		R = Play(12.0, Lag, Always, [](double T) { return T < 5.0; }, [](double T) { return T < 5.0 ? 1.0f : 0.8f; });
		assert(R.Apart < 1e-6 && R.Told == 0 && !R.bRunsAtEnd);

		// Too tired for a moment only: runs on afterwards.
		R = Play(12.0, Lag, Always, [](double T) { return T < 5.0 || T > 5.3; }, Whole);
		assert(R.Apart < 1e-6 && R.bRunsAtEnd);
	}
	// A machine that does not know, or does not care: the host has the last word,
	// and it settles there instead of pulling the other back for ever.
	const FResult R = Play(30.0, 0.08, Always, [](double T) { return T < 5.0; }, [](double T) { return T < 5.0 ? 1.0f : 0.8f; }, true);
	assert(R.Told > 0 && R.Told <= 26);
	assert(R.Apart < 30.0 * 0.45);

	// Before the first word the host goes by its own numbers.
	FJudge Fresh;
	bool bTell = true;
	assert(Fresh.Settle({false, Pack(0.5f)}, 0.0, bTell) == (FPace{false, Pack(0.5f)}) && !bTell);
	assert(Fresh.Settle({true, Full}, 0.5, bTell) == (FPace{false, Full}) && !bTell);   // nobody has said "run"
	// A guest may always be slower than allowed.
	Fresh.Hear({false, Pack(0.4f)});
	assert(Fresh.Settle({true, Full}, 1.0, bTell) == (FPace{false, Pack(0.4f)}) && !bTell);
	std::puts("pace rules ok");
}
