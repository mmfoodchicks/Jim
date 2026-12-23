#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

// Remnant sites as places: five states a site wakes through, six ways it can
// be held, what wakes it, what that changes, and what lies in it.
//
// From the design documents: the states and holds, the two named sites with
// their dangers and loot, what a site wakes from (coming deep, noise, power,
// taking its parts), an overclock that gives the best and the worst and ends
// by itself, and loot once from the world seed and the site. They name no
// numbers: every number here is ours.
//
// No engine types: Tools/Tests/remnant_rules.cpp runs this file as it is.
// Where things stand is in Private/QRRemnantLayout.h.
namespace QRRemnant
{
	// ─── Awake or asleep ──────────────────────────────────────────────────

	enum class EWake : unsigned char { Dormant, Warm, Active, Overclock, Dead, Count };

	// The numbers of EQRRemnantWakeState, which older saves and Blueprints
	// know: Stirring is warm, Hostile is overclocked, Subsiding (4) was the
	// way back down and is warm too. Dead is new.
	constexpr int SavedOf(EWake W) { return W==EWake::Dead ? 5 : int(W); }
	constexpr EWake WakeOf(int Saved)
	{
		return Saved==5 ? EWake::Dead : Saved==4 ? EWake::Warm :
			Saved>0 && Saved<4 ? EWake(Saved) : EWake::Dormant;
	}

	struct FState
	{
		const char* Word;    // "The Still Choir is <word>."
		float Danger;        // share of the site's dangers (1 = as when awake)
		float Study;         // research points of a study, times this
	};
	constexpr FState States[]=
	{
		{"asleep",      .35f, 1.f},
		{"warm",        .7f,  1.3f},
		{"awake",       1.f,  2.f},
		{"overclocked", 1.6f, 3.f},
		{"dead",        0.f,  .3f},
	};
	static_assert(sizeof(States)/sizeof(States[0])==std::size_t(EWake::Count),"one row per state");
	constexpr const FState& Of(EWake W) { return States[W<EWake::Count ? int(W) : 0]; }
	constexpr bool Awake(EWake W) { return W==EWake::Active || W==EWake::Overclock; }

	// ─── The four designs ─────────────────────────────────────────────────

	// One of each a world, in the order of EQRRemnantStructureType. The first
	// two are the named sites of the design document.
	enum class EDesign : unsigned char { Choir, Engine, Archive, Chamber, Count };

	struct FPull { float Air=0.f, Taint=0.f, Cold=0.f, Rad=0.f, Heat=0.f; };

	struct FDesign
	{
		const char* Id;             // codex id
		const char* Name;           // starts a sentence
		const char* About;          // codex text
		float Warm, Active, Over;   // the wake level (0 to 100) each begins at
		float Calm;                 // level lost a second when nothing stirs it
		float OverSeconds;          // how long an overclock lasts
		float Close, Noise, Power, Taken, Read;   // how it answers each cause
		FPull Heart, Cell, Pit;     // dangers when awake (1 = a locked wreck room)
	};
	constexpr FDesign Designs[]=
	{
		{"REM_STILL_CHOIR","The Still Choir",
			"Twelve bowed ribs round a spire, all leaning in as if to listen. It answers sound more than anything else.",
			25.f,55.f,92.f, .22f,75.f, .8f,1.5f,.8f,1.f,.8f,
			{.5f,0.f,0.f,0.f,0.f},{1.1f,0.f,0.f,0.f,0.f},{}},
		{"REM_CINDERJAW_ENGINE","The Cinderjaw Engine",
			"Two rows of teeth with a furnace between them. It never quite cools, and it runs away with itself when it is fed or robbed.",
			20.f,45.f,72.f, .12f,120.f, .8f,.8f,1.6f,1.3f,1.f,
			{0.f,0.f,0.f,.5f,.9f},{},{0.f,0.f,0.f,.6f,1.3f}},
		{"REM_SLAB_ARCHIVE","The Slab Archive",
			"A square court of standing slabs, kept cold. It minds being read, and minds being robbed more.",
			25.f,55.f,90.f, .2f,75.f, .8f,.8f,1.f,1.5f,1.6f,
			{0.f,0.f,.8f,0.f,0.f},{0.f,0.f,1.2f,0.f,0.f},{}},
		{"REM_COILED_CHAMBER","The Coiled Chamber",
			"Ribs that wind inward and grow taller as they go. It knows when somebody is close.",
			25.f,50.f,85.f, .2f,75.f, 1.8f,1.f,1.f,1.f,1.f,
			{0.f,0.f,0.f,.4f,0.f},{0.f,1.f,0.f,0.f,0.f},{0.f,0.f,0.f,1.f,0.f}},
	};
	static_assert(sizeof(Designs)/sizeof(Designs[0])==std::size_t(EDesign::Count),"one row per design");
	constexpr const FDesign& Of(EDesign D) { return Designs[D<EDesign::Count ? int(D) : 0]; }

