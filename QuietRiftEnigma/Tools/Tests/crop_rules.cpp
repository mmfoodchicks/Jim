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

	// What stands on the bed: bare, then four stages that only ever grow.
	static_assert(StageOf(false,true,72,72)==Stage::Bare && StageOf(true,false,0,72)==Stage::Bare);
	static_assert(StageOf(true,false,6,72)==Stage::Sprout && StageOf(true,false,30,72)==Stage::Young);
	static_assert(StageOf(true,false,60,72)==Stage::Grown && StageOf(true,false,72,72)==Stage::Grown);
	static_assert(StageOf(true,true,72,72)==Stage::Ripe && StageOf(true,false,5,0)==Stage::Bare);
	for (int h=1;h<=72;++h)
	{
		const float Was=SizeAt(StageOf(true,false,float(h-1),72)), Is=SizeAt(StageOf(true,false,float(h),72));
		assert(Is>=Was && Is<SizeAt(Stage::Ripe));
	}
	// Each step is one a player can see.
	static_assert(SizeAt(Stage::Young)>=2*SizeAt(Stage::Sprout) && SizeAt(Stage::Grown)>=1.5f*SizeAt(Stage::Young) &&
		SizeAt(Stage::Ripe)>=1.2f*SizeAt(Stage::Grown));

	static_assert(PlantOf("FOD_LATTICE_TUBER")==Plant::Bulb && PlantOf("FOD_POTATO_EARTH")==Plant::Leaf);
	static_assert(PlantOf("FOD_POTATO_MUTATED")==Plant::Leaf && PlantOf("FOD_MAWCAP_CAP")==Plant::Cap);
	static_assert(PlantOf("FOD_GRAIN_SACK")==Plant::Reed && PlantOf("MUT_FOD_LATTICE_TUBER")==Plant::Bulb);
	static_assert(PlantOf("")==Plant::Leaf);

	// A model fits its room at any import size and never pokes out of it.
	for (Plant Kind : {Plant::Leaf,Plant::Bulb,Plant::Reed,Plant::Cap,Plant::Cup,Plant::Thorn})
		for (float Import : {.01f,1.f,100.f})
			for (float H : {24.f,80.f,131.f})
				for (float W : {30.f,67.f,100.f})
				{
					const float S=Fit(RoomFor(Kind),H*Import,W*Import);
					if (S==0.f) { assert(Import==.01f); continue; }
					assert(S*H*Import<=RoomFor(Kind).HeightCm*1.001f && S*W*Import<=RoomFor(Kind).WidthCm*1.001f);
				}
	static_assert(Fit(RoomFor(Plant::Bulb),0,10)==0.f);

	// Rows: inside the bed, no two plants on one spot, rows further apart
	// than the plants in them.
	for (int a=0;a<BedPlants;++a)
	{
		assert(std::fabs(RowX(a))<=.85f && std::fabs(RowY(a))<=.85f);
		for (int b=0;b<a;++b) assert(std::fabs(RowX(a)-RowX(b))+std::fabs(RowY(a)-RowY(b))>.35f);
	}
	assert(RowY(RowPlants)-RowY(0)>RowX(1)-RowX(0));

	for (unsigned Seed : {0u,1u,2u,77u,123456u})
	{
		int Clean=0,Sick=0,Turned=0;
		float CleanLean=0,SickLean=0,SickTall=0,CleanTall=0,TurnedTall=0;
		for (int i=0;i<BedPlants;++i)
		{
			assert(!StemAt(Stage::Bare,State::Stable,Seed,i).bUp);
			const FStem C=StemAt(Stage::Ripe,State::Stable,Seed,i), S=StemAt(Stage::Ripe,State::Contaminated,Seed,i),
				M=StemAt(Stage::Ripe,State::Mutated,Seed,i);
			// Asked twice, the same plant.
			assert(StemAt(Stage::Ripe,State::Stable,Seed,i).TurnDeg==C.TurnDeg);
			Clean+=C.bUp; Sick+=S.bUp; Turned+=M.bUp;
			CleanLean=std::max(CleanLean,C.LeanDeg); CleanTall=std::max(CleanTall,C.Height);
			TurnedTall=std::max(TurnedTall,M.Height);
			if (S.bUp) { SickLean=SickLean==0?S.LeanDeg:std::min(SickLean,S.LeanDeg); SickTall=std::max(SickTall,S.Height); }
			// The first shoots all look alike.
			assert(StemAt(Stage::Sprout,State::Contaminated,Seed,i).bUp);
		}
		// Whole rows when clean; a contaminated bed has gaps, droops and is
		// shorter; a mutated one is full and taller than any clean plant.
		assert(Clean==BedPlants && Turned==BedPlants);
		assert(Sick>=BedPlants/2 && Sick<=BedPlants*3/4);
		assert(SickLean>=4*CleanLean && SickTall<CleanTall && TurnedTall>CleanTall);
	}
	assert(!StemAt(Stage::Ripe,State::Stable,1,BedPlants).bUp && !StemAt(Stage::Ripe,State::Stable,1,-1).bUp);
	// The dice cover their range.
	float Low=1,High=0;
	for (int i=0;i<200;++i) { const float D=Dice(9,i,1); Low=std::min(Low,D); High=std::max(High,D); }
	assert(Low>=0.f && High<=1.f && Low<.1f && High>.9f);

	// What can be sown: every crop once, and a trial only for the wild ones.
	// Water is worth having, never a must.
	for (const FCrop& One : Crops)
	{
		int Same=0;
		for (const FCrop& Other : Crops) Same+=Other.Id==One.Id;
		assert(Same==1 && One.Hours>=48.f && One.Hours<=120.f && One.Times>=1.f && One.Times<=3.f);
		assert(FindCrop(One.Id)==&One);
	}
	static_assert(!FindCrop("FOD_LATTICE_TUBER")->bWild && !FindCrop("FOD_POTATO_EARTH")->bWild && FindCrop("FOD_REED_GRAIN")->bWild);
	static_assert(!FindCrop("FOD_POTATO_MUTATED") && !FindCrop(""));
	static_assert(Pace(false,true)==1.f && Pace(false,false)==1.f && Pace(true,true)>1.f && Pace(true,false)<1.f);
	// One trial beside potatoes with pool water and dirty hands doesn't turn
	// them, four can.
	assert(!Mutates(true,Cycle(0,Water::Pool,false,3,TrialSpores,0),T) && Mutates(true,Cycle(0,Water::Pool,false,3,4*TrialSpores,0),T));

	std::puts("Crops: soil, water, hands, dose over a cycle, each remedy, spread and what stands on the bed passed");
}
