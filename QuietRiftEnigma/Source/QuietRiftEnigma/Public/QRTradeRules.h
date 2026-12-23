#pragma once

#include "QRCampRules.h"

// What things are worth to another camp, and what each kind of camp has to
// trade. Barter, no money: the numbers are a counting unit (TradeChits in the
// design documents) that nobody carries. No engine headers: tested by
// Tools/Tests/trade_rules.cpp and Tools/Tests/test_trade_values.py.
//
//   FinalPrice    = round(TradeValue x ConditionMult x FactionPriceMult)
//   ConditionMult = 0.25 + 0.75 x Condition
//
// Both formulas are the encyclopedia's (item addendum 3.2), and so are the
// values in Documented below. It prices those items and no others. Every other
// item gets a value from its class, tier and rarity, or from the short list in
// Ours. Those numbers, the two price multipliers and the goods lists are ours.

namespace QRTrade
{
	constexpr bool Same(const char* A, const char* B)
	{
		while (*A && *A==*B) { ++A; ++B; }
		return *A==*B;
	}
	constexpr bool Starts(const char* Text, const char* With)
	{
		while (*With && *Text==*With) { ++Text; ++With; }
		return !*With;
	}
	constexpr bool Holds(const char* Text, const char* Part)
	{
		for (; *Text; ++Text) if (Starts(Text,Part)) return true;
		return false;
	}

	// ── Values ───────────────────────────────────────────────────

	struct Known { const char* Id; int Worth; };

