// g++ -std=c++20 -Wall -Wextra -Wshadow Tools/Tests/remnant_rules.cpp -o /tmp/remnant && /tmp/remnant
#include "../../Source/QuietRiftEnigma/Public/QRRemnantRules.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <string>
using namespace QRRemnant;

namespace
{
	std::set<std::string> Ids(const char* Table, int Column)
	{
		std::ifstream In(std::string("Content/QuietRift/Data/")+Table);
		if (!In) In.open(std::string("../../Content/QuietRift/Data/")+Table);
		assert(In && "run from QuietRiftEnigma or from Tools/Tests");
		std::set<std::string> Out;
		std::string Line;
		while (std::getline(In,Line))
		{
			std::size_t From=0;
			for (int I=0;I<Column && From!=std::string::npos;++I) From=Line.find(',',From)+1;
			Out.insert(Line.substr(From,Line.find(',',From)-From));
		}
		return Out;
	}

	// Seconds of the same thing until the site is in a state; -1: never.
	float Until(EDesign D, EWake Want, float Rate, float Rest, bool bSteady=false)
	{
		FMachine M;
		for (int S=0;S<3600;++S)
		{
			if (M.State==Want) return float(S);
			Pass(M,Of(D),1.f,Rate,Rest,bSteady);
		}
		return -1.f;
	}
}

