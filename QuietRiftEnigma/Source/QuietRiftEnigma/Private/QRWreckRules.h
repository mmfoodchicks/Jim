#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

// Locked rooms in the wrecks: what shuts them, how long each way in takes,
// and what lies inside.
//
// Encyclopedia, "Points of Interest and Wreck Sites": a wreck has one kind of
// loot, a little general salvage, and up to three compartments behind access
// tags. From there: the tags and their scores, TierBump, the tier curve, the
// tier bracket and usual tags of each wreck, and the penalty for the same
// thing twice. Ours: seconds, noise, the rooms' names and what is in them.
//
// PRY, CUT, POWER and CLIMB are ways in and need their tool. AIR, HAZMAT, COLD
// and RAD are dangers (QRHazardRules.h): they start when the room is open and
// last until it has been emptied.
//
// No engine types: Tools/Tests/wreck_rules.cpp runs this file as it is, and
// test_wreck_loot.py checks every item name against the item tables.
namespace QRWreck
{
	enum ETag : unsigned
	{
		TagPry=1, TagCut=2, TagPower=4, TagClimb=8,
		TagAir=16, TagHazmat=32, TagCold=64, TagRad=128
	};
	constexpr unsigned Dangers=TagAir|TagHazmat|TagCold|TagRad;

	constexpr int Score(unsigned Tags)
	{
		int Sum=0;
		if (Tags&TagPry) Sum+=1;
		if (Tags&TagCut) Sum+=2;
		if (Tags&TagPower) Sum+=2;
		if (Tags&TagClimb) Sum+=1;
		if (Tags&TagAir) Sum+=2;
		if (Tags&TagHazmat) Sum+=3;
		if (Tags&TagCold) Sum+=3;
		if (Tags&TagRad) Sum+=4;
		return Sum;
	}
	constexpr int TierBump(unsigned Tags) { return Score(Tags)/2; }

	// ── The way in ───────────────────────────────────────────────
	enum class EStep : unsigned char { Unseal, Pry, Cut, Power, Climb, Empty, Count };
	struct FStep
	{
		const char* Tool;      // "" = bare hands. Tools are kept.
		float Seconds;
		float NoiseCm;         // how far the work is heard
		const char* Offer;     // what F does
		const char* Doing;     // "Cutting 40 %"
		const char* State;     // what the door looks like before it
		const char* Need;      // what to come back with
	};
	constexpr FStep Steps[]=
	{
		{"",                   3.f,  300.f,"Break the seal","Breaking the seal","sealed",""},
		{"TOL_PRY_BAR",        6.f, 1400.f,"Pry it open","Prying","jammed shut","a pry bar"},
		{"TOL_CUTTING_TORCH", 14.f, 2600.f,"Cut it open","Cutting","welded shut","a cutting torch"},
		{"TOL_POWER_COUPLER",  8.f,  600.f,"Power the lock","Feeding power","its lock is dead","a power coupler"},
		{"MAT_ROPE_REEL",      5.f,  500.f,"Climb up to it","Climbing","out of reach","a rope reel"},
		{"",                   3.f,  400.f,"Clear it out","Clearing it out","open",""},
	};
	static_assert(sizeof(Steps)/sizeof(Steps[0])==std::size_t(EStep::Count),"one row per step");
	constexpr const FStep& Of(EStep S) { return Steps[int(S)]; }

	// A dead lock also takes one of these, best kept things last, or a powered
	// grid close by.
	constexpr const char* Cells[]={"RAW_BATTERY","CON_BATTERY_CELL","RAW_POWER_CELL"};
	constexpr float GridReachCm=1200.f;

	// Reaching past gas, frost or a glowing pipe takes longer. This is the time
	// somebody has to bear the danger, so it is set against a full breath.
	constexpr float EmptyDangerousSeconds=12.f;
	constexpr float SecondsFor(EStep S, unsigned Tags)
	{
		return S==EStep::Empty && (Tags&Dangers) ? EmptyDangerousSeconds : Of(S).Seconds;
	}

