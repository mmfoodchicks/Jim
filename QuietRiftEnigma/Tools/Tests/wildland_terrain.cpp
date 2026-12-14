#include "../../Source/QuietRiftEnigma/Private/QRWildlands.h"
#include <cassert>
#include <cstdio>

using namespace QRWildlands;
static double Collision(std::uint32_t Seed, double X, double Y)
{
	const double P = QRClearing::Pitch;
	const double I = std::floor(X/P)*P, J = std::floor(Y/P)*P;
	const double U = (X-I)/P, V = (Y-J)/P;
	const double B = LocalHeight(Seed,I,J+P), C = LocalHeight(Seed,I+P,J);
	if (U+V <= 1) return LocalHeight(Seed,I,J)*(1-U-V)+B*V+C*U;
	return LocalHeight(Seed,I+P,J+P)*(U+V-1)+B*(1-U)+C*(1-V);
}

int main()
{
	double Smallest=1e6,Largest=0,MaxGrade=0,MaxWetError=0,MaxOuter=0;
	for (std::uint32_t Run=0; Run<128; ++Run)
	{
		const auto Seed = Run * 0x9e3779b9u;
		double Area = 0;
		WaterSurface(Seed,[&](WaterVertex A,WaterVertex B,WaterVertex C)
		{
			const double Cross = (B.X-A.X)*(C.Y-A.Y)-(B.Y-A.Y)*(C.X-A.X);
			assert(Cross <= 1e-10);
			Area -= .5*Cross;
			for (WaterVertex P : {A,B,C})
			{
				assert(std::hypot(P.X,P.Y)>80 && P.Depth>=0 && P.Depth <= .521);
				MaxWetError=std::max(MaxWetError,std::abs(P.Z-Collision(Seed,P.X,P.Y)-P.Depth));
			}
		});
		Smallest=std::min(Smallest,Area);
		Largest=std::max(Largest,Area);
		assert(Area>3800 && Area<8000);
		for(int Y=-125;Y<=125;Y++)
			assert(Collision(Seed,ChannelX(Seed,Y),Y) < Level(Y)-.2);
		for(int X=-68; X<=68; X+=4)
		for(int Y=-68; Y<=68; Y+=4)
			assert(LocalHeight(Seed,X,Y)==QRClearing::Height(Seed,X,Y));
		for (int X=44; X<=200; X+=4)
		for (int Y=-184; Y<=184; Y+=4)
		{
			const double A=LocalHeight(Seed,X,Y), B=LocalHeight(Seed,X+4,Y);
			const double C=LocalHeight(Seed,X,Y+4), D=LocalHeight(Seed,X+4,Y+4);
			MaxGrade=std::max({MaxGrade,std::hypot(B-A,C-A)/4,std::hypot(B-D,C-D)/4});
		}

		// Terrain sectors share exact samples on all seams. Check flat
		// landmark footprints, map edges and the join to the original floor.
		for(int I=0;I<Across;++I)
		for(int K=0;K<=Steps;++K)
		{
			const double X=I*Sector-HalfMap, Y=K*Pitch;
			assert(Relief(Seed,X,Y,900,0)<0);
			assert(Relief(Seed,X,Y,384,200)<0);
			assert(Relief(Seed,X,4000,900,200)<0);
			assert(Relief(Seed,X,Y,900,200)==Relief(Seed,(I-1)*Sector-HalfMap+Steps*Pitch,Y,900,200));
			assert(Relief(Seed,X,Y,900,200)<70);
			MaxOuter=std::max(MaxOuter,Relief(Seed,X,Y,900,200));
		}
	}
	std::printf("128 seeds: wet area %.0f..%.0f m2, max depth error %.5f m, max inner grade %.3f, outer high %.1f m\n",
		Smallest,Largest,MaxWetError,MaxGrade,MaxOuter);
	assert(MaxWetError < .002 && MaxGrade < 1.05);
}
