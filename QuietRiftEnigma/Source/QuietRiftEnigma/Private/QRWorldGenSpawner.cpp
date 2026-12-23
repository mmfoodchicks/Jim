#include "QRWorldGenSpawner.h"
#include "QRCave.h"
#include "QRWorldGenSubsystem.h"
#include "QRFaunaSpawnRule.h"
#include "QRRemnantSite.h"
#include "QRCrashSiteActor.h"
#include "QRCrashClearing.h"
#include "QRCaveEntrance.h"
#include "QRMinorPOIActor.h"
#include "QRWildlifeActor.h"
#include "QRWildlifeBase.h"
#include "QRFaunaPlacement.h"
#include "QRFaunaStreamer.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "QRNPCActor.h"
#include "QRFactionCamp.h"
#include "QRCampSimComponent.h"
#include "QRVanguardColony.h"
#include "QRCapitalOutpost.h"
#include "QRGameMode.h"
#include "QRBootLog.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "CollisionQueryParams.h"
#include "Math/RandomStream.h"
#include "TimerManager.h"
#include "HAL/PlatformTime.h"
#include "Engine/AssetManager.h"
#include "Misc/PackageName.h"


AQRWorldGenSpawner::AQRWorldGenSpawner()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	RemnantSiteClass     = AQRRemnantSite::StaticClass();
	CrashSiteClass       = AQRCrashSiteActor::StaticClass();
	CaveEntranceClass    = AQRCaveEntrance::StaticClass();
	MinorPOIClass        = AQRMinorPOIActor::StaticClass();
	WildlifeFallbackClass = AQRWildlifeActor::StaticClass();
	FactionSatelliteClass = AQRFactionCamp::StaticClass();
	// Was the only POI class with no default — bootstrap worlds spawned
	// nothing at the world center (while its phantom placement still
	// blocked min-spacing near the origin) and the Vanguard sim never
	// found its actor.
	ConcordatCapitalClass = AQRVanguardColony::StaticClass();

	PopulateDefaultCrashTemplates();
}


void AQRWorldGenSpawner::BeginPlay()
{
	Super::BeginPlay();
	if (bSpawnOnBeginPlay)
	{
		// A running loading-screen world build stages this spawner itself
		// (after worldgen) instead of a one-shot SpawnAll in BeginPlay.
		const AQRGameMode* BuildGM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
		if (BuildGM && BuildGM->IsWorldBuildActive())
		{
			bAwaitingWorldBuild = true;
			QRBoot::Mark(TEXT("WorldGenSpawner: SpawnAll deferred to the world build"));
		}
		else
		{
			SpawnAll();
		}
	}
}

void AQRWorldGenSpawner::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// A PIE stop / travel mid-pass must not leave a next-tick timer behind.
	CancelPendingFauna();
	Super::EndPlay(EndPlayReason);
}


// ─── Canonical crash-site loot templates ────────────────────────────
// Per Master GDD §11 + Visual World Bible §4. Item ids assume the
// canonical UQRItemDefinition naming under /Game/QuietRift/Data/Items/.

