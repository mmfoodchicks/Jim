#include "../../Source/QuietRiftEnigma/Private/QRFrameRules.h"
#include "../../Source/QuietRiftEnigma/Private/QRMenuState.h"
#include <cassert>
#include <cstdio>

using namespace QRFrame;

int main()
{
	int checks=0;
	for (int yaw=-360; yaw<=360; yaw+=15)
	for (int side=0; side<4; ++side)
	{
		const Pose base{Kind::Base,120050,-6050,450,double(yaw)};
		const Pose next=Side(base,side,Kind::Base);
		const Pose edge=Side(base,side,Kind::Opening);
		const Pose reverse=Side(next,2,Kind::Wall);
		assert(Coincident(edge,reverse) && Supports(edge,reverse));
		assert(Coincident(base,Side(next,2,Kind::Base)));
		assert(edge.Z==490 && next.Z==450);
		assert(std::abs(std::hypot(next.X-base.X,next.Y-base.Y)-400)<.001);
		assert(std::abs(std::hypot(edge.X-base.X,edge.Y-base.Y)-200)<.001);
		for (auto k : {Kind::Wall,Kind::Window,Kind::Opening,Kind::Half,Kind::Door,Kind::Floor,Kind::Flat})
		{
			auto candidate=edge;
			candidate.K=k;
			assert(Supports(edge,candidate)==(k==Kind::Wall || k==Kind::Window || k==Kind::Opening));
			candidate.Yaw+=90;
			assert(!Supports(edge,candidate));
			candidate.Yaw+=90;
			candidate.Z+=20;
			assert(!Supports(edge,candidate));
			++checks;
		}
		const Pose upper{Kind::Floor,base.X,base.Y,edge.Z+300,base.Yaw};
		assert(Side(upper,side,Kind::Wall).Z==810);
	}
	for (int mask=0; mask<16; ++mask)
	{
		const bool opposite=((mask&1) && (mask&4)) || ((mask&2) && (mask&8));
		assert(Spans(mask)==opposite);
	}
	assert(Footing(-14,0,1) && Footing(-14,15,.92));
	assert(!Footing(-14,16,1) && !Footing(-14,-16,1) && !Footing(-14,0,.91));
	assert(Dimensions(Kind::Door).Y<120 && Dimensions(Kind::Door).Z<220);
	assert(QRMenuState::BuildTab(4,false,false,false,true));
	assert(!QRMenuState::BuildTab(4,true,true,true,false));
	std::printf("Cabins: %d support cases, 16 spans, footings, door and plans passed\n",checks);
}
