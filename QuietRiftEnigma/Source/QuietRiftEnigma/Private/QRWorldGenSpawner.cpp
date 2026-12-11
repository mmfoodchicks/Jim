#include "QRWorldGenSpawner.h"
#include "QRWorldGenSubsystem.h"
#include "QRFaunaSpawnRule.h"
#include "QRRemnantSite.h"
#include "QRCrashSiteActor.h"
#include "QRCaveEntrance.h"
#include "QRMinorPOIActor.h"
#include "QRWildlifeActor.h"
#include "QRWildlifeBase.h"
#include "QRNPCActor.h"
#include "QRFactionCamp.h"
#include "QRCampSimComponent.h"
#include "QRVanguardColony.h"
#include "QRGameMode.h"
#include "QRResearchComponent.h"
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

	// The two real remnant tech nodes (DT_TechNodes). First unlock wakes
	// every site to Stirring, second to Active. Was empty, so remnants
	// stayed Dormant forever.
	RiftTechNodeProgression = { TEXT("TN_REMNANT_STUDY_T1"), TEXT("TN_REMNANT_INTERFACE_T2") };

	PopulateDefaultCrashTemplates();
}


void AQRWorldGenSpawner::BeginPlay()
{
	Super::BeginPlay();
	if (bSpawnOnBeginPlay) SpawnAll();

	// Subscribe to research events so Rift-tier unlocks bump every
	// spawned RemnantSite to the next wake state.
	if (AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr)
	{
		if (UQRResearchComponent* Research = GM->Research)
		{
			Research->OnTechNodeUnlocked.AddDynamic(this, &AQRWorldGenSpawner::HandleTechUnlocked);
		}
	}
}

void AQRWorldGenSpawner::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// A PIE stop / travel mid-pass must not leave a next-tick timer behind.
	CancelPendingFauna();
	Super::EndPlay(EndPlayReason);
}

void AQRWorldGenSpawner::HandleTechUnlocked(FName TechNodeId)
{
	const int32 Idx = RiftTechNodeProgression.IndexOfByKey(TechNodeId);
	if (Idx == INDEX_NONE) return;

	// A node unlocked out of order must not pull the sites back down:
	// re-derive from everything unlocked (highest index wins).
	RefreshRemnantWakeFromResearch();

	UE_LOG(LogTemp, Log, TEXT("[QRWorldGenSpawner] Rift research '%s' (progression step %d) unlocked"),
		*TechNodeId.ToString(), Idx);
}

// Progression index → wake state: index 0 (first node) → Stirring,
// 1 → Active, 2 → Hostile (dangerous!), 3+ → Subsiding.
static EQRRemnantWakeState QRWakeStateForProgressionIndex(int32 Idx)
{
	static const EQRRemnantWakeState States[] = {
		EQRRemnantWakeState::Stirring,
		EQRRemnantWakeState::Active,
		EQRRemnantWakeState::Hostile,
		EQRRemnantWakeState::Subsiding,
	};
	return States[FMath::Clamp(Idx, 0, static_cast<int32>(UE_ARRAY_COUNT(States)) - 1)];
}

void AQRWorldGenSpawner::RefreshRemnantWakeFromResearch()
{
	AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	UQRResearchComponent* Research = GM ? GM->Research.Get() : nullptr;
	if (!Research) return;

	for (int32 i = RiftTechNodeProgression.Num() - 1; i >= 0; --i)
	{
		if (Research->IsTechUnlocked(RiftTechNodeProgression[i]))
		{
			BumpAllRemnantsToState(QRWakeStateForProgressionIndex(i));
			return;
		}
	}
	// Nothing unlocked: leave the sites as they are (fresh sites are Dormant).
}

