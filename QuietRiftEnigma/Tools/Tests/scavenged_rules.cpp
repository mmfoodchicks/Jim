// g++ -std=c++20 -Wall -Wextra -Werror -I../../Source/QuietRiftEnigma/Private scavenged_rules.cpp -o /tmp/scavenged_rules && /tmp/scavenged_rules
#include "QRScavengedRules.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

int main()
{
	using namespace QRScavenged;
	assert(Counted(0, 24) == 0 && Counted(24, 60) == 12 && Counted(100, 124) == 24 && Counted(100, 100) == 0);
	assert(Gone(0, true) == 0);
	// Hour by hour or in one step, the same share is left.
	for (bool bCamp : { false, true })
	{
		double Left24 = 1;
		for (int H = 0; H < 240; ++H) Left24 *= 1 - Gone(1, bCamp);
		assert(std::fabs((1 - Left24) - Gone(240, bCamp)) < 1e-4);
	}
	assert(Gone(20 * 24, false) > .45f && Gone(20 * 24, false) < .55f);
	assert(Gone(8 * 24, true) > .45f && Gone(8 * 24, true) < .55f);
	assert(Left("TOL_MED_KEY") && Left("REF_FORGE_DIE_SET") && Left("TEC_DATA_CORE") && !Left("AMO_9MM") && !Left("TOL_AXE") && !Left(""));
	std::puts("scavenged_rules: ok");
}
