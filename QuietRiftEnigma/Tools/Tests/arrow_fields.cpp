// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/arrow_fields.cpp -o /tmp/arrow_fields && /tmp/arrow_fields
#include "../../Source/QRCombatThreat/Public/QRArrowFieldRules.h"
#include <cassert>
#include <cstdio>
using namespace QRField;

static bool Near(double A, double B, double By = 0.01) { return std::abs(A - B) <= By; }

int main()
{
	// Smoke: nothing is hidden while it fills out or thins, storms cut it short.
	assert(!SmokeThick(0.0f, 1.0f) && !SmokeThick(1.9f, 1.0f) && SmokeThick(2.0f, 1.0f) && SmokeThick(17.9f, 1.0f));
	assert(!SmokeThick(18.1f, 1.0f) && !SmokeThick(11.0f, 0.5f) && SmokeThick(9.0f, 0.5f));
	assert(Near(SmokeSeconds(1.0f), 24.0) && Near(SmokeSeconds(0.5f), 13.0));
	assert(SmokeRadius(0.0f) == 0.0f && SmokeRadius(0.5f) < SmokeRadius(1.5f) && SmokeRadius(2.0f) == SmokeCm && SmokeRadius(30.0f) == SmokeCm);

	// The way through a ball.
	const FPoint C{0.0, 0.0, 0.0};
	assert(Near(Inside({-1000, 0, 0}, {1000, 0, 0}, C, 450), 900.0));          // straight through
	assert(Near(Inside({-1000, 0, 0}, {0, 0, 0}, C, 450), 450.0));             // to somebody in the middle
	assert(Near(Inside({0, 0, 0}, {300, 0, 0}, C, 450), 300.0));               // both inside
	assert(Inside({-1000, 460, 0}, {1000, 460, 0}, C, 450) == 0.0);            // past it
	assert(Inside({-1000, 0, 0}, {-500, 0, 0}, C, 450) == 0.0);                // short of it
	assert(Inside({500, 0, 0}, {1000, 0, 0}, C, 450) == 0.0);                  // beyond it
	assert(Inside({0, 0, 0}, {0, 0, 0}, C, 450) == 0.0);
	// A graze does not hide, two metres in does.
	assert(Inside({-1000, 445, 0}, {1000, 445, 0}, C, 450) < SmokeHidesCm);
	assert(Inside({-1000, 0, 0}, {-250, 0, 0}, C, 450) >= SmokeHidesCm);
	// The cloud is wider than the reach at which it is no use.
	assert(SmokeCm > SmokeTouchCm && SmokeLose < SmokeStand);

	// EMP: dark, then immune, then it takes again.
	std::vector<FSurge> S;
	const FPoint Lamp{0, 0, 0}, Far{0, 700, 0}, Edge{0, 0, 600};
	assert(DarkUntil(S, Lamp) < 0.0);
	S.push_back({{0, 0, 0}, 100.0});
	assert(Near(DarkUntil(S, Lamp), 115.0) && Near(DarkUntil(S, Edge), 115.0) && DarkUntil(S, Far) < 0.0);
	S.push_back({{0, 100, 0}, 110.0});                   // while it is dark: no longer for it
	assert(Near(DarkUntil(S, Lamp), 115.0) && Near(DarkUntil(S, Far), 125.0));
	S.push_back({{0, 0, 0}, 150.0});                     // its breakers hold
	assert(Near(DarkUntil(S, Lamp), 115.0));
	S.push_back({{0, 0, 0}, 160.0});                     // rested
	assert(Near(DarkUntil(S, Lamp), 175.0));
	assert(!Spent(S[0], 160.0) && Spent(S[0], 160.1));
	// A pulse that did nothing is still nothing once the real one is forgotten.
	{
		std::vector<FSurge> Spot{{{0, 0, 0}, 0.0}, {{0, 0, 0}, 50.0}};
		Prune(Spot, 62.0);
		assert(Spot.size() == 2 && Near(DarkUntil(Spot, Lamp), 15.0));   // the lamp stays lit
		Prune(Spot, 70.0);
		Spot.push_back({{0, 0, 0}, 70.0});
		assert(Near(DarkUntil(Spot, Lamp), 85.0));                       // and the third one takes
		// Far from it, a wasted one never kept anything.
		std::vector<FSurge> Two{{{0, 0, 0}, 0.0}, {{0, 5000, 0}, 50.0}};
		Prune(Two, 62.0);
		assert(Two.size() == 1 && Two[0].Start == 50.0);
		Prune(Two, 110.1);
		assert(Two.empty());
		// Pruned as it goes, it gives the same answer as the whole list.
		std::vector<FSurge> All, Short;
		for (int T = 0; T < 900; T += 7)
		{
			const FSurge New{{0, double(T * 37 % 1300), 0}, double(T)};
			Prune(Short, New.Start);
			All.push_back(New);
			Short.push_back(New);
			for (const FPoint& P : {Lamp, Far, Edge})
				assert((New.Start < DarkUntil(All, P)) == (New.Start < DarkUntil(Short, P)));
		}
		// It empties again when the shooting stops.
		Prune(Short, 2000.0);
		assert(Short.empty());
	}
	// Never dark for more than a quarter of the time.
	{
		std::vector<FSurge> Rain;
		int Dark = 0;
		for (int T = 0; T < 600; ++T) { Rain.push_back({{0, 0, 0}, double(T)}); Dark += double(T) < DarkUntil(Rain, Lamp); }
		assert(Dark == 150);
	}

	// Cryo: half speed for a hunter, hardly anything for a giant.
	static_assert(PaceChilled(90.0f) == 0.5f && PaceChilled(150.0f) == 0.5f && PaceChilled(0.0f) == 0.5f);
	assert(Near(PaceChilled(600.0f), 0.875) && Near(PaceChilled(5000.0f), 0.9));
	assert(PaceChilled(200.0f) > PaceChilled(150.0f) && PaceChilled(400.0f) < PaceChilled(700.0f));
	assert(ChillTakes(0.0, -1.0e9) && !ChillTakes(5.0, 8.0) && !ChillTakes(19.9, 8.0) && ChillTakes(20.0, 8.0));
	// At most two seconds in five, however many arrows.
	assert(ChillSeconds / (ChillSeconds + ChillRest) <= 0.4f);

	assert(CloakShows > 0.4f && CloakShows < 1.0f);

	std::puts("arrow fields ok");
}
