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
	assert(std::abs(PackX-(DollWidth-RigX-Wide))<.001);
	assert(10+Slot*3+24 < DollHeight-Slot-12);
}
