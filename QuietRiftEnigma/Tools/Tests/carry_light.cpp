// The light a player carries: burn time, charge, how far it is seen.
//   g++ -std=c++20 -Wall -Wextra -Werror -I../../Source/QuietRiftEnigma/Public carry_light.cpp -o /tmp/carry_light && /tmp/carry_light
#include "QRCarryLightRules.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace QRCarryLight;

static double HoursOfTorch(double Rain)
{
	double Left = Full, Hours = 0.0;
	while (Left > 0.0 && Hours < 100.0) { Left = TorchAfter(Left, 0.01, Rain); Hours += 0.01; }
	return Hours;
}

int main()
{
	// A torch: about eight hours, a third of that in heavy rain, and a night takes two.
	assert(std::fabs(HoursOfTorch(0.0) - BurnsHours) < 0.05);
	assert(std::fabs(HoursOfTorch(1.0) - BurnsHours / RainTimes) < 0.05);
	assert(HoursOfTorch(0.0) < 12.0 && 2.0 * HoursOfTorch(0.0) > 12.0);
	// Sleeping through a night with one in the hand doesn't burn it up at once.
	assert(TorchAfter(Full, 9.0, 0.0) > 98.0);
	assert(TorchAfter(0.0, 1.0, 0.0) == 0.0 && TorchAfter(-3.0, 0.0, 0.0) == 0.0);

	// A lamp: more than a day, never quite nothing, and it fills beside a grid.
	double Charge = Full, Hours = 0.0;
	while (Charge > Spent && Hours < 200.0) { Charge = LampAfter(Charge, 0.05, true, false); Hours += 0.05; }
	assert(std::fabs(Hours - RunsHours) < 0.2 && Charge == Spent);
	assert(LampAfter(Charge, 0.05, true, false) == Spent);
	assert(LampAfter(50.0, 1.0, false, false) == 50.0);
	assert(LampAfter(Spent, FillsHours, false, true) >= Full - 1e-9 && LampAfter(99.0, 5.0, true, true) == Full);

	// Seen from farther only in the dark, and a flame farther than a lamp.
	assert(SeenTimes(EKind::Both, false) == 1.0 && SeenTimes(EKind::None, true) == 1.0);
	assert(SeenTimes(EKind::Torch, true) > SeenTimes(EKind::Lamp, true) && SeenTimes(EKind::Lamp, true) > 1.0);
	assert(SeenTimes(EKind::Both, true) == SeenTimes(EKind::Torch, true));
	assert(Has(EKind::Both, EKind::Torch) && Has(EKind::Both, EKind::Lamp) && !Has(EKind::Lamp, EKind::Torch));

	// The flame lives but never jumps or goes out by itself.
	double Low = 9.0, High = 0.0, Was = Flicker(0.0, 100.0);
	for (int i = 1; i < 60000; ++i)
	{
		const double Now = Flicker(i / 60.0, 100.0);
		Low = std::fmin(Low, Now); High = std::fmax(High, Now);
		assert(std::fabs(Now - Was) < 0.06);
		Was = Now;
	}
	assert(Low > 0.75 && High < 1.15);
	assert(Flicker(3.0, 1.0) < 0.6 * Flicker(3.0, 50.0) && Flicker(3.0, 0.0) > 0.2);
	assert(Fade(10.0) == 1.0 && Fade(0.0) > 0.3 && Fade(5.0) < 1.0);
	assert(ShineOf(EKind::None).Candela == 0.0 && ShineOf(EKind::Lamp).ReachCm > ShineOf(EKind::Torch).ReachCm);

	assert(Says(ETold::Nothing) == nullptr);
	for (int i = 1; i <= int(ETold::Jammed); ++i) { const char* Line = Says(ETold(i)); assert(Line && std::strlen(Line) < 130); }
	std::puts("carry_light: ok");
}