	inline constexpr Known Documented[] =
	{
		{"MAT_CLEAR_GRIT",1}, {"MAT_GRAVEL_SHARP",1}, {"MAT_SAND_GRIT",1}, {"MAT_STONE_DUST",1},
		{"MAT_STRIKE_CHIP",1}, {"MAT_BITTER_CRYSTAL",2}, {"MAT_CLAY_BINDING",2}, {"MAT_CLOTH_PATCH",2},
		{"MAT_GLASSBARK_BARK",2}, {"MAT_GLASS_SHARD",2}, {"MAT_SPARKSTONE_SHARD",2}, {"MAT_STONE_CHUNK",2},
		{"MAT_WAX_CLUMP",2}, {"MAT_WOOD_ASH_BAG",2}, {"MAT_FIBER_BUNDLE",3}, {"MAT_FLUX_PEBBLE",3},
		{"MAT_GLASSBARK_SAP",3}, {"MAT_GLASS_DUST",3}, {"MAT_TAR_GLOB",3}, {"MAT_VELVETSPINE_SAP",3},
		{"MAT_VITRIFIED_NODULE",3}, {"MAT_CHARCOAL_CHUNK",4}, {"MAT_DARKGLASS_CHUNK",4}, {"MAT_GLASSBARK_PLANK",4},
		{"MAT_GLASS_BOTTLE",4}, {"MAT_POLYMER_FLAKES",4}, {"MAT_RESIN_NODULE",4}, {"MAT_RUBBER_STRIP",4},
		{"MAT_SLAGROOT_SAP",4}, {"MAT_SOUR_BRINE_JAR",4}, {"MAT_LIME_POWDER",5}, {"MAT_SCRAP_METAL",5},
		{"MAT_SLAGROOT_BARK",5}, {"MAT_ASTERBARK_SAP",6}, {"MAT_BINDING_ROPE",6}, {"MAT_GLASSBARK_LOG",6},
		{"MAT_MORTAR_PASTE",6}, {"MAT_SLAGROOT_PLANK",6}, {"MAT_SPARKSTONE_CORE",6}, {"MAT_STONE_BLOCK",6},
		{"MAT_STONE_BRICK",7}, {"MAT_BRICK_FIRED",8}, {"MAT_MAGNET_INGOT",8}, {"MAT_GLASS_TUBE",9},
		{"MAT_PITCH_JAR",9}, {"MAT_RAZOR_SHARD",9}, {"MAT_SLAGROOT_LOG",9}, {"MAT_SUNWIRE_INGOT",9},
		{"MAT_VELVETSPINE_BARK",9}, {"MAT_ASTERBARK_BARK",10}, {"MAT_GLASS_SHEET",10}, {"MAT_ROPE_REEL",10},
		{"MAT_VELVETSPINE_PLANK",10}, {"MAT_BLACKGLASS_PLATE",11}, {"MAT_CERAMIC_TILE",12}, {"MAT_LEATHER_SHEET",12},
		{"MAT_CERAMIC_PIPE",14}, {"MAT_FROSTSPARK_CRYSTAL",14}, {"MAT_VELVETSPINE_LOG",14},
		{"MAT_ASTERBARK_PLANK",18}, {"MAT_CERAMIC_CRUCIBLE",18}, {"MAT_GLASS_TEMPERED",18}, {"MAT_MAGNET_GRAIN",18},
		{"MAT_SUNWIRE_VEIN",35}, {"MAT_ASTERBARK_LOG",55}, {"MAT_FROSTSPARK_NODULE",55},
		{"MAT_VOIDFILAMENT_STRAND",260},
		{"CMP_CABLE_TIE_BUNDLE",2}, {"CMP_HEATSHRINK_SLEEVE",2}, {"CMP_HOSE_CLAMP",2}, {"CMP_NEEDLE_PACK",3},
		{"CMP_WIRE_SLEEVE",3}, {"CMP_BUCKLE_SET",4}, {"CMP_HOSE_SECTION",4}, {"CMP_RIVET_SET",4},
		{"CMP_SCREW_SET",4}, {"CMP_WAXED_THREAD_SPOOL",4}, {"CMP_ZIPPER_KIT",4}, {"CMP_O_RING_KIT",5},
		{"CMP_CONNECTOR_HOUSING",6}, {"CMP_GASKET_RING",6}, {"CMP_GASKET_SHEET",6}, {"CMP_SAFETY_WIRE_SPOOL",6},
		{"CMP_THREAD_SPOOL",6}, {"CMP_CONTACT_PIN_SET",7}, {"CMP_GASKET_CUTOUT_SET",7}, {"CMP_HINGE_PAIR",7},
		{"CMP_GLASS_VIAL",8}, {"CMP_LATCH_ASSEMBLY",8}, {"CMP_SPRING_COIL",8}, {"CMP_BRACKET_SET",9},
		{"CMP_PIPE_SECTION",9}, {"CMP_TANNING_SALTS",9}, {"CMP_FASTENER_SET",10}, {"CMP_GLASS_SEAL",10},
		{"CMP_TERMINAL_BLOCK",10}, {"CMP_INSULATION_BAT",11}, {"CMP_CLOTH_BOLT",12}, {"CMP_FUSE_PACK",12},
		{"CMP_LEATHER_ROLL",14}, {"CMP_SEALANT_TUBE",14}, {"CMP_ADHESIVE_CARTRIDGE",15}, {"CMP_VALVE_CORE",16},
		{"CMP_SOLDER_WIRE",18}, {"CMP_BEARING_SET",20}, {"CMP_CONDUCTIVE_PASTE",22}, {"CMP_GEAR_SET",22},
		{"CMP_CERAMIC_INSULATOR",24}, {"CMP_LENS_BLANK",25}, {"CMP_CERAMIC_FILTER_CORE",28}, {"CMP_PLATE_PANEL",28},
		{"CMP_GLASS_FIBER_SPOOL",30}, {"CMP_WIRE_COIL",32}, {"CMP_HEATSINK_BLOCK",40}, {"CMP_CAPACITOR_BANK",55},
		{"CMP_CIRCUIT_BOARD",75}, {"CMP_THERMAL_LINER",95}, {"CMP_OPTIC_LENS",110}, {"CMP_ARMOR_PLATE_INSERT",180},
		{"CON_ABRASIVE_PAD",2}, {"CON_CLOTH_WIPES_BUNDLE",2}, {"CON_FUSE_LINK",2}, {"CON_ABRASIVE_GRIT_BAG",3},
		{"CON_LUBE_PACKET",3}, {"CON_PATCH_STRIP",3}, {"CON_FIBER_TAPE_ROLL",4}, {"CON_FILTER_PELLETS_POUCH",4},
		{"CON_POLISH_PASTE",4}, {"CON_SEAL_TAPE_ROLL",4}, {"CON_FILTER_INSERT",5}, {"CON_LUBE_TUBE",8},
		{"CON_THREADLOCK_VIAL",8}, {"CON_SOLVENT_BOTTLE",10}, {"CON_DEGREASER_SPRAY",12},
		{"CON_CONTACT_CLEANER_CAN",18}, {"CON_FILTER_MEMBRANE",28}, {"CON_BATTERY_CELL",40},
		{"EQP_SEWING_KIT",40}, {"EQP_THERMAL_UNDERLAYER",55}, {"EQP_HATCHET_T1",65}, {"EQP_PICKAXE_T1",75},
		{"EQP_MULTI_TOOL",95}, {"EQP_WATER_FILTER",110}, {"EQP_FIELD_JACKET",120}, {"EQP_RESPIRATOR",160},
		{"EQP_LIGHT_ARMOR_VEST",210}, {"EQP_COMPOSITE_VEST",520},
		{"ATT_STOCK_PAD",110}, {"ATT_VERTICAL_GRIP",120}, {"ATT_EXT_MAG",140}, {"ATT_RED_DOT",150},
		{"ATT_COMPENSATOR",160}, {"ATT_SUPPRESSOR",220}, {"ATT_16X_SCOPE",620},
		{"TEC_INTEL_FRAGMENT",12}, {"TEC_DATA_CORE",450}, {"TEC_REMNANT_MODULE",900},
	};

