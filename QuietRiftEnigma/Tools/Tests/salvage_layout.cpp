#include "../../Source/QuietRiftEnigma/Private/QRSalvageLayout.h"
#include <cassert>
#include <cmath>
#include <algorithm>
#include <vector>
#include <cstdio>

int main()
{
	using namespace QRSalvage;
	for (bool Bridge : {false,true})
	{
		std::vector<Piece> Pieces;
		int Floors=0, Radars=0, Machinery=0;
		double Peak=0;
		Plan(Bridge,[&](const Piece& P)
		{
			Pieces.push_back(P);
			Floors += P.Kind==Part::Floor;
			Radars += P.Kind==Part::Radar;
			Machinery += P.Kind==Part::Generator;
			assert(P.Width>0 && P.Depth>0 && P.Height>0);
			assert(InSection(P.X+P.Width*.5,std::abs(P.Y)+P.Depth*.5));
			assert(InSection(P.X-P.Width*.5,P.Y));
			assert(std::hypot(P.X+P.Width*.5,std::abs(P.Y)+P.Depth*.5)+std::sqrt(800.)<72);
			Peak=std::max(Peak,P.Z+P.Height);
		});
		assert(Floors==15 && Peak>15 && Radars==int(Bridge) && Machinery==(Bridge?0:6));
		auto Walkable = [&](double X,double Y)
		{
			// Full 1.1 m clearance around a standing capsule.
			for(const Piece& P:Pieces)
			{
				if (P.Kind==Part::Floor || P.Z>2.25) continue;
				if (std::abs(P.X-X)<P.Width*.5+.55 && std::abs(P.Y-Y)<P.Depth*.5+.55) return false;
			}
			return true;
		};
		for(int I=0;I<=240;++I) assert(Walkable(12+I*.1,0));
		for(int I=-90;I<=90;++I) assert(Walkable(24,I*.1));
		for(int K=0;K<2;++K)
		for(int I=0;I<=50;++I) assert(Walkable(BayX[K],BayY[K]*I/50));
		// Even at the smallest plausible scatter radius, enough of the
		// outer ring remains outside the reserved deck for a full haul.
		for(int R=10;R<=28;++R)
		{
			int Free=0;
			for(int I=0;I<48;++I)
			{
				const double A=I*6.283185307/48;
				Free+=!InSection(R*std::cos(A),R*std::sin(A));
			}
			assert(Free>=32);
		}
		std::printf("%s: %zu parts, %.1f m high, 4 open approaches and 2 reachable salvage bays\n",
			Bridge?"Bridge":"Engineering",Pieces.size(),Peak);
	}
}