void AQRWorldGenSpawner::PopulateDefaultCrashTemplates()
{
	auto MakeEntry = [](const FName& Id, int32 MinQ, int32 MaxQ, float Chance) -> FQRCrashLootEntry
	{
		FQRCrashLootEntry E;
		E.ItemId = Id; E.MinQty = MinQ; E.MaxQty = MaxQ; E.SpawnChance = Chance;
		return E;
	};

	// Slice 6 (S6-9): every wreck type also carries the reference parts
	// and bootstrap salvage the research tree needs (REF_ parts per the
	// item sheet's "where to find"; the two hero crashes near the start
	// guarantee the T0 ones). qr_import_datatables' validator assumes
	// these are findable -- keep the two lists in step.
	// Ids must be real UQRItemDefinition ids or the entry is dropped
	// with a warning. Ammo is AMO_PISTOL / AMO_RIFLE (what DT_ArmoryWeapons
	// fires); RAW_METAL_SCRAP and MED_PAINKILLERS are defined by
	// qr_seed_drop_items.py.

	// ArmoryWreck — military hardware
	{
		FQRCrashLootTemplate T;
		T.Entries.Add(MakeEntry(TEXT("WPN_SERVICE_PISTOL"),  1, 2, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("WPN_CARBINE"),          1, 1, 0.45f));
		T.Entries.Add(MakeEntry(TEXT("WPN_BOLT_SNIPER"),      1, 1, 0.15f));
		T.Entries.Add(MakeEntry(TEXT("ATT_SUPPRESSOR"),       1, 2, 0.55f));
		T.Entries.Add(MakeEntry(TEXT("ATT_OPTIC_RDS"),        1, 2, 0.55f));
		T.Entries.Add(MakeEntry(TEXT("AMO_PISTOL"),           20, 60, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("AMO_RIFLE"),            10, 40, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("TOL_CLEANING_KIT"),     1, 2, 0.70f));
		T.Entries.Add(MakeEntry(TEXT("REF_RECEIVER_ALIGNMENT_JIG"), 1, 1, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("REF_PRIMER_DIE_SET"), 1, 1, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("CMP_RECEIVER_FRAME"), 1, 2, 0.80f));
		T.Entries.Add(MakeEntry(TEXT("CMP_BARREL_BLANK"),   1, 2, 0.80f));
		T.Entries.Add(MakeEntry(TEXT("CMP_TRIGGER_GROUP"),  1, 2, 0.80f));
		CrashLootTemplates.Add(TEXT("ArmoryWreck"), T);
	}

	// MedBayWreck — medical supplies
	{
		FQRCrashLootTemplate T;
		T.Entries.Add(MakeEntry(TEXT("MED_PAINKILLERS"),      2, 8, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("MED_BANDAGE"),          3, 10, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("MED_ANTIBIOTIC"),       1, 4, 0.65f));
		T.Entries.Add(MakeEntry(TEXT("MED_BLOOD_BAG"),        1, 2, 0.40f));
		T.Entries.Add(MakeEntry(TEXT("MED_SUTURE_KIT"),       1, 3, 0.55f));
		T.Entries.Add(MakeEntry(TEXT("TOL_SCALPEL"),          1, 1, 0.45f));
		T.Entries.Add(MakeEntry(TEXT("REF_REACTOR_GLASS_SET"), 1, 1, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("REF_POLYMER_EXTRUDER_NOZZLE"), 1, 1, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("CMP_SEALANT_TUBE"),   1, 3, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("MAT_CERAMIC_CRUCIBLE"), 1, 1, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("MAT_GLASS_BOTTLE"),   1, 3, 0.85f));
		CrashLootTemplates.Add(TEXT("MedBayWreck"), T);
	}

	// GalleyWreck — food + cookware
	{
		FQRCrashLootTemplate T;
		T.Entries.Add(MakeEntry(TEXT("FOD_MRE_ASSORTED"),     3, 8, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("FOD_RATION_BAR"),       4, 12, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("FOD_DRIED_FRUIT"),      2, 6, 0.70f));
		T.Entries.Add(MakeEntry(TEXT("RAW_SALT"),             1, 3, 0.55f));
		T.Entries.Add(MakeEntry(TEXT("RAW_GRAIN"),            2, 6, 0.55f));
		T.Entries.Add(MakeEntry(TEXT("TOL_COOKWARE"),         1, 2, 0.45f));
		T.Entries.Add(MakeEntry(TEXT("REF_GALLEY_BURNER_HEAD"), 1, 1, 0.90f));
		T.Entries.Add(MakeEntry(TEXT("MAT_CERAMIC_TILE"),   2, 4, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("MAT_CHARCOAL_CHUNK"), 2, 6, 0.90f));
		T.Entries.Add(MakeEntry(TEXT("MAT_CERAMIC_CRUCIBLE"), 1, 1, 0.50f));
		T.Entries.Add(MakeEntry(TEXT("CMP_SEALANT_TUBE"),   1, 2, 0.50f));
		// Bootstrap chemistry: Cookfire research needs a Pitch Jar, and the
		// solvent / lube / cleaner recipes need bottles, brine and wax.
		// Each also has a renewable recipe or harvest source later.
		T.Entries.Add(MakeEntry(TEXT("MAT_PITCH_JAR"),      1, 2, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("MAT_GLASS_BOTTLE"),   1, 3, 0.80f));
		T.Entries.Add(MakeEntry(TEXT("MAT_SOUR_BRINE_JAR"), 1, 2, 0.70f));
		T.Entries.Add(MakeEntry(TEXT("MAT_WAX_CLUMP"),      1, 2, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("MAT_POLYMER_FLAKES"), 1, 2, 0.40f));   // food packaging
		// 2026-12-22: sealed ship stores (item-table ids that had no source).
		T.Entries.Add(MakeEntry(TEXT("FOD_MRE"), 2, 5, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("FOD_SHIPBOARD_FOOD"), 2, 6, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("FOD_FIELD_RATION"), 2, 6, 0.80f));
		T.Entries.Add(MakeEntry(TEXT("FOD_TUBER_CRATE"), 1, 1, 0.40f));
		CrashLootTemplates.Add(TEXT("GalleyWreck"), T);
	}

	// EngineeringWreck — tools + raw materials
	{
		FQRCrashLootTemplate T;
		T.Entries.Add(MakeEntry(TEXT("TOL_WRENCH"),           1, 2, 0.75f));
		T.Entries.Add(MakeEntry(TEXT("TOL_SCREWDRIVER_SET"),  1, 2, 0.75f));
		T.Entries.Add(MakeEntry(TEXT("TOL_SOLDERING_IRON"),   1, 1, 0.45f));
		T.Entries.Add(MakeEntry(TEXT("RAW_METAL_SCRAP"),      4, 12, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("RAW_WIRE"),             3, 10, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("RAW_DUCT_TAPE"),        1, 4, 0.55f));
		T.Entries.Add(MakeEntry(TEXT("RAW_GLUE"),             1, 3, 0.45f));
		T.Entries.Add(MakeEntry(TEXT("REF_TOOLMAKING_JIG"), 1, 1, 0.70f));
		T.Entries.Add(MakeEntry(TEXT("REF_FORGE_DIE_SET"),  1, 1, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("REF_GRINDING_WHEEL_CORE"), 1, 1, 0.50f));
		T.Entries.Add(MakeEntry(TEXT("REF_KILN_THERMOCOUPLE"), 1, 1, 0.50f));
		T.Entries.Add(MakeEntry(TEXT("CMP_FASTENER_SET"),   2, 6, 0.90f));
		T.Entries.Add(MakeEntry(TEXT("CMP_PLATE_PANEL"),    1, 3, 0.80f));
		T.Entries.Add(MakeEntry(TEXT("CMP_TERMINAL_BLOCK"), 1, 3, 0.70f));
		T.Entries.Add(MakeEntry(TEXT("MAT_LIME_POWDER"),    1, 3, 0.60f));
		// Seals + insulation off the engine bay (also Chem Bench recipes).
		T.Entries.Add(MakeEntry(TEXT("MAT_RUBBER_STRIP"),   1, 3, 0.65f));
		T.Entries.Add(MakeEntry(TEXT("MAT_POLYMER_FLAKES"), 1, 3, 0.55f));
		CrashLootTemplates.Add(TEXT("EngineeringWreck"), T);
	}

	// AvionicsWreck — electronics + early Remnant artifacts
	{
		FQRCrashLootTemplate T;
		T.Entries.Add(MakeEntry(TEXT("EQP_HEADLAMP"),         1, 1, 0.40f));
		T.Entries.Add(MakeEntry(TEXT("RAW_CIRCUIT_BOARD"),    2, 5, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("ATT_OPTIC_SCOPE"),      1, 1, 0.35f));
		T.Entries.Add(MakeEntry(TEXT("REM_ART_DATA_SHARD"),   1, 2, 0.25f));
		T.Entries.Add(MakeEntry(TEXT("RAW_BATTERY"),          1, 4, 0.65f));
		T.Entries.Add(MakeEntry(TEXT("RAW_ANTENNA_PARTS"),    1, 3, 0.55f));
		T.Entries.Add(MakeEntry(TEXT("REF_OPTICS_CALIBRATION_PRISM"), 1, 1, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("REF_ELECTRONICS_DIAGNOSTIC_TESTER"), 1, 1, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("MAT_GLASS_SHARD"),    2, 5, 0.90f));   // shattered canopy
		T.Entries.Add(MakeEntry(TEXT("TEC_DATA_CORE"),      1, 1, 0.25f));
		// 2026-12-22: flight logs.
		T.Entries.Add(MakeEntry(TEXT("TEC_INTEL_FRAGMENT"), 1, 2, 0.50f));
		CrashLootTemplates.Add(TEXT("AvionicsWreck"), T);
	}

	// LuggageWreck — civilian / personal
	{
		FQRCrashLootTemplate T;
		T.Entries.Add(MakeEntry(TEXT("COS_JACKET_DENIM"),     1, 1, 0.55f));
		T.Entries.Add(MakeEntry(TEXT("PACK_FIELD_SATCHEL"),   1, 1, 0.45f));
		T.Entries.Add(MakeEntry(TEXT("COS_HOODIE"),           1, 1, 0.35f));
		T.Entries.Add(MakeEntry(TEXT("FOD_RATION_BAR"),       1, 4, 0.55f));
		T.Entries.Add(MakeEntry(TEXT("RAW_FABRIC"),           2, 6, 0.75f));
		T.Entries.Add(MakeEntry(TEXT("TOL_LIGHTER"),          1, 1, 0.45f));
		T.Entries.Add(MakeEntry(TEXT("EQP_HEADLAMP"),         1, 1, 0.20f));
		T.Entries.Add(MakeEntry(TEXT("REF_SAWBLADE_PATTERN"), 1, 1, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("REF_SURVIVAL_MANUAL"), 1, 1, 0.40f));
		T.Entries.Add(MakeEntry(TEXT("MAT_CLOTH_PATCH"),    2, 4, 0.80f));   // torn clothing
		// 2026-12-22: crew luggage. Every clothing row in the item table has a
		// source here (Tools/Tests/test_progression.py).
		T.Entries.Add(MakeEntry(TEXT("COS_BOOTS_HIKING"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_BOOTS_TACTICAL"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_BRA_SPORTS"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_JACKET_BOMBER"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_PANTS_CARGO"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_PANTS_JEANS"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_SHIRT_BUTTONUP"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_SHIRT_LONGSLEEVE"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_SHIRT_SLEEVELESS"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_SHIRT_TSHIRT"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_SHOES_RUNNING"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_SHOES_TENNIS"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_SHORTS_ATHLETIC"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_SHORTS_CARGO"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_UNDERWEAR_BOXERS"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_UNDERWEAR_BRIEFS"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("COS_UNDERWEAR_PANTIES"), 1, 1, 0.30f));
		T.Entries.Add(MakeEntry(TEXT("FOD_FIELD_RATION"), 1, 3, 0.50f));
		CrashLootTemplates.Add(TEXT("LuggageWreck"), T);
	}

	// PowerModuleWreck — high-tier power components
	{
		FQRCrashLootTemplate T;
		T.Entries.Add(MakeEntry(TEXT("RAW_POWER_CELL"),       1, 3, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("RAW_REGULATOR"),        1, 2, 0.55f));
		T.Entries.Add(MakeEntry(TEXT("RAW_CAPACITOR"),        2, 6, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("REM_ART_POWER_CELL"),   1, 1, 0.15f));
		T.Entries.Add(MakeEntry(TEXT("RAW_METAL_INGOT"),      2, 5, 0.65f));
		T.Entries.Add(MakeEntry(TEXT("REF_INVERTER_MODULE"), 1, 1, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("REF_THERMAL_COUPLER"), 1, 1, 0.60f));
		CrashLootTemplates.Add(TEXT("PowerModuleWreck"), T);
	}

	// ── 2026-06-11 design pass: 2 hero crashes + 6 tool-gated.
	// Hero locations reuse the legacy loot tables but bump quantities
	// so the loot density matches their scale.
	{
		FQRCrashLootTemplate T;
		T.Entries.Add(MakeEntry(TEXT("WPN_CARBINE"),          2, 4, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("WPN_SERVICE_PISTOL"),   2, 4, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("WPN_BOLT_SNIPER"),      1, 2, 0.55f));
		T.Entries.Add(MakeEntry(TEXT("AMO_RIFLE"),            40, 120, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("REM_ART_DATA_SHARD"),   2, 4, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("RAW_CIRCUIT_BOARD"),    5, 12, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("TOL_DECRYPT_SPIKE"),    1, 1, 0.65f));
		T.Entries.Add(MakeEntry(TEXT("TOL_CUTTING_TORCH"),    1, 1, 0.55f));
		// The medbay override key is LOOT-ONLY (no recipe, per the entry-
		// tool design) and this hero crash is its guaranteed source --
		// the command bridge is where the crew keys would be.
		T.Entries.Add(MakeEntry(TEXT("TOL_MED_KEY"),           1, 1, 1.0f));
		T.Entries.Add(MakeEntry(TEXT("REF_SURVIVAL_MANUAL"), 1, 1, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("REF_GALLEY_BURNER_HEAD"), 1, 1, 1.00f));
		// F6D-3: loot rolls once per wreck, so every reference part the
		// research graph needs has one guaranteed (1.00) source on a hero
		// crash. The minor wrecks keep their lower rolls as extra copies.
		T.Entries.Add(MakeEntry(TEXT("REF_OPTICS_CALIBRATION_PRISM"), 1, 1, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("REF_ELECTRONICS_DIAGNOSTIC_TESTER"), 1, 1, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("REF_REACTOR_GLASS_SET"), 1, 1, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("REF_POLYMER_EXTRUDER_NOZZLE"), 1, 1, 1.00f));
		// F6D-2: guaranteed first copies of the chemistry bootstrap items.
		T.Entries.Add(MakeEntry(TEXT("MAT_PITCH_JAR"),      2, 3, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("MAT_GLASS_BOTTLE"),   2, 4, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("MAT_SOUR_BRINE_JAR"), 1, 2, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("MAT_WAX_CLUMP"),      2, 3, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("MAT_GLASS_SHARD"),    4, 8, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("TEC_DATA_CORE"),      1, 2, 1.00f));
		// 2026-12-22: crew lockers and the bridge's sealed stores. No tool
		// opens this wreck, so these rows are reachable on day one.
		T.Entries.Add(MakeEntry(TEXT("COS_BOOTS_TACTICAL"), 1, 1, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("COS_PANTS_CARGO"), 1, 1, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("COS_SHIRT_LONGSLEEVE"), 1, 1, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("COS_JACKET_BOMBER"), 1, 1, 0.40f));
		T.Entries.Add(MakeEntry(TEXT("FOD_MRE"), 2, 4, 0.90f));
		T.Entries.Add(MakeEntry(TEXT("FOD_SHIPBOARD_FOOD"), 2, 4, 0.90f));
		T.Entries.Add(MakeEntry(TEXT("FOD_FIELD_RATION"), 2, 4, 0.90f));
		T.Entries.Add(MakeEntry(TEXT("FOD_TUBER_CRATE"), 1, 1, 0.50f));
		T.Entries.Add(MakeEntry(TEXT("TEC_INTEL_FRAGMENT"), 1, 2, 0.80f));
		CrashLootTemplates.Add(TEXT("MajorCrash_CommandBridge"), T);
	}
	{
		FQRCrashLootTemplate T;
		T.Entries.Add(MakeEntry(TEXT("RAW_POWER_CELL"),       4, 10, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("RAW_CAPACITOR"),        8, 20, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("RAW_METAL_INGOT"),      10, 25, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("RAW_WIRE"),             12, 30, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("TOL_WRENCH"),           2, 3, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("TOL_POWER_COUPLER"),    1, 1, 0.65f));
		T.Entries.Add(MakeEntry(TEXT("REM_ART_POWER_CELL"),   1, 2, 0.45f));
		T.Entries.Add(MakeEntry(TEXT("REF_TOOLMAKING_JIG"), 1, 1, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("REF_FORGE_DIE_SET"),  1, 1, 1.00f));
		// F6D-3: every station / research reference part guaranteed here.
		T.Entries.Add(MakeEntry(TEXT("REF_SAWBLADE_PATTERN"), 1, 1, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("REF_GRINDING_WHEEL_CORE"), 1, 1, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("REF_KILN_THERMOCOUPLE"), 1, 1, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("REF_MACHINE_BENCH_GUIDE_RAIL"), 1, 1, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("REF_INVERTER_MODULE"), 1, 1, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("REF_RECEIVER_ALIGNMENT_JIG"), 1, 1, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("REF_THERMAL_COUPLER"), 1, 1, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("REF_PRIMER_DIE_SET"), 1, 1, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("MAT_LIME_POWDER"),    2, 4, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("CMP_FASTENER_SET"),   4, 8, 1.00f));
		T.Entries.Add(MakeEntry(TEXT("CMP_PLATE_PANEL"),    2, 4, 0.95f));
		T.Entries.Add(MakeEntry(TEXT("CMP_TERMINAL_BLOCK"), 2, 4, 0.85f));
		CrashLootTemplates.Add(TEXT("MajorCrash_EngineeringCore"), T);
	}

	// Minor crashes reuse the legacy templates 1:1 (loot DNA preserved
	// despite the renamed archetype) so designers don't have to re-author.
	// Copy to a local first: Add() can grow the map and leave a pointer
	// into it dangling mid-copy.
	auto CopyTemplate = [this](const TCHAR* From, const TCHAR* To)
	{
		if (const FQRCrashLootTemplate* P = CrashLootTemplates.Find(From))
		{
			const FQRCrashLootTemplate Copy = *P;
			CrashLootTemplates.Add(To, Copy);
		}
	};
	CopyTemplate(TEXT("ArmoryWreck"),      TEXT("MinorCrash_Armory"));
	CopyTemplate(TEXT("MedBayWreck"),      TEXT("MinorCrash_MedBay"));
	CopyTemplate(TEXT("GalleyWreck"),      TEXT("MinorCrash_Galley"));
	CopyTemplate(TEXT("AvionicsWreck"),    TEXT("MinorCrash_Avionics"));
	CopyTemplate(TEXT("LuggageWreck"),     TEXT("MinorCrash_Luggage"));
	CopyTemplate(TEXT("PowerModuleWreck"), TEXT("MinorCrash_PowerCore"));

	// 2026-12-23 (worldgen v6): the rover bay's spares, what lay about the
	// relay, and the kit of those who should have woken up.
	{
		FQRCrashLootTemplate T;
		T.Entries.Add(MakeEntry(TEXT("CMP_BEARING_SET"),    1, 3, 0.80f));
		T.Entries.Add(MakeEntry(TEXT("CMP_GEAR_SET"),       1, 2, 0.55f));
		T.Entries.Add(MakeEntry(TEXT("MAT_RUBBER_STRIP"),   2, 5, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("CON_LUBE_TUBE"),      1, 2, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("CMP_HOSE_SECTION"),   1, 3, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("CMP_PIPE_SECTION"),   1, 3, 0.50f));
		T.Entries.Add(MakeEntry(TEXT("RAW_BATTERY"),        1, 3, 0.75f));
		T.Entries.Add(MakeEntry(TEXT("RAW_METAL_INGOT"),    2, 6, 0.80f));
		T.Entries.Add(MakeEntry(TEXT("TOL_WRENCH"),         1, 1, 0.45f));
		T.Entries.Add(MakeEntry(TEXT("EQP_HEADLAMP"),       1, 1, 0.30f));
		CrashLootTemplates.Add(TEXT("MinorCrash_RoverBay"), T);
	}
	{
		FQRCrashLootTemplate T;
		T.Entries.Add(MakeEntry(TEXT("RAW_ANTENNA_PARTS"),  1, 3, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("RAW_WIRE"),           3, 8, 0.90f));
		T.Entries.Add(MakeEntry(TEXT("RAW_CIRCUIT_BOARD"),  1, 2, 0.55f));
		T.Entries.Add(MakeEntry(TEXT("CMP_CONNECTOR_HOUSING"), 1, 3, 0.55f));
		T.Entries.Add(MakeEntry(TEXT("RAW_METAL_INGOT"),    1, 4, 0.70f));
		T.Entries.Add(MakeEntry(TEXT("MAT_GLASS_SHARD"),    1, 4, 0.60f));
		CrashLootTemplates.Add(TEXT("MinorCrash_CommsRelay"), T);
	}
	{
		FQRCrashLootTemplate T;
		T.Entries.Add(MakeEntry(TEXT("MED_BANDAGE"),        2, 4, 0.80f));
		T.Entries.Add(MakeEntry(TEXT("CMP_GLASS_VIAL"),     2, 4, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("CMP_THERMAL_LINER"),  1, 2, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("EQP_THERMAL_UNDERLAYER"), 1, 1, 0.35f));
		T.Entries.Add(MakeEntry(TEXT("FOD_FIELD_RATION"),   1, 3, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("RAW_FABRIC"),         1, 3, 0.70f));
		T.Entries.Add(MakeEntry(TEXT("CMP_HOSE_SECTION"),   1, 2, 0.50f));
		CrashLootTemplates.Add(TEXT("MinorCrash_CryoBank"), T);
	}
}


// ─── Top-level ──────────────────────────────────────────────────────

void AQRWorldGenSpawner::SpawnAll()
{
	// The staged spawn run back to back (the world-build pipeline runs the
	// same steps under a per-frame budget -> identical results).
	BeginStagedSpawn();
	{
		FQRBootScope Boot(TEXT("WorldGenSpawner SpawnPOIs"));
		StepPOIs(TNumericLimits<double>::Max());
	}
	{
		// In a game world this only PLANS the animals; they spawn a batch
		// per frame afterwards (see TickFaunaSpawn).
		FQRBootScope Boot(TEXT("WorldGenSpawner SpawnFauna (plan)"));
		SpawnFauna();
	}
	{
		FQRBootScope Boot(TEXT("WorldGenSpawner SpawnCaves"));
		SpawnCaves();
	}
	FinishStagedSpawn();
}


void AQRWorldGenSpawner::BeginStagedSpawn()
{
	ClearAll();
	bAwaitingWorldBuild = false;
	POICursor           = 0;
	RemnantCycleIdx     = 0;
	bPOIPassActive      = true;
	bFaunaPlanActive    = false;
	bCavePassActive     = false;
	CaveCursor          = 0;
	CaveSinceLast       = 0;
}


void AQRWorldGenSpawner::FinishStagedSpawn()
{
	if (bPOIPassActive)
	{
		const UQRWorldGenSubsystem* Sub = GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldGenSpawner] staged spawn finished with %d POI placement(s) unvisited"),
			Sub ? FMath::Max(0, Sub->POIPlacements.Num() - POICursor) : 0);
		bPOIPassActive = false;
	}
	if (bFaunaPlanActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldGenSpawner] staged spawn finished mid fauna plan (%d planned so far)"),
			PendingFauna.Num());
		bFaunaPlanActive = false;
		FaunaClassCache.Reset();
	}
	if (bCavePassActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldGenSpawner] staged spawn timed out in the cave pass: cells from %d on were skipped"),
			CaveCursor);
		bCavePassActive = false;
	}
	UE_LOG(LogTemp, Log, TEXT("[QRWorldGenSpawner] SpawnAll done — %d actors live, %d animals still queued"),
		SpawnedActors.Num(), FMath::Max(0, PendingFauna.Num() - FaunaSpawnCursor));
}


