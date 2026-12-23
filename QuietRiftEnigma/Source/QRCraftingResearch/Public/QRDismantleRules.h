#pragma once

// Taking things apart at a bench. Engine-free.
//
// The lists are the "Grinder / Dismantle Breakdown Library" (Encyclopedia,
// appendix C): what a sound thing gives, what even a ruined one gives, and
// the time. Where the two versions in the design differ, the armory one is
// used, because Master GDD 20.8 wants subassemblies out of guns.
//
// Four things in the library cannot stand as written, and rows changed for
// them say so in a short note at the end of the line:
//   gain   the list was worth more than the thing. A glass bottle gave two
//          shards and dust, which is glass for two bottles. "At a camp": a
//          camp would have bought its own pistol back in pieces for more.
//   free   the list gave back everything. Making things teaches the colony,
//          so a round that costs nothing would be lessons for nothing.
//   stuff  the list named a material the thing does not hold ("scrap + flux"
//          for a rubber ring, metal out of plant fiber).
//   two ways  the thing has a cheap recipe and an armory one. It gives only
//          what is in it by either, or building it the cheap way would make
//          the armory's parts out of pipes.
// "ours" is a thing the library has no row for.
//
// Tools/Tests/dismantle_rules.cpp tests the functions below;
// Tools/Tests/test_dismantle.py reads this table and proves over every recipe
// that no round of building and taking apart gains anything.

#include <string_view>

namespace QRDismantle
{
	// Where a thing comes apart. Four benches, so nobody has to try them all.
	enum class Bench : unsigned char
	{
		Workbench,      // gear, clothes, packs, blades, armour, hand tools, arrows
		Armory,         // guns, what fits on them, their inner parts
		Grinder,        // small parts, rounds, wreck scrap
		Electronics     // anything with a circuit in it
	};

	constexpr const char* StationTag(Bench At)
	{
		return At == Bench::Armory ? "Station.ArmoryBench" : At == Bench::Grinder ? "Station.Grinder"
			: At == Bench::Electronics ? "Station.ElectronicsBench" : "Station.Workbench";
	}

	struct Part { const char* Id = nullptr; int Count = 0; };

	struct Row
	{
		const char* Id;
		Bench At;
		int Batch;       // so many go in together
		int Seconds;     // the library's times: small part 69, consumable 60, gear 86, gun 111
		int Sure;        // units that come out whatever its condition, counted from the front
		Part Parts[5];   // what a sound one gives
	};

	inline constexpr Bench Wb = Bench::Workbench, Ar = Bench::Armory, Gr = Bench::Grinder, El = Bench::Electronics;

