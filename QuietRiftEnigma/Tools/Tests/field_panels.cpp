#include "../../Source/QuietRiftEnigma/Private/QRFieldPanels.h"
#include <cassert>
#include <limits>
using namespace QRFieldPanels;

int main()
{
	for (int n=0;n<=2048;++n)
	{
		int visited=0;
		assert(Results(n,-1).Index==0 && Results(n,9999).End==n);
		for (int i=0;i<Results(n,0).Pages;++i)
		{
			const auto p=Results(n,i);
			assert(p.Index==i && p.First==visited && p.End>p.First);
			assert(p.End-p.First<=Page::Size && p.End<=n);
			visited=p.End;
		}
		assert(visited==n);
	}
	assert(Results(2147483647,2147483647).End==2147483647);
	assert(Setting(-1,80,135,100)==80 && Setting(160,80,135,100)==135);
	assert(Setting(std::numeric_limits<float>::quiet_NaN(),60,120,90)==90);
	assert(Setting(1.75f,.1f,4,1)==1.75f);
	assert(Countdown(3.5,0).Seconds==4 && Countdown(3.5,.5).Seconds==3);
	for(double t : {0.,.01,.8,3.5,60.})
	{
		auto last=Countdown(t,-1);
		for(int i=0;i<=1100;++i)
		{
			const auto step=Countdown(t,t*i/1000);
			assert(step.Seconds>=0 && step.Seconds<=last.Seconds);
			assert(step.Progress>=last.Progress && step.Progress<=1);
			assert(step.Fade>=last.Fade && step.Fade<=1);
			last=step;
		}
		assert(last.Seconds==0 && last.Progress==1 && last.Fade==1);
	}
}
