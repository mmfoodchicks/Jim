#include "QRWorldGenSubsystem.h"
#include "QRCaveRules.h"
#include "QRWorldFootprint.h"
#include "QRGameMode.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"   // FTexturePlatformData / FTexture2DMipMap (minimap)
#include "Engine/World.h"
#include "Math/UnrealMathUtility.h"
#include "HAL/PlatformTime.h"


// ─── Canonical biome → color palette for minimap output ─────────────
// Lifted from Visual World Bible §3 Biome Visual Table palette
// descriptions, condensed to single RGBs.
static const TMap<FName, FColor>& BiomeColorPalette()
{
	static const TMap<FName, FColor> Map = {
		// Surface tier — pale / black / slate
		{ TEXT("BasaltShelf"),    FColor(48,  48,  56)  },
		{ TEXT("WindPlains"),     FColor(110, 120, 130) },
		{ TEXT("MeltlineEdges"),  FColor(96,  82,  60)  },
		{ TEXT("CraterFloors"),   FColor(126, 96,  72)  },
		// Mid tier — rust / sulfur / teal moss / amber vent
		{ TEXT("WetBasins"),      FColor(72,  102, 80)  },
		{ TEXT("ShallowFens"),    FColor(54,  84,  60)  },
		{ TEXT("ThermalCracks"),  FColor(180, 134, 50)  },
		{ TEXT("GlassDunes"),     FColor(170, 178, 188) },
		{ TEXT("MossFields"),     FColor(50,  90,  70)  },
		// Deep tier — magnetic red / cold / impossible color highlights
		{ TEXT("MagneticRidges"), FColor(150, 50,  46)  },
		{ TEXT("HighRims"),       FColor(176, 192, 200) },
		{ TEXT("ColdBasins"),     FColor(170, 198, 218) },
		{ TEXT("CanyonWebs"),     FColor(48,  40,  40)  },
		{ TEXT("RidgeShadows"),   FColor(40,  44,  62)  },
		// Hazard belt + unmapped fallback
		{ TEXT("HazardBelt"),     FColor(80,  10,  10)  },
	};
	return Map;
}


// ─── Lifecycle ──────────────────────────────────────────────────────

void UQRWorldGenSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	PopulateDefaultBandPools();
}


void UQRWorldGenSubsystem::PopulateDefaultBandPools()
{
	// GDD §4 canonical biome assignment by depth band.
	BandPools.Reset();

	FQRBiomeBandPool Surface;
	Surface.Biomes = {
		TEXT("BasaltShelf"),
		TEXT("WindPlains"),
		TEXT("MeltlineEdges"),
		TEXT("CraterFloors"),
	};
	BandPools.Add(EQRDepthBand::Surface, Surface);

	FQRBiomeBandPool Mid;
	Mid.Biomes = {
		TEXT("WetBasins"),
		TEXT("ShallowFens"),
		TEXT("ThermalCracks"),
		TEXT("GlassDunes"),
		TEXT("MossFields"),
	};
	BandPools.Add(EQRDepthBand::Mid, Mid);

	FQRBiomeBandPool Deep;
	Deep.Biomes = {
		TEXT("MagneticRidges"),
		TEXT("HighRims"),
		TEXT("ColdBasins"),
		TEXT("CanyonWebs"),
		TEXT("RidgeShadows"),
	};
	BandPools.Add(EQRDepthBand::Deep, Deep);

	// Remnant band uses Deep palette + extra weight on CanyonWebs /
	// CraterWalls; we keep it simple and reuse Deep biomes here.
	FQRBiomeBandPool Remnant;
	Remnant.Biomes = {
		TEXT("CanyonWebs"),
		TEXT("MagneticRidges"),
		TEXT("HighRims"),
	};
	BandPools.Add(EQRDepthBand::Remnant, Remnant);
}


// ─── Top-level Generate ─────────────────────────────────────────────

void UQRWorldGenSubsystem::Generate(int32 InWorldSeed,
	float InWorldMapSizeKm, float InCellSizeMeters, int32 InWorldGenVersion)
{
	// One-shot (editor tools, the seed actor's button, the fallback boot):
	// the staged path run back to back, so both give the same world.
	BeginGenerate(InWorldSeed, InWorldMapSizeKm, InCellSizeMeters, InWorldGenVersion);
	StepGenerate(TNumericLimits<double>::Max());
	FinishGenerate();
}


// Restrict the override to the dev map's centred, pawn-blocking plate.
// A future Landscape, the heightmap exporter and authored maps keep their sizes.
static bool QRUsesDevPlate(UWorld* World)
{
	if (!World || !World->IsGameWorld() ||
		UGameplayStatics::GetCurrentLevelName(World, true) != TEXT("L_DevTest")) return false;
	const AQRGameMode* GM = World->GetAuthGameMode<AQRGameMode>();
	if (!GM || !GM->bAutoBootstrapWorld) return false;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		const UStaticMeshComponent* Floor = It->GetStaticMeshComponent();
		if (!Floor || !Floor->IsQueryCollisionEnabled() || Floor->GetCollisionObjectType() != ECC_WorldStatic ||
			Floor->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block) continue;
		const FBox Box = It->GetComponentsBoundingBox();
		const double Half = QRWorldFootprint::DevKm * 50000.0;
		if (Box.GetSize().Z <= 300 && FMath::Abs(Box.Min.X + Half) < 100 &&
			FMath::Abs(Box.Min.Y + Half) < 100 && FMath::Abs(Box.Max.X - Half) < 100 &&
			FMath::Abs(Box.Max.Y - Half) < 100) return true;
	}
	return false;
}