	// Every room has at least one way in and ends with clearing it out.
	constexpr int MaxSteps=6;
	constexpr int StepsOf(unsigned Tags, EStep (&Out)[MaxSteps])
	{
		int N=0;
		if (Tags&TagPry) Out[N++]=EStep::Pry;
		if (Tags&TagCut) Out[N++]=EStep::Cut;
		if (Tags&TagPower) Out[N++]=EStep::Power;
		if (Tags&TagClimb) Out[N++]=EStep::Climb;
		if (!N) Out[N++]=EStep::Unseal;
		Out[N++]=EStep::Empty;
		return N;
	}
	constexpr int StepCount(unsigned Tags) { EStep Out[MaxSteps]={}; return StepsOf(Tags,Out); }
	constexpr EStep StepAt(unsigned Tags, int I)
	{
		EStep Out[MaxSteps]={};
		const int N=StepsOf(Tags,Out);
		return Out[I<0 ? 0 : I>=N ? N-1 : I];
	}

	// A step stops when the worker walks off this far or is hit this hard.
	constexpr float LeashCm=120.f, HitStops=1.5f;
	// The danger reaches this far out of the opening, and hangs there for a
	// while after the room has been emptied.
	constexpr float DangerReachCm=280.f, LingerSeconds=20.f;

	// ── What lies inside ─────────────────────────────────────────
	// Tier as in DT_Items_Master. RAW_, TOL_ and REM_ things have none there:
	// those are ours.
	struct FLoot
	{
		const char* Item; int Tier; int Min, Max;
		const char* With=nullptr; int WithCount=0;   // lies with it: a gun has its rounds
	};
	struct FPool
	{
		const FLoot* At=nullptr;
		int Num=0;
		constexpr FPool()=default;
		template<std::size_t N> constexpr FPool(const FLoot (&Rows)[N]) : At(Rows), Num(int(N)) {}
	};

	struct FRoom
	{
		const char* Id;             // in every save: never rename
		const char* Site;           // the wreck it belongs to
		const char* Name;
		unsigned Tags;
		int TierLow, TierHigh;      // the wreck's bracket
		FPool Sure;                 // always there
		FPool Good; int Finds;      // what the room is worth opening for
		FPool Rest; int RestLow, RestHigh;
		int OneIn;                  // 1 = every world, 3 = one world in three
	};

	namespace Loot
	{
		// What the main story needs is certain: papers for MQ_021, and one part
		// of the escape craft (MQ_025) in each of the three hardest places.
		constexpr FLoot Papers[]={{"TEC_INTEL_FRAGMENT",0,2,2},{"REF_GUIDANCE_CORE",4,1,1}};
		constexpr FLoot Logs[]={{"TEC_INTEL_FRAGMENT",0,1,1}};
		constexpr FLoot Drive[]={{"REF_LAUNCH_DRIVE",4,1,1}};
		constexpr FLoot Cradle[]={{"REF_CRYO_CRADLE",4,1,1}};

		constexpr FLoot Guns[]=
		{
			{"WPN_SERVICE_PISTOL",2,1,1,"AMO_PISTOL",24},{"EQP_LIGHT_ARMOR_VEST",2,1,1},
			{"WPN_CARBINE",3,1,1,"AMO_RIFLE",30},{"WPN_SMG_COMPACT",3,1,1,"AMO_SMG",40},{"WPN_PUMP_SHOTGUN",3,1,1,"AMO_SHOTGUN",12},
			{"RIG_RECON_PLATE",3,1,1},
			{"WPN_DMR",4,1,1,"AMO_DMR",20},{"EQP_COMPOSITE_VEST",4,1,1},{"ATT_16X_SCOPE",4,1,1},
			{"WPN_BOLT_SNIPER",5,1,1,"AMO_SNIPER",10},{"WPN_LONGRANGE_SNIPER",6,1,1,"AMO_SNIPER",10},
		};
		constexpr FLoot Rounds[]=
		{
			{"CON_GUN_CLEANING_KIT",1,1,2},{"AMO_PISTOL",1,24,48},{"AMO_RIFLE",1,24,48},{"AMO_SMG",1,24,48},
			{"AMO_SHOTGUN",1,8,20},{"ATT_VERTICAL_GRIP",1,1,1},{"ATT_STOCK_PAD",1,1,1},
			{"AMO_DMR",2,16,32},{"ATT_4X_SCOPE",2,1,1},{"ATT_SUPPRESSOR",2,1,1},{"ATT_EXT_MAG",2,1,1},{"ATT_COMPENSATOR",2,1,1},
			{"MAG_PISTOL",1,1,2},{"MAG_SMG",2,1,2},{"MAG_RIFLE",2,1,2},{"MAG_DMR",3,1,1},
			{"AMO_SNIPER",3,8,16},{"CMP_ARMOR_PLATE_INSERT",3,1,2},
		};

