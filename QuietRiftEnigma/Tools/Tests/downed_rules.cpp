// g++ -std=c++20 -Wall -Wextra -Werror -I../../Source/QuietRiftEnigma/Private downed_rules.cpp -o /tmp/downed_rules && /tmp/downed_rules
#include "QRDownedRules.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

int main()
{
	using namespace QRDowned;
	assert(Bleed(QRDifficulty::Normal) == 180.0 && Bleed(QRDifficulty::Easy) > 180.0 && Bleed(QRDifficulty::Hard) < 180.0);
	assert(Help(0.0) == 12.0);
	double Last = Help(0.0), Health = HealthAfter(0.0);
	for (const FAid& Aid : Aids)
	{
		assert(Help(Aid.Support) < Last && HealthAfter(Aid.Support) > Health);
		Last = Help(Aid.Support);
		Health = HealthAfter(Aid.Support);
	}
	assert(Last > 5.0 && Health < 0.7);
	// One to two days with a camp, less without; 8 points a day.
	for (const int L : { QRDifficulty::Easy, QRDifficulty::Normal, QRDifficulty::Hard })
	{
		assert(WipeHours(L, true) >= 24.0 && WipeHours(L, true) <= 48.0);
		assert(WipeHours(L, false) < 24.0);
	}
	assert(std::fabs(SpiritsLost(48.0) - 16.0) < 1e-9 && std::fabs(FromStores - .45) < 1e-9);
	assert(Holds(true, 100.0, 0.0, 9.0) && !Holds(false, 100.0, 0.0, 9.0) && !Holds(true, 300.0, 0.0, 9.0));
	assert(!Holds(true, 100.0, 350.0, 9.0) && !Holds(true, 100.0, 0.0, .5));
	// Each mark once, whatever the step.
	int Told = 0;
	for (double Left = 180.0; Left > 0.0; Left -= .2) Told += TellsAt(Left, Left - .2);
	assert(Told == 4);
	std::puts("downed_rules: ok");
}