void UQRWorldGenSubsystem::BeginGenerate(int32 InWorldSeed,
	float InWorldMapSizeKm, float InCellSizeMeters, int32 InWorldGenVersion)
{
	WorldSeed       = InWorldSeed;
	WorldGenVersion = InWorldGenVersion < 0 ? CurrentWorldGenVersion : InWorldGenVersion;
	const bool bFitPlate = InWorldGenVersion < 0 && QRUsesDevPlate(GetWorld());
	WorldMapSizeKm  = QRWorldFootprint::SizeKm(InWorldMapSizeKm, WorldGenVersion, bFitPlate, InWorldGenVersion >= 0);
	CellSizeMeters  = QRWorldFootprint::CellMeters(InCellSizeMeters, WorldMapSizeKm);
	if (bFitPlate)
	{
		UE_LOG(LogTemp, Log, TEXT("[QRWorldGen] Fitted new dev world to %.0f km plate (requested %.0f km)"),
			WorldMapSizeKm, InWorldMapSizeKm);
	}

	GridW = FMath::Max(1, FMath::FloorToInt(WorldMapSizeKm * 1000.0f / CellSizeMeters));
	GridH = GridW;

	// Derive sub-stream seeds via combinatorial scramble — bias-free
	// for our purposes and keeps shareable seeds deterministic.
	BiomeRng.Initialize(  WorldSeed ^ 0xA1B2C3D4);
	POIRng.Initialize(    WorldSeed ^ 0xB2C3D4E5);
	EcologyRng.Initialize(WorldSeed ^ 0xC3D4E5F6);
	FactionRng.Initialize(WorldSeed ^ 0xD4E5F607);
	LootRng.Initialize(   WorldSeed ^ 0xE5F60718);

	// Version 1+: per-layer noise offsets so the seed reshapes the biome
	// map, not just POI placement. UE's Perlin repeats every 256 units,
	// so offsets in [0, 256) reach every distinct region of the field.
	if (WorldGenVersion >= 1)
	{
		// X then Y in separate statements: argument evaluation order is
		// unspecified, so one expression could swap them per compiler.
		auto Off = [this]()
		{
			const float X = BiomeRng.FRandRange(0.0f, 256.0f);
			const float Y = BiomeRng.FRandRange(0.0f, 256.0f);
			return FVector2D(X, Y);
		};
		NoiseOffBand  = Off();
		NoiseOffMacro = Off();
		NoiseOffMicro = Off();
		NoiseOffHab   = Off();
	}
	else
	{
		NoiseOffBand = NoiseOffMacro = NoiseOffMicro = NoiseOffHab = FVector2D::ZeroVector;
	}

	Cells.Reset();
	Cells.SetNum(GridW * GridH);
	POIPlacements.Reset();

	// Nothing may read the grid until FinishGenerate.
	bGenerated   = false;
	bGenerating  = true;
	GenRowCursor = 0;
}


bool UQRWorldGenSubsystem::StepGenerate(double DeadlineSeconds)
{
	if (!bGenerating) return true;
	// At least one row per call, then rows until the deadline.
	do
	{
		if (GenRowCursor >= GridH) break;
		GenerateCellRows(GenRowCursor, GenRowCursor + 1);
		++GenRowCursor;
	}
	while (FPlatformTime::Seconds() < DeadlineSeconds);
	return GenRowCursor >= GridH;
}


void UQRWorldGenSubsystem::FinishGenerate()
{
	if (!bGenerating) return;
	if (GenRowCursor < GridH)
	{
		StepGenerate(TNumericLimits<double>::Max());
	}
	bGenerating = false;

	PlacePOIs();

	bGenerated = true;
	OnWorldGenComplete.Broadcast();

	UE_LOG(LogTemp, Log,
		TEXT("[QRWorldGen] seed=%d version=%d size=%.0fkm grid=%dx%d cells=%d POIs=%d"),
		WorldSeed, WorldGenVersion, WorldMapSizeKm, GridW, GridH,
		Cells.Num(), POIPlacements.Num());
}


float UQRWorldGenSubsystem::GetGenerateFraction() const
{
	if (bGenerating)
	{
		return GridH > 0 ? FMath::Clamp(static_cast<float>(GenRowCursor) / GridH, 0.0f, 1.0f) : 1.0f;
	}
	return bGenerated ? 1.0f : 0.0f;
}


FVector UQRWorldGenSubsystem::GetSurfaceStartXY() const
{
	// Must match the formula AQRGameMode used before this moved here:
	// a seed-derived azimuth on the 0.78-radius ring (Surface band,
	// inside the hazard belt).
	FRandomStream Rng(WorldSeed ^ 0x57A27000);
	const float Az = Rng.FRandRange(0.0f, 2.0f * PI);
	const float RadiusCm = WorldMapSizeKm * 1000.0f * 0.5f * 100.0f * 0.78f;
	return FVector(FMath::Cos(Az) * RadiusCm, FMath::Sin(Az) * RadiusCm, 0.0f);
}


// ─── Cell grid ──────────────────────────────────────────────────────

