#include "../../Source/QuietRiftEnigma/Private/QRWildlifeEcology.h"
#include <initializer_list>
#include <cassert>
#include <cstdio>

int main()
{
	using namespace QRWildlifeEcology;
	// Passing a resting animal quietly differs from running past it.
	assert(!Senses(900,2000,100,true,false,false));
	assert(Senses(900,2000,250,false,false,false));
	assert(!Senses(1500,2000,0,false,true,true));
	assert(Senses(1500,2000,0,false,true,false));
	assert(Senses(1800,2000,600,false,false,true));
	assert(!Senses(2100,2000,600,false,true,false));
	assert(!Senses(1800,2000,300,false,false,false));
	assert(Senses(1800,2000,300,false,true,false));
	for (int d=0; d<3000; ++d)
	for (int speed : {0,10,100,440,650})
	{
		if (Senses(d,2000,speed,true,true,false))
			assert(Senses(d,2000,speed,false,true,false));
		if (Senses(d,2000,speed,false,true,true))
			assert(Senses(d,2000,speed,false,false,false));
	}
	assert(CanSleep(true,true,false));
	assert(!CanSleep(true,true,true));
	assert(!CanSleep(false,true,false));
	assert(!CanSleep(true,false,false));
	assert(GaitRate(0,250,false)==.65f && GaitRate(750,250,false)==1.6f);
	assert(GaitRate(250,250,false)==1.f && GaitRate(250,250,true)>1.f);
	assert(GaitRate(0,0,false)==1.f);
	assert(Reach(250,30,50)==250);
	const double range = Reach(80,95,120);
	assert(InReach(215,60,230,range));
	assert(!InReach(215,300,230,range));
	assert(!InReach(250,60,230,range));
	// A hunter notices a sprinter far out, a creeping person only up close,
	// and everything sooner at night. Never beyond its own range.
	assert(HuntNotice(2500,600,false,false) > HuntNotice(2500,300,false,false));
	assert(HuntNotice(2500,300,false,false) > HuntNotice(2500,0,false,false));
	assert(HuntNotice(2500,0,false,false) > HuntNotice(2500,100,true,false));
	assert(HuntNotice(2500,100,true,false) > HuntNotice(2500,0,true,false));
	assert(HuntNotice(2500,100,true,false) == 500);
	for (int speed : {0,100,440,650})
	for (bool crouch : {false,true})
	{
		assert(HuntNotice(2500,speed,crouch,true) > HuntNotice(2500,speed,crouch,false));
		assert(HuntNotice(2500,speed,crouch,true) <= 2500);
	}
	assert(VoicePitch(30) > VoicePitch(120) && VoicePitch(120) > VoicePitch(450));
	assert(VoicePitch(5000) == .55f && VoicePitch(0) <= 1.5f);
	std::puts("Wildlife hearing, sight, sleep, stride and contact checks passed.");
}
