#include "../../Source/QuietRiftEnigma/Private/QROrbitLayout.h"
#include <cassert>
#include <cstdio>

int main()
{
	using namespace QROrbit;
	constexpr Region Regions[] = {Title,Reason,Stage,Percent,Note};
	for (const Region& A : Regions)
	{
		assert(A.Left>=0 && A.Left<A.Right && A.Right<=1);
		assert(A.Top>=0 && A.Top<A.Bottom && A.Bottom<=1);
		assert(A.Bottom<TrackY-.01 || A.Top>TrackY+.01);
		for (const Region& B : Regions)
			assert(&A==&B || A.Right<=B.Left || A.Bottom<=B.Top || A.Left>=B.Right || A.Top>=B.Bottom);
	}
	assert(Cover(0,500,1672,941,.5).Width==0);
	assert(Cover(500,500,0,941,.5).Width==0);
	assert(Shade(Stage.Top,false)>.46 && Shade(Note.Top,false)>.87);
	assert(Shade(.326,false)==0 && Shade(.728,true)==0);
	assert(PercentFor(.999999)==99 && PercentFor(1)==100);
	int Samples=0;
	for (const int H : {320,480,720,941,1080,1440,2160})
	for (const double Ratio : {9./16,1.,4./3,16./10,16./9,21./9,32./9})
	{
		const double W=H*Ratio;
		double Previous=0;
		for (int I=0; I<=100; ++I)
		{
			const auto P=Cover(W,H,1672,941,.01*I);
			assert(P.X<=.0001 && P.Y<=.0001);
			assert(P.X+P.Width>=W-.0001 && P.Y+P.Height>=H-.0001);
			assert(std::abs(P.Width/P.Height-1672./941)<1.e-8);
			assert(P.Width>Previous);
			Previous=P.Width;
			// Full disc, sunrise and field-note captions remain separate.
			const double Jx=P.X+P.Width*892/1672, Jy=P.Y+P.Height*259/941;
			const double R=P.Height*35/941;
			assert(Jx>R && Jx+R<W && Jy-R>Title.Bottom*H && Jy+R<Stage.Top*H);
			assert(P.X+P.Width*1217/1672<W && P.Y+P.Height*308/941<Stage.Top*H);
			assert(PercentFor(.01*I)==I);
			++Samples;
		}
	}
	std::printf("%d orbital framing checks passed\n",Samples);
}