void AQRWorldGenSpawner::ClearAll()
{
	// An unfinished fauna pass belongs to the world being cleared.
	CancelPendingFauna();
	for (TWeakObjectPtr<AActor>& W : SpawnedActors)
	{
		if (AActor* A = W.Get()) A->Destroy();
	}
	SpawnedActors.Reset();
}


void AQRWorldGenSpawner::SpawnPOIsOnly() { ClearAll(); SpawnPOIs(); }
void AQRWorldGenSpawner::SpawnFaunaOnly() { /* keep POIs */ SpawnFauna(); }
void AQRWorldGenSpawner::SpawnCavesOnly() { /* keep POIs */ SpawnCaves(); }


// ─── POIs ───────────────────────────────────────────────────────────

void AQRWorldGenSpawner::SpawnPOIs()
{
	// One-shot: the staged POI pass run to the end.
	POICursor       = 0;
	RemnantCycleIdx = 0;
	bPOIPassActive  = true;
	StepPOIs(TNumericLimits<double>::Max());
}


bool AQRWorldGenSpawner::StepPOIs(double DeadlineSeconds)
{
	if (!bPOIPassActive) return true;
	UWorld* W = GetWorld();
	if (!W)
	{
		bPOIPassActive = false;
		return true;
	}
	UQRWorldGenSubsystem* Sub = W->GetSubsystem<UQRWorldGenSubsystem>();
	if (!Sub || !Sub->bGenerated)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldGenSpawner] worldgen subsystem not generated; run AQRWorldGenSeedActor::Generate first"));
		bPOIPassActive = false;
		return true;
	}

	// One placement per unit, in POI order (Camp_NNN and Remnant_NN ids
	// follow it), then the Concordat garrison as the last unit.
	do
	{
		if (POICursor < Sub->POIPlacements.Num())
		{
			const int32 Idx = POICursor++;
			SpawnOnePOI(Sub->POIPlacements[Idx], Sub);
		}
		else
		{
			SpawnConcordatGarrison();
			SpawnCapitalPosts(*Sub);
			bPOIPassActive = false;
			return true;
		}
	}
	while (FPlatformTime::Seconds() < DeadlineSeconds);
	return false;
}