		constexpr FLoot Officer[]=
		{
			{"EQP_THERMAL_UNDERLAYER",1,1,1},{"ATT_RED_DOT",1,1,1},
			{"WPN_SERVICE_PISTOL",2,1,1,"AMO_PISTOL",24},{"PACK_PATROL_RUCKSACK",2,1,1},{"EQP_MULTI_TOOL",2,1,1},{"RIG_PATROL",2,1,1},
			{"ATT_8X_SCOPE",3,1,1},{"PACK_VANGUARD_ASSAULT",3,1,1},{"EQP_COMPOSITE_VEST",4,1,1},
		};
		constexpr FLoot Pockets[]=
		{
			{"FOD_MRE",0,1,3},{"MED_BANDAGE",0,2,4},{"TEC_INTEL_FRAGMENT",0,1,1},
			{"AMO_PISTOL",1,12,36},{"MED_PAINKILLERS",1,2,4},{"CON_GUN_CLEANING_KIT",1,1,1},
			{"CON_BATTERY_CELL",2,1,2},
		};

		constexpr FLoot Circuits[]=
		{
			{"CMP_SOLDER_WIRE",2,1,2},{"CMP_CONDUCTIVE_PASTE",2,1,2},{"CMP_WIRE_COIL",2,1,2},
			{"CMP_CIRCUIT_BOARD",3,1,3},{"CMP_CAPACITOR_BANK",3,1,2},{"CMP_OPTIC_LENS",3,1,2},{"ATT_8X_SCOPE",3,1,1},
			{"TEC_DATA_CORE",4,1,1},{"ATT_16X_SCOPE",4,1,1},
		};
		constexpr FLoot Wiring[]=
		{
			{"RAW_WIRE",1,3,8},{"RAW_CAPACITOR",1,3,8},{"RAW_CIRCUIT_BOARD",1,1,3},{"CMP_FUSE_PACK",1,2,5},
			{"CMP_CONNECTOR_HOUSING",1,2,5},{"CMP_TERMINAL_BLOCK",1,1,3},{"RAW_BATTERY",1,1,2},
			{"CMP_CERAMIC_INSULATOR",2,1,3},{"CON_BATTERY_CELL",2,1,2},
		};
		constexpr FLoot Mast[]=
		{
			{"RAW_ANTENNA_PARTS",2,2,4},{"CMP_WIRE_COIL",2,2,3},{"CMP_GLASS_FIBER_SPOOL",2,1,2},{"MAT_MAGNET_INGOT",2,1,2},
			{"CMP_OPTIC_LENS",3,1,2},{"TEC_DATA_CORE",4,1,1},
		};