	constexpr FPull Scaled(const FPull& P, float By)
	{
		return {P.Air*By,P.Taint*By,P.Cold*By,P.Rad*By,P.Heat*By};
	}
	constexpr bool Any(const FPull& P) { return P.Air+P.Taint+P.Cold+P.Rad+P.Heat>0.f; }

	// Heat, which no other place in the game has. Water in millilitres.
	constexpr float HeatHealth=1.6f, HeatWaterMl=6.f;
	constexpr float HeatWithStabilizer=.25f;   // with a Thermal Stabilizer in the pack

	// ─── What wakes it ────────────────────────────────────────────────────

	enum class ECause : unsigned char { Itself, Close, Noise, Power, Taken, Read, Hurt, Burned, Count };
	constexpr const char* CauseText[]=
	{
		"It does that by itself, some days.",
		"It felt somebody come close.",
		"It heard the noise.",
		"It is drawing on power.",
		"Something was taken from it.",
		"It noticed being read.",
		"It was hurt.",
		"Its heart is cut open.",
	};
	static_assert(sizeof(CauseText)/sizeof(CauseText[0])==std::size_t(ECause::Count),"one line per cause");

	// Somebody near: level a second, by how deep they are. Crouched counts less.
	constexpr float DeepCm=1000.f, InsideCm=2600.f;
	constexpr float DeepRate=1.f, InsideRate=.15f, CrouchShare=.4f, MostCloseRate=1.6f;
	constexpr float CloseRate(float AwayCm, bool bCrouched)
	{
		return (AwayCm<DeepCm ? DeepRate : AwayCm<InsideCm ? InsideRate : 0.f)*(bCrouched ? CrouchShare : 1.f);
	}
	// A live power piece of the colony this near feeds it.
	constexpr float PowerNearCm=3000.f, PowerRate=.3f;
	// Things that happen once.
	constexpr float KickFed=20.f, KickSpot=12.f, KickHeart=45.f, KickRead=6.f, KickHurt=5.f;
	// A noise, by how far it carries and how far off it was.
	constexpr float KickNoise(float RadiusCm, float AwayCm)
	{
		return AwayCm>RadiusCm || RadiusCm<=0.f ? 0.f :
			std::clamp(RadiusCm/1500.f,1.f,8.f)*(1.f-.6f*AwayCm/RadiusCm);
	}
	constexpr float Answer(const FDesign& D, ECause C)
	{
		return C==ECause::Close ? D.Close : C==ECause::Noise ? D.Noise : C==ECause::Power ? D.Power :
			C==ECause::Taken ? D.Taken : C==ECause::Read ? D.Read : 1.f;
	}
	// The Remnant Interface Protocol: they wake slower for people who know how
	// to ask (its tech node says so).
	constexpr float SlowShare=.75f;

	struct FMachine
	{
		EWake State=EWake::Dormant;
		float Level=0.f;
		float OverLeft=0.f;     // seconds of the overclock still to come
		float SpentHours=0.f;   // game hours until it can overclock again
	};
	constexpr float StepBack=8.f;        // falls back this far under a threshold
	constexpr float SpentAfter=18.f;     // game hours after an overclock