float AQRWorldGenSpawner::GetPOIFraction() const
{
	if (!bPOIPassActive) return 1.0f;
	const UQRWorldGenSubsystem* Sub = GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	const int32 N = Sub ? Sub->POIPlacements.Num() : 0;
	return N > 0 ? FMath::Clamp(static_cast<float>(POICursor) / (N + 1), 0.0f, 1.0f) : 0.0f;
}


void AQRWorldGenSpawner::SpawnOnePOI(const FQRPOIPlacement& P, const UQRWorldGenSubsystem* Sub)
{
	static const EQRRemnantStructureType RemnantCycle[] = {
		EQRRemnantStructureType::SignalSpire,
		EQRRemnantStructureType::PowerCore,
		EQRRemnantStructureType::DataArchive,
		EQRRemnantStructureType::ResonanceChamber,
	};
	constexpr int32 RemnantCycleNum = static_cast<int32>(UE_ARRAY_COUNT(RemnantCycle));

	// Remnant ids follow POI order, claimed before the spawn so a
	// failed spawn can't shift later ids (and their saved cooldowns).
	const int32 RemnantIdx = (P.ArchetypeId == TEXT("RemnantSite")) ? RemnantCycleIdx++ : INDEX_NONE;
	auto StampRemnant = [&](AQRRemnantSite* R)
	{
		const int32 Ix = (RemnantIdx != INDEX_NONE) ? RemnantIdx : RemnantCycleIdx++;
		R->SiteId = FName(*FString::Printf(TEXT("Remnant_%02d"), Ix));
		R->Kind   = RemnantCycle[Ix % RemnantCycleNum];
	};
	FVector SpawnLoc = P.WorldLocation;
	FVector GroundHit;
	if (TraceGround(P.WorldLocation, GroundHit)) SpawnLoc = GroundHit;
	else if (P.ArchetypeId.ToString().StartsWith(TEXT("MajorCrash_")))
	{
		// Do not silently relocate a progression wreck. Location is part
		// of its persistent loot identity and the generated marker.
		UE_LOG(LogTemp, Warning, TEXT("[QRWreck] %s has no static ground at %s (seed %d). Check map coverage."),
			*P.ArchetypeId.ToString(), *P.WorldLocation.ToString(), Sub->WorldSeed);
	}
	// Seed-derived yaw (shared with the resource streamer's POI clusters).
	FRotator Rot(0.0f, AQRMinorPOIActor::PlacementYaw(Sub->WorldSeed, P.WorldLocation), 0.0f);
	if (P.ArchetypeId == TEXT("AbandonedCamp"))
	{
		// Its floor lies along the ground, or the camp is left out: on a steep
		// slope or past the edge of this level nobody built.
		const FVector Along = Rot.Vector() * 400.0, Across = Rot.RotateVector(FVector(0.0, 400.0, 0.0));
		FVector Front, Back, Left, Right;
		if (!TraceGround(SpawnLoc + Along, Front) || !TraceGround(SpawnLoc - Along, Back) ||
			!TraceGround(SpawnLoc + Across, Right) || !TraceGround(SpawnLoc - Across, Left)) return;
		const FVector Up = FVector::CrossProduct(Front - Back, Right - Left).GetSafeNormal();
		if (Up.Z < 0.96)
		{
			UE_LOG(LogTemp, Log, TEXT("[QRWorldGen] abandoned camp at %s left out: too steep"), *SpawnLoc.ToCompactString());
			return;
		}
		Rot = FRotationMatrix::MakeFromZX(Up, Rot.Vector()).Rotator();
	}

	if (P.ArchetypeId == TEXT("CaveMouthDeepVein"))
	{
		if (AQRCave* Cave = AQRCave::Raise(GetWorld(), FMath::Max(0, P.Number), Sub->WorldSeed, SpawnLoc, Rot.Yaw, P.BiomeTag)) SpawnedActors.Add(Cave);
		return;
	}

	// 1. POIArchetypeTable override path — if set and a row matches
	//    the archetype id, use the table's actor class + loot.
	UClass*                       OverrideCls    = nullptr;
	const FQRCrashLootTemplate*   OverrideTemplate = nullptr;
	UStaticMesh*                  OverrideMesh   = nullptr;
	if (POIArchetypeTable)
	{
		if (FQRPOIArchetypeRow* Row = POIArchetypeTable->FindRow<FQRPOIArchetypeRow>(P.ArchetypeId, TEXT("")))
		{
			OverrideCls = Row->ActorClass.LoadSynchronous();
			if (Row->LootTemplate.Entries.Num() > 0) OverrideTemplate = &Row->LootTemplate;
			if (Row->MeshOptions.Num() > 0)
			{
				const int32 PickIdx = static_cast<int32>(GetTypeHash(P.WorldLocation.ToString()) % static_cast<uint32>(Row->MeshOptions.Num()));
				OverrideMesh = Row->MeshOptions[PickIdx].LoadSynchronous();
			}
		}
	}

	// Table rows and built-in sites obey identical gates. Resolve the final
	// mesh before computing the drop ring, including a mesh-only override.
	auto ConfigureCrash = [&](AQRCrashSiteActor* Crash)
	{
		Crash->ArchetypeId = P.ArchetypeId;
		Crash->RequiredToolItemId = P.RequiredToolItemId;
		if (OverrideMesh) Crash->SetWreckVisual(OverrideMesh);
		else Crash->ApplyArchetypeVisual();
		if (!OverrideCls && !OverrideMesh && Crash->GetClass() == AQRCrashSiteActor::StaticClass())
		{
			const AQRGameMode* Mode = GetWorld()->GetAuthGameMode<AQRGameMode>();
			const AQRCrashClearing* Site = Mode ? Mode->GetCrashClearing() : nullptr;
			if (Site && Site->HasWildlands()) Crash->TryAddMajorSection();
		}
		if (Crash->DisplayName.IsEmpty()) Crash->DisplayName = AQRCrashSiteActor::NameOf(P.ArchetypeId);
		Crash->FurnishRooms();
		const FQRCrashLootTemplate* Loot = OverrideTemplate ? OverrideTemplate : CrashLootTemplates.Find(P.ArchetypeId);
		if (!Loot) return;
		const uint32 SiteHash = Sub->WorldGenVersion >= 3
			? GetTypeHash(P.ArchetypeId.ToString()) : GetTypeHash(P.ArchetypeId);
		const int32 LootSeed = Sub->WorldSeed ^ SiteHash ^ GetTypeHash(P.WorldLocation.ToString());
		Crash->PendingLootTemplate = *Loot;
		Crash->PendingLootSeed = LootSeed;
		Crash->bHasPendingLoot = true;
		if (P.ArchetypeId == TEXT("MajorCrash_CommandBridge"))
		{
			// A custom row must preserve the only source of this key.
			auto& Entries = Crash->PendingLootTemplate.Entries;
			FQRCrashLootEntry* Key = Entries.FindByPredicate([](const FQRCrashLootEntry& E)
				{ return E.ItemId == TEXT("TOL_MED_KEY"); });
			if (!Key) Key = &Entries.AddDefaulted_GetRef();
			Key->ItemId = TEXT("TOL_MED_KEY");
			Key->MinQty = Key->MaxQty = 1;
			Key->SpawnChance = 1.0f;
		}
		if (P.RequiredToolItemId.IsNone())
		{
			Crash->PopulateLoot(Crash->PendingLootTemplate, LootSeed);
		}
	};

	if (OverrideCls)
	{
		// Deferred: a remnant's Kind must be set before BeginPlay
		// picks its mesh (SpawnActor runs BeginPlay synchronously).
		if (AActor* A = SpawnAtDeferred(OverrideCls, SpawnLoc, Rot, [&](AActor* Pre)
			{
				if (AQRRemnantSite* R = Cast<AQRRemnantSite>(Pre))
				{
					StampRemnant(R);
				}
			}))
		{
			if (AQRCrashSiteActor* Crash = Cast<AQRCrashSiteActor>(A))
			{
				ConfigureCrash(Crash);
			}
			if (AQRFactionCamp* Camp = Cast<AQRFactionCamp>(A))
			{
				const int32 Idx = SpawnedActors.Num();
				const FString IdStr = FString::Printf(TEXT("Camp_%03d"), Idx);
				Camp->DisplayName = FText::FromString(IdStr);
				if (Camp->Sim)
				{
					Camp->Sim->CampId = FName(*IdStr);
					const uint32 LeadHash = GetTypeHash(P.WorldLocation.ToString()) ^ static_cast<uint32>(Sub->WorldSeed);
					Camp->Sim->FallbackLeadership = (LeadHash % 100u) / 10.0f;
				}
			}
			// Optional mesh override — assigns to the first
			// UStaticMeshComponent on the spawned actor.
			if (OverrideMesh && !A->IsA<AQRCrashSiteActor>())
			{
				if (UStaticMeshComponent* SMC = A->FindComponentByClass<UStaticMeshComponent>())
				{
					SMC->SetStaticMesh(OverrideMesh);
				}
			}
		}
		return;
	}

	// 2. Hardcoded fallback path — same logic as before.
	if (P.ArchetypeId == TEXT("ConcordatCapital") && ConcordatCapitalClass)
	{
		SpawnAt(ConcordatCapitalClass, SpawnLoc, Rot);
	}
	else if (P.ArchetypeId == TEXT("RemnantSite") && RemnantSiteClass)
	{
		// Deferred: Kind (and the stable SiteId) must be stamped
		// before BeginPlay, which picks the structure mesh from Kind.
		// Stamped after SpawnActor, every site read the default and
		// showed the SignalSpire mesh.
		SpawnAtDeferred(RemnantSiteClass, SpawnLoc, Rot, [&](AActor* Pre)
		{
			if (AQRRemnantSite* R = Cast<AQRRemnantSite>(Pre))
			{
				StampRemnant(R);
			}
		});
	}
	else if (P.ArchetypeId == TEXT("FactionSatellite") && FactionSatelliteClass)
	{
		if (AActor* A = SpawnAt(FactionSatelliteClass, SpawnLoc, Rot))
		{
			// Seed each camp's sim with a deterministic but varied
			// CampId + leadership. Same WorldSeed → same camps.
			if (AQRFactionCamp* Camp = Cast<AQRFactionCamp>(A))
			{
				const int32 Idx = SpawnedActors.Num();  // grows as we spawn
				const FString IdStr = FString::Printf(TEXT("Camp_%03d"), Idx);
				Camp->DisplayName = FText::FromString(IdStr);
				if (Camp->Sim)
				{
					Camp->Sim->CampId = FName(*IdStr);
					// Spread leadership across the camps so some are
					// dangerous strategists, others rush blindly.
					// Seeded by world+position so it's deterministic.
					const uint32 LeadHash = GetTypeHash(P.WorldLocation.ToString()) ^ static_cast<uint32>(Sub->WorldSeed);
					const float Leadership = (LeadHash % 100u) / 10.0f;  // 0..10
					Camp->Sim->FallbackLeadership = Leadership;
				}
			}
		}
	}
	else if (MinorPOIClass && AQRMinorPOIActor::IsMinorArchetype(P.ArchetypeId))
	{
		// Landmark only; deferred so BeginPlay picks the right mesh.
		// Minor POIs had no spawn path: all 20 placements were dropped.
		// Bore Eight (Codex Art/Crash/Bore03, GDD POI_ENGINEERING_BORE)
		// stands at ONE Razorstone Ridge: the first in placement order,
		// which is fixed per seed, so it is the same ridge every load.
		const bool bBoreHost = AQRMinorPOIActor::IsBoreEightHost(Sub->POIPlacements, P);
		SpawnAtDeferred(MinorPOIClass, SpawnLoc, Rot, [&](AActor* Pre)
		{
			if (AQRMinorPOIActor* M = Cast<AQRMinorPOIActor>(Pre))
			{
				M->ArchetypeId = P.ArchetypeId;
				M->bBoreEightHost = bBoreHost;
			}
		});
	}
	else if (CrashSiteClass && CrashLootTemplates.Contains(P.ArchetypeId))
	{
		if (AActor* A = SpawnAt(CrashSiteClass, SpawnLoc, Rot))
		{
			if (AQRCrashSiteActor* Crash = Cast<AQRCrashSiteActor>(A))
			{
				ConfigureCrash(Crash);
			}
		}
	}
}


