#include "../../Source/QuietRiftEnigma/Private/QRHabitat.h"
#include <cassert>
#include <cstdio>
using namespace QRHabitat;
int main()
{
	std::uint8_t Grid[Field*Field]{};
	for (int I=0; I<Field*Field; ++I) Grid[I] = I%Field<Field/2 ? Moss : Basin;
	assert(At(Grid,-4000,4000).Canopy==.95 && At(Grid,4000,-4000).Canopy==.04);
	assert(std::abs(At(Grid,0,0).Canopy-.495)<1e-8);
	for (int Seed=0; Seed<64; ++Seed)
	{
		for (int Y=-126; Y<=126; ++Y)
		{
			const double X = QRWildlands::ChannelX(Seed,Y);
			const Mix Water = GroundMix(Palette[Basin],Seed,X,Y,1);
			assert(Water.Silt==1 && Water.Frost==0 && Water.Rock==0);
		}
		for (const auto M : Palette)
		{
			assert(GroundMix(M,Seed,0,0,1).Green==0);
			assert(GroundMix(M,Seed,70,25,1).Green>.5);
			assert(GroundMix(M,Seed,600,0,1).Frost==M.Frost);
			assert(GroundMix(M,Seed,600,0,.8).Rock==1);
		}
	}
	std::puts("Habitat blend, cliffs, creek and starter clearing OK");
}