	constexpr float Ceiling(const FMachine& M, const FDesign& D, bool bSteady)
	{
		return bSteady || M.SpentHours>0.f ? D.Over-1.f : 100.f;
	}
	// Moves the state after the level; true when it is another one now.
	constexpr bool Settle(FMachine& M, const FDesign& D)
	{
		if (M.State==EWake::Dead || M.State==EWake::Overclock) return false;
		const EWake Was=M.State;
		if (M.Level>=D.Over) { M.State=EWake::Overclock; M.OverLeft=D.OverSeconds; }
		else if (M.Level>=D.Active) M.State=EWake::Active;
		else if (M.Level<D.Warm-StepBack) M.State=EWake::Dormant;
		else if (M.Level>=D.Warm && Was==EWake::Dormant) M.State=EWake::Warm;
		else if (M.Level<D.Active-StepBack && Was==EWake::Active) M.State=EWake::Warm;
		return M.State!=Was;
	}
	// Something happened there.
	constexpr bool Kick(FMachine& M, const FDesign& D, ECause C, float Amount, bool bSlow, bool bSteady)
	{
		if (M.State==EWake::Dead || M.State==EWake::Overclock || Amount<=0.f) return false;
		M.Level=std::clamp(M.Level+Amount*Answer(D,C)*(bSlow ? SlowShare : 1.f),0.f,Ceiling(M,D,bSteady));
		return Settle(M,D);
	}
	// Time passes. Rate: what stirs it, a second. Rest: where it calms to.
	constexpr bool Pass(FMachine& M, const FDesign& D, float Seconds, float Rate, float Rest, bool bSteady)
	{
		if (M.State==EWake::Dead || Seconds<=0.f) return false;
		if (M.State==EWake::Overclock)
		{
			M.OverLeft-=Seconds;
			if (M.OverLeft>0.f) return false;
			M.OverLeft=0.f; M.State=EWake::Warm; M.Level=D.Warm+10.f; M.SpentHours=SpentAfter;
			return true;
		}
		const float Top=Ceiling(M,D,bSteady);
		if (M.Level<Rest) M.Level=std::min(Rest,M.Level+(Rate+D.Calm)*Seconds);
		else if (Rate>0.f) M.Level+=Rate*Seconds;
		else M.Level=std::max(Rest,M.Level-D.Calm*Seconds);
		M.Level=std::clamp(M.Level,0.f,Top);
		return Settle(M,D);
	}

	// ─── Chance, the same on every load ───────────────────────────────────

	struct FRng
	{
		std::uint32_t S;
		constexpr explicit FRng(std::uint32_t Seed) : S(Seed ? Seed : 0x9E3779B9u) {}
		constexpr std::uint32_t Next() { S^=S<<13; S^=S>>17; S^=S<<5; return S; }
		constexpr float Frac() { return float(Next()%100000u)/100000.f; }
		constexpr float Range(float A, float B) { return A+(B-A)*Frac(); }
		constexpr int Range(int A, int B) { return B<=A ? A : A+int(Next()%std::uint32_t(B-A+1)); }
	};
	constexpr std::uint32_t Mix(std::uint32_t A, std::uint32_t B)
	{
		std::uint32_t H=A*0x9E3779B1u^(B+0x7F4A7C15u+(A<<6)+(A>>2));
		H^=H>>15; H*=0x85EBCA6Bu; H^=H>>13; H*=0xC2B2AE35u; H^=H>>16;
		return H;
	}
	constexpr std::uint32_t SeedOf(int WorldSeed, int Site) { return Mix(std::uint32_t(WorldSeed),std::uint32_t(Site)*2654435761u+11u); }

	// ─── Who holds it ─────────────────────────────────────────────────────

	enum class EHold : unsigned char { Unoccupied, Occupied, Cleared, Claimed, Reclaimed, Burned, Count };
	constexpr const char* HoldId[]={"Unoccupied","Occupied","Cleared","ClaimedByPlayer","Reclaimed","Burned"};
	static_assert(sizeof(HoldId)/sizeof(HoldId[0])==std::size_t(EHold::Count),"one id per hold");
	constexpr bool Garrisoned(EHold H) { return H==EHold::Occupied || H==EHold::Reclaimed; }