void AQRWorldGenSpawner::SpawnConcordatGarrison()
{
	// The Concordat raids like a camp (S4-G4): a garrison camp beside the
	// capital, with a big, well-led, fast-growing sim. Spawned after the
	// loop so the regular Camp_NNN ids (keyed by spawn order) don't shift
	// in saves made before it existed.
	if (FactionSatelliteClass)
	{
		AQRVanguardColony* Capital = nullptr;
		for (const TWeakObjectPtr<AActor>& Weak : SpawnedActors)
		{
			if (AQRVanguardColony* V = Cast<AQRVanguardColony>(Weak.Get())) { Capital = V; break; }
		}
		if (Capital)
		{
			const FVector Side = Capital->GetActorRotation().RotateVector(FVector(6000.0f, 0.0f, 0.0f));
			FVector At = Capital->GetActorLocation() + Side;
			FVector GroundHit;
			if (TraceGround(At, GroundHit)) At = GroundHit;
			if (AQRFactionCamp* Garrison = Cast<AQRFactionCamp>(SpawnAt(FactionSatelliteClass, At, Capital->GetActorRotation())))
			{
				Garrison->DisplayName = NSLOCTEXT("QR", "ConcordatGarrison", "the Concordat Garrison");
				if (UQRCampSimComponent* GarrisonSim = Garrison->Sim)
				{
					GarrisonSim->CampId                 = FName(TEXT("Camp_Concordat"));
					GarrisonSim->FallbackLeadership     = 8.0f;
					GarrisonSim->PopulationCap          = 80;
					GarrisonSim->BasePopGrowthPerDay    = 1.5f;
					GarrisonSim->ResourceIncomePerDay   = 12.0f;
					GarrisonSim->RaidMilitaryThreshold  = 8;
					GarrisonSim->State.Population       = 20;
					GarrisonSim->State.MilitaryStrength = 6;
				}
			}
		}
	}
}


void AQRWorldGenSpawner::SpawnCapitalPosts(const UQRWorldGenSubsystem& Sub)
{
	AQRVanguardColony* Capital = nullptr;
	for (const TWeakObjectPtr<AActor>& Weak : SpawnedActors)
	{
		if (AQRVanguardColony* V = Cast<AQRVanguardColony>(Weak.Get())) { Capital = V; break; }
	}
	if (!Capital) return;
	TArray<AQRCapitalOutpost::FSpot> Spots;
	AQRCapitalOutpost::Plan(Sub, Spots);
	for (const AQRCapitalOutpost::FSpot& Spot : Spots)
	{
		FVector Ground;
		if (!TraceGround(Spot.At, Ground)) continue;   // off the edge of this level
		SpawnAtDeferred(AQRCapitalOutpost::StaticClass(), Ground, FRotator(0.0f, Spot.Yaw, 0.0f), [&](AActor* Pre)
		{
			if (AQRCapitalOutpost* Post = Cast<AQRCapitalOutpost>(Pre))
			{
				Post->ParentColony = Capital;
				Post->PostId       = Spot.Id;
			}
		});
	}
}


// ─── Fauna ──────────────────────────────────────────────────────────

// Worldgen biomes with no FR_ rule asset borrow a close relative's.
static const TMap<FName, FName>& QRFaunaRuleAliases()
{
	static const TMap<FName, FName> Map = {
		{ TEXT("ShallowFens"), TEXT("WetBasins")     },
		{ TEXT("MossFields"),  TEXT("WetBasins")     },
		{ TEXT("GlassDunes"),  TEXT("WindPlains")    },
		{ TEXT("ColdBasins"),  TEXT("HighRims")      },
		{ TEXT("CanyonWebs"),  TEXT("TrenchSystems") },
	};
	return Map;
}

void AQRWorldGenSpawner::EnsureFaunaRulesLoaded(const UQRWorldGenSubsystem* Sub)
{
	// Designer / test-map rules win. Only a runtime-spawned spawner (the
	// GameMode bootstrap) arrives empty -- it used to fall through to
	// the 5% generic fallback for every biome.
	if (!Sub || FaunaRulesPerBiome.Num() > 0) return;

	auto LoadRule = [](FName Biome) -> UQRFaunaSpawnRule*
	{
		const FString B = Biome.ToString();
		const FString Path = FString::Printf(TEXT("/Game/QuietRift/Data/FaunaRules/FR_%s.FR_%s"), *B, *B);
		return LoadObject<UQRFaunaSpawnRule>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	};

	for (const TPair<EQRDepthBand, FQRBiomeBandPool>& Pair : Sub->BandPools)
	{
		for (const FName& Biome : Pair.Value.Biomes)
		{
			if (FaunaRulesPerBiome.Contains(Biome)) continue;
			UQRFaunaSpawnRule* Rule = LoadRule(Biome);
			if (!Rule)
			{
				if (const FName* Alias = QRFaunaRuleAliases().Find(Biome)) Rule = LoadRule(*Alias);
			}
			if (Rule) FaunaRulesPerBiome.Add(Biome, Rule);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[QRWorldGenSpawner] loaded %d fauna rule(s) from /Game/QuietRift/Data/FaunaRules"),
		FaunaRulesPerBiome.Num());
}

const UQRFaunaSpawnRule* AQRWorldGenSpawner::FindFaunaRule(FName Biome)
{
	if (FaunaRulesPerBiome.Num() == 0)
	{
		EnsureFaunaRulesLoaded(GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr);
	}
	const TObjectPtr<UQRFaunaSpawnRule>* Found = FaunaRulesPerBiome.Find(Biome);
	if (!Found)
	{
		if (const FName* Alias = QRFaunaRuleAliases().Find(Biome)) Found = FaunaRulesPerBiome.Find(*Alias);
	}
	return Found ? Found->Get() : nullptr;
}

void AQRWorldGenSpawner::SpawnFauna()
{
	BeginFaunaPlan();
	StepFaunaPlan(TNumericLimits<double>::Max());

	// Nothing to spawn: no budget / no ground (plain return, as before),
	// or an empty plan (StepFaunaPlan already ran FinishFaunaPass).
	if (!IsFaunaSpawnPending()) return;
	UWorld* W = GetWorld();
	if (!W) return;

	if (W->IsGameWorld())
	{
		// Each animal is a skinned ACharacter + AI controller with its own
		// BeginPlay loads. Spawning hundreds inside the GameMode's BeginPlay
		// froze the first frame; a batch per frame keeps the editor pumping.
		QRBoot::Mark(FString::Printf(TEXT("SpawnFauna: %d animals queued, %d per frame"),
			PendingFauna.Num(), FMath::Max(1, FaunaSpawnsPerFrame)));
		FaunaSpawnTimer = W->GetTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateUObject(this, &AQRWorldGenSpawner::TickFaunaSpawn));
	}
	else
	{
		// Editor world (CallInEditor buttons): its timers may not tick, and
		// a designer pressing the button expects the result now.
		SpawnPendingFauna(PendingFauna.Num());
		FinishFaunaPass();
	}
}