		constexpr FLoot Tools[]=
		{
			{"TOL_WRENCH",1,1,1},{"CMP_BEARING_SET",1,2,4},
			{"EQP_MULTI_TOOL",2,1,1},{"EQP_HATCHET_T2",2,1,1},{"EQP_PICKAXE_T2",2,1,1},{"CMP_GEAR_SET",2,1,3},{"TOL_CUTTING_TORCH",2,1,1},
			{"EQP_RESPIRATOR",2,1,1},
			{"EQP_HATCHET_T3",3,1,1},{"EQP_PICKAXE_T3",3,1,1},{"TOL_POWER_COUPLER",3,1,1},
		};
		constexpr FLoot Workshop[]=
		{
			{"CMP_SCREW_SET",0,3,6},{"CON_SEAL_TAPE_ROLL",0,1,3},
			{"CMP_FASTENER_SET",1,2,5},{"CMP_BRACKET_SET",1,2,4},{"CMP_PIPE_SECTION",1,1,3},{"MAT_RUBBER_STRIP",1,1,4},
			{"CMP_SEALANT_TUBE",1,1,3},{"CON_LUBE_TUBE",1,1,2},
			{"CMP_PLATE_PANEL",2,1,2},{"CMP_VALVE_CORE",2,1,2},
		};
		constexpr FLoot Reactor[]=
		{
			{"RAW_POWER_CELL",2,2,4},{"CMP_HEATSINK_BLOCK",2,1,3},{"MAT_SUNWIRE_INGOT",2,2,4},
			{"CMP_CAPACITOR_BANK",3,2,3},{"MAT_FROSTSPARK_CRYSTAL",3,2,4},
			{"REM_ART_POWER_CELL",4,1,1},{"TEC_DATA_CORE",4,1,1},
		};
		constexpr FLoot Coolant[]=
		{
			{"CMP_VALVE_CORE",2,2,4},{"CMP_HEATSINK_BLOCK",2,1,3},{"CMP_THERMAL_LINER",2,1,2},{"CON_CONTACT_CLEANER_CAN",2,1,3},
			{"MAT_FROSTSPARK_CRYSTAL",3,2,5},{"CMP_CAPACITOR_BANK",3,1,2},
		};
		constexpr FLoot Cells_[]=
		{
			{"RAW_BATTERY",1,2,5},{"CON_BATTERY_CELL",2,2,5},{"RAW_POWER_CELL",2,2,4},
			{"CMP_CAPACITOR_BANK",3,1,3},{"REM_ART_POWER_CELL",4,1,1},
		};

		constexpr FLoot Baggage[]=
		{
			{"PACK_FIELD_BACKPACK",1,1,1},{"EQP_THERMAL_UNDERLAYER",1,1,1},{"EQP_SEWING_KIT",1,1,1},
			{"EQP_FIELD_JACKET",2,1,1},{"PACK_PATROL_RUCKSACK",2,1,1},{"EQP_WATER_FILTER",2,1,1},
			{"PACK_EXPEDITION_LONGHAUL",3,1,1},
		};
		constexpr FLoot Clothes[]=
		{
			{"RAW_FABRIC",0,2,5},{"CMP_ZIPPER_KIT",0,2,4},{"CMP_BUCKLE_SET",0,2,4},{"FOD_RATION_BAR",0,2,4},
			{"CMP_CLOTH_BOLT",1,1,2},{"CMP_INSULATION_BAT",1,1,2},{"CMP_THERMAL_LINER",2,1,1},
		};
		constexpr FLoot Strongbox[]=
		{
			{"ATT_RED_DOT",1,1,1},{"WPN_SERVICE_PISTOL",2,1,1,"AMO_PISTOL",24},{"EQP_LIGHT_ARMOR_VEST",2,1,1},{"EQP_MULTI_TOOL",2,1,1},
			{"RIG_RECON_PLATE",3,1,1},{"ATT_8X_SCOPE",3,1,1},{"WPN_SMG_COMPACT",3,1,1,"AMO_SMG",40},{"TEC_DATA_CORE",4,1,1},
		};

		constexpr FLoot Larder[]=
		{
			{"FOD_SHIPBOARD_FOOD",0,4,8},{"FOD_MRE",0,3,6},{"FOD_FIELD_RATION",0,4,8},{"FOD_POTATO_EARTH",0,4,8},{"FOD_TUBER_CRATE",0,1,2},
		};
		constexpr FLoot Kitchen[]=
		{
			{"FOD_RATION_BAR",0,3,6},{"CON_FILTER_INSERT",0,1,3},{"MAT_GLASS_BOTTLE",1,2,4},{"RAW_SALT",0,2,5},
			{"EQP_WATER_FILTER",2,1,1},{"MAT_CERAMIC_CRUCIBLE",2,1,1},
		};

		constexpr FLoot Ward[]=
		{
			{"MED_ANTIBIOTIC",1,3,6},{"MED_ANTITOXIN",1,2,4},{"MED_SUTURE_KIT",1,1,3},
			{"MED_BLOOD_BAG",2,2,4},{"CMP_GLASS_VIAL",1,4,8},{"EQP_SEALED_SUIT",3,1,1},
		};
		constexpr FLoot Shelves[]=
		{
			{"MED_BANDAGE",0,3,6},{"MED_SPLINT",0,1,3},{"CMP_GLASS_VIAL",1,2,5},{"MED_PAINKILLERS",1,3,6},{"CON_FILTER_INSERT",0,1,2},
		};