	// People of a camp who stay there, by how many the camp has. They are gone
	// from it as long as they are out here, and a camp keeps enough at home:
	// Spare is 0 when it cannot send anybody.
	constexpr int LeastGuards=3, MostGuards=6, KeepHome=6;
	constexpr int GarrisonOf(int People) { return std::clamp(People/8,LeastGuards,MostGuards); }
	constexpr int Spare(int People) { return People-GarrisonOf(People)>=KeepHome ? GarrisonOf(People) : 0; }
	// Every site a camp holds makes its raids bigger, up to three.
	constexpr float HeldSize=.15f;
	constexpr float RaidSizeWith(int Sites) { return 1.f+HeldSize*float(std::clamp(Sites,0,3)); }

	// Game hours. A site somebody was driven out of is wanted back; one with a
	// relay of ours on it draws a party, which is seen coming.
	constexpr float CampBackLeast=72.f, CampBackMost=120.f;
	constexpr float PartyLeast=120.f, PartyMost=216.f, PartyWarning=12.f, WarningMost=48.f;
	// The further the relay is from home, the earlier it hears them: somebody
	// has to be able to walk there. 225 m are an hour's jog.
	constexpr float WarningFor(float HomeCm) { return std::clamp(HomeCm/22500.f*1.4f,PartyWarning,WarningMost); }
	constexpr float CoreParty=.6f;         // a core in the relay: sooner
	constexpr float HoldOutSeconds=45.f;   // nobody of ours there this long: lost
	constexpr float HoldOutCm=6000.f;
	// Light like an overclock's is seen for miles. It brings people to a site
	// nobody asked about before, and those who are on their way come sooner.
	constexpr float DrawnLeast=24.f, DrawnMost=60.f;
	constexpr float PartyGivesUp=8.f;      // a party that gets nowhere goes home
	constexpr float PartyStageCm=20000.f;  // steps out this far from the middle
	constexpr float CapitalShare=.7f;      // mostly the capital's people, now and then others
	constexpr float NeighbourCm=500000.f;  // others only from this near

	// The clock of a hold: hours until somebody comes. 0 = nobody will.
	struct FClock { float Hours=0.f; int Times=0; bool bWarned=false; };
	enum class ENews : unsigned char { None, Coming, Here };
	constexpr void Wind(FClock& C, std::uint32_t Seed, EHold H, bool bCore)
	{
		const bool bRelay=H==EHold::Claimed;
		C.bWarned=false;
		if (!bRelay && H!=EHold::Cleared) { C.Hours=0.f; return; }
		FRng Rng(Mix(Seed,900u+std::uint32_t(++C.Times)));
		C.Hours=(bRelay ? Rng.Range(PartyLeast,PartyMost) : Rng.Range(CampBackLeast,CampBackMost))*(bRelay && bCore ? CoreParty : 1.f);
	}
	constexpr void Attract(FClock& C, std::uint32_t Seed, EHold H)
	{
		if (Garrisoned(H) || H==EHold::Burned) return;
		const float Soon=FRng(Mix(Seed,900u+std::uint32_t(++C.Times))).Range(DrawnLeast,DrawnMost);
		if (C.Hours<=0.f || Soon<C.Hours) C.Hours=Soon;
	}
	// Whoever holds a relay is always warned, also when they slept through it.
	constexpr ENews Run(FClock& C, float Hours, bool bWarns, float Warning=PartyWarning)
	{
		if (C.Hours<=0.f || Hours<=0.f) return ENews::None;
		C.Hours-=Hours;
		if (bWarns && !C.bWarned && C.Hours<=Warning)
		{
			C.bWarned=true;
			C.Hours=std::max(C.Hours,Warning*.5f);
			return ENews::Coming;
		}
		if (C.Hours>0.f) return ENews::None;
		C=FClock{0.f,C.Times,false};
		return ENews::Here;
	}

	// Where a site calms to.
	constexpr float RestBare=5.f, RestGuarded=15.f, RestRelay=0.f, RestPerBurned=8.f;
	constexpr float RestStabilizer=-10.f;
	constexpr float RestOf(const FDesign& D, EHold H, bool bCore, bool bStabilizer, int BurnedOthers, bool bOwnDay)
	{
		float R=Garrisoned(H) ? RestGuarded : H==EHold::Claimed ? RestRelay : RestBare;
		if (H==EHold::Claimed && bCore) R=D.Warm+5.f;
		if (H==EHold::Claimed && bStabilizer) R+=RestStabilizer;
		R+=RestPerBurned*float(std::max(0,BurnedOthers));
		if (bOwnDay) R=std::max(R,D.Warm+5.f);
		return std::clamp(R,0.f,D.Active-1.f);
	}