// The fauna plan's 32x32 ground probe (budget per km2 of REAL ground).
static constexpr int32 QRFaunaProbeN = 32;

void AQRWorldGenSpawner::BeginFaunaPlan()
{
	// A re-run replaces an unfinished pass (SpawnFaunaOnly, a regenerate).
	CancelPendingFauna();

	bFaunaPlanActive = false;
	FaunaGroundSquares.Reset();
	FaunaProbeCursor = 0;
	FaunaPlanTotal   = -1;
	FaunaPlanned     = 0;
	FaunaAttempts    = 0;
	FaunaNoGround    = 0;
	FaunaMaxAttempts = 0;
	FaunaClassCache.Reset();

	UWorld* W = GetWorld();
	if (!W) return;
	UQRWorldGenSubsystem* Sub = W->GetSubsystem<UQRWorldGenSubsystem>();
	if (!Sub || !Sub->bGenerated || Sub->Cells.Num() == 0 || Sub->GridW <= 0 || Sub->GridH <= 0) return;

	EnsureFaunaRulesLoaded(Sub);

	// In a running game the animals stream in around the players instead
	// (AQRFaunaStreamer). The plan stays empty, so every caller that waits
	// on it (the loading screen's fauna steps, SpawnFauna) finishes at once.
	// Editor buttons and qr.FaunaStream 0 keep the one-shot fill below.
	if (W->IsGameWorld() && AQRFaunaStreamer::IsEnabled() && AQRFaunaStreamer::Ensure(W))
	{
		QRBoot::Mark(TEXT("fauna: streaming around players (qr.FaunaStream 1), no one-shot fill"));
		return;
	}

	FaunaPlanRng.Initialize(Sub->WorldSeed ^ 0x0F4B0FAB);  // "FaB" — fauna seed
	FaunaGroundSquares.Reserve(QRFaunaProbeN * QRFaunaProbeN);
	bFaunaPlanActive = true;
}


UClass* AQRWorldGenSpawner::ResolveFaunaClass(const FQRFaunaEntry& Entry)
{
	// One class resolve per species for the whole pass, misses included
	// (a missing class used to retry LoadSynchronous for every group).
	// BeginFaunaClassPreload normally has the classes in memory already.
	if (Entry.ActorClass.IsNull()) return WildlifeFallbackClass.Get();
	const FSoftObjectPath Path = Entry.ActorClass.ToSoftObjectPath();
	if (UClass** Known = FaunaClassCache.Find(Path)) return *Known;
	UClass* Loaded = Entry.ActorClass.LoadSynchronous();
	FaunaClassCache.Add(Path, Loaded);
	if (Loaded) PendingFaunaClasses.AddUnique(Loaded);
	return Loaded;
}


