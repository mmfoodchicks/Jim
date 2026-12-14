// From QuietRiftEnigma: c++ -std=c++17 -O2 Tools/Tests/crash_clearing.cpp -o /tmp/qr_site && /tmp/qr_site
#include "../../Source/QuietRiftEnigma/Private/QRClearingLayout.h"
#include <cassert>
#include <algorithm>
#include <cstdio>

int main()
{
	using namespace QRClearing;
	int Fewest = TreeCount, Most = 0;
	double LowestPeak = 1000, HighestPeak = 0, MaxGrade = 0;
	for (unsigned int Run = 0; Run < 128; ++Run)
	{
		const std::uint32_t Seed = 0x9e3779b9u * Run;
		int Trees = 0;
		double Peak = 0;
		for (int Index = 0; Index < TreeCount; ++Index)
		{
			double X,Y,X2,Y2;
			if (!Tree(Seed,Index,X,Y)) continue;
			assert(Tree(Seed,Index,X2,Y2) && X == X2 && Y == Y2);
			const double D = std::hypot(X,Y);
			assert(D >= 24 && D <= 66 && (D <= 36 || D >= 45));
			assert(!Open(X,Y));
			assert(std::hypot(X-23,Y-19) >= 6);
			++Trees;
		}
		assert(Trees >= 20 && Trees < 125);
		Fewest = std::min(Fewest,Trees);
		Most = std::max(Most,Trees);
		for (int J = -Extent; J <= Extent; J += Pitch)
		for (int I = -Extent; I <= Extent; I += Pitch)
		{
			const double H = Height(Seed,I,J);
			assert(std::isfinite(H) && H >= -.35 && H < 70);
			if (I*I + J*J <= 53*53) assert(H == Pad);
			if (std::abs(I)==Extent || std::abs(J)==Extent) assert(H < 0);
			Peak = std::max(Peak,H);
			const double B = Height(Seed,I+Pitch,J), C = Height(Seed,I,J+Pitch);
			const double D = Height(Seed,I+Pitch,J+Pitch);
			MaxGrade = std::max(MaxGrade,std::max(std::hypot(H-B,H-C),std::hypot(D-B,D-C))/Pitch);
		}
		assert(Peak > 18);
		LowestPeak = std::min(LowestPeak,Peak);
		HighestPeak = std::max(HighestPeak,Peak);
	}
	assert(MaxGrade < 1.0); // sampled triangles stay below 45 degrees
	assert(Height(12,170,-50) != Height(13,170,-50));
	std::printf("128 seeds: %d..%d harvest slots, %.1f..%.1f m peaks, maximum triangle slope %.2f degrees\n",
		Fewest,Most,LowestPeak,HighestPeak,std::atan(MaxGrade)*180/3.14159265);
}
