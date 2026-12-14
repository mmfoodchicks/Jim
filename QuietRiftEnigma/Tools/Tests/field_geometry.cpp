#include "../../Source/QuietRiftEnigma/Private/QRFieldGeometry.h"
#include <cassert>
#include <cmath>
int main()
{
	using namespace QRFieldGeometry;
	for (double AxisLength : {64., 280., 540., 720., 768., 1080., 1440., 2160., 3440.})
	for (double DPI : {.75,1.,1.5,2.})
	for (double Pointer : {-5.,0.,.1,.5,.9,1.,2.})
	for (double Wanted : {156.,248.,320.})
	{
		const double Extent = AxisLength/DPI;
		const auto R = Popup(Extent,Pointer*Extent,Wanted);
		assert(R.Position>=0 && R.Size>0 && R.Size<=Wanted);
		assert(R.Position+R.Size<=Extent);
	}
	// HUD widths previously collided when the fixed 738-unit row met
	// vitals on a small PIE window. Include a long objective and caption.
	for (double Width : {640., 1024., 1280., 1366., 1920., 2560., 3440., 3840.})
	for (double Height : {360., 540., 720., 768., 1080., 1440., 2160.})
	for (double DPI : {.75,1.,1.5,2.})
	{
		for (Region R : {Vitals, Belt, Readout, Objectives})
		{
			assert(R.Top>0 && R.Bottom<1 && R.Left>0 && R.Right<1);
			const double W = (R.Right-R.Left)*Width/DPI, H = (R.Bottom-R.Top)*Height/DPI;
			for (double Desired : {320.,738.,1200.})
			{
				const double Fit = std::min({1., W/Desired, H/180.});
				assert(Fit>0 && Desired*Fit<=W+.001 && 180*Fit<=H+.001);
			}
		}
	}
	assert(std::abs(PackX-(DollWidth-RigX-Wide))<.001);
	assert(10+Slot*3+24 < DollHeight-Slot-12);
}