	// One row a line, always in this shape: the test reads the file.
	inline constexpr Row Table[] = {
		// ── Guns ──
		{"WPN_SERVICE_PISTOL",   Ar, 1, 111, 1, {{"CMP_RECEIVER_FRAME",1},{"MAT_SCRAP_METAL",2},{"CMP_SCREW_SET",1}}},   // gain, at a camp
		{"WPN_SMG_COMPACT",      Ar, 1, 111, 1, {{"MAT_SCRAP_METAL",2},{"CMP_SCREW_SET",1},{"CMP_SPRING_COIL",1},{"CMP_PIPE_SECTION",1}}},   // two ways
		{"WPN_CARBINE",          Ar, 1, 111, 1, {{"MAT_SCRAP_METAL",2},{"CMP_SCREW_SET",1},{"CMP_SPRING_COIL",1},{"CMP_PIPE_SECTION",1}}},   // two ways
		{"WPN_DMR",              Ar, 1, 111, 1, {{"MAT_SCRAP_METAL",2},{"CMP_SCREW_SET",1},{"CMP_SPRING_COIL",1},{"CMP_PIPE_SECTION",1},{"CMP_OPTIC_LENS",1}}},   // two ways
		{"WPN_PUMP_SHOTGUN",     Ar, 1, 111, 1, {{"CMP_RECEIVER_FRAME",1},{"CMP_BARREL_ASSEMBLY",1},{"CMP_HINGE_PAIR",1},{"CMP_LATCH_ASSEMBLY",1}}},
		{"WPN_BOLT_SNIPER",      Ar, 1, 111, 1, {{"CMP_RECEIVER_FRAME",1},{"CMP_BARREL_ASSEMBLY",1},{"CMP_TRIGGER_GROUP",1},{"CMP_BOLT_GROUP",1}}},
		{"WPN_LONGRANGE_SNIPER", Ar, 1, 111, 1, {{"CMP_RECEIVER_FRAME",1},{"CMP_BARREL_ASSEMBLY",1},{"CMP_TRIGGER_GROUP",1},{"CMP_BOLT_GROUP",1},{"CMP_LENS_BLANK",1}}},
		// ── What fits on them ──
		{"ATT_SUPPRESSOR",       Ar, 1, 111, 1, {{"CMP_BAFFLE_CORE",1},{"CMP_PIPE_SECTION",1},{"CMP_GASKET_RING",1}}},
		{"ATT_COMPENSATOR",      Ar, 1, 111, 1, {{"CMP_BRACKET_SET",1},{"MAT_CERAMIC_PIPE",1},{"CMP_GASKET_RING",1}}},
		{"ATT_EXT_MAG",          Ar, 1, 111, 1, {{"CMP_MAG_BODY",1},{"CMP_SPRING_COIL",1},{"CMP_RIVET_SET",1}}},
		{"MAG_PISTOL",           Ar, 1, 69, 1, {{"CMP_SPRING_COIL",1}}},
		{"MAG_SMG",              Ar, 1, 69, 1, {{"CMP_SPRING_COIL",1}}},
		{"MAG_RIFLE",            Ar, 1, 69, 1, {{"CMP_SPRING_COIL",1}}},
		{"MAG_DMR",              Ar, 1, 69, 1, {{"CMP_SPRING_COIL",1}}},
		{"ATT_RED_DOT",          Ar, 1, 111, 1, {{"CMP_OPTIC_LENS",1},{"MAT_SUNWIRE_INGOT",1}}},   // two ways
		{"ATT_4X_SCOPE",         Ar, 1, 111, 1, {{"MAT_GLASS_TUBE",1},{"CMP_LENS_BLANK",1},{"CMP_BRACKET_SET",1}}},   // two ways
		{"ATT_8X_SCOPE",         Ar, 1, 111, 1, {{"MAT_GLASS_TUBE",1},{"CMP_LENS_BLANK",2},{"CMP_OPTIC_LENS",1},{"CMP_CIRCUIT_BOARD",1}}},
		{"ATT_16X_SCOPE",        Ar, 1, 111, 1, {{"MAT_GLASS_TUBE",1},{"CMP_LENS_BLANK",3},{"CMP_OPTIC_LENS",1},{"CMP_CIRCUIT_BOARD",1}}},
		{"ATT_STOCK_PAD",        Ar, 1, 111, 1, {{"MAT_RUBBER_STRIP",1},{"CMP_INSULATION_BAT",1}}},   // stuff
		{"ATT_VERTICAL_GRIP",    Ar, 1, 111, 1, {{"MAT_SCRAP_METAL",2},{"CMP_SCREW_SET",1}}},
		// ── Their inner parts (ours, after the library's "small parts") ──
		{"CMP_RECEIVER_FRAME",   Ar, 1, 69, 1, {{"MAT_SCRAP_METAL",2},{"CMP_SCREW_SET",1}}},
		{"CMP_BARREL_ASSEMBLY",  Ar, 1, 69, 1, {{"MAT_SCRAP_METAL",2},{"MAT_FLUX_PEBBLE",1}}},
		{"CMP_BARREL_BLANK",     Ar, 1, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_FLUX_PEBBLE",1}}},
		{"CMP_BOLT_GROUP",       Ar, 1, 69, 1, {{"MAT_SCRAP_METAL",2},{"CMP_SCREW_SET",1}}},
		{"CMP_TRIGGER_GROUP",    Ar, 1, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_SUNWIRE_INGOT",1}}},
		{"CMP_MAG_BODY",         Ar, 1, 69, 1, {{"MAT_SCRAP_METAL",2},{"MAT_FLUX_PEBBLE",1}}},
		{"CMP_BAFFLE_CORE",      Ar, 1, 69, 1, {{"MAT_BLACKGLASS_PLATE",1}}},
		// ── Rounds: a grinder keeps the metal, never the powder ──
		{"AMO_PISTOL",           Gr, 30, 60, 2, {{"MAT_SCRAP_METAL",1},{"MAT_CLEAR_GRIT",1}}},
		{"AMO_SUBSONIC_PISTOL",  Gr, 20, 60, 1, {{"MAT_SCRAP_METAL",1}}},
		{"AMO_SMG",              Gr, 30, 60, 2, {{"MAT_SCRAP_METAL",1},{"MAT_CHARCOAL_CHUNK",1}}},
		{"AMO_RIFLE",            Gr, 20, 60, 2, {{"MAT_SCRAP_METAL",1},{"MAT_FLUX_PEBBLE",1}}},
		{"AMO_DMR",              Gr, 20, 60, 1, {{"MAT_SCRAP_METAL",1}}},   // stuff
		{"AMO_SNIPER",           Gr, 10, 60, 2, {{"MAT_MAGNET_GRAIN",1},{"MAT_SCRAP_METAL",1}}},
		{"AMO_SHOTGUN",          Gr, 10, 60, 2, {{"MAT_POLYMER_FLAKES",1},{"MAT_WAX_CLUMP",1}}},
		{"CMP_PISTOL_CASING_SET", Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1}}},   // ours
		{"CMP_RIFLE_CASING_SET", Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_FLUX_PEBBLE",1}}},   // ours
		{"CMP_SNIPER_CASING_SET", Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_MAGNET_GRAIN",1}}},   // ours
		{"CMP_SHOT_HULL_SET",    Gr, 1, 69, 1, {{"MAT_POLYMER_FLAKES",2}}},   // ours
		{"CMP_FUSE_LINK_PACK",   Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1}}},   // ours
		// ── Arrows and bolts, ten at a time (ours). A special head comes off and is spoiled; the shafts are whole ──
		{"AMO_ARROW_STANDARD",   Wb, 10, 60, 2, {{"MAT_SCRAP_METAL",1},{"MAT_BRANCH",1}}},
		{"AMO_ARROW_BROADHEAD",  Wb, 10, 60, 2, {{"MAT_SCRAP_METAL",1},{"MAT_BRANCH",1}}},
		// The tips break: they may be blackglass or a digger's teeth.
		{"AMO_ARROW_ARMOR_PIERCING", Wb, 10, 60, 2, {{"MAT_BRANCH",1},{"MAT_MEMBRANE_FIN",1}}},
		{"AMO_BOLT_STANDARD",    Wb, 10, 60, 2, {{"MAT_SCRAP_METAL",1},{"MAT_BRANCH",1}}},
		{"AMO_BOLT_ARMOR_PIERCING", Wb, 10, 60, 2, {{"MAT_BLACKGLASS_PLATE",1},{"MAT_BRANCH",1}}},
		{"AMO_ARROW_FIRE",       Wb, 10, 60, 10, {{"AMO_ARROW_STANDARD",10}}},
		{"AMO_ARROW_POISON",     Wb, 10, 60, 10, {{"AMO_ARROW_STANDARD",10}}},
		{"AMO_ARROW_TRANQ",      Wb, 10, 60, 10, {{"AMO_ARROW_STANDARD",10}}},
		{"AMO_ARROW_SMOKE",      Wb, 10, 60, 10, {{"AMO_ARROW_STANDARD",10}}},
		{"AMO_ARROW_CRYO",       Wb, 10, 60, 10, {{"AMO_ARROW_STANDARD",10}}},
		{"AMO_ARROW_TRACKER",    Wb, 10, 60, 10, {{"AMO_ARROW_STANDARD",10}}},
		{"AMO_ARROW_EMP",        Wb, 10, 60, 10, {{"AMO_ARROW_STANDARD",10}}},
		{"AMO_ARROW_EXPLOSIVE",  Wb, 10, 60, 10, {{"AMO_ARROW_STANDARD",10}}},
		{"AMO_BOLT_EXPLOSIVE",   Wb, 10, 60, 10, {{"AMO_BOLT_STANDARD",10}}},
		// ── Small parts: metal ──
		{"CMP_ARMOR_PLATE_INSERT", Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_FLUX_PEBBLE",1}}},
		{"CMP_BEARING_SET",      Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_FLUX_PEBBLE",1}}},
		{"CMP_BRACKET_SET",      Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_FLUX_PEBBLE",1}}},
		{"CMP_FASTENER_SET",     Gr, 2, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_FLUX_PEBBLE",1}}},   // gain, at a camp
		{"CMP_GEAR_SET",         Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_FLUX_PEBBLE",1}}},
		{"CMP_HEATSINK_BLOCK",   Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_MAGNET_GRAIN",1}}},   // stuff
		{"CMP_HINGE_PAIR",       Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_FLUX_PEBBLE",1}}},
		{"CMP_HOSE_CLAMP",       Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1}}},   // stuff
		{"CMP_HOSE_SECTION",     Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1}}},   // stuff
		{"CMP_LATCH_ASSEMBLY",   Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_FLUX_PEBBLE",1}}},
		{"CMP_PIPE_SECTION",     Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1}}},   // stuff
		{"CMP_PLATE_PANEL",      Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_FLUX_PEBBLE",1}}},
		{"CMP_RIVET_SET",        Gr, 2, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_FLUX_PEBBLE",1}}},   // gain, at a camp
		{"CMP_SCREW_SET",        Gr, 2, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_FLUX_PEBBLE",1}}},   // gain, at a camp
		{"CMP_SPRING_COIL",      Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_FLUX_PEBBLE",1}}},
		{"CMP_VALVE_CORE",       Gr, 1, 69, 1, {{"MAT_SCRAP_METAL",1},{"MAT_FLUX_PEBBLE",1}}},
		// ── Small parts: rubber, plastic, glass, clay ──
		{"CMP_ADHESIVE_CARTRIDGE", Gr, 1, 69, 1, {{"MAT_GLASS_TUBE",1}}},   // stuff
		{"CMP_CABLE_TIE_BUNDLE", Gr, 1, 69, 1, {{"MAT_POLYMER_FLAKES",1}}},   // stuff
		{"CMP_CERAMIC_FILTER_CORE", Gr, 1, 69, 1, {{"MAT_CLEAR_GRIT",1}}},   // stuff
		{"CMP_CERAMIC_INSULATOR", Gr, 1, 69, 1, {{"MAT_CLEAR_GRIT",1}}},   // stuff
		{"CMP_CONDUCTIVE_PASTE", Gr, 1, 69, 1, {{"CMP_GLASS_VIAL",1}}},   // stuff
		{"CMP_CONNECTOR_HOUSING", Gr, 1, 69, 1, {{"MAT_POLYMER_FLAKES",2}}},   // stuff
		{"CMP_GASKET_CUTOUT_SET", Gr, 1, 69, 1, {{"MAT_RUBBER_STRIP",1}}},   // stuff
		{"CMP_GASKET_RING",      Gr, 1, 69, 1, {{"MAT_RUBBER_STRIP",1}}},   // stuff
		{"CMP_GASKET_SHEET",     Gr, 1, 69, 1, {{"MAT_RUBBER_STRIP",1}}},   // stuff
		{"CMP_GLASS_FIBER_SPOOL", Gr, 1, 69, 1, {{"MAT_GLASS_DUST",2},{"MAT_CLEAR_GRIT",1}}},
		{"CMP_GLASS_SEAL",       Gr, 1, 69, 1, {{"MAT_GLASS_DUST",1}}},   // stuff
		{"CMP_GLASS_VIAL",       Gr, 1, 69, 1, {{"MAT_GLASS_DUST",2},{"MAT_CLEAR_GRIT",1}}},
		{"CMP_HEATSHRINK_SLEEVE", Gr, 1, 69, 1, {{"MAT_POLYMER_FLAKES",1}}},   // stuff
		{"CMP_LENS_BLANK",       Gr, 1, 69, 1, {{"MAT_GLASS_DUST",2},{"MAT_CLEAR_GRIT",1}}},
		{"CMP_OPTIC_LENS",       Gr, 1, 69, 1, {{"MAT_GLASS_DUST",2},{"MAT_CLEAR_GRIT",1}}},
		{"CMP_O_RING_KIT",       Gr, 1, 69, 1, {{"MAT_RUBBER_STRIP",1}}},   // stuff
		{"CMP_SCRAP_PLASTIC_TUB", Gr, 1, 69, 1, {{"MAT_POLYMER_FLAKES",1}}},   // ours
		{"CMP_SEALANT_TUBE",     Gr, 1, 69, 1, {{"MAT_GLASS_TUBE",1}}},   // stuff
		{"CMP_TANNING_SALTS",    Gr, 1, 69, 1, {{"CMP_GLASS_VIAL",1}}},   // stuff
		{"CMP_WIRE_SLEEVE",      Gr, 1, 69, 1, {{"MAT_POLYMER_FLAKES",1}}},   // stuff
		// ── Small parts: a circuit or its wire ──
		{"CMP_CAPACITOR_BANK",   El, 1, 69, 1, {{"MAT_SUNWIRE_INGOT",1},{"MAT_MAGNET_GRAIN",1}}},
		{"CMP_CIRCUIT_BOARD",    El, 1, 69, 1, {{"MAT_SUNWIRE_INGOT",1},{"MAT_MAGNET_GRAIN",1}}},
		{"CMP_CONTACT_PIN_SET",  El, 1, 69, 1, {{"MAT_SUNWIRE_INGOT",1},{"MAT_MAGNET_GRAIN",1}}},   // stuff
		{"CMP_FUSE_PACK",        El, 1, 69, 1, {{"MAT_SUNWIRE_INGOT",1},{"MAT_MAGNET_GRAIN",1}}},   // stuff
		{"CMP_SAFETY_WIRE_SPOOL", El, 1, 69, 1, {{"MAT_SUNWIRE_INGOT",1},{"MAT_MAGNET_GRAIN",1}}},
		{"CMP_SOLDER_WIRE",      El, 1, 69, 1, {{"MAT_SUNWIRE_INGOT",1}}},   // stuff
		{"CMP_TERMINAL_BLOCK",   El, 1, 69, 1, {{"MAT_SUNWIRE_INGOT",1},{"MAT_MAGNET_GRAIN",1}}},
		{"CMP_WIRE_COIL",        El, 1, 69, 1, {{"MAT_SUNWIRE_INGOT",1}}},   // stuff
		{"CON_BATTERY_CELL",     El, 1, 60, 1, {{"MAT_MAGNET_GRAIN",1},{"CMP_CAPACITOR_BANK",1},{"CMP_WIRE_COIL",1}}},
		{"CON_FUSE_LINK",        El, 1, 60, 1, {{"MAT_SUNWIRE_INGOT",1},{"MAT_MAGNET_GRAIN",1}}},   // stuff
		{"TEC_DATA_CORE",        El, 1, 206, 1, {{"MAT_MAGNET_INGOT",1},{"CMP_OPTIC_LENS",1},{"CMP_CIRCUIT_BOARD",1}}},
		{"TEC_REMNANT_MODULE",   El, 1, 206, 1, {{"MAT_MAGNET_INGOT",1},{"CMP_OPTIC_LENS",1},{"CMP_CIRCUIT_BOARD",1}}},
		{"TOL_DECRYPT_SPIKE",    El, 1, 86, 2, {{"REM_ART_DATA_SHARD",1},{"RAW_CIRCUIT_BOARD",1}}},   // ours
		{"TOL_POWER_COUPLER",    El, 1, 86, 1, {{"MAT_SCRAP_METAL",1},{"RAW_WIRE",2}}},   // ours
		{"WPN_PLASMA_SHIELD",    El, 1, 111, 1, {{"MAT_BLACKGLASS_PLATE",1},{"CMP_CAPACITOR_BANK",1},{"CMP_HEATSINK_BLOCK",1}}},   // ours
		// ── Cloth and leather ──
		{"CMP_BUCKLE_SET",       Wb, 1, 69, 1, {{"MAT_FIBER_BUNDLE",1},{"MAT_CLOTH_PATCH",1}}},   // stuff
		{"CMP_CLOTH_BOLT",       Wb, 1, 69, 1, {{"MAT_CLOTH_PATCH",2},{"MAT_FIBER_BUNDLE",1}}},   // free
		{"CMP_GOURD_POUCH",      Wb, 1, 69, 1, {{"MAT_FIBER_BUNDLE",1}}},   // ours
		{"CMP_INSULATION_BAT",   Wb, 1, 69, 1, {{"MAT_FIBER_BUNDLE",1},{"MAT_CLOTH_PATCH",1}}},   // stuff
		{"CMP_LEATHER_ROLL",     Wb, 1, 69, 1, {{"MAT_LEATHER_SHEET",1}}},   // stuff
		{"CMP_NEEDLE_PACK",      Wb, 1, 69, 1, {{"MAT_FIBER_BUNDLE",1},{"MAT_CLOTH_PATCH",1}}},   // stuff
		{"CMP_RESIN_POUCH",      Wb, 1, 69, 1, {{"MAT_CLOTH_PATCH",1}}},   // ours
		{"CMP_THERMAL_LINER",    Wb, 1, 69, 1, {{"MAT_FIBER_BUNDLE",1},{"MAT_CLOTH_PATCH",1}}},   // stuff
		{"CMP_THREAD_SPOOL",     Wb, 1, 69, 1, {{"MAT_FIBER_BUNDLE",1},{"MAT_CLOTH_PATCH",1}}},   // gain, at a camp
		{"CMP_WAXED_THREAD_SPOOL", Wb, 1, 69, 1, {{"MAT_FIBER_BUNDLE",1},{"MAT_CLOTH_PATCH",1}}},   // gain, at a camp
		{"CMP_ZIPPER_KIT",       Wb, 1, 69, 1, {{"MAT_FIBER_BUNDLE",1},{"MAT_CLOTH_PATCH",1}}},   // stuff
		// ── Consumables ──
		{"CON_ABRASIVE_GRIT_BAG", Gr, 1, 60, 1, {{"MAT_CLEAR_GRIT",1}}},   // gain
		{"CON_ABRASIVE_PAD",     Gr, 1, 60, 1, {{"MAT_CLEAR_GRIT",1}}},   // gain
		{"CON_POLISH_PASTE",     Gr, 1, 60, 1, {{"MAT_CLEAR_GRIT",1}}},   // gain
		{"CON_CLOTH_WIPES_BUNDLE", Wb, 1, 60, 1, {{"MAT_CLOTH_PATCH",2}}},   // stuff
		{"CON_LUBE_PACKET",      Wb, 1, 60, 1, {{"MAT_GLASS_BOTTLE",1}}},   // gain
		{"CON_LUBE_TUBE",        Wb, 1, 60, 1, {{"MAT_GLASS_BOTTLE",1}}},   // gain
		{"CON_THREADLOCK_VIAL",  Wb, 1, 60, 1, {{"MAT_GLASS_BOTTLE",1}}},   // gain
		{"CON_CONTACT_CLEANER_CAN", Wb, 1, 60, 1, {{"MAT_GLASS_BOTTLE",1},{"MAT_SOUR_BRINE_JAR",1}}},
		{"CON_DEGREASER_SPRAY",  Wb, 1, 60, 1, {{"MAT_GLASS_BOTTLE",1},{"MAT_SOUR_BRINE_JAR",1}}},
		{"CON_SOLVENT_BOTTLE",   Wb, 1, 60, 1, {{"MAT_GLASS_BOTTLE",1},{"MAT_SOUR_BRINE_JAR",1}}},
		{"CON_FIBER_TAPE_ROLL",  Wb, 1, 60, 1, {{"CMP_ADHESIVE_CARTRIDGE",1},{"MAT_CLOTH_PATCH",1}}},   // free
		{"CON_PATCH_STRIP",      Wb, 1, 60, 1, {{"CMP_ADHESIVE_CARTRIDGE",1},{"MAT_CLOTH_PATCH",1}}},   // free
		{"CON_SEAL_TAPE_ROLL",   Wb, 1, 60, 1, {{"CMP_ADHESIVE_CARTRIDGE",1},{"MAT_CLOTH_PATCH",1}}},   // free
		{"CON_FILTER_INSERT",    Wb, 1, 60, 1, {{"MAT_FIBER_BUNDLE",1},{"MAT_CLEAR_GRIT",1}}},   // gain, once filters are studied
		{"CON_FILTER_MEMBRANE",  Wb, 1, 60, 1, {{"MAT_FIBER_BUNDLE",1}}},   // gain
		{"CON_FILTER_PELLETS_POUCH", Wb, 1, 60, 1, {{"MAT_CLEAR_GRIT",1}}},   // gain
		{"CON_GUN_CLEANING_KIT", Wb, 1, 60, 1, {{"MAT_CLOTH_PATCH",1}}},   // ours
		// ── Tools and gear ──
		{"EQP_HATCHET_T1",       Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",1},{"CMP_SCREW_SET",1},{"CON_LUBE_PACKET",1}}},
		{"EQP_HATCHET_T2",       Wb, 1, 86, 1, {{"MAT_MAGNET_INGOT",1},{"CMP_BRACKET_SET",1}}},   // ours
		{"EQP_HATCHET_T3",       Wb, 1, 86, 1, {{"MAT_BLACKGLASS_PLATE",1},{"MAT_MAGNET_INGOT",1},{"CMP_BEARING_SET",1}}},   // ours
		{"EQP_PICKAXE_T1",       Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",1},{"CMP_SCREW_SET",1},{"CON_LUBE_PACKET",1}}},
		{"EQP_PICKAXE_T2",       Wb, 1, 86, 1, {{"MAT_MAGNET_INGOT",1},{"MAT_SCRAP_METAL",1}}},   // ours
		{"EQP_PICKAXE_T3",       Wb, 1, 86, 1, {{"MAT_BLACKGLASS_PLATE",1},{"MAT_MAGNET_INGOT",1},{"CMP_BEARING_SET",1}}},   // ours
		{"EQP_MULTI_TOOL",       Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",1},{"CMP_SCREW_SET",1},{"CON_LUBE_PACKET",1}}},
		{"EQP_RESPIRATOR",       Wb, 1, 86, 1, {{"MAT_RUBBER_STRIP",1},{"CON_FILTER_INSERT",1}}},   // stuff
		{"EQP_SEWING_KIT",       Wb, 1, 86, 1, {{"MAT_CLOTH_PATCH",1},{"CMP_THREAD_SPOOL",1}}},   // stuff
		{"EQP_HEADLAMP",         El, 1, 86, 1, {{"CMP_WIRE_COIL",1},{"CMP_OPTIC_LENS",1}}},   // ours
		{"EQP_MAP_EYEPIECE",     El, 1, 86, 1, {{"CMP_CIRCUIT_BOARD",1},{"CMP_BRACKET_SET",1}}},   // ours
		{"EQP_WATER_FILTER",     Wb, 1, 86, 1, {{"CMP_PIPE_SECTION",1},{"CMP_GASKET_RING",1}}},   // stuff
		{"EQP_CANTEEN",          Wb, 1, 86, 1, {{"MAT_RAW_HIDE",1}}},   // ours
		{"EQP_COMPOSITE_VEST",   Wb, 1, 86, 1, {{"CMP_ARMOR_PLATE_INSERT",1},{"CMP_BUCKLE_SET",1},{"MAT_CLOTH_PATCH",2}}},   // stuff
		{"EQP_FIELD_JACKET",     Wb, 1, 86, 2, {{"MAT_CLOTH_PATCH",4},{"CMP_THREAD_SPOOL",1},{"CMP_ZIPPER_KIT",1}}},   // stuff
		{"EQP_LIGHT_ARMOR_VEST", Wb, 1, 86, 2, {{"MAT_CLOTH_PATCH",4},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},   // stuff
		{"EQP_THERMAL_UNDERLAYER", Wb, 1, 86, 2, {{"MAT_CLOTH_PATCH",4},{"CMP_WAXED_THREAD_SPOOL",1}}},   // gain
		{"EQP_SEALED_SUIT",      Wb, 1, 86, 1, {{"MAT_POLYMER_SHEET",1},{"CMP_CLOTH_BOLT",1},{"CMP_ZIPPER_KIT",1}}},   // ours
		{"EQP_SCAVENGER_COMPOSITE_VEST", Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",2},{"MAT_LEATHER_SHEET",1}}},   // ours
		{"EQP_BOILED_LEATHER_VEST", Wb, 1, 86, 1, {{"MAT_LEATHER_SHEET",1},{"CMP_LEATHER_ROLL",1},{"CMP_BUCKLE_SET",1}}},   // ours
		{"EQP_SHELL_VEST",       Wb, 1, 86, 1, {{"MAT_CERAMIC_PLATE",2},{"MAT_SINEW_STRAND",1}}},
		{"EQP_IRONSTAG_CUIRASS", Ar, 1, 130, 1, {{"MAT_IRONSTAG_HIDE",1},{"CMP_BUCKLE_SET",1}}},   // the plate is drilled through
		{"EQP_WISP_CLOAK",       Wb, 1, 86, 1, {{"MAT_WISP_RIBBON",3},{"MAT_CLOTH_PATCH",1}}},
		{"EQP_BEAST_RESPIRATOR", Wb, 1, 86, 1, {{"CMP_CERAMIC_FILTER_CORE",1},{"CMP_LEATHER_ROLL",1},{"CMP_BUCKLE_SET",1}}},   // ours
		{"EQP_DRAG_SLED",        Wb, 1, 86, 2, {{"MAT_GLASSBARK_PLANK",4},{"MAT_BINDING_ROPE",1}}},   // ours
		{"EQP_HAND_CART",        Wb, 1, 86, 3, {{"MAT_GLASSBARK_PLANK",5},{"MAT_SCRAP_METAL",2},{"CMP_FASTENER_SET",1}}},   // ours
		{"EQP_TRAVOIS",          Wb, 1, 86, 3, {{"MAT_BRANCH",6},{"MAT_BINDING_ROPE",1}}},   // ours
		// ── Gear for animals (ours) ──
		{"EQP_CALM_BAND",        Wb, 1, 86, 1, {{"MAT_LEATHER_SHEET",1}}},
		{"EQP_WORK_GLOVES",      Wb, 1, 86, 1, {{"MAT_SINEW_STRAND",1}}},
		{"EQP_HOBBLE_KIT",       Wb, 1, 86, 1, {{"MAT_BINDING_ROPE",1},{"MAT_LEATHER_SHEET",1}}},
		{"EQP_HOOF_PADS",        Wb, 1, 86, 1, {{"MAT_RUBBER_STRIP",1}}},
		{"EQP_REINS",            Wb, 1, 86, 1, {{"CMP_BUCKLE_SET",1}}},
		{"EQP_PACK_FRAME",       Wb, 1, 86, 1, {{"MAT_GLASSBARK_PLANK",2},{"MAT_BINDING_ROPE",1}}},
		{"EQP_SADDLE_FRAME",     Wb, 1, 86, 1, {{"MAT_GLASSBARK_PLANK",1},{"CMP_LEATHER_ROLL",1},{"CMP_BUCKLE_SET",1}}},
		{"EQP_MOUNT_HARNESS",    Wb, 1, 86, 1, {{"MAT_BINDING_ROPE",1},{"CMP_LEATHER_ROLL",2},{"CMP_BUCKLE_SET",2}}},
		{"EQP_HEAVY_BARDING",    Wb, 1, 86, 2, {{"CMP_PLATE_PANEL",4},{"CMP_LEATHER_ROLL",2},{"CMP_BUCKLE_SET",2}}},
		// ── Packs and rigs (ours, after "soft gear returns cloth and leather bits") ──
		{"PACK_FIBER_SLING",     Wb, 1, 86, 1, {{"MAT_FIBER_BUNDLE",2}}},
		{"PACK_FIELD_SATCHEL",   Wb, 1, 86, 1, {{"MAT_FIBER_BUNDLE",3},{"CMP_BUCKLE_SET",1}}},
		{"PACK_LEATHER_KNAPSACK", Wb, 1, 86, 1, {{"MAT_RAW_HIDE",2},{"CMP_BUCKLE_SET",1}}},
		{"PACK_SCRAP_BACKPACK",  Wb, 1, 86, 1, {{"MAT_RAW_HIDE",1},{"CMP_BUCKLE_SET",2}}},
		{"PACK_PATROL_RUCKSACK", Wb, 1, 86, 2, {{"MAT_RAW_HIDE",2},{"CMP_BUCKLE_SET",3},{"CMP_BRACKET_SET",2},{"MAT_POLYMER_SHEET",1}}},
		{"PACK_OUTPOST_HAULER",  Wb, 1, 86, 3, {{"MAT_RAW_HIDE",3},{"CMP_BUCKLE_SET",4},{"CMP_BRACKET_SET",3},{"MAT_POLYMER_SHEET",1}}},
		{"PACK_VANGUARD_ASSAULT", Wb, 1, 86, 2, {{"MAT_POLYMER_SHEET",2},{"CMP_BUCKLE_SET",4},{"CMP_BRACKET_SET",3},{"CMP_ARMOR_PLATE_INSERT",1}}},
		{"PACK_EXPEDITION_LONGHAUL", Wb, 1, 86, 4, {{"MAT_RAW_HIDE",2},{"MAT_POLYMER_SHEET",2},{"CMP_BUCKLE_SET",4},{"CMP_BRACKET_SET",4}}},
		{"PACK_FIELD_BACKPACK",  Wb, 1, 86, 2, {{"MAT_CLOTH_PATCH",4},{"CMP_BUCKLE_SET",2}}},
		{"PACK_HAULER_BACKPACK", Wb, 1, 86, 3, {{"MAT_CLOTH_PATCH",6},{"CMP_BUCKLE_SET",3}}},
		{"RIG_FIBERWEAVE",       Wb, 1, 86, 1, {{"MAT_FIBER_BUNDLE",2},{"CMP_BUCKLE_SET",1}}},
		{"RIG_LEATHER_BANDOLIER", Wb, 1, 86, 1, {{"MAT_RAW_HIDE",1},{"CMP_BUCKLE_SET",1}}},
		{"RIG_PATROL",           Wb, 1, 86, 2, {{"MAT_RAW_HIDE",2},{"CMP_BUCKLE_SET",3},{"CMP_BRACKET_SET",1}}},
		{"RIG_RECON_PLATE",      Wb, 1, 86, 1, {{"CMP_ARMOR_PLATE_INSERT",1},{"CMP_BUCKLE_SET",3},{"CMP_BRACKET_SET",2}}},
		{"RIG_SCAVENGER",        Wb, 1, 86, 1, {{"MAT_RAW_HIDE",1},{"CMP_BUCKLE_SET",2}}},
		{"RIG_SCRAP_CHESTRIG",   Wb, 1, 86, 1, {{"MAT_CLOTH_PATCH",2},{"CMP_BUCKLE_SET",2}}},
		{"RIG_TACTICAL_RIG",     Wb, 1, 86, 1, {{"MAT_CLOTH_PATCH",3},{"CMP_BUCKLE_SET",3}}},
		// ── Ship clothes (ours): the cloth that is in them, by weight ──
		{"COS_BOOTS_HIKING",     Wb, 1, 86, 1, {{"MAT_RUBBER_STRIP",1},{"MAT_CLOTH_PATCH",2}}},
		{"COS_BOOTS_TACTICAL",   Wb, 1, 86, 1, {{"MAT_RUBBER_STRIP",1},{"MAT_CLOTH_PATCH",2}}},
		{"COS_HOODIE",           Wb, 1, 86, 1, {{"MAT_CLOTH_PATCH",4}}},
		{"COS_JACKET_BOMBER",    Wb, 1, 86, 2, {{"MAT_CLOTH_PATCH",5},{"CMP_ZIPPER_KIT",1}}},
		{"COS_JACKET_DENIM",     Wb, 1, 86, 2, {{"MAT_CLOTH_PATCH",6}}},
		{"COS_PANTS_CARGO",      Wb, 1, 86, 1, {{"MAT_CLOTH_PATCH",4}}},
		{"COS_PANTS_JEANS",      Wb, 1, 86, 1, {{"MAT_CLOTH_PATCH",4}}},
		{"COS_SHIRT_BUTTONUP",   Wb, 1, 86, 1, {{"MAT_CLOTH_PATCH",2}}},
		{"COS_SHIRT_LONGSLEEVE", Wb, 1, 86, 1, {{"MAT_CLOTH_PATCH",2}}},
		{"COS_SHIRT_SLEEVELESS", Wb, 1, 86, 1, {{"MAT_CLOTH_PATCH",1}}},
		{"COS_SHIRT_TSHIRT",     Wb, 1, 86, 1, {{"MAT_CLOTH_PATCH",1}}},
		{"COS_SHOES_RUNNING",    Wb, 1, 86, 1, {{"MAT_RUBBER_STRIP",1}}},
		{"COS_SHOES_TENNIS",     Wb, 1, 86, 1, {{"MAT_RUBBER_STRIP",1},{"MAT_CLOTH_PATCH",1}}},
		{"COS_SHORTS_ATHLETIC",  Wb, 1, 86, 1, {{"MAT_CLOTH_PATCH",1}}},
		{"COS_SHORTS_CARGO",     Wb, 1, 86, 1, {{"MAT_CLOTH_PATCH",2}}},
		// ── Blades, clubs, shields, bows and hand tools (ours): half the metal, what holds it ──
		{"WPN_FERRIC_SWORD",     Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_FERRIC_AXE",       Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_FERRIC_SPEAR",     Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_MAGNET_SWORD",     Wb, 1, 86, 1, {{"MAT_MAGNET_INGOT",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_MAGNET_AXE",       Wb, 1, 86, 1, {{"MAT_MAGNET_INGOT",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_MAGNET_SPEAR",     Wb, 1, 86, 1, {{"MAT_MAGNET_INGOT",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_SUNWIRE_SWORD",    Wb, 1, 86, 1, {{"MAT_SUNWIRE_INGOT",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_SUNWIRE_AXE",      Wb, 1, 86, 1, {{"MAT_SUNWIRE_INGOT",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_SUNWIRE_SPEAR",    Wb, 1, 86, 1, {{"MAT_SUNWIRE_INGOT",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_BLACKGLASS_SWORD", Wb, 1, 86, 1, {{"MAT_BLACKGLASS_PLATE",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_BLACKGLASS_AXE",   Wb, 1, 86, 1, {{"MAT_BLACKGLASS_PLATE",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_BLACKGLASS_SPEAR", Wb, 1, 86, 1, {{"MAT_BLACKGLASS_PLATE",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_FROSTSPARK_SWORD", Wb, 1, 86, 1, {{"MAT_FROSTSPARK_CRYSTAL",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_FROSTSPARK_AXE",   Wb, 1, 86, 1, {{"MAT_FROSTSPARK_CRYSTAL",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_FROSTSPARK_SPEAR", Wb, 1, 86, 1, {{"MAT_FROSTSPARK_CRYSTAL",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_SPARKSTONE_SWORD", Wb, 1, 86, 1, {{"MAT_SPARKSTONE_CORE",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_SPARKSTONE_AXE",   Wb, 1, 86, 1, {{"MAT_SPARKSTONE_CORE",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_SPARKSTONE_SPEAR", Wb, 1, 86, 1, {{"MAT_SPARKSTONE_CORE",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_REMNANT_SWORD",    Wb, 1, 86, 1, {{"MAT_BLACKGLASS_PLATE",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_REMNANT_AXE",      Wb, 1, 86, 1, {{"MAT_BLACKGLASS_PLATE",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_REMNANT_SPEAR",    Wb, 1, 86, 1, {{"MAT_BLACKGLASS_PLATE",1},{"CMP_RIVET_SET",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_CROSSBOW",         Wb, 1, 86, 1, {{"MAT_GLASSBARK_PLANK",1},{"CMP_SPRING_COIL",1},{"CMP_BEARING_SET",1}}},
		{"WPN_RECURVE_BOW",      Wb, 1, 86, 1, {{"MAT_SINEW_STRAND",1},{"MAT_LEATHER_SHEET",1}}},
		{"WPN_SHORTBOW",         Wb, 1, 86, 1, {{"MAT_SINEW_STRAND",1},{"MAT_FIBER_BUNDLE",1}}},
		{"WPN_SLING",            Wb, 1, 86, 1, {{"MAT_LEATHER_SHEET",1}}},
		{"WPN_DAGGER",           Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",1}}},
		{"WPN_MACHETE",          Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",1}}},
		{"WPN_HATCHET",          Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_PICKAXE",          Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",1},{"MAT_GLASSBARK_PLANK",1}}},
		{"WPN_KNUCKLE_DUSTER",   Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",1},{"MAT_LEATHER_SHEET",1}}},
		{"WPN_STONE_AXE",        Wb, 1, 86, 1, {{"MAT_STONE_CHUNK",1},{"MAT_BRANCH",1}}},
		{"WPN_STONE_SPEAR",      Wb, 1, 86, 1, {{"MAT_BRANCH",2}}},
		{"WPN_WOOD_CLUB",        Wb, 1, 86, 1, {{"MAT_BRANCH",2}}},
		{"WPN_WOOD_SHIELD",      Wb, 1, 86, 1, {{"MAT_GLASSBARK_PLANK",1},{"CMP_RIVET_SET",1}}},
		{"WPN_SCRAP_SHIELD",     Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",2},{"CMP_RIVET_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"WPN_SHELL_SHIELD",     Wb, 1, 86, 1, {{"MAT_SHELLMAW_PLATE",1},{"MAT_SINEW_STRAND",1}}},
		{"WPN_RIOT_SHIELD",      Wb, 1, 86, 1, {{"CMP_PLATE_PANEL",1},{"CMP_BUCKLE_SET",1},{"MAT_POLYMER_SHEET",1}}},
		{"TOL_STONE_PICK",       Wb, 1, 86, 1, {{"MAT_STONE_CHUNK",1},{"MAT_BRANCH",1}}},
		{"TOL_PRY_BAR",          Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",1}}},
		{"TOL_CUTTING_TORCH",    Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",1},{"CMP_VALVE_CORE",1}}},
		// ── Armour (ours): half the metal, a buckle set, a sheet of leather ──
		{"ARM_FERRIC_HELM",      Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",1},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_FERRIC_LEGS",      Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",1},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_FERRIC_CHEST",     Wb, 1, 86, 1, {{"MAT_SCRAP_METAL",2},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_MAGNET_HELM",      Wb, 1, 86, 1, {{"MAT_MAGNET_INGOT",1},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_MAGNET_LEGS",      Wb, 1, 86, 1, {{"MAT_MAGNET_INGOT",1},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_MAGNET_CHEST",     Wb, 1, 86, 1, {{"MAT_MAGNET_INGOT",2},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_SUNWIRE_HELM",     Wb, 1, 86, 1, {{"MAT_SUNWIRE_INGOT",1},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_SUNWIRE_LEGS",     Wb, 1, 86, 1, {{"MAT_SUNWIRE_INGOT",1},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_SUNWIRE_CHEST",    Wb, 1, 86, 1, {{"MAT_SUNWIRE_INGOT",2},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_BLACKGLASS_HELM",  Wb, 1, 86, 1, {{"MAT_BLACKGLASS_PLATE",1},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_BLACKGLASS_LEGS",  Wb, 1, 86, 1, {{"MAT_BLACKGLASS_PLATE",1},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_BLACKGLASS_CHEST", Wb, 1, 86, 1, {{"MAT_BLACKGLASS_PLATE",2},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_FROSTSPARK_HELM",  Wb, 1, 86, 1, {{"MAT_FROSTSPARK_CRYSTAL",1},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_FROSTSPARK_LEGS",  Wb, 1, 86, 1, {{"MAT_FROSTSPARK_CRYSTAL",1},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_FROSTSPARK_CHEST", Wb, 1, 86, 1, {{"MAT_FROSTSPARK_CRYSTAL",2},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_SPARKSTONE_HELM",  Wb, 1, 86, 1, {{"MAT_SPARKSTONE_CORE",1},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_SPARKSTONE_LEGS",  Wb, 1, 86, 1, {{"MAT_SPARKSTONE_CORE",1},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_SPARKSTONE_CHEST", Wb, 1, 86, 1, {{"MAT_SPARKSTONE_CORE",2},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_REMNANT_HELM",     Wb, 1, 86, 1, {{"MAT_BLACKGLASS_PLATE",1},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_REMNANT_LEGS",     Wb, 1, 86, 1, {{"MAT_BLACKGLASS_PLATE",1},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		{"ARM_REMNANT_CHEST",    Wb, 1, 86, 1, {{"MAT_BLACKGLASS_PLATE",2},{"CMP_BUCKLE_SET",1},{"MAT_LEATHER_SHEET",1}}},
		// ── Other ──
		{"MAT_GLASS_BOTTLE",     Gr, 1, 34, 1, {{"MAT_GLASS_DUST",1}}},   // gain
		// Wreck salvage nothing is made from: the grinder's "bulk conversion" (ours, same weight in and out).
		{"RAW_METAL_SCRAP",      Gr, 3, 69, 2, {{"MAT_SCRAP_METAL",2}}},
		{"RAW_METAL_INGOT",      Gr, 3, 69, 2, {{"MAT_SCRAP_METAL",2}}},
		{"RAW_FABRIC",           Wb, 1, 60, 2, {{"MAT_CLOTH_PATCH",2}}},
	};

	inline constexpr int RowCount = int(sizeof(Table) / sizeof(Table[0]));

	// Rough rounds (QRCartridgeRules.h) go in by the same batch, but the hand
	// recipe puts less into them: only their metal comes back (stuff).
	inline constexpr Part RoughRounds = {"MAT_SCRAP_METAL", 1};

	constexpr const Row* Find(std::string_view Id)
	{
		for (const Row& R : Table) if (Id == R.Id) return &R;
		return nullptr;
	}

	// ── What comes out ──────────────────────────────────────────────

	constexpr int PartKinds(const Row& R)
	{
		int N = 0;
		while (N < 5 && R.Parts[N].Id) ++N;
		return N;
	}

	constexpr int UnitsIn(const Row& R)
	{
		int N = 0;
		for (const Part& P : R.Parts) N += P.Count;
		return N;
	}

	// Units that come out at this condition (0..1; below 0 = a thing that
	// does not wear). Nothing is rolled: the list on the panel is the list
	// you get. The sure units always come; of the E others the k-th comes
	// from a condition of k / (E + 1).
	constexpr int UnitsOut(const Row& R, float Condition)
	{
		const int All = UnitsIn(R);
		const int Extra = All - R.Sure;
		if (Condition < 0.f || Condition >= 1.f || Extra <= 0) return All;
		const int More = int(Condition * float(Extra + 1) + 0.0001f);
		return R.Sure + (More > Extra ? Extra : More);
	}

	// How many of the Index-th part that is.
	constexpr int CountOut(const Row& R, int Index, int Units)
	{
		int Before = 0;
		for (int I = 0; I < Index; ++I) Before += R.Parts[I].Count;
		const int Left = Units - Before;
		return Left <= 0 ? 0 : Left < R.Parts[Index].Count ? Left : R.Parts[Index].Count;
	}

	// ── Loaded rounds ───────────────────────────────────────────────

	// A gun nobody has drawn yet counts as loaded (LoadedRounds -1), here as
	// in the hand. The numbers are UQRWeaponComponent::ConfigureForWeaponId's,
	// which this module cannot see; the test compares them.
	struct Magazine { const char* Gun; const char* Round; int Holds; };
	inline constexpr Magazine Magazines[] = {
		{"WPN_SERVICE_PISTOL",   "AMO_PISTOL",  15},
		{"WPN_SMG_COMPACT",      "AMO_SMG",     30},
		{"WPN_CARBINE",          "AMO_RIFLE",   30},
		{"WPN_DMR",              "AMO_DMR",     20},
		{"WPN_PUMP_SHOTGUN",     "AMO_SHOTGUN", 6},
		{"WPN_BOLT_SNIPER",      "AMO_SNIPER",  5},
		{"WPN_LONGRANGE_SNIPER", "AMO_SNIPER",  5},
		{"WPN_CROSSBOW",         "AMO_BOLT_STANDARD",  1},
		{"WPN_RECURVE_BOW",      "AMO_ARROW_STANDARD", 1},
		{"WPN_SHORTBOW",         "AMO_ARROW_STANDARD", 1},
		// Spare magazines (QRMagazineRules.h).
		{"MAG_PISTOL",           "AMO_PISTOL",  15},
		{"MAG_SMG",              "AMO_SMG",     30},
		{"MAG_RIFLE",            "AMO_RIFLE",   30},
		{"MAG_DMR",              "AMO_DMR",     20},
	};

	constexpr const Magazine* MagazineOf(std::string_view Gun)
	{
		for (const Magazine& M : Magazines) if (Gun == M.Gun) return &M;
		return nullptr;
	}

	// A spare magazine nobody has filled is empty.
	constexpr int RoundsIn(const Magazine& M, int Loaded)
	{
		return Loaded >= 0 ? Loaded : std::string_view(M.Gun).substr(0, 4) == "MAG_" ? 0 : M.Holds;
	}

	// ── What is refused, and why ────────────────────────────────────

	constexpr bool Begins(std::string_view Id, std::string_view With)
	{
		return Id.size() >= With.size() && Id.substr(0, With.size()) == With;
	}

	// Null when the thing has a row. The line follows "Can't be taken apart: "
	// or the names of the things it is about.
	constexpr const char* Refusal(std::string_view Id)
	{
		if (Find(Id)) return nullptr;
		if (Begins(Id, "FOD_")) return "food is for eating.";
		if (Begins(Id, "MED_")) return "medicine is no use in pieces.";
		if (Begins(Id, "REF_")) return "the colony learns from reference parts while they are whole.";
		// The library has a row for the tokens too, but a token of 20 grams
		// cannot hold a kilo and a half of scrap.
		if (Begins(Id, "LDR_")) return "it is a leader's token, not scrap.";
		if (Begins(Id, "TOL_MED_KEY")) return "it is a key. It fits one lock and works only whole.";
		if (Begins(Id, "TEC_") || Begins(Id, "REM_ART_")) return "it holds a part of the story of this place.";
		if (Begins(Id, "KIT_")) return "it is a packed kit. Hang it on an Armory Rack.";
		if (Begins(Id, "PLACE_")) return "it is packed for placing. Put it up, then remove it.";
		if (Begins(Id, "MAT_") || Begins(Id, "RAW_")) return "it is a raw material already.";
		return "nothing worth keeping would come out of it.";
	}
}
