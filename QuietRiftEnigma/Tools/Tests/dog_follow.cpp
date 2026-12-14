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
}
