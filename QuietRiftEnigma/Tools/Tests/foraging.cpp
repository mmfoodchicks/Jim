#include "../../Source/QuietRiftEnigma/Private/QRForaging.h"
#include <cassert>
#include <cstdio>
int main()
{
	using namespace QRForaging;
	int Checked = 0;
	for (int Seed=0; Seed<128; ++Seed)
	for (int Y=-140; Y<=140; Y+=4)
	for (int Side : {-1,1})
	{
		const auto G = BankGoal(Seed,125+Side*70,Y,Side*3.);
		assert(G.Facing==-Side);
		assert(Depth(Seed,G.X,G.Y)<0);
		assert(Depth(Seed,G.X+G.Facing*.8,G.Y)>0);
		++Checked;
	}
	assert(AtWater(50,30,true) && !AtWater(50,30,false));
	assert(!AtWater(170,0,true) && !AtWater(15,180,true));
	assert(!AbandonHunt(10,8,1,0) && AbandonHunt(10,6,1,0));
	assert(AbandonHunt(30,30,1,0) && !AbandonHunt(30,30,1,31));
	std::printf("%d dry shoreline approaches with water ahead\n",Checked);
}