	// Ours, where class and tier alone would be silly: food by the meal, gun
	// parts by what goes into them, small tools, and salvage by its use.
	inline constexpr Known Ours[] =
	{
		{"FOD_LANTERN_BERRY_RIPE",1}, {"FOD_RUSTCAP_CAP",1}, {"FOD_MELTPOD_GEL",1}, {"FOD_REED_GRAIN",1},
		{"FOD_POTATO_MUTATED",2}, {"FOD_RATION_BAR",4}, {"FOD_TUBER_STEW",5}, {"FOD_TUBER_CRATE",6}, {"FOD_GRAIN_SACK",7},
		{"FOD_DRAY_MEAT_LARGE",6}, {"FOD_GRAZER_MEAT_LARGE",6}, {"FOD_HAULER_MEAT_LARGE",6},
		{"FOD_MRE",9}, {"FOD_MRE_ASSORTED",9}, {"MAT_BULK_MEAT_SACK",15}, {"MAT_CHEST_PLATE_IRON",25},
		{"CMP_PISTOL_CASING_SET",15}, {"CMP_BARREL_BLANK",22}, {"CMP_RIFLE_CASING_SET",26}, {"CMP_SHOT_HULL_SET",30},
		{"CMP_BAFFLE_CORE",40}, {"CMP_SNIPER_CASING_SET",45}, {"CMP_MAG_BODY",50}, {"CMP_TRIGGER_GROUP",50},
		{"MAG_PISTOL",70}, {"MAG_SMG",75}, {"MAG_RIFLE",75}, {"MAG_DMR",85},
		{"CMP_BARREL_ASSEMBLY",60}, {"CMP_RECEIVER_FRAME",75}, {"CMP_BOLT_GROUP",75},
		{"RAW_METAL_SCRAP",5}, {"RAW_WIRE",5}, {"RAW_CAPACITOR",6}, {"RAW_METAL_INGOT",9}, {"RAW_ANTENNA_PARTS",12},
		{"RAW_REGULATOR",16}, {"RAW_BATTERY",20}, {"RAW_CIRCUIT_BOARD",30}, {"RAW_POWER_CELL",45},
		{"TOL_LIGHTER",10}, {"TOL_PRY_BAR",11}, {"TOL_SCALPEL",12}, {"TOL_COOKWARE",18}, {"TOL_CUTTING_TORCH",80}, {"TOL_DECRYPT_SPIKE",220},
		{"WPN_SLING",6}, {"WPN_KNUCKLE_DUSTER",18}, {"WPN_DAGGER",20}, {"WPN_SHORTBOW",30}, {"WPN_CROSSBOW",90},
		{"WPN_RIOT_SHIELD",110}, {"WPN_PLASMA_SHIELD",380}, {"PACK_FIBER_SLING",14}, {"RIG_SCRAP_CHESTRIG",14},
	};

