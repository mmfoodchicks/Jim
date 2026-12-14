#include "../../Source/QuietRiftEnigma/Private/QRWoodland.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <tuple>

using namespace QRWoodland;
int main()
{
	// Ties are stable. The near ring fills before any unprimed terrain.
	using Key = std::tuple<int,int,int>;
	std::set<Key> Previous;
	for (int Step=0; Step<=32; ++Step)
	{
		const int Center=Step-16;
		std::set<Key> Next;
		int Retained = 0, Count = 0;
		EachTile(Center,-1,[&](int X,int Y,int Layer)
		{
			const int Dist = std::max(std::abs(X-Center),std::abs(Y+1));
			assert(Dist <= (Layer ? 1 : 3));
			assert((Count<18) == (Dist<=1));
			assert(Next.emplace(X,Y,Layer).second);
			Retained += Previous.count({X,Y,Layer});
			++Count;
		});
		assert(Count==58 && (!Step || Retained==48));
		Previous.swap(Next);
	}
	assert(Density(0,290)>.8 && Density(0,595)==0);
	assert(Density(.9,500)>Density(.3,500));

	int Forest=0,Plain=0,Harvest=0;
	for (unsigned Run=0; Run<128; ++Run)
	{
		const auto Seed=Run*0x9e3779b9u;
		std::set<int> Slots;
		for (int I=-64; I<64; ++I)
		for (int J=-64; J<64; ++J)
		{
			const auto P=Cell(Seed,I,J), Again=Cell(Seed,I,J);
			assert(std::floor(P.X/Pitch)==I && std::floor(P.Y/Pitch)==J);
			assert(P.X==Again.X && P.Y==Again.Y && P.Slot==Again.Slot && P.Harvest==Again.Harvest);
			assert(P.Slot>=SlotBase && Slots.insert(P.Slot).second);
			assert(Cell(Seed,I+1,J).X-P.X>3.39);
			assert(!Grow(Seed,I,J,P,0,0,.95,0));
			const bool Wood=Grow(Seed,I,J,P,0,0,.95,180);
			const bool Open=Grow(Seed,I,J,P,0,0,.25,180);
			assert(!Open || Wood);
			if (Wood)
			{
				assert(std::hypot(P.X,P.Y)>=(P.Harvest?77:220));
				assert(QRWildlands::Bank(Seed,P.X,P.Y)>=4 && !QRWildlands::CreekPath(P.X,P.Y));
				Harvest+=P.Harvest;
			}
			Forest+=Wood;
			Plain+=Open;
		}
	}
	assert(Forest>Plain && Harvest>Forest*.012 && Harvest<Forest*.02);
	// Resource tiles and forest batches have different widths. Cells
	// straddling a resource boundary must still belong to only one tile.
	for (int Edge : {50,128,250,350})
	{
		std::set<int> Nodes;
		int Expected=0;
		for (int Y=-12;Y<12;++Y)
		for (int X=-12;X<12;++X)
		for (int J=int(std::floor(Y*Edge/double(Pitch)));J<=int(std::floor((Y+1)*Edge/double(Pitch)));++J)
		for (int I=int(std::floor(X*Edge/double(Pitch)));I<=int(std::floor((X+1)*Edge/double(Pitch)));++I)
		{
			const auto P=Cell(19,I,J);
			if (std::floor(P.X/Edge)!=X || std::floor(P.Y/Edge)!=Y || P.Slot<0 || !P.Harvest) continue;
			assert(Nodes.insert(P.Slot).second);
		}
		for(int I=-Half;I<Half;++I)
		for(int J=-Half;J<Half;++J)
		{
			const auto P=Cell(19,I,J);
			if (P.Harvest && P.X>=-12*Edge && P.X<12*Edge && P.Y>=-12*Edge && P.Y<12*Edge) ++Expected;
		}
		assert(Expected==int(Nodes.size()));
	}
	std::printf("128 seeds, 58 batches, 4 resource tile sizes, %d/%d reserved harvest slots\n",Harvest,Forest);
}