bool AQRWorldGenSpawner::StepFaunaPlan(double DeadlineSeconds)
{
	if (!bFaunaPlanActive) return true;
	UWorld* W = GetWorld();
	UQRWorldGenSubsystem* Sub = W ? W->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	if (!Sub || !Sub->bGenerated || Sub->Cells.Num() == 0 || Sub->GridW <= 0 || Sub->GridH <= 0)
	{
		bFaunaPlanActive = false;
		FaunaClassCache.Reset();
		return true;
	}

	FRandomStream& Rng = FaunaPlanRng;
	int32 Units = 0;

	// ── Budget per km² of REAL ground (2026-12-11) ──────────────────
	// The worldgen square is usually bigger than the level's terrain
	// (L_DevTest: an 8 km floor under a 16 or 64 km map). Probe a 32x32
	// grid of vertical traces first: the fraction that hits ground scales
	// the budget, and only the probe squares with ground are sampled, so
	// almost no attempt is wasted over the void. A full landscape probes
	// 100% and keeps the old FaunaPerKm2Base x map-area budget.
	constexpr int32 ProbeN = QRFaunaProbeN;
	const float CellCm = Sub->CellSizeMeters * 100.0f;
	const float SpanX  = Sub->GridW * CellCm;
	const float SpanY  = Sub->GridH * CellCm;
	const float SqX    = SpanX / ProbeN;
	const float SqY    = SpanY / ProbeN;
	while (FaunaProbeCursor < ProbeN * ProbeN)
	{
		// Same order as the old nested loop (i outer, j inner).
		const int32 i = FaunaProbeCursor / ProbeN;
		const int32 j = FaunaProbeCursor % ProbeN;
		++FaunaProbeCursor;
		const FVector Probe(-SpanX * 0.5f + (i + 0.5f) * SqX, -SpanY * 0.5f + (j + 0.5f) * SqY, 0.0f);
		FVector ProbeHit;
		if (TraceGround(Probe, ProbeHit)) FaunaGroundSquares.Add(FIntPoint(i, j));
		if ((++Units % 32) == 0 && FPlatformTime::Seconds() >= DeadlineSeconds) return false;
	}

	if (FaunaPlanTotal < 0)
	{
		const float GroundFrac = FaunaGroundSquares.Num() / static_cast<float>(ProbeN * ProbeN);
		const float WorldKm2   = Sub->WorldMapSizeKm * Sub->WorldMapSizeKm;
		const int32 Uncapped   = FMath::FloorToInt(FaunaPerKm2Base * WorldKm2 * GroundFrac);
		const int32 TotalDesired = FMath::Clamp(Uncapped, 0, FMath::Max(0, MaxFaunaPerPopulate));
		if (Uncapped > TotalDesired)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRWorldGenSpawner] fauna budget %d capped at MaxFaunaPerPopulate=%d"),
				Uncapped, TotalDesired);
		}
		UE_LOG(LogTemp, Log, TEXT("[QRWorldGenSpawner] fauna budget: %.0f km2 map, %.0f%% has ground -> %d animals (%.1f/km2 base)"),
			WorldKm2, GroundFrac * 100.0f, TotalDesired, FaunaPerKm2Base);
		FaunaPlanTotal = TotalDesired;
		if (TotalDesired <= 0 || FaunaGroundSquares.Num() == 0)
		{
			bFaunaPlanActive = false;
			FaunaClassCache.Reset();
			return true;
		}
		FaunaMaxAttempts = TotalDesired * 8;
		PendingFauna.Reserve(TotalDesired);
	}

	auto Plan = [this](UClass* Cls, const FVector& Loc, float Yaw, int32 HerdId)
	{
		FQRPendingFaunaSpawn P;
		P.Cls = Cls;
		P.Location = Loc;
		P.Yaw = Yaw;
		P.HerdId = HerdId;
		PendingFauna.Add(P);
	};

	// Sample ground squares at random and place a group of the cell
	// biome's fauna there. Every iteration counts toward MaxAttempts.
	const int32 TotalDesired = FaunaPlanTotal;
	while (FaunaPlanned < TotalDesired && FaunaAttempts < FaunaMaxAttempts)
	{
		// Budget check BEFORE the attempt draws anything, so a resumed
		// step continues the exact same RNG sequence.
		if ((++Units % 8) == 0 && FPlatformTime::Seconds() >= DeadlineSeconds) return false;

		++FaunaAttempts;
		const FIntPoint Sq = FaunaGroundSquares[Rng.RandRange(0, FaunaGroundSquares.Num() - 1)];
		// Separate statements: argument evaluation order is unspecified.
		const float Fx = Rng.FRand();
		const float Fy = Rng.FRand();
		const FVector WorldXY(-SpanX * 0.5f + (Sq.X + Fx) * SqX, -SpanY * 0.5f + (Sq.Y + Fy) * SqY, 0.0f);
		int32 CX = 0, CY = 0;
		if (!Sub->WorldToCell(WorldXY, CX, CY)) continue;
		const int32 CellIdx = CY * Sub->GridW + CX;
		if (!Sub->Cells.IsValidIndex(CellIdx)) continue;
		const FQRWorldCell& Cell = Sub->Cells[CellIdx];
		if (Cell.MacroBiome == TEXT("HazardBelt")) continue;

		TObjectPtr<UQRFaunaSpawnRule>* RuleFound = FaunaRulesPerBiome.Find(Cell.MacroBiome);
		if (!RuleFound)
		{
			// A designer map keyed by the rule names (TrenchSystems...)
			// still serves the worldgen biomes that alias to them.
			if (const FName* Alias = QRFaunaRuleAliases().Find(Cell.MacroBiome))
			{
				RuleFound = FaunaRulesPerBiome.Find(*Alias);
			}
		}
		const UQRFaunaSpawnRule* Rule = RuleFound ? RuleFound->Get() : nullptr;
		if (!Rule || Rule->Entries.Num() == 0)
		{
			// No rules for this biome — use a sparse fallback if there's
			// a wildlife class wired so the world isn't completely empty.
			if (!WildlifeFallbackClass) continue;
			if (Rng.FRand() > 0.05f) continue;  // 5% sparse fallback
			FVector Hit;
			if (!TraceGround(WorldXY, Hit)) { ++FaunaNoGround; continue; }
			const float Yaw = Rng.FRandRange(0.0f, 360.0f);
			Plan(WildlifeFallbackClass.Get(), Hit, Yaw, 0);
			++FaunaPlanned;
			continue;
		}

		// Weighted pick.
		float TotalWeight = 0.0f;
		for (const FQRFaunaEntry& E : Rule->Entries) TotalWeight += FMath::Max(0.0f, E.Weight);
		if (TotalWeight <= 0.0f) continue;
		const float Pick = Rng.FRandRange(0.0f, TotalWeight);
		float Acc = 0.0f;
		int32 EntryIdx = Rule->Entries.Num() - 1;
		for (int32 i = 0; i < Rule->Entries.Num(); ++i)
		{
			Acc += FMath::Max(0.0f, Rule->Entries[i].Weight);
			if (Pick <= Acc) { EntryIdx = i; break; }
		}
		const FQRFaunaEntry& Entry = Rule->Entries[EntryIdx];

		// Predator density cap.
		if (Entry.bIsPredator && Rng.FRand() > Rule->MaxPredatorFraction) continue;
		if (QRFaunaCells::Depth(Cell.DistKm, Sub->WorldMapSizeKm) < Entry.MinDepth) continue;   // too near the rim

		// Anchor location, ground-traced. A probe square can straddle the
		// level's edge, so a miss is still possible: retry elsewhere.
		FVector Hit;
		if (!TraceGround(WorldXY, Hit)) { ++FaunaNoGround; continue; }

		const int32 GroupSize = Rng.RandRange(Entry.MinGroupSize,
			FMath::Max(Entry.MinGroupSize, Entry.MaxGroupSize));

		UClass* Cls = ResolveFaunaClass(Entry);
		if (!Cls) continue;

		// One herd id per spawned GROUP — nothing ever assigned
		// HerdGroupId, so AlertHerd() and every species' herd reaction
		// were dead code. Solitary spawns stay 0 (no herd).
		const int32 HerdId = (GroupSize > 1) ? FaunaAttempts : 0;
		const AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(Cls->GetDefaultObject());
		const UCharacterMovementComponent* Move = Animal ? Animal->GetCharacterMovement() : nullptr;
		FQRFaunaCapsule Body{};
		if (Animal)
		{
			Body = FQRFaunaCapsule::FromBody(Animal->BodyLengthMeters, Animal->BodyHeightMeters);
			if (const UCapsuleComponent* Initial = Animal->GetCapsuleComponent())
			{
				Body.IncludeInitial(Initial->GetScaledCapsuleRadius(), Initial->GetScaledCapsuleHalfHeight());
			}
		}

		const int32 FirstMember = PendingFauna.Num();
		// A separate stream keeps retries out of the seed's species and yaw draws.
		FRandomStream SpacingRng(Rng.GetCurrentSeed() ^ 0x49BD13);
		for (int32 g = 0; g < GroupSize && FaunaPlanned < TotalDesired; ++g)
		{
			const float Ox  = Rng.FRandRange(-200.0f, 200.0f);
			const float Oy  = Rng.FRandRange(-200.0f, 200.0f);
			const float Yaw = Rng.FRandRange(0.0f, 360.0f);
			FVector XY = Hit + FVector(Ox, Oy, 0.0f);
			if (Animal)
			{
				// A tight herd can start with two capsules inside one another.
				// Widen only the conflicting offsets, before tracing the final XY.
				auto Crowded = [&]()
				{
					for (int32 i = FirstMember; i < PendingFauna.Num(); ++i)
					{
						if (Body.Overlaps(FVector::DistSquared2D(XY, PendingFauna[i].Location))) return true;
					}
					return false;
				};
				for (int32 Retry = 0; Retry < 8 && Crowded(); ++Retry)
				{
					const float Spread = 200.0f + (Retry + 1) * Body.Radius;
					XY.X = Hit.X + SpacingRng.FRandRange(-Spread, Spread);
					XY.Y = Hit.Y + SpacingRng.FRandRange(-Spread, Spread);
				}
				if (Crowded()) continue;
			}

			// The anchor can be on a different hill or just inside a floor edge.
			FHitResult Surface;
			if (!TraceSurface(XY, Surface)) { ++FaunaNoGround; continue; }
			FVector Loc = Surface.ImpactPoint;
			if (Animal)
			{
				const UPrimitiveComponent* Ground = Surface.GetComponent();
				if (!Ground || Ground->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block ||
					!Move || Surface.ImpactNormal.Z <= 0.0 || !Move->IsWalkable(Surface)) continue;
				Loc.Z += Body.LiftCm(Surface.ImpactNormal.Z);
			}
			Plan(Cls, Loc, Yaw, HerdId);
			PendingFauna.Last().HerdMember = PendingFauna.Num() - FirstMember - 1;
			++FaunaPlanned;
		}
	}

	if (FaunaPlanned < TotalDesired)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldGenSpawner] SpawnFauna hit the %d-attempt cap: planned %d / %d "
			"(%d samples had no ground under them)"), FaunaMaxAttempts, FaunaPlanned, TotalDesired, FaunaNoGround);
	}

	FaunaSpawnCursor      = 0;
	FaunaPlacedThisPass   = 0;
	FaunaBatchesThisPass  = 0;
	FaunaPassStartSeconds = FPlatformTime::Seconds();
	UE_LOG(LogTemp, Log, TEXT("[QRWorldGenSpawner] SpawnFauna planned %d / %d in %d samples (%d without ground), %d species class(es)"),
		FaunaPlanned, TotalDesired, FaunaAttempts, FaunaNoGround, FaunaClassCache.Num());

	bFaunaPlanActive = false;
	FaunaClassCache.Reset();          // PendingFaunaClasses holds the classes now
	FaunaClassPreloadHandle.Reset();  // the plan resolved them; drop the preload
	if (PendingFauna.Num() == 0)
	{
		FinishFaunaPass();
	}
	return true;
}


float AQRWorldGenSpawner::GetFaunaPlanFraction() const
{
	if (!bFaunaPlanActive) return 1.0f;
	constexpr float ProbeShare = 0.3f;
	if (FaunaPlanTotal < 0)
	{
		return ProbeShare * FaunaProbeCursor / static_cast<float>(QRFaunaProbeN * QRFaunaProbeN);
	}
	const float ByPlanned  = FaunaPlanTotal > 0 ? FaunaPlanned / static_cast<float>(FaunaPlanTotal) : 1.0f;
	const float ByAttempts = FaunaMaxAttempts > 0 ? FaunaAttempts / static_cast<float>(FaunaMaxAttempts) : 1.0f;
	return ProbeShare + (1.0f - ProbeShare) * FMath::Clamp(FMath::Max(ByPlanned, ByAttempts), 0.0f, 1.0f);
}


bool AQRWorldGenSpawner::StepFaunaSpawn(double DeadlineSeconds)
{
	if (!IsFaunaSpawnPending()) return true;
	// The pipeline drives the drain now: a timer left armed by SpawnFauna
	// (or a hand-off) would spawn a second batch each frame.
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(FaunaSpawnTimer);
	}
	FaunaSpawnTimer.Invalidate();

	const double T0 = FPlatformTime::Seconds();
	int32 Consumed = 0;
	do
	{
		Consumed += SpawnPendingFauna(1);
	}
	while (IsFaunaSpawnPending() && FPlatformTime::Seconds() < DeadlineSeconds);

	++FaunaBatchesThisPass;
	if (FaunaBatchesThisPass == 1)
	{
		QRBoot::Mark(FString::Printf(TEXT("SpawnFauna first batch: %d animals in %.1f ms"),
			Consumed, (FPlatformTime::Seconds() - T0) * 1000.0));
	}
	if (!IsFaunaSpawnPending())
	{
		FinishFaunaPass();
		return true;
	}
	return false;
}


float AQRWorldGenSpawner::GetFaunaSpawnFraction() const
{
	return PendingFauna.Num() > 0
		? FMath::Clamp(FaunaSpawnCursor / static_cast<float>(PendingFauna.Num()), 0.0f, 1.0f)
		: 1.0f;
}


void AQRWorldGenSpawner::HandOffFaunaToTimer()
{
	if (!IsFaunaSpawnPending() || FaunaSpawnTimer.IsValid()) return;
	UWorld* W = GetWorld();
	if (!W) return;
	QRBoot::Mark(FString::Printf(TEXT("SpawnFauna: %d animals left to the per-frame timer (%d per frame)"),
		PendingFauna.Num() - FaunaSpawnCursor, FMath::Max(1, FaunaSpawnsPerFrame)));
	FaunaSpawnTimer = W->GetTimerManager().SetTimerForNextTick(
		FTimerDelegate::CreateUObject(this, &AQRWorldGenSpawner::TickFaunaSpawn));
}


