#include "../../Source/QuietRiftEnigma/Private/QRNavCoverage.h"
#include <cassert>
#include <cmath>

int main()
{
	using namespace QRNavCoverage;
	assert(std::abs(250 * ScaleFactor(25000,401000) - 4010) < 1e-6);
	assert(25 * ScaleFactor(2500,9000) == 90);
	assert(ScaleFactor(500000,401000) == 1);
	assert(ScaleFactor(0,401000) == 1);
	bool Prev = false;
	assert(!Sample(false,4,Prev));
	assert(!Sample(true,4,Prev));
	assert(!Sample(true,2,Prev));
	assert(!Sample(true,3,Prev));
	assert(Sample(true,4,Prev));
	assert(!Sample(false,4,Prev));
	assert(!Sample(true,4,Prev));
	assert(Sample(true,3,Prev));
}