	// ─── The relay we put there ───────────────────────────────────────────

	struct FCost { const char* Item; int Count; };
	constexpr FCost RelayCost[]={{"MAT_SCRAP_METAL",6},{"CMP_WIRE_COIL",1},{"CMP_CIRCUIT_BOARD",1},{"CON_BATTERY_CELL",2}};
	constexpr float RelaySeconds=40.f;
	// What it does: points a day, and a thing a day in its tray while it is
	// on. The best the site itself can make, not the best there is.
	constexpr float RelayPoints=12.f;      // a game day
	constexpr int TrayHolds=3;
	constexpr FCost TrayGives[]={{"REM_ART_DATA_SHARD",1},{"CON_BATTERY_CELL",2},{"TEC_INTEL_FRAGMENT",2},{"CMP_CAPACITOR_BANK",1}};
	static_assert(sizeof(TrayGives)/sizeof(TrayGives[0])==std::size_t(EDesign::Count),"one thing per design");
	constexpr float CoreShare=2.f;         // with a power core set in the relay
	constexpr const char* CoreItem="TEC_REMNANT_POWER_CORE";
	constexpr const char* SteadyItem="TEC_THERMAL_STABILIZER";
	constexpr float RelayMapM=600.f;       // the ground round it goes on everybody's map
	// Where it stands: behind the middle and to the side, free ground in every
	// design (Tools/Tests/remnant_layout.cpp). A garrison's things stand there
	// before us.
	constexpr float RelayTurn=135.f, RelayOut=180.f;
	// Things pile up in the tray, one a day, until it is full.
	constexpr void FillTray(int& Tray, float& Into, float Hours)
	{
		if (Tray>=TrayHolds) { Tray=TrayHolds; Into=0.f; return; }
		Into+=std::max(0.f,Hours);
		while (Into>=24.f && Tray<TrayHolds) { Into-=24.f; ++Tray; }
		if (Tray>=TrayHolds) Into=0.f;
	}

	// ─── The garrison's papers ────────────────────────────────────────────

	// A chest beside the middle. Whoever gets that far can empty it, whether
	// the garrison is still there or not.
	constexpr FCost PapersGive[]={{"TEC_INTEL_FRAGMENT",2},{"MED_BANDAGE",2},{"AMO_RIFLE",12}};

	// ─── Cutting its heart out ────────────────────────────────────────────

	constexpr const char* BurnTool="TOL_CUTTING_TORCH";
	constexpr float BurnSeconds=30.f;      // the cutting
	constexpr float BurnRun=90.f;          // and then: run
	constexpr float BurnPoints=60.f;
	constexpr float BlastCm=2600.f, BlastHarm=140.f;

	// Everybody near it, by how near. Nothing stops it.
	constexpr float BlastAt(float AwayCm) { return AwayCm<BlastCm ? BlastHarm*(1.f-AwayCm/BlastCm*.8f) : 0.f; }

	// ─── What others make of it ───────────────────────────────────────────

	// What happened at a site, counted for good (AQRRemnantSite::TallyOf). The
	// story reads it, and so can whatever comes after it.
	enum class ETally : int
	{
		SeenHeld,     // 1: somebody came by while a garrison held it
		Papers,       // times a garrison's chest was emptied
		Understood,   // studies while it was awake
		Provoked,     // times it ran away with itself
		Quieted,      // times words or a stabilizer calmed it
		Cleared,      // garrisons driven out
		Claimed,      // relays set up
		Burned,       // 1: its heart was cut out
		Steadied,     // 1: a stabilizer was set into the relay, which counts as calming it once
		Count
	};

