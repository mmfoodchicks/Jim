// g++ -std=c++20 -O2 -Wall -Wextra -Werror Tools/Tests/pressure_rules.cpp -o /tmp/pressure_rules && /tmp/pressure_rules
#include "../../Source/QuietRiftEnigma/Public/Wildlife/QRPressureRules.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace QRPressure;

static float DaysUntil(float Goal, const Camp& C)
{
	float P = 0.f;
	for (int H=0; H<24*60; ++H)
	{
		if (P>=Goal) return float(H)/24.f;
		P = Step(P,C,(H%24)>=12,1.f);   // the clock starts at dawn
	}
	return 1e9f;
}

int main()
{
	// Three camps. Two people with a fire and a few cuts of meat are left
	// alone; five who eat well are looked over and now and then visited by a
	// loner; a yard full of animals, machines and butchering draws packs.
	Camp Small; Small.Light=.2f; Small.Food=10.f; Small.RawKg=2.f;
	Camp Five; Five.Light=.4f; Five.Food=50.f; Five.RawKg=8.f; Five.Noise=.15f; Five.Carrion=2.f;
	Camp Yard; Yard.Light=.6f; Yard.Food=60.f; Yard.RawKg=15.f; Yard.Noise=.5f; Yard.Carrion=8.f; Yard.Herd=3.f;
	float Lowest = 1000.f;
	for (const Visitor& V : Visitors) Lowest = std::min(Lowest,V.Threshold);
	assert(Settles(Small)<TracksAt && Settles(Small)>10.f);
	assert(Settles(Five)>Lowest && Settles(Five)<55.f);
	assert(Settles(Yard)>=80.f);
	const float FirstLoner = DaysUntil(Lowest,Five), FirstPack = DaysUntil(55.f,Yard);
	assert(FirstLoner>1.f && FirstLoner<8.f);
	assert(FirstPack>.9f && FirstPack<3.f);

	// More of anything draws more; a pit draws less; light only at night.
	for (bool bNight : {false,true})
	{
		const float Was = Growth(Five,bNight);
		Camp C = Five; C.Noise+=.2f; assert(Growth(C,bNight)>Was);
		C = Five; C.Carrion+=3.f; assert(Growth(C,bNight)>Was);
		C = Five; C.RawKg+=5.f; assert(Growth(C,bNight)>Was);
		C = Five; C.Food+=5.f; assert(Growth(C,bNight)>Was);
		C = Five; C.Herd+=1.f; assert(Growth(C,bNight)>Was);
		C = Five; C.Clean=1.f; assert(Growth(C,bNight)<Was);
		C = Five; C.Light+=.3f; assert(bNight ? Growth(C,true)>Was : Growth(C,false)==Was);
	}
	// The night gives more than the day, whatever the camp.
	assert(Growth(Small,true)>Growth(Small,false));

	// Bounds, long skips, nothing left.
	Camp Everything{5.f,5.f,500.f,500.f,5000.f,50.f,0.f};
	assert(Step(0.f,Everything,true,10000.f)<=100.f && Step(99.f,Camp{},false,240.f)<12.f);
	assert(Step(40.f,Five,false,0.f)==40.f && Step(40.f,Five,false,-5.f)==40.f);
	const float Slept = Step(20.f,Five,true,8.f);
	float Awake = 20.f;
	for (int I=0; I<8; ++I) Awake = Step(Awake,Five,true,1.f);
	assert(Slept>Awake-.01f && Slept<Awake+.01f);
	const float Halves = Step(Step(20.f,Five,true,.5f),Five,true,.5f);
	assert(Halves>Step(20.f,Five,true,1.f)-.05f && Halves<Step(20.f,Five,true,1.f)+.05f);

	// The reason given is the one that weighs most, and one that can be mended
	// goes before the plain fact that there is food.
	Cause Because[2];
	assert(Why(Camp{},Because)==0 && Because[0]==Cause::None);
	assert(Why(Yard,Because)==2 && Because[0]==Cause::Herd);
	Camp Meat; Meat.Carrion=10.f; Meat.Food=60.f;
	assert(Why(Meat,Because)==2 && Because[0]==Cause::Carrion && Because[1]==Cause::Food);
	for (Cause What : Causes) assert(std::strlen(Said(What))>0);
	assert(!*Said(Cause::None));

	// Who dares, and how often.
	assert(sizeof(Visitors)/sizeof(Visitors[0])==7);
	for (const Visitor& V : Visitors)
	{
		assert(Find(V.Species)==&V && V.Threshold>=35.f && V.Threshold<=75.f && V.Night>=1.2f && V.Night<=1.5f);
		assert(Dares(V,10.f)<0.f && Dares(V,100.f)>0.f);
	}
	assert(!Find("PRD_NEEDLE_MAW") && !Find("PRD_VANE_RIPPERS_GALEPACK") && !Find(""));
	assert(Chance(-1.f,0)==0.f && Chance(0.f,0)>=.1f && Chance(60.f,0)<=.5f);
	assert(Chance(10.f,4)<Chance(10.f,0) && Chance(10.f,100)>0.f);
	// Over one night a pack that just dares comes three times out of four.
	float None = 1.f;
	for (int I=0; I<12; ++I) None *= 1.f-Chance(0.f,0);
	assert(None>.1f && None<.35f);

	// Driven off, they leave the camp alone for longer than when they were fed.
	// The clock starts at dawn and nights are its second half: a visit in the
	// middle of one night can be followed by one the next night, or not.
	for (float At : {13.f,18.f,23.f})
	{
		assert(At+RestHours(true)<48.f);
		assert(At+RestHours(false)>48.f && At+RestHours(false)<72.f);
	}
	auto Again = [&](bool bFed)
	{
		float P = After(60.f,bFed);
		int H = 0;
		for (; P<55.f && H<1000; ++H) P = Step(P,Yard,(H%24)>=12,1.f);
		return H;
	};
	const int Fed = Again(true), Beaten = Again(false);
	assert(Beaten>Fed+4 && Beaten<72);

	assert(HadEnough(4,2) && !HadEnough(5,2) && HadEnough(1,1) && !HadEnough(3,1) && !HadEnough(0,0));
	assert(MealKg(30.f)==1.f && MealKg(1000.f)==6.f && MealKg(100.f)>MealKg(50.f));
	assert(PackKg>MealKg(1000.f) && DecoyCm>StageMaxCm && CampCm<StageMinCm && SeenFromCm>=StageMaxCm);
	assert(GetsThrough(0,0,false)>GetsThrough(2,0,false) && GetsThrough(9,9,true)>=.1f);

	// People: company is safety, and nobody is bitten to the last drop.
	assert(GoesFor(0,1.f) && GoesFor(1,.5f) && !GoesFor(2,1.f) && !GoesFor(0,.3f));
	for (bool bFar : {false,true})
	{
		assert(MindedCm(false,false,bFar)<MindedCm(true,false,bFar));
		assert(MindedCm(true,false,bFar)<MindedCm(true,true,bFar));
	}
	assert(MindedCm(true,true,true)<=CampCm && AmongUsCm<CampCm);
	// They run clear of the place where they minded it, and no further than out
	// of the camp's middle. Through a wall only what is right outside counts.
	assert(RunFromCm>=1.9f*MindedCm(false,false,true) && RunFromCm<=AmongUsCm);
	assert(.75f*RunFromCm>MindedCm(false,false,true) && ThroughWallsCm<MindedCm(false,false,false)/2);
	// Two of them through a timber wall (650) in well under the time they
	// give it, through a plated stone gate (1870) only just.
	const auto Through = [](float Hp, float Blow, int Heads) { return Hp/(Blow*float(Heads))*3.f; };
	assert(Through(650.f,45.f,DigTogether)<30.f && Through(650.f,45.f,1)<DigSeconds);
	assert(Through(1870.f,45.f,DigTogether)<DigSeconds && Through(1870.f,45.f,1)>DigSeconds);

	// Noise: shots add up, and quiet work does not carry.
	assert(OfShot(1200.f)==0.f && OfShot(12000.f)>=.2f && OfShot(90000.f)<=.25f);
	assert(OfMachines(0,0)==0.f && OfMachines(1,0)>=.25f && OfMachines(9,20)<=.6f);
	assert(OfLights(0,0)==0.f && OfLights(3,10)==1.f);

	// Meat by its name.
	for (const char* Raw : {"FOD_RAW_MEAT","FOD_BOAR_MEAT","FOD_DRAY_MEAT_LARGE","MAT_BULK_MEAT_SACK","FOD_IRONSTAG_MEAT"})
		assert(IsRawMeat(Raw));
	for (const char* Not : {"FOD_COOKED_MEAT","FOD_JERKY_STRIP","FOD_LATTICE_TUBER","MAT_LOG","","FOD_"})
		assert(!IsRawMeat(Not));
	assert(KeepsShut("PL_COLD_STORE_T1") && !KeepsShut("PL_DRYING_RACK_T0") && !KeepsShut(""));

	std::printf("pressure_rules: ok (camps settle at %.0f, %.0f and %.0f; first loner after %.1f days, first pack after %.1f; back after %d h fed, %d h beaten)\n",
		Settles(Small),Settles(Five),Settles(Yard),FirstLoner,FirstPack,Fed,Beaten);
}