	// Class = how the item id starts. Seven tiers as in the item catalog; the
	// last number is the tier taken when neither catalog nor id gives one.
	// MAT to TEC sit in the middle of the documented values of that tier.
	struct ClassRow { const char* Prefix; float Worth[7]; int Tier; };
	inline constexpr ClassRow Classes[] =
	{
		{ "MAT_",  {  2,   5,  10,  19,  45, 130, 260 }, 0 },
		{ "CMP_",  {  4,   9,  21,  70, 120, 200, 320 }, 1 },
		{ "CON_",  {  3,   9,  22,  45,  70, 100, 150 }, 1 },
		{ "EQP_",  { 20,  57, 120, 220, 350, 520, 700 }, 1 },
		{ "ATT_",  { 60, 110, 130, 160, 240, 380, 560 }, 1 },
		{ "TEC_",  { 10,  30,  70, 120, 173, 300, 500 }, 2 },
		{ "RAW_",  {  3,   8,  18,  40,  70, 110, 170 }, 0 },
		{ "FOD_",  {  3,   5,   9,  14,  20,  28,  40 }, 0 },
		{ "MED_",  {  5,  11,  20,  35,  50,  70, 100 }, 0 },
		{ "AMO_",  {  1,   2,   4,   8,  12,  18,  30 }, 1 },   // one round
		{ "TOL_",  {  4,  35,  80, 140, 220, 320, 450 }, 1 },
		{ "WPN_",  { 14,  45, 110, 190, 240, 270, 320 }, 1 },
		{ "ARM_",  { 25,  70, 130, 190, 260, 360, 500 }, 1 },
		{ "RIG_",  { 12,  40,  85, 150, 230, 320, 450 }, 1 },
		{ "PACK_", { 14,  45,  95, 170, 260, 360, 500 }, 1 },
		{ "REM_",  { 40,  70, 110, 160, 220, 300, 420 }, 3 },
		{ "COS_",  {  8,  14,  22,  32,  45,  60,  80 }, 0 },
	};

	// Reference parts and leader tokens are the colony's progress, not goods,
	// and nobody takes a building kit or somebody else's key.
	constexpr bool Refused(const char* Id)
	{
		return Starts(Id,"REF_") || Starts(Id,"LDR_") || Starts(Id,"KIT_") || Starts(Id,"PLACE_") || Same(Id,"TOL_MED_KEY");
	}

	// A tier for the items the catalog has no row for, read from the material
	// or mark in the id. The first match counts, so SPARKSTONE stands before STONE.
	struct Word { const char* Part; int Tier; };
	inline constexpr Word Words[] =
	{
		{"REMNANT",3}, {"BLACKGLASS",2}, {"FROSTSPARK",2}, {"SPARKSTONE",2}, {"FERRIC",1}, {"MAGNET",1}, {"SUNWIRE",1},
		{"ARMOR_PIERCING",2}, {"_CRYO",2}, {"_EMP",2}, {"EXPLOSIVE",2}, {"HAULER_BACK",2}, {"TACTICAL",2},
		{"_T2",2}, {"_T3",3}, {"_HIDE",1}, {"STONE",0}, {"WOOD",0}, {"BONE",0},
	};

	// Grade is FQRItemCatalog::Grade: "Tier 2 ... Uncommon". Either part, or
	// all of it, may be missing.
	constexpr int TierIn(const char* Grade)
	{
		for (; *Grade; ++Grade)
			if (Starts(Grade,"Tier ")) return Grade[5]>='0' && Grade[5]<='6' ? Grade[5]-'0' : -1;
		return -1;
	}
	constexpr float RarityIn(const char* Grade)
	{
		if (Holds(Grade,"Uncommon"))  return 1.15f;
		if (Holds(Grade,"Rare"))      return 1.5f;
		if (Holds(Grade,"Epic"))      return 2.f;
		if (Holds(Grade,"Prototype")) return 2.6f;
		if (Holds(Grade,"Remnant"))   return 3.f;
		return 1.f;
	}

	// What one of these is worth when it is in good order. 0 = not traded.
	constexpr int Worth(const char* Id, const char* Grade)
	{
		if (!Id || !*Id || Refused(Id)) return 0;
		for (const Known& K : Documented) if (Same(K.Id,Id)) return K.Worth;
		for (const Known& K : Ours)       if (Same(K.Id,Id)) return K.Worth;
		for (const ClassRow& C : Classes)
		{
			if (!Starts(Id,C.Prefix)) continue;
			int Tier=TierIn(Grade);
			if (Tier<0)
			{
				Tier=C.Tier;
				for (const Word& W : Words) if (Holds(Id,W.Part)) { Tier=W.Tier; break; }
			}
			const int Out=int(C.Worth[Tier]*RarityIn(Grade)+.5f);
			return Out>1 ? Out : 1;
		}
		return 0;
	}

	// ── Prices ───────────────────────────────────────────────────

	// Durability is -1 on things that do not wear.
	constexpr float Condition(float Durability, float Most)
	{
		if (Durability<0.f || Most<=0.f) return 1.f;
		return Durability<Most ? Durability/Most : 1.f;
	}
	constexpr int FinalPrice(int Worth, float InCondition, float FactionMult)
	{
		return int(float(Worth)*(.25f+.75f*InCondition)*FactionMult+.5f);
	}
	// What a camp asks for its own goods, and what it gives for yours. It
	// trades with friends only (AQRFactionCamp::OnGoodTerms); an ally pays less
	// and gets more, but the camp always keeps something.
	constexpr float Asks(bool bAllied)  { return bAllied ? 1.05f : 1.20f; }
	constexpr float Gives(bool bAllied) { return bAllied ? .90f : .75f; }