	enum class EDeed : unsigned char { Claimed, DroveOut, Burned, Count };
	// Trust of the four kinds of camp that talk, in the order of QRCamp::Kind:
	// a commonwealth, scientists, engineers, scavengers. Ours, from what the
	// design says each of them wants.
	constexpr int TalkingKinds=4;
	constexpr float TrustFor[int(EDeed::Count)][TalkingKinds]=
	{
		{  3.f,  6.f,  4.f, -3.f },   // a relay there: neighbours are safer, scavengers wanted the parts
		{  5.f,  4.f,  3.f,  2.f },   // the capital's people driven out
		{ -2.f,-15.f, -6.f, -4.f },   // its heart cut out
	};
	// How angry the capital gets: its own score (0 to 100), and what the people
	// at its gate feel (0 to 1), which brings raids. Losing a garrison most.
	constexpr float CapitalMinds[]={4.f,8.f,6.f};
	constexpr float CampMinds[]={.04f,.08f,.05f};
	static_assert(sizeof(CapitalMinds)/sizeof(float)==std::size_t(EDeed::Count) && sizeof(CampMinds)/sizeof(float)==std::size_t(EDeed::Count));

	// Herds do not come this near to a site: the light and the hum, and where
	// people live. A dead one is a pile of stones.
	constexpr float HerdsOff(EWake W, EHold H)
	{
		const float Itself=W==EWake::Warm ? 12000.f : W==EWake::Active ? 35000.f : W==EWake::Overclock ? 70000.f : 0.f;
		return std::max(Itself,Garrisoned(H) ? 15000.f : H==EHold::Claimed ? 6000.f : 0.f);
	}

	// ─── The eye over the heart ───────────────────────────────────────────

	// Awake, it opens for a moment, gathers light, and strikes everybody it
	// can see. Ribs, slabs and walls are cover. Open, it can be hurt; hurt
	// enough it goes blind for some hours.
	struct FEye { float Every, Open, Harm, ReachCm; };
	constexpr FEye EyeOf(EWake W)
	{
		return W==EWake::Overclock ? FEye{7.f,2.f,24.f,2800.f} :
			W==EWake::Active ? FEye{11.f,2.4f,15.f,2200.f} : FEye{0.f,0.f,0.f,0.f};
	}
	constexpr float EyeHealth=300.f, EyeBlindHours=10.f;
	// Seconds into the round at which it opens: it strikes at the round's end.
	constexpr bool EyeIsOpen(const FEye& E, float Into) { return E.Every>0.f && Into>=E.Every-E.Open; }

	// Vents: blow for a while, then rest. The whole site breathes together.
	constexpr float VentEvery=9.f, VentBlows=3.5f, VentHeat=2.4f;
	constexpr bool VentBlowing(float Clock, int Number)
	{
		const float T=Clock+float(Number)*3.f;
		return T-VentEvery*float(static_cast<long long>(T/VentEvery))<VentBlows;
	}

	// ─── Spots ────────────────────────────────────────────────────────────

	constexpr float FeedSeconds=8.f;      // a battery cell into the slab of a vault

	enum class ESpot : unsigned char
	{
		Loft,    // up on blocks: a climb
		Cell,    // a small room with the site's bad air, cold or taint in it
		Vault,   // a small room behind a slab that wants power
		Pit,     // heat or radiation in the open
		Cache,   // only an overclock opens it
		Heart,   // the module: opens when the site is awake
		Count
	};
	constexpr const char* SpotName[]={"High Shelf","Cell","Sealed Cell","Glowing Pit","Cache","Heart"};
	static_assert(sizeof(SpotName)/sizeof(SpotName[0])==std::size_t(ESpot::Count),"one name per spot");

	// Is it open? A vault stays open once it was fed.
	constexpr bool OpenIn(ESpot S, EWake W, bool bFed)
	{
		return S==ESpot::Vault ? bFed || Awake(W) || W==EWake::Dead :
			S==ESpot::Cache ? W==EWake::Overclock :
			S==ESpot::Heart ? Awake(W) : true;
	}

	// ─── What somebody does there ─────────────────────────────────────────