int main()
{
	// The saved numbers: old ones keep their meaning, every state comes back.
	static_assert(SavedOf(EWake::Dormant)==0 && SavedOf(EWake::Warm)==1 && SavedOf(EWake::Active)==2 &&
		SavedOf(EWake::Overclock)==3 && SavedOf(EWake::Dead)==5);
	static_assert(WakeOf(4)==EWake::Warm && WakeOf(-1)==EWake::Dormant && WakeOf(99)==EWake::Dormant);
	for (int W=0;W<int(EWake::Count);++W) assert(WakeOf(SavedOf(EWake(W)))==EWake(W));

	// Everything takes a while; the cell, where the air is bad, longest.
	for (int J=int(EJob::Search);J<int(EJob::Count);++J)
		for (int S=0;S<int(ESpot::Count);++S)
			assert(SecondsFor(EJob(J),ESpot(S))>=4.f && SecondsFor(EJob::Search,ESpot(S))<=SecondsFor(EJob::Search,ESpot::Cell));

	// The more it is awake the more it hurts and the more it teaches; dead is safe.
	static_assert(Of(EWake::Dormant).Danger<Of(EWake::Warm).Danger && Of(EWake::Warm).Danger<Of(EWake::Active).Danger &&
		Of(EWake::Active).Danger<Of(EWake::Overclock).Danger && Of(EWake::Dead).Danger==0.f);
	static_assert(Of(EWake::Dormant).Study<Of(EWake::Warm).Study && Of(EWake::Active).Study<Of(EWake::Overclock).Study &&
		Of(EWake::Dead).Study<Of(EWake::Dormant).Study);

	for (int I=0;I<int(EDesign::Count);++I)
	{
		const EDesign Id=EDesign(I);
		const FDesign& D=Of(Id);
		assert(D.Warm<D.Active && D.Active<D.Over && D.Over<100.f && D.Warm>StepBack);

		// Left alone it stays asleep, whoever holds it.
		for (int H=0;H<int(EHold::Count);++H)
			assert(Until(Id,EWake::Warm,0.f,RestOf(D,EHold(H),false,false,0,false))<0.f);
		// Somebody at the heart: warm in half a minute or so, awake after the
		// first minute, never overclocked before anybody can act.
		const float Deep=DeepRate*D.Close;
		const float W=Until(Id,EWake::Warm,Deep,5.f), A=Until(Id,EWake::Active,Deep,5.f), O=Until(Id,EWake::Overclock,Deep,5.f);
		assert(W>=10.f && W<=40.f && A>W+10.f && A<=75.f && O>=40.f && O>A+15.f);
		// Crouching gives more than twice the time.
		assert(Until(Id,EWake::Active,Deep*CrouchShare,5.f)>2.f*A);

		// It calms again when left alone.
		FMachine M; M.Level=D.Active+2.f; Settle(M,D);
		assert(M.State==EWake::Active);
		int S=0;
		while (M.State!=EWake::Dormant && S<3600) { Pass(M,D,1.f,0.f,5.f,false); ++S; }
		assert(M.State==EWake::Dormant && S>120 && S<600);

		// An overclock ends by itself, leaves it warm, and cannot be farmed.
		M=FMachine(); M.Level=99.f; assert(Settle(M,D) && M.State==EWake::Overclock && M.OverLeft==D.OverSeconds);
		assert(!Kick(M,D,ECause::Taken,50.f,false,false));
		for (S=0;M.State==EWake::Overclock;++S) Pass(M,D,1.f,2.f,5.f,false);
		assert(std::fabs(float(S)-D.OverSeconds)<=1.f && M.State==EWake::Warm && M.SpentHours>0.f);
		for (S=0;S<600;++S) Pass(M,D,1.f,2.f,5.f,false);
		assert(M.State==EWake::Active);
		M.SpentHours=0.f;
		for (S=0;S<600 && M.State!=EWake::Overclock;++S) Pass(M,D,1.f,2.f,5.f,false);
		assert(M.State==EWake::Overclock);

		// A stabilizer keeps a relay's site from ever running away.
		assert(Until(Id,EWake::Overclock,2.f,0.f,true)<0.f && Until(Id,EWake::Active,2.f,0.f,true)>0.f);
		// Dead stays dead.
		M=FMachine(); M.State=EWake::Dead;
		assert(!Kick(M,D,ECause::Hurt,100.f,false,false) && !Pass(M,D,100.f,5.f,50.f,false) && M.State==EWake::Dead);

		// Rest: a relay sleeps best, a core keeps it warm, no rest wakes it fully.
		assert(RestOf(D,EHold::Claimed,false,false,0,false)<RestOf(D,EHold::Unoccupied,false,false,0,false));
		assert(RestOf(D,EHold::Claimed,true,false,0,false)>D.Warm);
		assert(RestOf(D,EHold::Occupied,false,false,3,true)<D.Active);

		// Taking the heart while it is awake is what tips it over: the engine
		// at once, nobody else before the hands are free.
		M=FMachine(); M.Level=D.Active; Settle(M,D);
		Kick(M,D,ECause::Taken,KickHeart,false,false);
		assert(M.State==EWake::Overclock);

		// The dangers of the design document for the named two; every site has one.
		assert(Any(D.Heart));
		int Kinds=0;
		for (int P=0;P<int(ESpot::Count);++P) Kinds+=Has(Id,ESpot(P)) ? 1 : 0;
		assert(Kinds>=4 && Kinds<=6 && Has(Id,ESpot::Heart) && Has(Id,ESpot::Cache));
		assert(Has(Id,ESpot::Cell)==Any(D.Cell) && Has(Id,ESpot::Pit)==Any(D.Pit));
	}
	assert(Of(EDesign::Choir).Heart.Air>0.f && Has(EDesign::Choir,ESpot::Loft) && Has(EDesign::Choir,ESpot::Vault));
	assert(Of(EDesign::Engine).Heart.Heat>0.f && Of(EDesign::Engine).Heart.Rad>0.f && Has(EDesign::Engine,ESpot::Vault));
	// It tends to overclock; the choir hears best.
	for (int I=0;I<int(EDesign::Count);++I)
	{
		assert(I==int(EDesign::Engine) || (Designs[I].Over>Of(EDesign::Engine).Over && Designs[I].OverSeconds<Of(EDesign::Engine).OverSeconds));
		assert(I==int(EDesign::Choir) || Designs[I].Noise<Of(EDesign::Choir).Noise);
	}

	// Noise: louder and nearer is more, out of earshot is nothing.
	static_assert(KickNoise(6000.f,0.f)>KickNoise(3000.f,0.f) && KickNoise(6000.f,1000.f)>KickNoise(6000.f,5000.f) &&
		KickNoise(3000.f,3001.f)==0.f && KickNoise(0.f,0.f)==0.f);
	static_assert(KickNoise(1000000.f,0.f)<=8.f);
	// Three rifle shots at the heart wake the choir from warm.
	{
		FMachine M; M.Level=26.f; Settle(M,Of(EDesign::Choir));
		for (int I=0;I<3;++I) Kick(M,Of(EDesign::Choir),ECause::Noise,KickNoise(12000.f,500.f),false,false);
		assert(M.State==EWake::Active);
	}
	assert(CloseRate(500.f,false)>CloseRate(2000.f,false) && CloseRate(3000.f,false)==0.f && CloseRate(500.f,true)<CloseRate(500.f,false));

	// Doors.
	static_assert(!OpenIn(ESpot::Vault,EWake::Warm,false) && OpenIn(ESpot::Vault,EWake::Dormant,true) && OpenIn(ESpot::Vault,EWake::Active,false));
	static_assert(OpenIn(ESpot::Cache,EWake::Overclock,false) && !OpenIn(ESpot::Cache,EWake::Active,true) && !OpenIn(ESpot::Heart,EWake::Dead,false));
	static_assert(OpenIn(ESpot::Loft,EWake::Dormant,false) && OpenIn(ESpot::Cell,EWake::Dormant,false));

	// The eye: only awake, always with a warning, worse when overclocked, and
	// nobody dies from two strikes.
	static_assert(EyeOf(EWake::Warm).Every==0.f && EyeOf(EWake::Dead).Every==0.f);
	for (EWake W : {EWake::Active,EWake::Overclock})
	{
		const FEye E=EyeOf(W);
		assert(E.Open>=1.5f && E.Every>2.f*E.Open && E.Harm*3.f<100.f && E.ReachCm>InsideCm*.8f);
		assert(!EyeIsOpen(E,0.f) && EyeIsOpen(E,E.Every-.1f));
	}
	static_assert(EyeOf(EWake::Overclock).Every<EyeOf(EWake::Active).Every);
	int Blows=0;
	for (int I=0;I<900;++I) Blows+=VentBlowing(float(I)*.1f,1) ? 1 : 0;
	assert(Blows>300 && Blows<400);

	// Loot: the same every time, within its bounds, the first thing certain,
	// real items, and the design document's things at the named sites.
	const std::set<std::string> Items=Ids("DT_ItemStats.csv",0);
	std::set<std::string> Choir, Engine;
	for (int Seed=1;Seed<200;++Seed)
		for (int I=0;I<int(EDesign::Count);++I)
			for (int P=0;P<int(ESpot::Count);++P)
			{
				FDrop A[MostThings], B[MostThings];
				const std::uint32_t At=SeedOf(Seed,I);
				const int N=Fill(EDesign(I),ESpot(P),At,A);
				assert(N==Fill(EDesign(I),ESpot(P),At,B) && (N>0)==Has(EDesign(I),ESpot(P)));
				for (int T=0;T<N;++T)
				{
					assert(!std::strcmp(A[T].Item,B[T].Item) && A[T].Count==B[T].Count && A[T].Count>0);
					if (Seed==1 && !Items.count(A[T].Item)) std::printf("no stats row: %s\n",A[T].Item);
					assert(Items.count(A[T].Item));
					if (I==0) Choir.insert(A[T].Item);
					if (I==1) Engine.insert(A[T].Item);
				}
				if (N) assert(!std::strcmp(A[0].Item,LootOf(EDesign(I),ESpot(P)).Things[0].Item));
			}
	assert(Choir.count("TEC_REMNANT_MODULE") && Choir.count("TEC_DATA_CORE") && Choir.count("TEC_LANGUAGE_FRAGMENT"));
	assert(Engine.count("TEC_REMNANT_POWER_CORE") && Engine.count("TEC_THERMAL_STABILIZER"));
	for (const FCost& C : RelayCost) assert(Items.count(C.Item) && C.Count>0);
	for (const FCost& C : TrayGives) assert(Items.count(C.Item) && C.Count>0);
	assert(Items.count(BurnTool) && Ids("DT_TechNodes.csv",1).count(HeartNode) && Ids("DT_TechNodes.csv",1).count(GaugeNode));
	// The choir alone teaches the words.
	{
		int Words=0;
		for (const FLoot& L : Loot[0]) for (const FThing& T : L.Things) if (!std::strcmp(T.Item,"TEC_LANGUAGE_FRAGMENT")) Words+=T.Least;
		assert(Words>=WordsToSpeak);
	}

	// Own days: rare, not at the start, and not every site on the same day.
	int Days=0, Both=0;
	for (int Day=0;Day<800;++Day)
	{
		Days+=OwnDay(SeedOf(7,0),Day); Both+=OwnDay(SeedOf(7,0),Day) && OwnDay(SeedOf(7,1),Day);
		assert(Day>2 || !OwnDay(SeedOf(7,Day),Day));
	}
	assert(Days>60 && Days<140 && Both<30);
	int Third=0;
	for (int Seed=0;Seed<400;++Seed) { const int G=GarrisonSite(Seed); assert(G==2 || G==3); Third+=G==2; }
	assert(Third>120 && Third<280);
	static_assert(GarrisonOf(0)==LeastGuards && GarrisonOf(40)==5 && GarrisonOf(900)==MostGuards);
	// A camp that keeps too few at home sends nobody.
	static_assert(Spare(8)==0 && Spare(9)==3 && Spare(48)==6 && Spare(0)==0);
	static_assert(RaidSizeWith(0)==1.f && RaidSizeWith(2)>RaidSizeWith(1) && RaidSizeWith(9)==RaidSizeWith(3) && RaidSizeWith(9)<1.5f);

	// The clock of a hold. A relay draws parties, which are always seen
	// coming, also by people who slept until then; a cleared site is wanted
	// back; nobody comes to the rest.
	{
		const std::uint32_t At=SeedOf(3,2);
		FClock C;
		for (EHold H : {EHold::Unoccupied,EHold::Occupied,EHold::Reclaimed,EHold::Burned})
		{
			Wind(C,At,H,true);
			assert(C.Hours==0.f && Run(C,1000.f,true)==ENews::None);
		}
		for (int T=0;T<50;++T)
		{
			Wind(C,At,EHold::Claimed,false);
			assert(C.Hours>=PartyLeast && C.Hours<=PartyMost && !C.bWarned);
			Wind(C,At,EHold::Claimed,true);
			assert(C.Hours<=PartyMost*CoreParty && C.Hours>PartyWarning*2.f);
			Wind(C,At,EHold::Cleared,false);
			assert(C.Hours>=CampBackLeast && C.Hours<=CampBackMost);
		}
		Wind(C,At,EHold::Claimed,false);
		assert(Run(C,C.Hours-PartyWarning-1.f,true)==ENews::None && Run(C,2.f,true)==ENews::Coming && Run(C,1.f,true)==ENews::None);
		assert(Run(C,PartyWarning,true)==ENews::Here && C.Hours==0.f && Run(C,99.f,true)==ENews::None);
		Wind(C,At,EHold::Claimed,false);
		assert(Run(C,1000.f,true)==ENews::Coming && C.Hours>=PartyWarning*.5f && Run(C,1000.f,true)==ENews::Here);
		Wind(C,At,EHold::Cleared,false);
		assert(Run(C,1000.f,false)==ENews::Here);

		// An overclock is seen: somebody comes to a site nobody wanted, and
		// sooner to the others, but never to one that is held or burned out.
		C=FClock(); Attract(C,At,EHold::Unoccupied);
		assert(C.Hours>=DrawnLeast && C.Hours<=DrawnMost);
		Wind(C,At,EHold::Claimed,false); Attract(C,At,EHold::Claimed); assert(C.Hours<=DrawnMost);
		C.Hours=5.f; Attract(C,At,EHold::Claimed); assert(C.Hours==5.f);
		C=FClock(); Attract(C,At,EHold::Occupied); Attract(C,At,EHold::Burned); assert(C.Hours==0.f);
	}
	// The tray: one a day, never more than it holds, nothing saved up.
	{
		int Tray=0; float Into=0.f;
		FillTray(Tray,Into,23.f); assert(Tray==0);
		FillTray(Tray,Into,2.f); assert(Tray==1 && Into<2.f);
		FillTray(Tray,Into,500.f); assert(Tray==TrayHolds && Into==0.f);
		FillTray(Tray,Into,500.f); assert(Tray==TrayHolds && Into==0.f);
		Tray=0; FillTray(Tray,Into,23.9f); assert(Tray==0);
	}
	// The blast: whoever stays at the heart dies, whoever runs does not.
	static_assert(BlastAt(0.f)>120.f && BlastAt(BlastCm*.9f)<50.f && BlastAt(BlastCm)==0.f && BlastAt(BlastCm*.5f)<BlastAt(100.f));
	for (int K=0;K<TalkingKinds;++K) assert(TrustFor[int(EDeed::Burned)][K]<0.f && TrustFor[int(EDeed::DroveOut)][K]>0.f);
	static_assert(HerdsOff(EWake::Dormant,EHold::Unoccupied)==0.f && HerdsOff(EWake::Active,EHold::Unoccupied)>HerdsOff(EWake::Warm,EHold::Unoccupied) &&
		HerdsOff(EWake::Dormant,EHold::Occupied)>0.f && HerdsOff(EWake::Dead,EHold::Burned)==0.f);
	for (const FCost& C : PapersGive) assert(Items.count(C.Item) && C.Count>0);
	assert(Items.count(CoreItem) && Items.count(SteadyItem));

	// The further from home, the earlier the relay warns, and always in time.
	assert(WarningFor(0.f)==PartyWarning && WarningFor(260000.f)>16.f && WarningFor(1.e7f)==WarningMost);
	assert(WarningMost<PartyLeast*CoreParty);
	{
		FClock C{47.f,1,false};
		assert(Run(C,1.f,true,WarningFor(1.e7f))==ENews::Coming && C.bWarned && C.Hours>45.f);
	}
	std::puts("remnant_rules: ok");
	return 0;
}
