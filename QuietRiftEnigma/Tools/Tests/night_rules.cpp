// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/night_rules.cpp -o /tmp/night_rules && /tmp/night_rules
#include "../../Source/QuietRiftEnigma/Private/QRNightRules.h"
#include "../../Source/QuietRiftEnigma/Private/QRFirstNight.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace QRNight;

namespace
{
	FPerson Lies(double SinceIn = 5.0) { FPerson P; P.bLies = true; P.SinceIn = SinceIn; return P; }
	FPerson Agrees(double SinceIn = 5.0) { FPerson P; P.bAgrees = true; P.SinceIn = SinceIn; return P; }
}

int main()
{
	const FPerson Awake;
	assert(Judge({}) == EStep::Nobody && Judge({Awake, Awake}) == EStep::Nobody);
	// Agreeing alone passes no night: somebody has to lie down.
	assert(Judge({Agrees(), Agrees()}) == EStep::Nobody);
	assert(Judge({Lies()}) == EStep::Everybody);                       // alone
	assert(Judge({Lies(), Awake}) == EStep::Waits);
	assert(Judge({Lies(), Agrees()}) == EStep::Everybody);
	assert(Judge({Lies(), Lies(), Agrees(), Awake}) == EStep::Waits);

	// Getting up: waited for again. Turning over is not getting up.
	FPerson Up = Lies();
	Up.MovedCm = 20.0;
	assert(Judge({Up, Lies()}) == EStep::Everybody);
	Up.MovedCm = 90.0;
	assert(Judge({Up, Lies()}) == EStep::Waits && Judge({Up, Agrees()}) == EStep::Nobody);

	// A blow after lying down or agreeing ends it; an old one, or one to
	// somebody who is not in on it, does not.
	FPerson Hit = Agrees(5.0);
	Hit.SinceHurt = 1.0;
	assert(Judge({Lies(), Hit}) == EStep::Hurt);
	Hit.SinceHurt = 30.0;
	assert(Judge({Lies(), Hit}) == EStep::Everybody);
	FPerson Other;
	Other.SinceHurt = 0.5;
	assert(Judge({Lies(), Other}) == EStep::Waits);

	// Nor does time pass over a fight: a shot, or something after them.
	FPerson Busy = Agrees(5.0);
	Busy.SinceFight = 0.0;
	assert(Judge({Lies(), Busy}) == EStep::Waits);
	Busy = Lies(5.0);
	Busy.SinceFight = 2.0;
	assert(Judge({Busy, Agrees()}) == EStep::Nobody);

	assert(Line({}, {"Ben"}, true).empty());
	assert(Line({"Ana"}, {"Ben"}, true) == "Ana wants to sleep until dawn.  Waiting for Ben.");
	assert(Line({"Ana", "Ben"}, {"Cleo", "Dan", "Eve"}, false)
		== "Ana and Ben want to rest for a while.  Waiting for Cleo, Dan and Eve.");
	assert(Line({"Ana"}, {}, true) == "Ana wants to sleep until dawn.");

	// Everybody pays for the same hours: half a day costs half a day's food.
	const auto Cost = QRFirstNight::Cost(12.0, 1200.0, 50.0 / 1200.0, 50.0 / 1200.0);
	assert(std::fabs(Cost.Seconds - 600.0) < 1e-9 && std::fabs(Cost.Food - 25.0) < 1e-9);
	std::puts("night rules ok");
}
