#include "../../Source/QuietRiftEnigma/Public/Wildlife/QRDogFollow.h"
#include <cassert>

int main()
{
	FQRDogFollow D;
	D.Update(360,0,0);
	assert(!D.Moving);
	D.Update(460,0,1);
	assert(D.Moving && !D.Running);
	D.Update(360,215,2);
	assert(D.Moving);
	D.Update(780,220,3);
	assert(D.Running);
	D.Update(600,650,4);
	assert(D.Running);
	D.Update(420,600,5);
	assert(D.Moving && !D.Running);
	D.Update(275,215,6);
	assert(!D.Moving);
	D.Update(420,0,7);
	assert(!D.Moving);
	D.Update(3600,0,8);
	assert(!D.NeedsRecovery(3600,17.99));
	D.Update(3600,300,18);
	assert(!D.NeedsRecovery(3600,18));
	D.Update(3600,0,20);
	assert(D.NeedsRecovery(3600,30));
	D.Update(3400,0,31);
	assert(!D.NeedsRecovery(3400,60));
	assert(D.NeedsRecovery(9500,61));
	// Warning: a moving hunter at 30 m, a lurking one only at 16 m, raiders at 45 m.
	using namespace QRDogWarn;
	assert(Smells(3000,true,false) && !Smells(3000,false,false));
	assert(Smells(1500,false,false) && !Smells(3600,true,false));
	assert(Smells(4400,false,true) && !Smells(4600,true,true));
	assert(ShouldWarn(false,5,4) && !ShouldWarn(true,5,4) && ShouldWarn(true,20,4));
	// Facing +X: +Y is right, -X behind, -Y left.
	assert(Side(1,0,10,1)==0 && Side(1,0,1,10)==1 && Side(1,0,-10,1)==2 && Side(1,0,1,-10)==3);
	// Facing +Y: -X is right.
	assert(Side(0,1,-10,0)==1 && Side(0,1,10,0)==3 && Side(0,1,0,10)==0);
}