		// What keeps wheels turning.
		constexpr FLoot Drivetrain[]=
		{
			{"RAW_BATTERY",1,2,4},{"CMP_BEARING_SET",1,2,4},{"CMP_GEAR_SET",2,2,3},{"CON_BATTERY_CELL",2,2,4},{"CMP_HEATSINK_BLOCK",2,1,2},
			{"CMP_CAPACITOR_BANK",3,1,2},{"TOL_POWER_COUPLER",3,1,1},
		};
		// The landing party took what they could carry.
		constexpr FLoot Left[]=
		{
			{"FOD_FIELD_RATION",0,2,4},{"MED_BANDAGE",0,2,3},{"MAT_ROPE_REEL",1,1,1},{"EQP_HEADLAMP",1,1,1},{"CON_GUN_CLEANING_KIT",1,1,1},
			{"EQP_FIELD_JACKET",2,1,1},{"EQP_WATER_FILTER",2,1,1},
		};
		constexpr FLoot Bits[]=
		{
			{"CMP_SCREW_SET",0,1,4},{"RAW_FABRIC",0,1,3},{"CON_FILTER_INSERT",0,1,2},{"RAW_WIRE",1,1,4},{"CMP_FASTENER_SET",1,1,3},
		};
	}

	constexpr FRoom Rooms[]=
	{
		{"BRIDGE_LOCKER","MajorCrash_CommandBridge","Captain's Locker",TagPry,0,3,{},Loot::Officer,1,Loot::Pockets,2,4,1},
		{"BRIDGE_RECORDER","MajorCrash_CommandBridge","Flight Recorder Bay",TagPower,2,4,Loot::Papers,Loot::Circuits,1,Loot::Wiring,2,4,1},
		{"BRIDGE_ARMS","MajorCrash_CommandBridge","Arms Locker",TagCut|TagPower,2,4,{},Loot::Guns,2,Loot::Rounds,2,4,1},

		{"CORE_CRIB","MajorCrash_EngineeringCore","Tool Crib",TagPry,1,4,{},Loot::Tools,2,Loot::Workshop,3,5,1},
		{"CORE_COOLANT","MajorCrash_EngineeringCore","Coolant Store",TagCut|TagCold,1,4,{},Loot::Coolant,2,Loot::Workshop,2,4,1},
		{"CORE_CRAWLWAY","MajorCrash_EngineeringCore","Reactor Crawlway",TagCut|TagRad,1,4,Loot::Drive,Loot::Reactor,2,Loot::Wiring,2,4,1},

		{"LUGGAGE_BAY","MinorCrash_Luggage","Cabin Luggage Bay",TagPry,0,3,{},Loot::Baggage,2,Loot::Clothes,3,5,1},
		{"LUGGAGE_STRONGBOX","MinorCrash_Luggage","Crew Strongbox",TagCut,0,3,{},Loot::Strongbox,1,Loot::Pockets,2,3,1},

		{"GALLEY_STORES","MinorCrash_Galley","Galley Stores",TagPry,0,3,{},Loot::Larder,1,Loot::Kitchen,2,4,1},
		{"GALLEY_COLD","MinorCrash_Galley","Cold Store",TagPry|TagAir,0,3,{},Loot::Larder,3,Loot::Kitchen,1,2,1},

		{"MEDBAY_DISPENSARY","MinorCrash_MedBay","Dispensary",TagPry,1,4,{},Loot::Ward,1,Loot::Shelves,2,4,1},
		{"MEDBAY_WARD","MinorCrash_MedBay","Isolation Ward",TagHazmat|TagAir,1,4,Loot::Cradle,Loot::Ward,3,Loot::Shelves,2,3,1},

		{"AVIONICS_SENSORS","MinorCrash_Avionics","Sensor Cabinet",TagPower,2,4,Loot::Logs,Loot::Circuits,2,Loot::Wiring,2,4,1},
		{"AVIONICS_MAST","MinorCrash_Avionics","Mast Platform",TagClimb,2,4,{},Loot::Mast,2,Loot::Wiring,1,3,1},

		{"POWER_VAULT","MinorCrash_PowerCore","Cell Vault",TagPower|TagCold,2,4,{},Loot::Cells_,2,Loot::Wiring,2,4,1},
		{"POWER_CRACKED","MinorCrash_PowerCore","Cracked Core",TagCut|TagRad,2,4,{},Loot::Reactor,2,Loot::Wiring,1,3,3},

		{"ARMORY_CAGE","MinorCrash_Armory","Weapons Cage",TagCut,2,4,{},Loot::Guns,1,Loot::Rounds,3,5,1},
		{"ARMORY_SECURE","MinorCrash_Armory","Secure Locker",TagCut|TagPower,2,4,{},Loot::Guns,2,Loot::Rounds,1,3,1},

		{"BORE_STORE","BoreEight","Drill Store",TagPry,1,4,{},Loot::Tools,2,Loot::Workshop,3,5,1},
		{"BORE_CONTROL","BoreEight","Bore Control",TagCut|TagPower,1,4,{},Loot::Circuits,2,Loot::Wiring,2,4,1},

		// Since worldgen v6. Older worlds do not have these places, so nothing
		// that somebody cannot do without lies here.
		{"ROVER_PARTS","MinorCrash_RoverBay","Parts Cage",TagPry,1,3,{},Loot::Tools,1,Loot::Workshop,3,5,1},
		{"ROVER_PIT","MinorCrash_RoverBay","Service Pit",TagCut,1,4,{},Loot::Drivetrain,2,Loot::Workshop,1,3,1},
		{"RELAY_DISH","MinorCrash_CommsRelay","Dish Platform",TagClimb,2,4,{},Loot::Mast,1,Loot::Wiring,1,3,1},
		{"RELAY_SET","MinorCrash_CommsRelay","Transmitter",TagPower,2,4,{},Loot::Circuits,1,Loot::Wiring,1,3,1},
		{"CRYO_KIT","MinorCrash_CryoBank","Recovery Kit Store",TagPry,1,3,{},Loot::Ward,1,Loot::Shelves,2,3,1},
		{"CRYO_COLD","MinorCrash_CryoBank","Cold Row",TagPower|TagCold,1,4,{},Loot::Ward,2,Loot::Shelves,2,3,1},
		{"CAMP_LOCKER","AbandonedCamp","Old Supply Locker",0u,0,2,{},Loot::Left,1,Loot::Bits,1,3,1},
	};
	// With this one open, the relay's last survey of the land is read out.
	constexpr const char* SurveyRoom="RELAY_SET";
	constexpr double SurveyM=2000.;
	constexpr int RoomCount=int(sizeof(Rooms)/sizeof(Rooms[0]));

