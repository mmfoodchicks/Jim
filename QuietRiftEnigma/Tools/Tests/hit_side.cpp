// g++ -std=c++20 -Wall -Wextra -Werror -ISource/QRUI/Public Tools/Tests/hit_side.cpp -o /tmp/hit_side && /tmp/hit_side
#include "QRHitSide.h"
#include <cassert>
#include <cstdio>
using namespace QRHitSide;

static bool Near(double A, double B) { return std::fabs(A - B) < 1e-6; }

int main()
{
	// Looking along +X: +Y is to the right.
	assert(Near(BearingDeg(500, 0, 0), 0) && Near(BearingDeg(0, 500, 0), 90) && Near(BearingDeg(0, -500, 0), -90));
	assert(Near(std::fabs(BearingDeg(-500, 0, 0)), 180));
	// The mark turns against the view: turn right by 90 and what was right is ahead.
	assert(Near(BearingDeg(0, 500, 90), 0) && Near(BearingDeg(500, 0, 90), -90));
	for (int Turn = -4; Turn <= 4; ++Turn) assert(Near(BearingDeg(300, 400, 30 + 360.0 * Turn), BearingDeg(300, 400, 30)));
	for (int Yaw = -720; Yaw <= 720; Yaw += 7)
	{
		const double Side = BearingDeg(-120, 77, Yaw);
		assert(Side >= -180.0 && Side < 180.0);
	}
	assert(BearingDeg(0, 0, 45) == 0.0);
	assert(SameSide(500, 0, 900, 60) && !SameSide(500, 0, 0, 500) && SameSide(-500, 5, -500, -5));
	assert(Weight(-3) == 0 && Weight(25) == .5 && Weight(400) == 1 && HalfWidthDeg(1) > HalfWidthDeg(0));
	assert(Fade(0) == 1 && Fade(.6) == 1 && Fade(1.2) < 1 && Fade(1.2) > 0 && Fade(5) == 0 && Fade(-1) == 0);
	std::printf("hit side ok\n");
}