void UQRWorldGenSubsystem::GenerateCellRows(int32 RowBegin, int32 RowEnd)
{
	const float HalfWorldM    = WorldMapSizeKm * 1000.0f * 0.5f;
	const float PlayableRadM  = HalfWorldM;
	// Scale the hazard belt with map size. A fixed 5 km belt on the 8 km
	// bootstrap map left a 3 km playable core — the Surface and Mid bands
	// were 100% hazard, so wrecks/camps/fauna/caves could never place and
	// New Game produced a nearly empty world.
	const float EffectiveBeltM = FMath::Min(HazardBeltMeters, PlayableRadM * 0.15f);
	const float HazardInnerM  = FMath::Max(0.0f, PlayableRadM - EffectiveBeltM);

	RowBegin = FMath::Max(0, RowBegin);
	RowEnd   = FMath::Min(GridH, RowEnd);
	for (int32 Y = RowBegin; Y < RowEnd; ++Y)
	{
		for (int32 X = 0; X < GridW; ++X)
		{
			const int32 Idx = Y * GridW + X;
			FQRWorldCell& Cell = Cells[Idx];
			Cell.X = X;
			Cell.Y = Y;

			// World position at cell center (origin = world center).
			const float WX = ((X - GridW * 0.5f) + 0.5f) * CellSizeMeters;
			const float WY = ((Y - GridH * 0.5f) + 0.5f) * CellSizeMeters;
			const float DistM = FMath::Sqrt(WX * WX + WY * WY);
			Cell.DistKm = DistM / 1000.0f;

			// Sample macro noise to distort the band boundary so the
			// tier rings aren't perfect circles.
			const bool bV1 = WorldGenVersion >= 1;
			const float MNoise = FMath::PerlinNoise2D(
				FVector2D(WX * MacroNoiseScale, WY * MacroNoiseScale) + NoiseOffBand);
			// v1 scales the wobble to the map: a fixed 4 km swing on a
			// 16 km map (8 km radius) could push a cell two bands over.
			const float DistortM = bV1 ? FMath::Min(4000.0f, HalfWorldM * 0.12f) : 4000.0f;
			const float DistortedDistM = DistM + MNoise * DistortM;
			Cell.DepthBand = DepthBandForDistanceKm(DistortedDistM / 1000.0f);

			// Hazard belt at the outer edge — set BiomeTag to HazardBelt
			// regardless of band so spawning code can skip it cleanly.
			if (DistM >= HazardInnerM)
			{
				Cell.MacroBiome = TEXT("HazardBelt");
				continue;
			}

			// Pick a biome from the band pool using a Voronoi-feeling
			// sample: combine two noise scales so adjacent cells stick
			// together into patches.
			const float V1 = FMath::PerlinNoise2D(FVector2D(
				WX * MacroNoiseScale * 1.7f + 1000.0f,
				WY * MacroNoiseScale * 1.7f - 1000.0f) + NoiseOffMacro);
			const float V2 = FMath::PerlinNoise2D(FVector2D(
				WX * MacroNoiseScale * 3.1f - 2000.0f,
				WY * MacroNoiseScale * 3.1f + 2000.0f) + NoiseOffMacro);
			// v1 stretches the sample: Perlin sums cluster near 0, so the
			// pool-edge biomes (BasaltShelf, CraterFloors, MossFields,
			// RidgeShadows) were rare. PickBiomeForBand clamps.
			const float Sample = (V1 + V2 * 0.5f) * (bV1 ? 1.6f : 1.0f);

			Cell.MacroBiome = PickBiomeForBand(Cell.DepthBand, Sample);

			// Micro overlay sampling.
			const float UNoise = FMath::PerlinNoise2D(
				FVector2D(WX * MicroNoiseScale, WY * MicroNoiseScale) + NoiseOffMicro);
			Cell.MicroBiome = PickMicroOverlay(Cell, UNoise);

			// Habitat flags via thresholded micro noise.
			const float HabSample = FMath::PerlinNoise2D(
				FVector2D(WX * MicroNoiseScale * 2.0f + 5000.0f,
				          WY * MicroNoiseScale * 2.0f - 5000.0f) + NoiseOffHab);
			if (HabSample > 0.45f)
			{
				Cell.HabitatFlags |= static_cast<uint8>(EQRHabitatFlag::Caves);
			}
			if (HabSample < -0.55f)
			{
				Cell.HabitatFlags |= static_cast<uint8>(EQRHabitatFlag::AbandonedStructure);
			}
		}
	}
}


EQRDepthBand UQRWorldGenSubsystem::DepthBandForDistanceKm(float DistKm) const
{
	// Concentric rings — the Concordat sits at center, so deeper
	// (smaller DistKm) means harder tier. Boundaries at quartiles of
	// the playable radius.
	const float HalfWorldKm = WorldMapSizeKm * 0.5f;
	const float Frac = FMath::Clamp(DistKm / HalfWorldKm, 0.0f, 1.0f);
	if (Frac <= 0.15f) return EQRDepthBand::Remnant;
	if (Frac <= 0.40f) return EQRDepthBand::Deep;
	if (Frac <= 0.70f) return EQRDepthBand::Mid;
	return EQRDepthBand::Surface;
}


FName UQRWorldGenSubsystem::PickBiomeForBand(EQRDepthBand Band, float NoiseSample) const
{
	const FQRBiomeBandPool* Pool = BandPools.Find(Band);
	if (!Pool || Pool->Biomes.Num() == 0)
	{
		return TEXT("BasaltShelf");
	}
	// Map noise (-1..1) → index. Adding 1.0 then multiplying by
	// half count keeps the distribution uniform-ish across the pool.
	const int32 N = Pool->Biomes.Num();
	const float Mapped = FMath::Clamp((NoiseSample + 1.0f) * 0.5f, 0.0f, 0.9999f);
	const int32 Idx = FMath::FloorToInt(Mapped * N);
	return Pool->Biomes[Idx];
}


