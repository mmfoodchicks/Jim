// g++ -std=c++20 -Wall -Wextra -Werror weather_rules.cpp -o /tmp/weather_rules && /tmp/weather_rules
//
// Weather: signs before it, a price in the open, nothing under a roof, and
// never a death sentence for somebody who went for cover.
#include "../../Source/QuietRiftEnigma/Private/QRWeatherRules.h"
#include "../../Source/QuietRiftEnigma/Private/QRHazardRules.h"
#include "../../Source/QuietRiftEnigma/Private/QRFirstNight.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>

using namespace QRWeather;

static constexpr float RealSecondsPerHour=50.f;   // a game day is 1200 real seconds

int main()
{
	// What comes: only what fits the time of day, never the same twice, and
	// over many rolls every kind that can come does.
	for (int Night=0; Night<2; ++Night) for (int Last=0; Last<=Kinds; ++Last)
	{
		std::set<int> Seen;
		for (int I=0; I<=1000; ++I)
		{
			const ESky Next=Pick(float(I)/1000.f,Night!=0,ESky(Last));
			assert(Next!=ESky::Clear && int(Next)!=Last && Weight(Next,Night!=0)>0);
			Seen.insert(int(Next));
		}
		int Can=0;
		for (int I=1; I<=Kinds; ++I) Can+=I!=Last && Weight(ESky(I),Night!=0)>0;
		assert(int(Seen.size())==Can && Can>=4);
	}
	assert(Weight(ESky::HeatWave,true)==0 && Weight(ESky::IceFog,false)==0);
	assert(StrengthOf(0.f)==WeakestStrength && StrengthOf(1.f)==1.f && StrengthOf(7.f)==1.f);

	// Signs: in time to reach a roof. 350 cm/s walking, 100 real seconds.
	assert(SignAt(2.f,false)==ESign::Sky && SignAt(2.1f,false)==ESign::None);
	assert(SignAt(9.f,true)==ESign::Spire && SignAt(9.f,false)==ESign::None && SignAt(1.f,true)==ESign::Sky);
	assert(SignHours*RealSecondsPerHour*3.5f>=300.f);

	// Under a roof nothing chokes or burns, except gas beside the vents.
	for (int K=0; K<=Kinds; ++K) for (float S : {.3f,.65f,1.f})
	{
		const FBody Inside=On(ESky(K),S,1.f,0.f), Open=On(ESky(K),S,0.f,0.f), Wood=On(ESky(K),S,Trees,0.f);
		assert(!Inside.Harms());
		assert(Wood.Air<=Open.Air && Wood.Taint<=Open.Taint && Wood.Thirst<=Open.Thirst);
		assert(Open.Thirst>=1.f && Open.Thirst<=2.f && std::fabs(Open.Shift)<=4.f);
	}
	assert(On(ESky::VentEruption,1.f,1.f,1.f).Harms());
	assert(!On(ESky::MagneticStorm,1.f,0.f,1.f).Harms() && !On(ESky::Clear,1.f,0.f,1.f).Harms());

	// Somebody who stays out: the longest weak storm never gets them, an
	// average one very nearly, a full one well before it is over. By then
	// they have had a minute's warning on the oxygen bar or the skin.
	auto Choke=[](float S) { return 100.f/(On(ESky::DustStorm,S,0.f,0.f).Air*QRHazard::FoulAir); };
	auto Poison=[](float S) { return QRHazard::DoseFull/(On(ESky::AcidRain,S,0.f,0.f).Taint*QRHazard::DosePerSecond); };
	const float Longest=LongestHours*RealSecondsPerHour, Middle=5.f*RealSecondsPerHour;
	assert(Choke(WeakestStrength)>Longest && Poison(WeakestStrength)>Longest);
	assert(Choke(.65f)<Middle && Choke(.65f)>.7f*Middle && Poison(.65f)<Middle && Poison(.65f)>.7f*Middle);
	assert(Choke(1.f)>120.f && Poison(1.f)>120.f);
	// The felt warning comes at half: a full minute to act at the worst.
	assert(Poison(1.f)*QRHazard::DoseFelt/QRHazard::DoseFull>60.f);
	// On hot ground it is a matter of seconds, as in a wreck room, half as fast.
	const float Vent=100.f/(On(ESky::VentEruption,1.f,0.f,1.f).Air*QRHazard::FoulAir);
	assert(Vent>25.f && Vent<40.f);
	assert(VentShare(true,9999.f)==1.f && VentShare(false,200.f)==1.f && VentShare(false,600.f)==.5f && VentShare(false,900.f)==0.f);

	// Cold: a night in ice fog freezes you in the open, warm clothes halve it,
	// a fire holds it off. Heat overheats by day; a roof takes care of that.
	const double Fog=On(ESky::IceFog,1.f,0.f,0.f).Shift, Heat=On(ESky::HeatWave,1.f,0.f,0.f).Shift;
	assert(QRFirstNight::Target(true,Fog,false,false)<35.);
	assert(QRFirstNight::Target(true,Fog,false,false,true)>QRFirstNight::Target(true,Fog,false,false));
	assert(QRFirstNight::Target(true,Fog,true,true)>36.);
	assert(QRFirstNight::Target(false,Heat,false,false)>38.5 && QRFirstNight::Target(false,Heat,true,false)<38.);
	// Warm clothes do nothing about heat.
	assert(QRFirstNight::Target(false,Heat,false,false,true)==QRFirstNight::Target(false,Heat,false,false));

	// Eyes, guns, wires.
	for (int K=0; K<=Kinds; ++K)
	{
		assert(Sight(ESky(K),1.f)>=.29f && Sight(ESky(K),1.f)<=1.f && Sight(ESky(K),0.f)==1.f);
		assert(Fouling(ESky(K),1.f,0.f)<=2.f && Fouling(ESky(K),1.f,1.f)==1.f);
		assert(GridLoad(ESky(K),1.f)<=2.f && WallWear(ESky(K),0.f)==1.f);
	}
	assert(Fouling(ESky::DustStorm,1.f,0.f)==2.f && Sight(ESky::IceFog,1.f)<Sight(ESky::DustStorm,1.f));
	assert(Jams(ESky::MagneticStorm,.5f) && !Jams(ESky::MagneticStorm,.4f) && !Jams(ESky::DustStorm,1.f));

	// People's eyes: 13 m or so in the thickest fog, what stands before them
	// always, clear air changes nothing, and a lamp helps till it is thick.
	assert(SeenAt(5000.f,1.f)==5000.f && SeenAt(900.f,Sight(ESky::IceFog,1.f))==900.f);
	for (int K=0; K<=Kinds; ++K)
		for (float Cm=300.f; Cm<=30000.f; Cm+=700.f)
		{
			const float Seen=SeenAt(Cm,Sight(ESky(K),1.f));
			assert(Seen<=Cm && Seen>=std::min(Cm,1200.f));
		}
	assert(SeenAt(5000.f,Sight(ESky::IceFog,1.f))<1600.f);
	assert(Sight(ESky::IceFog,1.f)<Blind && Sight(ESky::DustStorm,1.f)<Blind && Sight(ESky::VentEruption,1.f)>=Blind);

	// Who goes in: from two fifths up, for what hurts. Fog only stops the
	// scouts, heat and a magnetic storm nobody.
	assert(DrivesIn(ESky::DustStorm,.4f) && DrivesIn(ESky::AcidRain,1.f) && DrivesIn(ESky::VentEruption,.5f));
	assert(!DrivesIn(ESky::DustStorm,.39f) && !DrivesIn(ESky::IceFog,1.f) && HoldsUp(ESky::IceFog,.4f));
	assert(!HoldsUp(ESky::HeatWave,1.f) && !HoldsUp(ESky::MagneticStorm,1.f) && !HoldsUp(ESky::Clear,1.f));
	assert(StormRisk(-1.)==0. && StormRisk(2.)>.05 && StormRisk(2.)<.07 && StormRisk(400.)<=.2);
	assert(NoRoofMorale<0.f && NoRoofMorale>=-5.f);

	// Beds: an average acid rain costs a third, the worst one stops at the cap,
	// what grows here anyway shrugs most of it off.
	const float Acid=CropHarm(ESky::AcidRain,.65f,false,false)*5.f;
	assert(Acid>.28f && Acid<.38f);
	assert(CropHarm(ESky::AcidRain,1.f,false,false)*LongestHours<=WorstCropLoss+.001f);
	assert(CropHarm(ESky::AcidRain,1.f,true,false)<.5f*CropHarm(ESky::AcidRain,1.f,false,false));
	assert(CropHarm(ESky::HeatWave,1.f,false,true)<.5f*CropHarm(ESky::HeatWave,1.f,false,false));
	assert(CropHarm(ESky::MagneticStorm,1.f,false,false)==0.f && CropHarm(ESky::Clear,1.f,false,false)==0.f);

	// Words: there, short enough for a HUD line, and each one its own.
	std::set<std::string> All;
	for (int K=1; K<=Kinds; ++K)
		for (const char* Copy : {Sign(ESky(K)),Start(ESky(K)),End(ESky(K)),Name(ESky(K))})
		{
			assert(*Copy && std::strlen(Copy)<=84);
			assert(All.insert(Copy).second);
		}
	std::printf("weather: dust chokes in %.0f s at full strength, acid poisons in %.0f s, vent gas in %.0f s\n",
		Choke(1.f),Poison(1.f),Vent);
	return 0;
}
