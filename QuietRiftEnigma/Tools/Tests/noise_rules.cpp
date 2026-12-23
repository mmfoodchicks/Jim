// g++ -std=c++17 -Wall -Wextra -Wshadow noise_rules.cpp -o noise_rules && ./noise_rules
#include "../../Source/QuietRiftEnigma/Private/QRNoiseRules.h"
#include "../../Source/QuietRiftEnigma/Private/QRStanceArt.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace QRNoiseRules;
using G=QRFootRules::ESurface;

static bool Near(float A, float B) { return std::fabs(A-B)<.01f*std::fmax(1.f,std::fabs(B)); }

int main()
{
	// The plain case is what the animals heard before there was a rule.
	assert(Near(HeardAt(PaceOf(0.f,false),EStance::Standing,1.f),160.f));
	assert(Near(HeardAt(PaceOf(0.f,false),EStance::Crouched,1.f),160.f));
	assert(Near(HeardAt(PaceOf(150.f,false),EStance::Crouched,1.f),400.f));
	assert(Near(HeardAt(PaceOf(350.f,false),EStance::Standing,1.f),1000.f));
	assert(Near(HeardAt(PaceOf(600.f,true),EStance::Standing,1.f),2400.f));
	// An animal has no sprint key: its speed says it.
	assert(PaceOf(460.f,false)==EPace::Run && PaceOf(440.f,false)==EPace::Walk);
	// Half a pack slows a sprint below 450 cm/s. It is still a sprint.
	assert(PaceOf(600.f*(1.f-.55f*.6f),true)==EPace::Run);
	// Holding the key against a wall is not.
	assert(PaceOf(5.f,true)==EPace::Still);

	// Ground.
	assert(Surface(G::Dirt)==1.f && Surface(G::Concrete)==1.f && Surface(G::None)==1.f);
	assert(Surface(G::Sand)<1.f && Surface(G::Snow)<1.f);
	for (G Loud : {G::Leaves,G::Wood,G::Slush,G::Gravel,G::Metal,G::Glass}) assert(Surface(Loud)>1.f);
	assert(Surface(G::Metal)>Surface(G::Gravel) && Surface(G::Gravel)>Surface(G::Leaves));

	// Pack and sled.
	assert(Load(0.f)==1.f && Load(.5f)==1.f && Near(Load(.75f),1.15f) && Near(Load(1.f),1.3f) && Near(Load(4.f),1.3f));
	assert(Load(-1.f)==1.f);
	assert(Sled(-1.f)==1.f && Near(Sled(0.f),1.3f) && Near(Sled(1.f),1.7f) && Near(Sled(3.f),1.7f));

	// Weather.
	for (int W=0; W<=int(EWeather::MagneticStorm); ++W)
	{
		assert(Weather(EWeather(W),0.f)==1.f);
		for (float I : {.25f,.5f,1.f,2.f}) assert(Weather(EWeather(W),I)<=1.f && Weather(EWeather(W),I)>=.5f);
	}
	assert(Near(Weather(EWeather::DustStorm,1.f),.5f));
	assert(Weather(EWeather::DustStorm,1.f)<Weather(EWeather::AcidRain,1.f));
	assert(Weather(EWeather::IceFog,1.f)==1.f && Weather(EWeather::None,1.f)==1.f);

	// In every mix a faster pace is louder, a crouch quieter, and nobody is
	// quieter than standing still.
	for (int S=0; S<=int(G::None); ++S)
	for (float R : {0.f,.6f,1.f})
	for (float D : {-1.f,0.f,1.f})
	for (int W=0; W<=int(EWeather::MagneticStorm); ++W)
	{
		const float Around=Surface(G(S))*Load(R)*Sled(D)*Weather(EWeather(W),1.f);
		const float Still=HeardAt(EPace::Still,EStance::Standing,Around);
		const float Creep=HeardAt(EPace::Walk,EStance::Crouched,Around);
		const float Walk=HeardAt(EPace::Walk,EStance::Standing,Around);
		const float Run=HeardAt(EPace::Run,EStance::Standing,Around);
		assert(Still==StillCm && Creep>=Still && Creep<Walk && Walk<Run);
		assert(HeardAt(EPace::Walk,EStance::Riding,Around)>Walk);
		assert(D>=0.f || Run<FullCm);   // room on the meter for a shot (nobody runs with a sled)
	}
	// Dragging a full sled is louder than walking and not as loud as running.
	assert(HeardAt(EPace::Walk,EStance::Standing,Sled(1.f))<RunCm);
	// Creeping over sand in a storm: closer than two body lengths and a half.
	assert(HeardAt(EPace::Walk,EStance::Crouched,Surface(G::Sand)*Weather(EWeather::DustStorm,1.f))<=160.f);

	// The meter: quarters you can tell apart, full for a shot.
	assert(Level(0.f)==0.f && Level(StillCm)==0.f && Level(FullCm)==1.f && Level(20000.f)==1.f);
	assert(std::fabs(Level(400.f)-.25f)<.03f);
	assert(std::fabs(Level(WalkCm)-.5f)<.03f);
	assert(std::fabs(Level(RunCm)-.75f)<.03f);
	float Last=-1.f;
	for (float Cm=0.f; Cm<8000.f; Cm+=40.f) { assert(Level(Cm)>=Last); Last=Level(Cm); }
	assert(AfterBlow(9000.f,0.f)==9000.f && AfterBlow(9000.f,BlowSeconds)==0.f && AfterBlow(9000.f,60.f)==0.f);
	assert(AfterBlow(9000.f,.3f)>AfterBlow(9000.f,.6f));

	// Raiders: 11 m for a rabble, 26 m for a captain (QRRaidPartyAI).
	for (float Look : {1100.f,1500.f,2200.f,2600.f})
	{
		assert(Noticed(Look,WalkCm,EStance::Standing)==Look);              // as it always was
		assert(Noticed(Look,400.f,EStance::Crouched)==Look*.5f);            // creeping halves it
		assert(Noticed(Look,StillCm,EStance::Standing)==Look);             // a post in the open is still seen
		assert(Noticed(Look,RunCm*1.7f,EStance::Standing)<=Look*1.5f);     // never past where they lose it
		assert(Noticed(Look,RunCm,EStance::Standing)>=Noticed(Look,WalkCm,EStance::Standing));
	}
	assert(Noticed(1100.f,RunCm,EStance::Standing)==1650.f);
	// Flat on the ground: quieter than a crouch and seen from less far.
	assert(HeardAt(EPace::Walk,EStance::Prone,1.f)<HeardAt(EPace::Walk,EStance::Crouched,1.f));
	assert(Noticed(2000.f,StillCm,EStance::Prone)<Noticed(2000.f,StillCm,EStance::Crouched));
	assert(Shows(EStance::Prone)<=Shows(EStance::Crouched)*FlatterThanCrouched+1e-4f);

	// The signs beside the meter: something to see, and no two alike.
	for (int P=0; P<int(QRStanceArt::Pose::Count); ++P)
	{
		const auto Sign=QRStanceArt::Figure(QRStanceArt::Pose(P));
		const auto Drawn=std::count(Sign.Pixels.begin(),Sign.Pixels.end(),0xffffffffu);
		assert(Drawn>300 && Drawn<1200);
		for (int O=0; O<P; ++O) assert(QRStanceArt::Figure(QRStanceArt::Pose(O)).Pixels!=Sign.Pixels);
	}

	std::puts("Noise: pace, stance, ground, pack, sled, weather, the meter, its signs and the raiders passed");
}