	// Part, Start and Answer belong to the last undertaking of the Root Cause
	// ending (QRRootCauseRules.h).
	enum class EJob : unsigned char { None, Search, Feed, Study, Read, Speak, Relay, Burn, Tray, Core, Steady, Papers, Part, Start, Answer, Count };
	// These are done at the relay's place, the rest but Search and Feed at the
	// thing in the middle.
	constexpr bool AtRelay(EJob J) { return J==EJob::Tray || J==EJob::Core || J==EJob::Steady || J==EJob::Papers || J==EJob::Part; }
	// Seconds, by spot: long where something in the air makes them count.
	constexpr float SearchSeconds[]={4.f,12.f,6.f,8.f,6.f,10.f};
	static_assert(sizeof(SearchSeconds)/sizeof(SearchSeconds[0])==std::size_t(ESpot::Count),"one time per spot");
	constexpr float StudySeconds=8.f, ReadSeconds=8.f, SpeakSeconds=10.f;
	constexpr float TraySeconds=4.f, FitSeconds=8.f, PapersSeconds=6.f;
	constexpr float StartSeconds=10.f, AnswerSeconds=5.f;
	constexpr float ReadPoints=15.f;      // Remnant research for each word learned
	constexpr float BlowStops=8.f;        // health lost at once that breaks a job off
	constexpr float SecondsFor(EJob J, ESpot S)
	{
		return J==EJob::Search ? SearchSeconds[S<ESpot::Count ? int(S) : 0] : J==EJob::Feed ? FeedSeconds :
			J==EJob::Study ? StudySeconds : J==EJob::Read ? ReadSeconds : J==EJob::Relay ? RelaySeconds :
			J==EJob::Burn ? BurnSeconds : J==EJob::Tray ? TraySeconds : J==EJob::Papers ? PapersSeconds :
			J==EJob::Core || J==EJob::Steady || J==EJob::Part ? FitSeconds : J==EJob::Start ? StartSeconds :
			J==EJob::Answer ? AnswerSeconds : SpeakSeconds;
	}

	// ─── What lies in it ──────────────────────────────────────────────────

	// Nothing comes back: a site gives each thing once.
	struct FThing { const char* Item=""; int Least=0, Most=0; float Chance=0.f; };
	constexpr int MostThings=4;
	struct FLoot { FThing Things[MostThings]; };
	// By design and spot. The first thing of a spot is certain.
	constexpr FLoot Loot[int(EDesign::Count)][int(ESpot::Count)]=
	{
		{   // The Still Choir: module, data core, language fragments
			{{{"TEC_LANGUAGE_FRAGMENT",2,2,1.f},{"REM_ART_DATA_SHARD",1,1,.6f}}},
			{{{"TEC_LANGUAGE_FRAGMENT",1,1,1.f},{"TEC_INTEL_FRAGMENT",1,3,.7f}}},
			{{{"TEC_DATA_CORE",1,1,1.f},{"CMP_CAPACITOR_BANK",1,2,.6f}}},
			{},
			{{{"MAT_VOIDFILAMENT_STRAND",1,2,1.f},{"LDR_DOCTRINE_SEAL",1,1,1.f},{"TEC_DATA_CORE",1,1,.5f}}},
			{{{"TEC_REMNANT_MODULE",1,1,1.f}}},
		},
		{   // The Cinderjaw Engine: power core, thermal stabilizer, high tech
			{{{"CMP_HEATSINK_BLOCK",1,2,1.f},{"MAT_BLACKGLASS_PLATE",2,4,.7f}}},
			{},
			{{{"CMP_CAPACITOR_BANK",2,3,1.f},{"REM_ART_POWER_CELL",1,1,.7f}}},
			{{{"TEC_THERMAL_STABILIZER",1,1,1.f},{"TEC_LANGUAGE_FRAGMENT",1,1,.5f}}},
			{{{"TEC_THERMAL_STABILIZER",1,1,1.f},{"LDR_DOCTRINE_SEAL",1,1,1.f},{"MAT_VOIDFILAMENT_STRAND",1,2,.8f},{"TEC_DATA_CORE",1,1,.5f}}},
			{{{"TEC_REMNANT_POWER_CORE",1,1,1.f}}},
		},
		{   // The Slab Archive: what is written down
			{{{"TEC_INTEL_FRAGMENT",2,4,1.f},{"REM_ART_DATA_SHARD",1,1,.5f}}},
			{{{"REM_ART_DATA_SHARD",1,2,1.f},{"TEC_LANGUAGE_FRAGMENT",1,1,.6f}}},
			{{{"TEC_DATA_CORE",1,1,1.f},{"CMP_CIRCUIT_BOARD",1,2,.6f}}},
			{},
			{{{"TEC_DATA_CORE",1,1,1.f},{"LDR_PROOF_TOKEN",1,2,1.f},{"MAT_VOIDFILAMENT_STRAND",1,1,.6f}}},
			{{{"TEC_DATA_CORE",2,2,1.f},{"TEC_LANGUAGE_FRAGMENT",1,1,1.f}}},
		},
		{   // The Coiled Chamber: parts of whatever it was
			{{{"MAT_VOIDFILAMENT_STRAND",1,1,1.f},{"TEC_LANGUAGE_FRAGMENT",1,1,.5f}}},
			{{{"REM_ART_DATA_SHARD",1,1,1.f},{"MAT_BLACKGLASS_PLATE",2,3,.6f}}},
			{},
			{{{"REM_ART_POWER_CELL",1,1,1.f},{"CMP_CAPACITOR_BANK",1,1,.5f}}},
			{{{"TEC_THERMAL_STABILIZER",1,1,1.f},{"LDR_PROOF_TOKEN",1,2,1.f},{"TEC_DATA_CORE",1,1,.5f}}},
			{{{"TEC_REMNANT_MODULE",1,1,1.f}}},
		},
	};
	constexpr const FLoot& LootOf(EDesign D, ESpot S)
	{
		return Loot[D<EDesign::Count ? int(D) : 0][S<ESpot::Count ? int(S) : 0];
	}
	constexpr bool Has(EDesign D, ESpot S) { return LootOf(D,S).Things[0].Most>0; }

