#include "../../Source/QuietRiftEnigma/Private/QRCropRules.h"
#include <cassert>
#include <cstdio>
using namespace QRCrop;
int main()
{
	constexpr float T=4.f;
	// Soil follows the biome and ash takes the edge off for a week.
	static_assert(Soil("ThermalCracks")==2.f && Soil("WetBasins")==1.5f && Soil("WindPlains")==0.f && Soil("")==0.f);
	static_assert(SoilNow(2.f,1.f)==.5f && SoilNow(1.f,LimeHours)==0.f && SoilNow(2.f,0.f)==2.f);
	// Water: raw pool, brine, research halves it, carried clean water zeroes it.
	static_assert(WaterRisk(Water::Rain,false,0)==0.f && WaterRisk(Water::Pool,false,0)==1.f);
	static_assert(WaterRisk(Water::Brine,false,0)==2.f && WaterRisk(Water::Brine,true,0)==1.f);
	static_assert(WaterRisk(Water::Brine,false,.1f)==0.f);
	static_assert(CarriedHours(0,250)==12.f && CarriedHours(70,500)==72.f && CarriedHours(-5,0)==0.f);
	static_assert(PourML(0,500)==500 && PourML(60,1000)==250 && PourML(72,500)==0 && PourML(0,-3)==0);
	// Hands.
	static_assert(HandsAfterHarvest(0,true,false,0)==1.f && HandsAfterHarvest(0,false,true,0)==1.5f);
	static_assert(HandsAfterHarvest(2.5f,true,true,0)==3.f && HandsAfterHarvest(2,false,false,0)==2.f);
	static_assert(HandsAfterHarvest(3,true,true,1.f)==0.f);
	static_assert(!Dirty(.49f) && Dirty(.5f));
	assert(std::fabs(HandsDecay(3.f,24.f)-1.5f)<1e-5f && HandsDecay(0,10)==0 && HandsDecay(2,0)==2);
	for (int h=1;h<400;++h) assert(HandsDecay(3.f,float(h))<HandsDecay(3.f,float(h-1)));
	// Split steps decay the same as one step.
	assert(std::fabs(HandsDecay(HandsDecay(3.f,7.f),17.f)-HandsDecay(3.f,24.f))<1e-5f);

	// A native crop never turns; a vulnerable one needs sustained pressure.
	static_assert(Growing(false,false,9,50,T)==State::Stable && !Mutates(false,9,T));
	static_assert(Growing(true,false,3,5,T)==State::Stable);
	static_assert(Growing(true,false,2,6,T)==State::Contaminated && Growing(true,false,1.99f,60,T)==State::Stable);
	static_assert(Growing(true,true,0,0,T)==State::Mutated);
	static_assert(Mutates(true,4,T) && !Mutates(true,3.99f,T));
	static_assert(MutantOf("FOD_POTATO_EARTH")=="FOD_POTATO_MUTATED" && MutantOf("FOD_LATTICE_TUBER").empty());
	static_assert(Worst(0,0,0,0)==Cause::None && Worst(1,2,0,1)==Cause::Water && Worst(1,1,1,1)==Cause::Spores);
	static_assert(Worst(2,1,0,3)==Cause::Hands && Worst(2,1,0,0)==Cause::Soil);

	// A whole 72 h cycle, hour by hour.
	auto Cycle=[](float SoilTerm,Water Kind,bool Treated,float Hands0,float Spores,float Carried)
	{
		float Sum=0,Hands=Hands0;
		for (int h=0;h<72;++h)
		{
			Sum+=Pressure(SoilTerm,WaterRisk(Kind,Treated,Carried),Spores,Hands);
			Hands=HandsDecay(Hands,1.f);
			Carried=std::max(0.f,Carried-1.f);
		}
		return Mean(Sum,72.f);
	};
	// Clean site, clean hands: nothing happens.
	assert(Growing(true,false,Cycle(0,Water::Rain,false,0,0,0),72,T)==State::Stable);
	// One dirty visit on rain-fed ground is noticed by nobody.
	assert(Cycle(0,Water::Rain,false,3,0,0)<2.f);
	// Pool water and a farmer straight off the native rows: contaminated, not mutated.
	const float Mixed=Cycle(0,Water::Pool,false,3,0,0);
	assert(Mixed>=2.f && Mixed<4.f);
	// The same on thermal ground mutates...
	assert(Mutates(true,Cycle(2,Water::Pool,false,3,0,0),T));
	// ...and each fix alone pulls it back under: ash, clean water, treated water, a wash.
	assert(!Mutates(true,Cycle(SoilNow(2,LimeHours),Water::Pool,false,3,0,0),T));
	assert(!Mutates(true,Cycle(2,Water::Pool,false,3,0,72),T));
	assert(!Mutates(true,Cycle(2,Water::Pool,true,3,0,0),T));
	assert(!Mutates(true,Cycle(2,Water::Pool,false,0,0,0),T));
	// Two mutated neighbours beside pool water and dirty hands spread it.
	assert(Mutates(true,Cycle(0,Water::Pool,false,3,2,0),T));
	// Brine on thermal ground needs nothing else.
	assert(Mutates(true,Cycle(2,Water::Brine,false,0,0,0),T));
	std::puts("Crops: soil, water, hands, dose over a cycle, each remedy and spread passed");
}