FName UQRWorldGenSubsystem::PickMicroOverlay(const FQRWorldCell& Cell, float NoiseSample) const
{
	// Only thermal/vent biomes get vent-rim micro overlays; ridge
	// biomes get IronBasalt; cold biomes get IceCaves at thresholds.
	// Stricter threshold first, or SteamVents can never be returned.
	if (Cell.MacroBiome == TEXT("ThermalCracks") && NoiseSample > 0.55f) return TEXT("SteamVents");
	if (Cell.MacroBiome == TEXT("ThermalCracks") && NoiseSample > 0.35f) return TEXT("VentRims");
	if (Cell.MacroBiome == TEXT("MagneticRidges") && NoiseSample < -0.30f) return TEXT("IronBasalt");
	if (Cell.MacroBiome == TEXT("ColdBasins")     && NoiseSample > 0.50f) return TEXT("IceCaves");
	if (Cell.MacroBiome == TEXT("WetBasins")      && NoiseSample < -0.40f) return TEXT("ShadowFens");
	return NAME_None;
}


// ─── POI placement ──────────────────────────────────────────────────

void UQRWorldGenSubsystem::PlacePOIs()
{
	// Reusable scratch helpers.
	auto WorldPosForCell = [&](int32 X, int32 Y) -> FVector
	{
		const float WX = ((X - GridW * 0.5f) + 0.5f) * CellSizeMeters * 100.0f;  // m → cm
		const float WY = ((Y - GridH * 0.5f) + 0.5f) * CellSizeMeters * 100.0f;
		return FVector(WX, WY, 0.0f);
	};

	auto MinSpacingOK = [&](const FVector& Loc, float MinDistCm) -> bool
	{
		for (const FQRPOIPlacement& P : POIPlacements)
		{
			if (FVector::DistSquared(P.WorldLocation, Loc) < MinDistCm * MinDistCm)
				return false;
		}
		return true;
	};

	// Spacing against SAME-archetype placements only. The all-placements
	// check made RemnantSites mathematically unplaceable: the capital
	// sits at the origin and the whole Remnant band is within 8 km of
	// it, so every candidate failed and zero remnants ever spawned.
	auto MinSpacingOKSameType = [&](const FVector& Loc, float MinDistCm, FName Type) -> bool
	{
		for (const FQRPOIPlacement& P : POIPlacements)
		{
			if (P.ArchetypeId != Type) continue;
			if (FVector::DistSquared(P.WorldLocation, Loc) < MinDistCm * MinDistCm)
				return false;
		}
		return true;
	};

	// Spacing constants scale with the map so small bootstrap maps can
	// still satisfy them (8 km apart is meaningless on an 8 km map).
	const float MapHalfM = WorldMapSizeKm * 1000.0f * 0.5f;

	auto SampleRandomCellInBand = [&](EQRDepthBand Band, int32 MaxTries,
		FName RequireBiome = NAME_None) -> int32
	{
		for (int32 Try = 0; Try < MaxTries; ++Try)
		{
			const int32 Idx = POIRng.RandRange(0, Cells.Num() - 1);
			const FQRWorldCell& C = Cells[Idx];
			if (C.DepthBand != Band) continue;
			if (C.MacroBiome == TEXT("HazardBelt")) continue;
			if (!RequireBiome.IsNone() && C.MacroBiome != RequireBiome) continue;
			return Idx;
		}
		return INDEX_NONE;
	};

	auto AddPlacement = [&](FName Archetype, const FVector& Loc, float Radius,
		const FQRWorldCell& Cell, FName RequiredTool = NAME_None)
	{
		FQRPOIPlacement P;
		P.ArchetypeId        = Archetype;
		P.WorldLocation      = Loc;
		P.RadiusCm           = Radius;
		P.BiomeTag           = Cell.MacroBiome;
		P.DepthBand          = Cell.DepthBand;
		P.RequiredToolItemId = RequiredTool;
		POIPlacements.Add(P);
	};

	// ── 1. Concordat capital — exact center.
	{
		const FVector Center(0, 0, 0);
		const int32 CenterIdx = (GridH / 2) * GridW + (GridW / 2);
		if (Cells.IsValidIndex(CenterIdx))
		{
			AddPlacement(TEXT("ConcordatCapital"), Center, 2500.0f, Cells[CenterIdx]);
		}
	}

	// Version 1+ measures start safety from the real surface start (the
	// player spawns on the outer ring, not at the capital) and scales
	// every spacing to the map. Version 0 keeps the legacy rules so old
	// saves regenerate the exact same POIs.
	const bool bV1 = WorldGenVersion >= 1;
	const FVector StartXY = GetSurfaceStartXY();
	auto StartSafeOK = [&](const FVector& Loc, float SafeM) -> bool
	{
		const FVector From = bV1 ? StartXY : FVector::ZeroVector;
		return FVector::DistSquared2D(Loc, From) >= FMath::Square(SafeM * 100.0f);
	};
	auto MinSpacingOKPrefix = [&](const FVector& Loc, float MinDistCm, const TCHAR* Prefix) -> bool
	{
		for (const FQRPOIPlacement& P : POIPlacements)
		{
			if (!P.ArchetypeId.ToString().StartsWith(Prefix)) continue;
			if (FVector::DistSquared(P.WorldLocation, Loc) < MinDistCm * MinDistCm)
				return false;
		}
		return true;
	};

	// ── 2. Remnant sites — 4 in the Remnant band. Retry-until-placed
	// (the old 4-sample loop consumed an attempt on every spacing
	// rejection), spaced only against other remnants and scaled to map.
	{
		// v1: spacing fits the Remnant band (inner 15% of the radius) so
		// all four can place; the legacy 40%-of-radius spacing let only
		// one or two fit on a 16 km map.
		const float RemnantSpacingCm = (bV1
			? FMath::Min(8000.0f, MapHalfM * 0.15f * 0.8f)
			: FMath::Min(8000.0f, MapHalfM * 0.4f)) * 100.0f;
		int32 PlacedRemnants = 0;
		for (int32 Try = 0; Try < 200 && PlacedRemnants < 4; ++Try)
		{
			const int32 Idx = SampleRandomCellInBand(EQRDepthBand::Remnant, 200);
			if (Idx == INDEX_NONE) break;
			const FQRWorldCell& C = Cells[Idx];
			const FVector Loc = WorldPosForCell(C.X, C.Y);
			if (!StartSafeOK(Loc, StartSafeRadiusMeters)) continue;
			if (!MinSpacingOKSameType(Loc, RemnantSpacingCm, TEXT("RemnantSite"))) continue;
			AddPlacement(TEXT("RemnantSite"), Loc, 2000.0f, C);
			++PlacedRemnants;
		}
	}

	// ── 3. Faction satellites — ring in Deep band. Same-type spacing:
	// the 4 km all-placements check could never pass vs the capital at
	// origin when the whole Deep band is within ~3 km of it.
	{
		const float SatSpacingCm = FMath::Min(4000.0f, MapHalfM * 0.25f) * 100.0f;
		int32 PlacedSats = 0;
		for (int32 Try = 0; Try < 200 && PlacedSats < 8; ++Try)
		{
			const int32 Idx = SampleRandomCellInBand(EQRDepthBand::Deep, 200);
			if (Idx == INDEX_NONE) break;
			const FQRWorldCell& C = Cells[Idx];
			const FVector Loc = WorldPosForCell(C.X, C.Y);
			if (!MinSpacingOKSameType(Loc, SatSpacingCm, TEXT("FactionSatellite"))) continue;
			AddPlacement(TEXT("FactionSatellite"), Loc, 1500.0f, C);
			++PlacedSats;
		}
	}

	// ── 4. Crash wrecks.
	// Per 2026-06-11 design call: 2 MASSIVE hero crashes (CommandBridge
	// + EngineeringCore — always-accessible, huge POI) plus 6 SMALLER
	// tool-gated wrecks (interior locked behind a cutter / power coupler
	// / decryption-spike item ID). Keeps the world "pretty" -- no
	// wreckage-everywhere scatter -- and concentrates the action at
	// distinct, memorable locations. The small wrecks each set a
	// RequiredToolItemId; the spawner forwards this to the crash
	// actor's loot container interaction.
	struct FCrashEntry
	{
		FName ArchetypeId;
		float RadiusCm;
		FName RequiredToolItemId;   // NAME_None = no tool required
	};
	static const TArray<FCrashEntry> MajorCrashes = {
		{ TEXT("MajorCrash_CommandBridge"),   2400.0f, NAME_None },
		{ TEXT("MajorCrash_EngineeringCore"), 2400.0f, NAME_None },
	};
	static const TArray<FCrashEntry> MinorCrashes = {
		{ TEXT("MinorCrash_Armory"),    900.0f, TEXT("TOL_CUTTING_TORCH")  },
		{ TEXT("MinorCrash_MedBay"),    900.0f, TEXT("TOL_MED_KEY")        },
		{ TEXT("MinorCrash_Galley"),    900.0f, TEXT("TOL_PRY_BAR")        },
		{ TEXT("MinorCrash_Avionics"),  900.0f, TEXT("TOL_DECRYPT_SPIKE")  },
		{ TEXT("MinorCrash_Luggage"),   900.0f, TEXT("TOL_PRY_BAR")        },
		{ TEXT("MinorCrash_PowerCore"), 900.0f, TEXT("TOL_POWER_COUPLER")  },
	};

	// v1 crash rules: retry until placed; spacing only against the same
	// family (hero vs hero, minor vs minor) plus a small all-type
	// clearance; a 300 m keep-out around the surface start. The legacy
	// 6 km all-placement check could never pass on a 16 km map (the
	// capital and satellites blank the whole Surface ring), so the
	// CommandBridge -- the only TOL_MED_KEY source -- never spawned.
	const float ClearanceCm = FMath::Min(1500.0f, MapHalfM * 0.15f) * 100.0f;
	auto PlaceCrashV1 = [&](const FCrashEntry& E, bool bMajor, FRandomStream& Rng) -> bool
	{
		const float FamilyCm = (bMajor
			? FMath::Min(6000.0f, MapHalfM * 0.5f)
			: FMath::Min(2000.0f, MapHalfM * 0.2f)) * 100.0f;
		const TCHAR* Family = bMajor ? TEXT("MajorCrash_") : TEXT("MinorCrash_");
		// A failed random sample must not silently delete a progression
		// wreck. Scan the remaining candidates without consuming more RNG.
		return QRWorldFootprint::PlaceWreck(WorldGenVersion, Cells.Num(),
			[&]() { return Rng.RandRange(0, Cells.Num() - 1); }, [&](int32 Idx)
		{
			const FQRWorldCell& C = Cells[Idx];
			if (C.DepthBand != EQRDepthBand::Surface) return false;
			if (C.MacroBiome == TEXT("HazardBelt")) return false;
			const FVector Loc = WorldPosForCell(C.X, C.Y);
			if (FVector::DistSquared2D(Loc, StartXY) < FMath::Square(QRWorldFootprint::WreckKeepoutCm(WorldGenVersion))) return false;
			if (!MinSpacingOK(Loc, ClearanceCm)) return false;
			if (!MinSpacingOKPrefix(Loc, FamilyCm, Family)) return false;
			AddPlacement(E.ArchetypeId, Loc, E.RadiusCm, C, E.RequiredToolItemId);
			return true;
		});
	};

	if (bV1)
	{
		auto PlaceRequired = [&](const FCrashEntry& E, bool bMajor)
		{
			if (!PlaceCrashV1(E, bMajor, POIRng))
			{
				UE_LOG(LogTemp, Warning, TEXT("[QRWreck] No eligible site for %s (seed %d, v%d)"),
					*E.ArchetypeId.ToString(), WorldSeed, WorldGenVersion);
			}
		};
		for (const FCrashEntry& E : MajorCrashes) PlaceRequired(E, true);
		for (const FCrashEntry& E : MinorCrashes) PlaceRequired(E, false);
	}
	else
	{
		// Legacy (v0) placement, kept bit-for-bit so old saves get the
		// same wrecks back. Single attempt each.
		for (const FCrashEntry& E : MajorCrashes)
		{
			const int32 Idx = SampleRandomCellInBand(EQRDepthBand::Surface, 200);
			if (Idx == INDEX_NONE) break;
			const FQRWorldCell& C = Cells[Idx];
			const FVector Loc = WorldPosForCell(C.X, C.Y);
			if (Loc.SizeSquared() < StartSafeRadiusMeters * StartSafeRadiusMeters * 10000.0f) continue;
			if (!MinSpacingOK(Loc, 6000.0f * 100.0f)) continue;
			AddPlacement(E.ArchetypeId, Loc, E.RadiusCm, C, E.RequiredToolItemId);
		}
		for (const FCrashEntry& E : MinorCrashes)
		{
			const int32 Idx = SampleRandomCellInBand(EQRDepthBand::Surface, 200);
			if (Idx == INDEX_NONE) break;
			const FQRWorldCell& C = Cells[Idx];
			const FVector Loc = WorldPosForCell(C.X, C.Y);
			if (Loc.SizeSquared() < StartSafeRadiusMeters * StartSafeRadiusMeters * 10000.0f) continue;
			if (!MinSpacingOK(Loc, 2000.0f * 100.0f)) continue;
			AddPlacement(E.ArchetypeId, Loc, E.RadiusCm, C, E.RequiredToolItemId);
		}
	}

	// ── 5. Minor POIs — biome-specific filler.
	for (int32 i = 0; i < 20; ++i)
	{
		const int32 Idx = POIRng.RandRange(0, Cells.Num() - 1);
		if (!Cells.IsValidIndex(Idx)) continue;
		const FQRWorldCell& C = Cells[Idx];
		if (C.MacroBiome == TEXT("HazardBelt")) continue;
		const FVector Loc = WorldPosForCell(C.X, C.Y);
		if (!MinSpacingOK(Loc, 800.0f * 100.0f)) continue;

		// Default landmark is the meteor field (its mesh); the old name
		// "SurveyMarker" labelled a crater as a survey marker.
		FName Archetype = TEXT("MeteorImpactField");
		if (C.MacroBiome == TEXT("ThermalCracks"))   Archetype = TEXT("ThermalVentField");
		else if (C.MacroBiome == TEXT("MagneticRidges")) Archetype = TEXT("RazorstoneRidge");
		else if (C.MacroBiome == TEXT("WetBasins"))      Archetype = TEXT("FloodedSinkhole");
		else if (C.MacroBiome == TEXT("ColdBasins"))     Archetype = TEXT("IceTunnel");
		AddPlacement(Archetype, Loc, 500.0f, C);
	}

	// v0 repair (append-only): legacy rules almost never placed the hero
	// crashes, so a v0 world can be missing the CommandBridge -- the only
	// TOL_MED_KEY source -- forever. Place any missing hero with the v1
	// rules from a SEPARATE stream: nothing already placed moves, and
	// PopulateLoot's per-wreck guard scatters it once.
	if (!bV1)
	{
		FRandomStream RepairRng(WorldSeed ^ 0x4E120C4A);
		for (const FCrashEntry& E : MajorCrashes)
		{
			const bool bHave = POIPlacements.ContainsByPredicate(
				[&E](const FQRPOIPlacement& P) { return P.ArchetypeId == E.ArchetypeId; });
			if (!bHave) PlaceCrashV1(E, true, RepairRng);
		}
	}

	// ── 6. Caves (v5). Last, and from a stream of their own: everything
	// above lies where it did before.
	if (WorldGenVersion >= 5)
	{
		static const FName Mouths(TEXT("CaveMouthDeepVein"));
		FRandomStream CaveRng(WorldSeed ^ 0x0CA7E0D1);
		int32 Standing = 0;
		for (int32 N = 0; N < QRCave::Count; ++N)
		{
			const int32 Before = POIPlacements.Num();
			const QRCave::FWant& Want = QRCave::Wanted[N];
			// Rocky country first, then any, then at any distance: a small
			// map has no place 20 km out.
			for (int32 Round = 0, Try = 0; Round < 3; Try = Try + 1 < 3000 ? Try + 1 : 0, Round += Try == 0)
			{
				const int32 Idx = CaveRng.RandRange(0, Cells.Num() - 1);
				if (!Cells.IsValidIndex(Idx)) break;
				const FQRWorldCell& C = Cells[Idx];
				if (C.MacroBiome == TEXT("HazardBelt")) continue;
				const FVector Loc = WorldPosForCell(C.X, C.Y);
				const double Far = FVector::Dist2D(Loc, StartXY) * 0.01;
				if (Far < Want.Near || (Round < 2 && Far > Want.Far)) continue;
				if (Round == 0 && C.MacroBiome != TEXT("CanyonWebs") && C.MacroBiome != TEXT("RidgeShadows")
					&& C.MacroBiome != TEXT("HighRims") && C.MacroBiome != TEXT("ColdBasins")) continue;
				const bool bClear = !POIPlacements.ContainsByPredicate([&](const FQRPOIPlacement& P)
				{
					const double Apart = P.ArchetypeId == Mouths ? QRCave::ApartM : QRCave::ClearM + P.RadiusCm * 0.01;
					return FVector::DistSquared2D(P.WorldLocation, Loc) < FMath::Square(Apart * 100.0);
				});
				if (!bClear) continue;
				AddPlacement(Mouths, Loc, float(QRCave::ReachM * 100.0), C);
				break;
			}
			if (POIPlacements.Num() == Before)
			{
				UE_LOG(LogTemp, Warning, TEXT("[QRWorldGen] no place for cave %d (seed %d, %.0f km)"), N, WorldSeed, WorldMapSizeKm);
				continue;
			}
			// Worlds from before v6 counted only those that found a place.
			POIPlacements.Last().Number = WorldGenVersion >= 6 ? N : Standing;
			++Standing;
		}
	}

	// ── 7. Four more kinds of place (v6), again after everything else.
	if (WorldGenVersion >= 6)
	{
		struct FMore
		{
			FCrashEntry Site;
			double Near, Far;         // metres from the start
			TArray<FName> Country;    // where it would like to lie
			bool bMust;               // in every world, wherever there is room
		};
		static const FName OldCamp(TEXT("AbandonedCamp"));
		static const TArray<FMore> More = {
			{ { TEXT("MinorCrash_RoverBay"),   900.0f, TEXT("TOL_PRY_BAR") }, 1200.0, 4500.0, { TEXT("BasaltShelf"), TEXT("CanyonWebs") }, true },
			{ { TEXT("MinorCrash_CommsRelay"), 900.0f, NAME_None },           1800.0, 6000.0, { TEXT("HighRims"), TEXT("MagneticRidges"), TEXT("RidgeShadows") }, true },
			{ { TEXT("MinorCrash_CryoBank"),   900.0f, TEXT("TOL_PRY_BAR") }, 2500.0, 9000.0, { TEXT("ColdBasins"), TEXT("WetBasins") }, true },
			// A landing party came down before the ship; these go where the
			// ground says somebody once built (EQRHabitatFlag).
			{ { OldCamp, 700.0f, NAME_None },  600.0,  1600.0, {}, true },
			{ { OldCamp, 700.0f, NAME_None }, 1000.0,  3000.0, {}, false },
			{ { OldCamp, 700.0f, NAME_None }, 1800.0,  5000.0, {}, false },
			{ { OldCamp, 700.0f, NAME_None }, 2500.0,  8000.0, {}, false },
			{ { OldCamp, 700.0f, NAME_None }, 4000.0, 14000.0, {}, false },
			{ { OldCamp, 700.0f, NAME_None }, 6000.0, 22000.0, {}, false },
		};
		const double KeepoutM = QRWorldFootprint::WreckKeepoutCm(WorldGenVersion) * 0.01;
		FRandomStream MoreRng(WorldSeed ^ 0x5EE4B1A5);
		for (const FMore& Want : More)
		{
			const FCrashEntry& E = Want.Site;
			bool bPlaced = false;
			// The country it likes, then any, then at any distance, and last
			// for the wrecks also close by.
			for (int32 Round = 0; Round < (Want.bMust ? 4 : 3) && !bPlaced; ++Round)
			for (int32 Try = 0; Try < 3000 && !bPlaced && Cells.Num() > 0; ++Try)
			{
				const FQRWorldCell& C = Cells[MoreRng.RandRange(0, Cells.Num() - 1)];
				if (C.MacroBiome == TEXT("HazardBelt")) continue;
				const FVector Loc = WorldPosForCell(C.X, C.Y);
				const double Metres = FVector::Dist2D(Loc, StartXY) * 0.01;
				if (Metres < (Round == 3 ? KeepoutM : Want.Near) || (Round < 2 && Metres > Want.Far)) continue;
				if (Round == 0 && (E.ArchetypeId == OldCamp
					? !(C.HabitatFlags & static_cast<uint8>(EQRHabitatFlag::AbandonedStructure))
					: !Want.Country.Contains(C.MacroBiome))) continue;
				if (POIPlacements.ContainsByPredicate([&](const FQRPOIPlacement& P)
				{
					const double Apart = P.ArchetypeId == E.ArchetypeId ? 900.0 : 280.0 + P.RadiusCm * 0.01;
					return FVector::DistSquared2D(P.WorldLocation, Loc) < FMath::Square(Apart * 100.0);
				})) continue;
				AddPlacement(E.ArchetypeId, Loc, E.RadiusCm, C, E.RequiredToolItemId);
				bPlaced = true;
			}
			if (!bPlaced && Want.bMust)
				UE_LOG(LogTemp, Warning, TEXT("[QRWorldGen] no place for %s (seed %d, %.0f km)"), *E.ArchetypeId.ToString(), WorldSeed, WorldMapSizeKm);
		}
	}
}


