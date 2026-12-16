#include "../../Source/QuietRiftEnigma/Private/QRWorkRules.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace QRWork;
int main()
{
	static_assert(!Fulfilled(true,8,1) && !Fulfilled(true,7,2) && Fulfilled(true,8,2));
	static_assert(!Fulfilled(false,11,3) && Fulfilled(false,12,0));
	int peak=0;
	for (int i=0;i<10000;i++) peak=Reserve(peak,i%6,true);
	assert(peak==5 && Reserve(peak,100,true)==8 && Reserve(peak,100,false)==12);
	assert(Reserve(8,0,true)==8 && Reserve(12,0,false)==12);

	static_assert(Level(0)==0 && Level(2)==0 && Level(3)==1 && Level(14)==1 && Level(15)==2);
	static_assert(Level(1154)==9 && Level(1155)==10 && Level(999999)==10);
	static_assert(Escalation(10,6,1)==0 && Escalation(10,15,1)<100 && Escalation(10,16,1)==100);
	static_assert(Wear(0,48,1)==1 && Wear(48,60,1)==.75f && Wear(0,2000,1)==.5f);
	static_assert(Progress(0,999,1)<.05f && Progress(.99f,.5f,4)==1);
	static_assert(Rate(.1f,.2f,0)==.2f && Rate(5,5,9999)==4);
	for (int x=0;x<1000;++x)
	{
		assert(Score(1,1,16,x,200)>=Score(1,1,16,x+1,200));
		assert(Score(1,1,16,x,200)>Score(1,1,16,x,3000));
		assert(Score(1,3,16,x,200)>Score(1,1,16,x,200));
		assert(Level(x)<=Level(x+1));
	}
	for (int age=0;age<300;++age)
		for (int step=1;step<=48;step++)
			assert(std::abs(Wear(0,age+step,1)-Wear(age,step,Wear(0,age,1)))<1.e-5f);
	puts("Workforce: prioritization, trade XP, escalation, construction and 14400 upkeep splits passed");
}
