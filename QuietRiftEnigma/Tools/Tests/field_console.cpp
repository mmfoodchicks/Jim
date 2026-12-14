#include "../../Source/QuietRiftEnigma/Private/QRFieldGeometry.h"
#include "../../Source/QuietRiftEnigma/Private/QRFieldArt.h"
#include <cassert>
#include <cstdio>
#include <set>

int main()
{
	using namespace QRFieldGeometry;
	assert(Gear(0,true).W==0 && Gear(8,false).H==0);
	int Samples=0;
	for (bool List : {false,true})
	for (int I=1;I<=7;++I)
	{
		const auto A=Gear(I,List);
		assert(A.X>=0 && A.Y>=0 && A.W>0 && A.H>0 && A.X+A.W<=DollWidth && A.Y+A.H<=DollHeight);
		assert(List || A.X+A.W<=(DollWidth-184)/2 || A.X>=(DollWidth+184)/2);
		for (int J=1; J<I; ++J)
		{
			const auto B=Gear(J,List);
			assert(A.X+A.W<=B.X || B.X+B.W<=A.X || A.Y+A.H<=B.Y || B.Y+B.H<=A.Y);
		}
		// Apply the outer sheet's down-only fit after DPI and user zoom.
		// A drag at the centre of a rendered slot must have one destination.
		for (double W : {640.,900.,1280.,1920.,2560.,3440.})
		for (double H : {360.,540.,720.,1080.,1440.})
		for (double DPI : {.75,1.,1.5,2.})
		for (double Zoom : {.8,1.,1.35})
		{
			const double S=std::min({Zoom*DPI,W*.936/1056,H*.92/656});
			const double Left=(W-1056*S)*.5+21*S, Top=(H-656*S)*.5+120*S;
			const double X=Left+(A.X+A.W*.5)*S, Y=Top+(A.Y+A.H*.5)*S;
			assert(X>0 && X<W && Y>0 && Y<H);
			for (int K=1;K<=7;++K)
			{
				const auto R=Gear(K,List);
				const bool Hit=X>=Left+R.X*S && X<Left+(R.X+R.W)*S &&
					Y>=Top+R.Y*S && Y<Top+(R.Y+R.H)*S;
				assert(Hit==(K==I));
			}
			const double Fit=std::min({Zoom*DPI,(Belt.Right-Belt.Left)*W/BeltWidth,(Belt.Bottom-Belt.Top)*H/150.});
			assert((W-BeltWidth*Fit)/2>Vitals.Right*W && (W+BeltWidth*Fit)/2<Readout.Left*W);
			++Samples;
		}
	}
	assert(Fraction(-1,100)==0 && Fraction(2,0)==0 && Fraction(105,100)==1);
	assert(!Low(0,0) && Low(10,50) && Low(0,100) && !Low(21,100));
	assert(Condition(3,0)==-1 && Condition(-1,10)==100 && Condition(0,100)==0);
	assert(Condition(.01f,100)==1 && Condition(99.99f,100)==99 && Condition(25,20)==100);
	for (int I=0; I<=100; ++I) assert(Condition(float(I),100)==I);
	using namespace QRFieldArt;
	std::set<std::vector<Color>> Marks;
	for (int I=0; I<int(Mark::Count); ++I)
	{
		const auto C=Vital(Mark(I));
		const auto Filled=std::count(C.Pixels.begin(),C.Pixels.end(),0xffffffff);
		assert(Filled>225 && Filled<1152);
		assert(Marks.insert(C.Pixels).second);
	}
	const auto Mask=PauseShade().Pixels;
	assert((Mask.front()>>24)>230 && (Mask.back()>>24)<100);
	assert(std::is_sorted(Mask.rbegin(),Mask.rend()));
	std::printf("%d scaled gear and belt checks passed\n",Samples);
}