	// The deal stands when yours is worth at least what you ask for.
	constexpr bool Fair(int Yours, int Theirs) { return Theirs>0 && Yours>=Theirs; }

	// A camp of a few dozen people wants only so much of one thing before the
	// next morning: many sticks, one rifle. Counts what already lies there.
	constexpr int Appetite(int Worth)
	{
		if (Worth<=0) return 0;
		const int Some=(60+Worth/2)/Worth;
		return Some<1 ? 1 : Some>40 ? 40 : Some;
	}

	// Trust from an honest deal, by the worth that reached the camp. Small,
	// and only so much in a day: friendship is made with help.
	constexpr float TradeTrustPerDay=3.f;
	constexpr float TradeTrust(int Received, float Today)
	{
		const float Room=TradeTrustPerDay-Today, Won=float(Received)/40.f;
		return Room<=0.f ? 0.f : Won<Room ? Won : Room;
	}

	// ── What lies on the shelf ───────────────────────────────────

	// Least to Most of one thing, on the days it is there at all. Things that
	// feed, water or heal come out of the camp's own stores (Of), and are not
	// offered while the camp runs short of them.
	struct Good { QRCamp::Kind Who; const char* Id; int Least, Most; QRCamp::Store Of; };
	inline constexpr Good Goods[] =
	{
		// The Commonwealth: water, filters, food and cloth.
		{ QRCamp::Kind::Commonwealth, "CON_FILTER_INSERT",        2,  6, QRCamp::Water },
		{ QRCamp::Kind::Commonwealth, "CON_FILTER_PELLETS_POUCH", 2,  6, QRCamp::Water },
		{ QRCamp::Kind::Commonwealth, "CON_FILTER_MEMBRANE",      1,  2, QRCamp::Water },
		{ QRCamp::Kind::Commonwealth, "CMP_CERAMIC_FILTER_CORE",  1,  2, QRCamp::Water },
		{ QRCamp::Kind::Commonwealth, "EQP_WATER_FILTER",         1,  1, QRCamp::Water },
		{ QRCamp::Kind::Commonwealth, "EQP_CANTEEN",              1,  2, QRCamp::Stores },
		{ QRCamp::Kind::Commonwealth, "FOD_RATION_BAR",           3,  8, QRCamp::Food },
		{ QRCamp::Kind::Commonwealth, "FOD_JERKY_STRIP",          3,  6, QRCamp::Food },
		{ QRCamp::Kind::Commonwealth, "FOD_DRIED_FRUIT",          4, 10, QRCamp::Food },
		{ QRCamp::Kind::Commonwealth, "FOD_POTATO_EARTH",         3,  8, QRCamp::Food },
		{ QRCamp::Kind::Commonwealth, "FOD_REED_GRAIN",           6, 16, QRCamp::Food },
		{ QRCamp::Kind::Commonwealth, "MED_BANDAGE",              2,  4, QRCamp::Medicine },
		{ QRCamp::Kind::Commonwealth, "MAT_BINDING_ROPE",         3,  8, QRCamp::Stores },
		{ QRCamp::Kind::Commonwealth, "MAT_LEATHER_SHEET",        2,  5, QRCamp::Stores },
		{ QRCamp::Kind::Commonwealth, "CMP_CLOTH_BOLT",           1,  4, QRCamp::Stores },
		{ QRCamp::Kind::Commonwealth, "CMP_THREAD_SPOOL",         1,  3, QRCamp::Stores },
		{ QRCamp::Kind::Commonwealth, "EQP_SEWING_KIT",           1,  1, QRCamp::Stores },
		// The Science Directorate: an infirmary, glass and electronics.
		{ QRCamp::Kind::Science, "MED_ANTIBIOTIC",                1,  3, QRCamp::Medicine },
		{ QRCamp::Kind::Science, "MED_ANTITOXIN",                 1,  3, QRCamp::Medicine },
		{ QRCamp::Kind::Science, "MED_ANTIPARASITIC",             1,  3, QRCamp::Medicine },
		{ QRCamp::Kind::Science, "MED_PAINKILLERS",               2,  5, QRCamp::Medicine },
		{ QRCamp::Kind::Science, "MED_SUTURE_KIT",                1,  2, QRCamp::Medicine },
		{ QRCamp::Kind::Science, "MED_SPLINT",                    1,  3, QRCamp::Medicine },
		{ QRCamp::Kind::Science, "MED_BLOOD_BAG",                 1,  1, QRCamp::Medicine },
		{ QRCamp::Kind::Science, "TOL_SCALPEL",                   1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Science, "CMP_GLASS_VIAL",                2,  6, QRCamp::Stores },
		{ QRCamp::Kind::Science, "CMP_LENS_BLANK",                1,  2, QRCamp::Stores },
		{ QRCamp::Kind::Science, "CMP_OPTIC_LENS",                1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Science, "CMP_CIRCUIT_BOARD",             1,  2, QRCamp::Stores },
		{ QRCamp::Kind::Science, "CMP_SOLDER_WIRE",               1,  3, QRCamp::Stores },
		{ QRCamp::Kind::Science, "MAT_BLACKGLASS_PLATE",          2,  5, QRCamp::Stores },
		{ QRCamp::Kind::Science, "CON_DEGREASER_SPRAY",           1,  2, QRCamp::Stores },
		{ QRCamp::Kind::Science, "RAW_CAPACITOR",                 2,  5, QRCamp::Stores },
		{ QRCamp::Kind::Science, "RAW_BATTERY",                   1,  3, QRCamp::Stores },
		{ QRCamp::Kind::Science, "TEC_INTEL_FRAGMENT",            1,  3, QRCamp::Stores },
		// The Engineer Compact: tools, metal and machine parts.
		{ QRCamp::Kind::Engineers, "EQP_HATCHET_T1",              1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "EQP_PICKAXE_T1",              1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "EQP_MULTI_TOOL",              1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "TOL_WRENCH",                  1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "TOL_SCREWDRIVER_SET",         1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "TOL_CUTTING_TORCH",           1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "CMP_SCREW_SET",               4, 10, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "CMP_RIVET_SET",               4, 10, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "CMP_BRACKET_SET",             2,  6, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "CMP_SPRING_COIL",             2,  4, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "CMP_PIPE_SECTION",            2,  5, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "CMP_PLATE_PANEL",             1,  3, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "CMP_GEAR_SET",                1,  3, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "CMP_BEARING_SET",             1,  2, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "CMP_WIRE_COIL",               1,  2, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "CMP_CAPACITOR_BANK",          1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "MAT_MAGNET_INGOT",            2,  6, QRCamp::Stores },
		{ QRCamp::Kind::Engineers, "MAT_SUNWIRE_INGOT",           2,  6, QRCamp::Stores },
		// The Free Scavengers: whatever they found, and nobody asks where.
		{ QRCamp::Kind::Scavengers, "MAT_SCRAP_METAL",            6, 14, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "RAW_WIRE",                   3,  8, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "RAW_CIRCUIT_BOARD",          1,  2, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "AMO_PISTOL",                12, 30, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "AMO_SMG",                   15, 30, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "AMO_RIFLE",                 10, 24, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "AMO_SHOTGUN",                6, 16, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "WPN_SERVICE_PISTOL",         1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "WPN_PUMP_SHOTGUN",           1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "WPN_MACHETE",                1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "ATT_RED_DOT",                1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "ATT_EXT_MAG",                1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "MAG_PISTOL",                 1,  2, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "MAG_RIFLE",                  1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "PACK_SCRAP_BACKPACK",        1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "RIG_SCAVENGER",              1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "TOL_KNIFE",                  1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "TOL_LIGHTER",                1,  1, QRCamp::Stores },
		{ QRCamp::Kind::Scavengers, "FOD_MRE_ASSORTED",           1,  4, QRCamp::Food },
		{ QRCamp::Kind::Scavengers, "TEC_INTEL_FRAGMENT",         1,  2, QRCamp::Stores },
	};
	constexpr int GoodsCount=int(sizeof(Goods)/sizeof(Goods[0]));

	// How many of one row are out on a given morning (0 = none today). Host
	// and test get the same answer; the seed is the camp's own.
	constexpr int OnShelfPercent=60;
	constexpr int OutToday(int Row, unsigned Seed, int Day)
	{
		const unsigned Roll=QRCamp::Mix(Seed+unsigned(Day)*2654435761u+unsigned(Row)*40503u);
		if (int(Roll%100u)>=OnShelfPercent) return 0;
		const Good& G=Goods[Row];
		return G.Least+int((Roll/100u)%unsigned(G.Most-G.Least+1));
	}
}