	// The heart's module needs the Remnant Interface Protocol to be drawn.
	constexpr const char* HeartNode="TN_REMNANT_INTERFACE_T2";
	// With Remnant Site Analysis people read off how far a site is stirred.
	constexpr const char* GaugeNode="TN_REMNANT_STUDY_T1";
	// The words people learn from language fragments: with enough of them a
	// site can be spoken to, which calms it.
	constexpr int WordsToSpeak=3;
	constexpr float SpeakCalms=30.f, SpeakEveryHours=6.f;

	// ─── What it gives ────────────────────────────────────────────────────

	struct FDrop { const char* Item=""; int Count=0; };
	// What lies in one spot of one site of one world.
	constexpr int Fill(EDesign D, ESpot S, std::uint32_t Seed, FDrop (&Out)[MostThings])
	{
		FRng Rng(Mix(Seed,100u+std::uint32_t(S)));
		int N=0;
		for (const FThing& T : LootOf(D,S).Things)
		{
			if (T.Most<=0) continue;
			const bool bGives=Rng.Frac()<T.Chance || T.Chance>=1.f;
			const int Count=Rng.Range(T.Least,T.Most);
			if (bGives) Out[N++]={T.Item,Count};
		}
		return N;
	}

	// Some days a site is up by itself: about one in eight, never the first two.
	constexpr bool OwnDay(std::uint32_t Seed, int Day) { return Day>2 && Mix(Seed,5000u+std::uint32_t(Day))%8u==0u; }
	// The one site a camp sits on when the world begins: the third or the
	// fourth. The named sites are nobody's.
	constexpr int GarrisonSite(int WorldSeed) { return 2+int(Mix(std::uint32_t(WorldSeed),77u)&1u); }

	// ─── How near ─────────────────────────────────────────────────────────

	constexpr float KnownCm=4500.f;       // its name is said and noted
	constexpr float TellCm=8000.f;        // who is told that it changed
	constexpr float BuildCm=40000.f, DropCm=50000.f;   // stands / is put away
	constexpr float LiveCm=16000.f;       // looks and danger run
	constexpr float ReachCm=320.f;        // from the eye to a spot
	constexpr float WorkCm=450.f;         // how close a job keeps somebody
	constexpr float CellReachCm=1200.f;   // a live power piece opens a vault
	constexpr float KeepOpenCm=450.f;     // no door shuts on somebody this near
}
