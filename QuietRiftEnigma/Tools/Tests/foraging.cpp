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
	// No wandering while disguised. A live pursuit or a flight from
	// injury must never be interrupted just because 20 seconds passed.
	assert(Ambush(true,false,false,10,0,20,0)==EAmbush::Watch);
	assert(Ambush(true,false,false,10,0,20,12)==EAmbush::Rest);
	assert(Ambush(true,true,false,10,0,20,12)==EAmbush::Surface);
	assert(Ambush(false,false,false,29.9,10,20,0)==EAmbush::Active);
	assert(Ambush(false,true,false,30,10,20,0)==EAmbush::Active);
	assert(Ambush(false,false,true,30,10,20,0)==EAmbush::Active);
	assert(Ambush(false,false,false,30,10,20,0)==EAmbush::Settle);
	std::printf("%d dry shoreline approaches with water ahead\n",Checked);
}