	// ── Rolling it ───────────────────────────────────────────────
	// The same numbers on every machine: a room holds what it holds from the
	// day the world is made.
	struct FDice
	{
		std::uint32_t State;
		constexpr explicit FDice(std::uint32_t Seed) : State(Seed)
		{
			State^=State>>16; State*=0x85EBCA6Bu; State^=State>>13; State*=0xC2B2AE35u; State^=State>>16;
			if (!State) State=0x9E3779B9u;
		}
		constexpr std::uint32_t Next() { State^=State<<13; State^=State>>17; State^=State<<5; return State; }
		constexpr float Share() { return float(Next()>>8)/16777216.f; }
		constexpr int Between(int A, int B) { return B<=A ? A : A+int(Next()%std::uint32_t(B-A+1)); }
	};

	// Depth 0 at the landing, 1 at the far edge of what the design calls deep.
	inline float TierMid(int Low, int High, float Depth)
	{
		return float(Low)+float(High-Low)*std::pow(std::clamp(Depth,0.f,1.f),1.35f);
	}
	inline float TierWeight(int Tier, float Mid)
	{
		const float Off=float(Tier)-Mid;
		return std::exp(-Off*Off/(2.f*.85f*.85f));
	}
	inline int RollTier(FDice& Dice, int Low, int High, float Depth)
	{
		const float Mid=TierMid(Low,High,Depth);
		float Sum=0.f;
		for (int T=Low;T<=High;++T) Sum+=TierWeight(T,Mid);
		float Left=Dice.Share()*Sum;
		for (int T=Low;T<High;++T)
		{
			Left-=TierWeight(T,Mid);
			if (Left<0.f) return T;
		}
		return High;
	}