// ─── Lookups ────────────────────────────────────────────────────────

bool UQRWorldGenSubsystem::WorldToCell(FVector WorldPos, int32& OutX, int32& OutY) const
{
	if (!bGenerated || GridW == 0 || GridH == 0) return false;
	const float CellCm = CellSizeMeters * 100.0f;
	const float FX = WorldPos.X / CellCm + GridW * 0.5f;
	const float FY = WorldPos.Y / CellCm + GridH * 0.5f;
	OutX = FMath::FloorToInt(FX);
	OutY = FMath::FloorToInt(FY);
	return (OutX >= 0 && OutX < GridW && OutY >= 0 && OutY < GridH);
}


FQRWorldCell UQRWorldGenSubsystem::GetCellAt(FVector WorldPos) const
{
	int32 X = 0, Y = 0;
	if (WorldToCell(WorldPos, X, Y))
	{
		const int32 Idx = Y * GridW + X;
		if (Cells.IsValidIndex(Idx)) return Cells[Idx];
	}
	return FQRWorldCell();
}


FName UQRWorldGenSubsystem::GetBiomeAt(FVector WorldPos) const
{
	return GetCellAt(WorldPos).MacroBiome;
}


EQRDepthBand UQRWorldGenSubsystem::GetDepthBandAt(FVector WorldPos) const
{
	return GetCellAt(WorldPos).DepthBand;
}