void AQRWorldGenSpawner::BumpAllRemnantsToState(EQRRemnantWakeState NewState)
{
	for (TWeakObjectPtr<AActor>& W : SpawnedActors)
	{
		if (AQRRemnantSite* R = Cast<AQRRemnantSite>(W.Get()))
		{
			R->SetWakeState(NewState);
		}
	}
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
		T.Entries.Add(MakeEntry(TEXT("RAW_CIRCUIT_BOARD"),    2, 5, 0.85f));
		T.Entries.Add(MakeEntry(TEXT("ATT_OPTIC_SCOPE"),      1, 1, 0.35f));
		T.Entries.Add(MakeEntry(TEXT("REM_ART_DATA_SHARD"),   1, 2, 0.25f));
		T.Entries.Add(MakeEntry(TEXT("RAW_BATTERY"),          1, 4, 0.65f));
		T.Entries.Add(MakeEntry(TEXT("RAW_ANTENNA_PARTS"),    1, 3, 0.55f));
		T.Entries.Add(MakeEntry(TEXT("REF_OPTICS_CALIBRATION_PRISM"), 1, 1, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("REF_ELECTRONICS_DIAGNOSTIC_TESTER"), 1, 1, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("MAT_GLASS_SHARD"),    2, 5, 0.90f));   // shattered canopy
		T.Entries.Add(MakeEntry(TEXT("TEC_DATA_CORE"),      1, 1, 0.25f));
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
		T.Entries.Add(MakeEntry(TEXT("REF_SAWBLADE_PATTERN"), 1, 1, 0.60f));
		T.Entries.Add(MakeEntry(TEXT("REF_SURVIVAL_MANUAL"), 1, 1, 0.40f));
		T.Entries.Add(MakeEntry(TEXT("MAT_CLOTH_PATCH"),    2, 4, 0.80f));   // torn clothing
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
}


// ─── Top-level ──────────────────────────────────────────────────────

void AQRWorldGenSpawner::SpawnAll()
{
	ClearAll();
	{
		FQRBootScope Boot(TEXT("WorldGenSpawner SpawnPOIs"));
		SpawnPOIs();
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
	// New games: research is already live. Resumed games call this
	// again after FQRSaveSnapshot::ApplyResearch (research restores
	// after the world is rebuilt).
	RefreshRemnantWakeFromResearch();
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
	UWorld* W = GetWorld();
	if (!W) return;
	UQRWorldGenSubsystem* Sub = W->GetSubsystem<UQRWorldGenSubsystem>();
	if (!Sub || !Sub->bGenerated)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldGenSpawner] worldgen subsystem not generated; run AQRWorldGenSeedActor::Generate first"));
		return;
	}

	int32 RemnantCycleIdx = 0;
	const TArray<EQRRemnantStructureType> RemnantCycle = {
		EQRRemnantStructureType::SignalSpire,
		EQRRemnantStructureType::PowerCore,
		EQRRemnantStructureType::DataArchive,
		EQRRemnantStructureType::ResonanceChamber,
	};

	for (const FQRPOIPlacement& P : Sub->POIPlacements)
	{
		// Remnant ids follow POI order, claimed before the spawn so a
		// failed spawn can't shift later ids (and their saved cooldowns).
		const int32 RemnantIdx = (P.ArchetypeId == TEXT("RemnantSite")) ? RemnantCycleIdx++ : INDEX_NONE;
		auto StampRemnant = [&](AQRRemnantSite* R)
		{
			const int32 Ix = (RemnantIdx != INDEX_NONE) ? RemnantIdx : RemnantCycleIdx++;
			R->SiteId = FName(*FString::Printf(TEXT("Remnant_%02d"), Ix));
			R->Kind   = RemnantCycle[Ix % RemnantCycle.Num()];
		};
		FVector SpawnLoc = P.WorldLocation;
		FVector GroundHit;
		if (TraceGround(P.WorldLocation, GroundHit)) SpawnLoc = GroundHit;
		// Seed-derived yaw — FMath::FRandRange broke the deterministic-
		// world contract (every run/resume re-rotated each POI).
		FRandomStream YawRng(Sub->WorldSeed ^ static_cast<int32>(GetTypeHash(P.WorldLocation.ToString())));
		const FRotator Rot(0.0f, YawRng.FRandRange(0.0f, 360.0f), 0.0f);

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
					Crash->ArchetypeId = P.ArchetypeId;
					Crash->ApplyArchetypeVisual();
					const int32 LootSeed = Sub->WorldSeed
						^ GetTypeHash(P.ArchetypeId)
						^ GetTypeHash(P.WorldLocation.ToString());
					if (OverrideTemplate)
					{
						Crash->PopulateLoot(*OverrideTemplate, LootSeed);
					}
					else if (CrashLootTemplates.Contains(P.ArchetypeId))
					{
						Crash->PopulateLoot(CrashLootTemplates[P.ArchetypeId], LootSeed);
					}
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
				if (OverrideMesh)
				{
					if (UStaticMeshComponent* SMC = A->FindComponentByClass<UStaticMeshComponent>())
					{
						SMC->SetStaticMesh(OverrideMesh);
					}
				}
			}
			continue;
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
			SpawnAtDeferred(MinorPOIClass, SpawnLoc, Rot, [&](AActor* Pre)
			{
				if (AQRMinorPOIActor* M = Cast<AQRMinorPOIActor>(Pre))
				{
					M->ArchetypeId = P.ArchetypeId;
				}
			});
		}
		else if (CrashSiteClass && CrashLootTemplates.Contains(P.ArchetypeId))
		{
			if (AActor* A = SpawnAt(CrashSiteClass, SpawnLoc, Rot))
			{
				if (AQRCrashSiteActor* Crash = Cast<AQRCrashSiteActor>(A))
				{
					Crash->ArchetypeId        = P.ArchetypeId;
					Crash->RequiredToolItemId = P.RequiredToolItemId;
					Crash->ApplyArchetypeVisual();

					const int32 LootSeed = Sub->WorldSeed
						^ GetTypeHash(P.ArchetypeId)
						^ GetTypeHash(P.WorldLocation.ToString());

					// Major (unkeyed) crashes scatter their loot immediately
					// -- they're the always-accessible hero locations. Tool-
					// gated minor crashes stash the template + seed so
					// TryUnlockWithInventory (F-interact with the right tool
					// in the pack) scatters it on first unlock.
					if (P.RequiredToolItemId.IsNone())
					{
						Crash->PopulateLoot(CrashLootTemplates[P.ArchetypeId], LootSeed);
					}
					else
					{
						Crash->PendingLootTemplate = CrashLootTemplates[P.ArchetypeId];
						Crash->PendingLootSeed     = LootSeed;
						Crash->bHasPendingLoot     = true;
					}
				}
			}
		}
	}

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