	constexpr bool Same(const char* A, const char* B)
	{
		while (*A && *A==*B) { ++A; ++B; }
		return *A==*B;
	}

	struct FDrop { const char* Item; int Tier; int Count; bool bMany; };
	constexpr int MaxDrops=12;

	// One roll: mostly the best the pool has at this tier, each tier below it
	// less than half as often, and then more of it. The same thing again is
	// worth .75 as much to the dice; a single piece of gear never comes twice.
	inline void Draw(FDice& Dice, const FPool& Pool, int Tier, FDrop (&Out)[MaxDrops], int& Num)
	{
		const auto Had=[&Out,&Num](const char* Item)
		{
			for (int I=0;I<Num;++I) if (Same(Out[I].Item,Item)) return I;
			return -1;
		};
		int Lowest=99, Best=-1;
		for (int I=0;I<Pool.Num;++I)
		{
			Lowest=std::min(Lowest,Pool.At[I].Tier);
			if (Pool.At[I].Tier<=Tier) Best=std::max(Best,Pool.At[I].Tier);
		}
		if (Best<0) Best=Lowest;
		const auto Weight=[&](const FLoot& Row)
		{
			if (Row.Tier>Best) return 0.f;
			const bool bAgain=Had(Row.Item)>=0;
			if (bAgain && Row.Max<=1) return 0.f;
			float W=bAgain ? .75f : 1.f;
			for (int T=Row.Tier;T<Best;++T) W*=.4f;
			return W;
		};
		float Sum=0.f;
		for (int I=0;I<Pool.Num;++I) Sum+=Weight(Pool.At[I]);
		if (Sum<=0.f) return;
		float Left=Dice.Share()*Sum;
		const FLoot* Pick=nullptr;
		for (int I=0;I<Pool.Num && !Pick;++I)
		{
			const float W=Weight(Pool.At[I]);
			if (W<=0.f) continue;
			Left-=W;
			if (Left<0.f) Pick=&Pool.At[I];
		}
		if (!Pick) return;
		int Count=Dice.Between(Pick->Min,Pick->Max);
		const bool bMany=Pick->Max>1;
		if (bMany) Count=int(std::lround(float(Count)*(1.f+.25f*float(std::max(0,Tier-Pick->Tier)))));
		const auto Add=[&](const char* Item, int ItsTier, int N, int Most, bool bItsMany)
		{
			const int At=Had(Item);
			if (At>=0) Out[At].Count=std::min(Out[At].Count+N,Most);
			else if (Num<MaxDrops) Out[Num++]={Item,ItsTier,std::min(N,Most),bItsMany};
		};
		Add(Pick->Item,Pick->Tier,Count,bMany ? 2*Pick->Max : 1,bMany);
		if (Pick->With) Add(Pick->With,0,Pick->WithCount,2*Pick->WithCount,true);
	}

	inline int Fill(const FRoom& Room, std::uint32_t Seed, float Depth, FDrop (&Out)[MaxDrops])
	{
		FDice Dice(Seed);
		int Num=0;
		for (int I=0;I<Room.Sure.Num && Num<MaxDrops;++I)
			Out[Num++]={Room.Sure.At[I].Item,Room.Sure.At[I].Tier,Dice.Between(Room.Sure.At[I].Min,Room.Sure.At[I].Max),Room.Sure.At[I].Max>1};
		for (int I=0;I<Room.Finds;++I)
		{
			const int Tier=RollTier(Dice,Room.TierLow,Room.TierHigh,Depth);
			Draw(Dice,Room.Good,std::clamp(Tier+TierBump(Room.Tags),0,6),Out,Num);
		}
		const int Extra=Dice.Between(Room.RestLow,Room.RestHigh);
		for (int I=0;I<Extra;++I)
			Draw(Dice,Room.Rest,RollTier(Dice,Room.TierLow,Room.TierHigh,Depth),Out,Num);
		return Num;
	}

	constexpr bool InThisWorld(const FRoom& Room, std::uint32_t Seed)
	{
		return Room.OneIn<=1 || FDice(Seed^0x51ED27u).Next()%std::uint32_t(Room.OneIn)==0u;
	}
}