TArray<FQRPOIPlacement> UQRWorldGenSubsystem::GetPOIs(FName Archetype) const
{
	if (Archetype.IsNone()) return POIPlacements;
	TArray<FQRPOIPlacement> Out;
	for (const FQRPOIPlacement& P : POIPlacements)
	{
		if (P.ArchetypeId == Archetype) Out.Add(P);
	}
	return Out;
}


// ─── Minimap texture ────────────────────────────────────────────────

bool UQRWorldGenSubsystem::BuildMinimapPixels(int32 PixelsPerCell,
	TArray<FColor>& OutPixels, int32& OutW, int32& OutH) const
{
	OutPixels.Reset();
	OutW = OutH = 0;
	if (!bGenerated || Cells.Num() == 0) return false;
	PixelsPerCell = FMath::Clamp(PixelsPerCell, 1, 8);

	const int32 W = GridW * PixelsPerCell;
	const int32 H = GridH * PixelsPerCell;
	TArray<FColor>& Pixels = OutPixels;
	Pixels.SetNumUninitialized(W * H);

	const TMap<FName, FColor>& Palette = BiomeColorPalette();
	const FColor Fallback(140, 0, 140);  // magenta on unmapped biome

	for (int32 Y = 0; Y < GridH; ++Y)
	{
		for (int32 X = 0; X < GridW; ++X)
		{
			const FQRWorldCell& Cell = Cells[Y * GridW + X];
			const FColor* Found = Palette.Find(Cell.MacroBiome);
			const FColor Color = Found ? *Found : Fallback;

			// Splat PixelsPerCell × PixelsPerCell pixel block.
			for (int32 dy = 0; dy < PixelsPerCell; ++dy)
			{
				for (int32 dx = 0; dx < PixelsPerCell; ++dx)
				{
					const int32 PX = X * PixelsPerCell + dx;
					const int32 PY = Y * PixelsPerCell + dy;
					Pixels[PY * W + PX] = Color;
				}
			}
		}
	}

	// Overlay POIs as bright dots.
	for (const FQRPOIPlacement& P : POIPlacements)
	{
		int32 PX = FMath::FloorToInt(P.WorldLocation.X / (CellSizeMeters * 100.0f) + GridW * 0.5f) * PixelsPerCell;
		int32 PY = FMath::FloorToInt(P.WorldLocation.Y / (CellSizeMeters * 100.0f) + GridH * 0.5f) * PixelsPerCell;
		FColor Dot = FColor::Yellow;
		if (P.ArchetypeId == TEXT("ConcordatCapital")) Dot = FColor::Red;
		else if (P.ArchetypeId == TEXT("RemnantSite")) Dot = FColor(255, 100, 200);
		else if (P.ArchetypeId == TEXT("FactionSatellite")) Dot = FColor::Orange;
		const int32 R = FMath::Max(1, PixelsPerCell);
		for (int32 dy = -R; dy <= R; ++dy)
		{
			for (int32 dx = -R; dx <= R; ++dx)
			{
				const int32 X = PX + dx, Y = PY + dy;
				if (X >= 0 && X < W && Y >= 0 && Y < H)
				{
					Pixels[Y * W + X] = Dot;
				}
			}
		}
	}

	OutW = W;
	OutH = H;
	return true;
}


UTexture2D* UQRWorldGenSubsystem::BuildMinimapTexture(int32 PixelsPerCell) const
{
	// Runtime-safe: FImageUtils::CreateTexture2D is editor-only (Fatal
	// in a packaged build) and reused the fixed name T_QRMinimap.
	// CreateTransient gets a unique name and raw B8G8R8A8 mip data.
	TArray<FColor> Pixels;
	int32 W = 0, H = 0;
	if (!BuildMinimapPixels(PixelsPerCell, Pixels, W, H)) return nullptr;

	UTexture2D* Tex = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
	if (!Tex || !Tex->GetPlatformData() || Tex->GetPlatformData()->Mips.Num() == 0)
	{
		return nullptr;
	}
	Tex->SRGB = true;
	Tex->Filter = TF_Nearest;
	FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
	void* Data = Mip.BulkData.Lock(LOCK_READ_WRITE);
	if (Data)
	{
		FMemory::Memcpy(Data, Pixels.GetData(), static_cast<SIZE_T>(W) * H * sizeof(FColor));
	}
	Mip.BulkData.Unlock();
	Tex->UpdateResource();
	return Tex;
}