void AQRWorldGenSpawner::BeginFaunaClassPreload()
{
	if (FaunaClassPreloadHandle.IsValid()) return;
	UWorld* W = GetWorld();
	const UQRWorldGenSubsystem* Sub = W ? W->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	EnsureFaunaRulesLoaded(Sub);

	TArray<FSoftObjectPath> Paths;
	for (const TPair<FName, TObjectPtr<UQRFaunaSpawnRule>>& Pair : FaunaRulesPerBiome)
	{
		const UQRFaunaSpawnRule* Rule = Pair.Value.Get();
		if (!Rule) continue;
		for (const FQRFaunaEntry& E : Rule->Entries)
		{
			if (E.ActorClass.IsNull() || E.ActorClass.Get()) continue;   // nothing to load / already loaded
			const FSoftObjectPath P = E.ActorClass.ToSoftObjectPath();
			// Skip missing packages: the plan's resolve logs those once.
			if (!FPackageName::DoesPackageExist(P.GetLongPackageName())) continue;
			Paths.AddUnique(P);
		}
	}
	if (Paths.Num() == 0)
	{
		QRBoot::Mark(TEXT("fauna class preload: nothing to load"));
		return;
	}
	QRBoot::Mark(FString::Printf(TEXT("fauna class preload: %d species class(es) requested"), Paths.Num()));
	FaunaClassPreloadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths, FStreamableDelegate());
}


bool AQRWorldGenSpawner::IsFaunaClassPreloadDone() const
{
	return !FaunaClassPreloadHandle.IsValid()
		|| FaunaClassPreloadHandle->HasLoadCompleted()
		|| FaunaClassPreloadHandle->WasCanceled();
}


float AQRWorldGenSpawner::GetFaunaClassPreloadProgress() const
{
	return IsFaunaClassPreloadDone() ? 1.0f : FMath::Clamp(FaunaClassPreloadHandle->GetProgress(), 0.0f, 1.0f);
}


int32 AQRWorldGenSpawner::SpawnPendingFauna(int32 MaxCount)
{
	int32 Done = 0;
	while (Done < MaxCount && FaunaSpawnCursor < PendingFauna.Num())
	{
		// Copy: a spawned actor's BeginPlay could (in theory) clear the
		// queue; the loop condition re-checks the cursor every pass.
		const FQRPendingFaunaSpawn P = PendingFauna[FaunaSpawnCursor++];
		++Done;
		if (!P.Cls) continue;
		if (AActor* A = SpawnAt(P.Cls, P.Location, FRotator(0.0f, P.Yaw, 0.0f)))
		{
			if (AQRWildlifeBase* WB = Cast<AQRWildlifeBase>(A))
			{
				WB->JoinHerd(P.HerdId, P.HerdMember);
			}
			++FaunaPlacedThisPass;
		}
	}
	return Done;
}


void AQRWorldGenSpawner::TickFaunaSpawn()
{
	FaunaSpawnTimer.Invalidate();
	if (!IsFaunaSpawnPending()) return;

	const double T0 = FPlatformTime::Seconds();
	const int32 Consumed = SpawnPendingFauna(FMath::Max(1, FaunaSpawnsPerFrame));
	++FaunaBatchesThisPass;
	if (FaunaBatchesThisPass == 1)
	{
		QRBoot::Mark(FString::Printf(TEXT("SpawnFauna first batch: %d animals in %.1f ms"),
			Consumed, (FPlatformTime::Seconds() - T0) * 1000.0));
	}

	if (!IsFaunaSpawnPending())
	{
		FinishFaunaPass();
		return;
	}

	// Every batch consumes >= 1 placement, so this ends after at most
	// PendingFauna.Num() frames; the cap is a belt-and-braces stop.
	const int32 MaxBatches = PendingFauna.Num() + 8;
	if (FaunaBatchesThisPass >= MaxBatches)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldGenSpawner] SpawnFauna stopped after %d batches with %d animals unspawned"),
			FaunaBatchesThisPass, PendingFauna.Num() - FaunaSpawnCursor);
		FinishFaunaPass();
		return;
	}

	if (UWorld* W = GetWorld())
	{
		FaunaSpawnTimer = W->GetTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateUObject(this, &AQRWorldGenSpawner::TickFaunaSpawn));
	}
}


void AQRWorldGenSpawner::FinishFaunaPass()
{
	const int32 Planned = PendingFauna.Num();
	QRBoot::Mark(FString::Printf(TEXT("SpawnFauna done: placed %d / %d planned over %d frame(s), %.1f s"),
		FaunaPlacedThisPass, Planned, FaunaBatchesThisPass,
		FPlatformTime::Seconds() - FaunaPassStartSeconds));
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(FaunaSpawnTimer);
	}
	PendingFauna.Reset();
	PendingFaunaClasses.Reset();   // the spawned animals hold their classes now
	FaunaSpawnCursor = 0;
}


void AQRWorldGenSpawner::CancelPendingFauna()
{
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(FaunaSpawnTimer);
	}
	FaunaSpawnTimer.Invalidate();
	if (FaunaSpawnCursor < PendingFauna.Num())
	{
		UE_LOG(LogTemp, Log, TEXT("[QRWorldGenSpawner] fauna pass cancelled with %d animals unspawned"),
			PendingFauna.Num() - FaunaSpawnCursor);
	}
	PendingFauna.Reset();
	PendingFaunaClasses.Reset();
	FaunaSpawnCursor = 0;
}


// ─── Caves ──────────────────────────────────────────────────────────

void AQRWorldGenSpawner::SpawnCaves()
{
	BeginCaves();
	StepCaves(TNumericLimits<double>::Max());
}


void AQRWorldGenSpawner::BeginCaves()
{
	bCavePassActive = false;
	CaveCursor      = 0;
	CaveSinceLast   = 0;
	UWorld* W = GetWorld();
	if (!W || !CaveEntranceClass) return;
	UQRWorldGenSubsystem* Sub = W->GetSubsystem<UQRWorldGenSubsystem>();
	if (!Sub || !Sub->bGenerated) return;
	// Since v5 caves are placed with the other sites, eight and real ones.
	if (Sub->WorldGenVersion >= 5) return;

	CaveRng.Initialize(Sub->WorldSeed ^ 0x0CAFE100);
	bCavePassActive = true;
}


bool AQRWorldGenSpawner::StepCaves(double DeadlineSeconds)
{
	if (!bCavePassActive) return true;
	UWorld* W = GetWorld();
	UQRWorldGenSubsystem* Sub = W ? W->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	if (!Sub || !Sub->bGenerated || !CaveEntranceClass)
	{
		bCavePassActive = false;
		return true;
	}

	int32 Units = 0;
	while (CaveCursor < Sub->Cells.Num())
	{
		if ((++Units % 256) == 0 && FPlatformTime::Seconds() >= DeadlineSeconds) return false;

		const FQRWorldCell& Cell = Sub->Cells[CaveCursor++];
		if (!(Cell.HabitatFlags & static_cast<uint8>(EQRHabitatFlag::Caves))) continue;
		++CaveSinceLast;
		if (CaveSinceLast < OneCavePerNFlaggedCells) continue;
		CaveSinceLast = 0;

		FVector WorldXY(
			((Cell.X - Sub->GridW * 0.5f) + 0.5f) * Sub->CellSizeMeters * 100.0f,
			((Cell.Y - Sub->GridH * 0.5f) + 0.5f) * Sub->CellSizeMeters * 100.0f,
			0.0f);
		FVector Hit;
		if (!TraceGround(WorldXY, Hit)) continue;
		SpawnAt(CaveEntranceClass, Hit, FRotator(0, CaveRng.FRandRange(0.0f, 360.0f), 0));
	}
	bCavePassActive = false;
	return true;
}


float AQRWorldGenSpawner::GetCaveFraction() const
{
	if (!bCavePassActive) return 1.0f;
	const UQRWorldGenSubsystem* Sub = GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	const int32 N = Sub ? Sub->Cells.Num() : 0;
	return N > 0 ? FMath::Clamp(CaveCursor / static_cast<float>(N), 0.0f, 1.0f) : 0.0f;
}


// ─── Helpers ────────────────────────────────────────────────────────

AActor* AQRWorldGenSpawner::SpawnAt(UClass* Cls, const FVector& Loc, const FRotator& Rot)
{
	if (!Cls) return nullptr;
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	if (AActor* A = GetWorld()->SpawnActor<AActor>(Cls, Loc, Rot, Params))
	{
		SpawnedActors.Add(A);
		return A;
	}
	return nullptr;
}


AActor* AQRWorldGenSpawner::SpawnAtDeferred(UClass* Cls, const FVector& Loc, const FRotator& Rot,
	TFunctionRef<void(AActor*)> ConfigureBeforeBeginPlay)
{
	if (!Cls || !GetWorld()) return nullptr;
	const FTransform Xf(Rot, Loc);
	AActor* A = GetWorld()->SpawnActorDeferred<AActor>(Cls, Xf, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!A) return nullptr;
	ConfigureBeforeBeginPlay(A);
	A->FinishSpawning(Xf);
	SpawnedActors.Add(A);
	return A;
}


bool AQRWorldGenSpawner::TraceGround(const FVector& XY, FVector& OutHit) const
{
	FHitResult Hit;
	if (!TraceSurface(XY, Hit)) return false;
	OutHit = Hit.ImpactPoint;
	return true;
}


bool AQRWorldGenSpawner::TraceSurface(const FVector& XY, FHitResult& Hit) const
{
	UWorld* W = GetWorld();
	if (!W) return false;
	const FVector Start(XY.X, XY.Y, 50000.0f);
	const FVector End  (XY.X, XY.Y, -50000.0f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRSpawnerTrace), /*bComplex*/ false);
	Params.AddIgnoredActor(this);
	// Object-type query, not the WorldStatic trace CHANNEL: pawns block
	// that channel, so a later animal could be placed on an earlier
	// one's capsule.
	return W->LineTraceSingleByObjectType(Hit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
}