void AQRWorldGenSpawner::SpawnFauna()
{
	// A re-run replaces an unfinished pass (SpawnFaunaOnly, a regenerate).
	CancelPendingFauna();

	UWorld* W = GetWorld();
	if (!W) return;
	UQRWorldGenSubsystem* Sub = W->GetSubsystem<UQRWorldGenSubsystem>();
	if (!Sub || !Sub->bGenerated || Sub->Cells.Num() == 0 || Sub->GridW <= 0 || Sub->GridH <= 0) return;

	EnsureFaunaRulesLoaded(Sub);

	FRandomStream Rng(Sub->WorldSeed ^ 0x0F4B0FAB);  // "FaB" — fauna seed

	// ── Budget per km² of REAL ground (2026-12-11) ──────────────────
	// The worldgen square is usually bigger than the level's terrain
	// (L_DevTest: an 8 km floor under a 16 or 64 km map). Probe a 32x32
	// grid of vertical traces first: the fraction that hits ground scales
	// the budget, and only the probe squares with ground are sampled, so
	// almost no attempt is wasted over the void. A full landscape probes
	// 100% and keeps the old FaunaPerKm2Base x map-area budget.
	constexpr int32 ProbeN = 32;
	const float CellCm = Sub->CellSizeMeters * 100.0f;
	const float SpanX  = Sub->GridW * CellCm;
	const float SpanY  = Sub->GridH * CellCm;
	const float SqX    = SpanX / ProbeN;
	const float SqY    = SpanY / ProbeN;
	TArray<FIntPoint> GroundSquares;
	GroundSquares.Reserve(ProbeN * ProbeN);
	for (int32 i = 0; i < ProbeN; ++i)
	{
		for (int32 j = 0; j < ProbeN; ++j)
		{
			const FVector Probe(-SpanX * 0.5f + (i + 0.5f) * SqX, -SpanY * 0.5f + (j + 0.5f) * SqY, 0.0f);
			FVector ProbeHit;
			if (TraceGround(Probe, ProbeHit)) GroundSquares.Add(FIntPoint(i, j));
		}
	}
	const float GroundFrac = GroundSquares.Num() / static_cast<float>(ProbeN * ProbeN);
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
	if (TotalDesired <= 0 || GroundSquares.Num() == 0) return;

	// One class resolve per species for the whole pass, misses included
	// (a missing class used to retry LoadSynchronous for every group).
	TMap<FSoftObjectPath, UClass*> ClassCache;
	auto ResolveClass = [&](const FQRFaunaEntry& Entry) -> UClass*
	{
		if (Entry.ActorClass.IsNull()) return WildlifeFallbackClass.Get();
		const FSoftObjectPath Path = Entry.ActorClass.ToSoftObjectPath();
		if (UClass** Known = ClassCache.Find(Path)) return *Known;
		UClass* Loaded = Entry.ActorClass.LoadSynchronous();
		ClassCache.Add(Path, Loaded);
		if (Loaded) PendingFaunaClasses.AddUnique(Loaded);
		return Loaded;
	};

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
	int32 Planned  = 0;
	int32 Attempts = 0;
	int32 NoGround = 0;
	const int32 MaxAttempts = TotalDesired * 8;
	PendingFauna.Reserve(TotalDesired);

	while (Planned < TotalDesired && Attempts < MaxAttempts)
	{
		++Attempts;
		const FIntPoint Sq = GroundSquares[Rng.RandRange(0, GroundSquares.Num() - 1)];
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
			if (!TraceGround(WorldXY, Hit)) { ++NoGround; continue; }
			const float Yaw = Rng.FRandRange(0.0f, 360.0f);
			Plan(WildlifeFallbackClass.Get(), Hit, Yaw, 0);
			++Planned;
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

		// Anchor location, ground-traced. A probe square can straddle the
		// level's edge, so a miss is still possible: retry elsewhere.
		FVector Hit;
		if (!TraceGround(WorldXY, Hit)) { ++NoGround; continue; }

		const int32 GroupSize = Rng.RandRange(Entry.MinGroupSize,
			FMath::Max(Entry.MinGroupSize, Entry.MaxGroupSize));

		UClass* Cls = ResolveClass(Entry);
		if (!Cls) continue;

		// One herd id per spawned GROUP — nothing ever assigned
		// HerdGroupId, so AlertHerd() and every species' herd reaction
		// were dead code. Solitary spawns stay 0 (no herd).
		const int32 HerdId = (GroupSize > 1) ? Attempts : 0;
		for (int32 g = 0; g < GroupSize && Planned < TotalDesired; ++g)
		{
			const float Ox  = Rng.FRandRange(-200.0f, 200.0f);
			const float Oy  = Rng.FRandRange(-200.0f, 200.0f);
			const float Yaw = Rng.FRandRange(0.0f, 360.0f);
			Plan(Cls, Hit + FVector(Ox, Oy, 0.0f), Yaw, HerdId);
			++Planned;
		}
	}

	if (Planned < TotalDesired)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldGenSpawner] SpawnFauna hit the %d-attempt cap: planned %d / %d "
			"(%d samples had no ground under them)"), MaxAttempts, Planned, TotalDesired, NoGround);
	}

	FaunaSpawnCursor      = 0;
	FaunaPlacedThisPass   = 0;
	FaunaBatchesThisPass  = 0;
	FaunaPassStartSeconds = FPlatformTime::Seconds();
	UE_LOG(LogTemp, Log, TEXT("[QRWorldGenSpawner] SpawnFauna planned %d / %d in %d samples (%d without ground), %d species class(es)"),
		Planned, TotalDesired, Attempts, NoGround, ClassCache.Num());

	if (PendingFauna.Num() == 0)
	{
		FinishFaunaPass();
		return;
	}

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
				WB->HerdGroupId = P.HerdId;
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
	UWorld* W = GetWorld();
	if (!W || !CaveEntranceClass) return;
	UQRWorldGenSubsystem* Sub = W->GetSubsystem<UQRWorldGenSubsystem>();
	if (!Sub || !Sub->bGenerated) return;

	FRandomStream Rng(Sub->WorldSeed ^ 0x0CAFE100);

	int32 SinceLastSpawn = 0;
	for (const FQRWorldCell& Cell : Sub->Cells)
	{
		if (!(Cell.HabitatFlags & static_cast<uint8>(EQRHabitatFlag::Caves))) continue;
		++SinceLastSpawn;
		if (SinceLastSpawn < OneCavePerNFlaggedCells) continue;
		SinceLastSpawn = 0;

		FVector WorldXY(
			((Cell.X - Sub->GridW * 0.5f) + 0.5f) * Sub->CellSizeMeters * 100.0f,
			((Cell.Y - Sub->GridH * 0.5f) + 0.5f) * Sub->CellSizeMeters * 100.0f,
			0.0f);
		FVector Hit;
		if (!TraceGround(WorldXY, Hit)) continue;
		SpawnAt(CaveEntranceClass, Hit, FRotator(0, Rng.FRandRange(0.0f, 360.0f), 0));
	}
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
	UWorld* W = GetWorld();
	if (!W) return false;
	const FVector Start(XY.X, XY.Y, 50000.0f);
	const FVector End  (XY.X, XY.Y, -50000.0f);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRSpawnerTrace), /*bComplex*/ false);
	Params.AddIgnoredActor(this);
	// Object-type query, not the WorldStatic trace CHANNEL: pawns block
	// that channel, so a later animal could be placed on an earlier
	// one's capsule.
	if (W->LineTraceSingleByObjectType(Hit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		OutHit = Hit.ImpactPoint;
		return true;
	}
	return false;
}
