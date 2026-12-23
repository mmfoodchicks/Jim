#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "QRWorldGenTypes.h"
#include "QRWorldGenSubsystem.generated.h"

class UTexture2D;
class AQRWorldGenSeedActor;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnWorldGenComplete);


/**
 * UWorldSubsystem that owns the per-cell biome grid and POI placement
 * plan produced by the GDD §4 worldgen pipeline.
 *
 * Pipeline (matches GDD §4):
 *   1. Derive 5 RNG streams from WorldSeed (BiomeRng / POIRng /
 *      EcologyRng / FactionRng / LootRng).
 *   2. For every cell in GridW × GridH:
 *        a. Compute world position from cell coords.
 *        b. Compute DistanceToCenter; distort by macro noise.
 *        c. Assign DepthBand based on distorted distance band.
 *        d. Assign MacroBiome by picking from the band pool weighted
 *           by macro-scale noise (Voronoi-feeling but cheap).
 *        e. Layer MicroBiome / Habitat flags from micro-scale noise.
 *   3. Place POIs in canonical order:
 *        Remnant (anchor at center + scatter in Remnant band)
 *        Faction satellites (ring in Deep band)
 *        Major crash wrecks (Surface band, spread)
 *        Minor POIs (any band, biome-restricted)
 *        Micro POIs (filler)
 *   4. Generate a minimap texture for debug / UI.
 *
 * Lookups (GetCellAt / GetBiomeAt / GetDepthBandAt) are O(1) integer
 * grid math, suitable for per-tick query from the scatter actor or
 * any other consumer.
 *
 * The subsystem is created automatically per UWorld; designer drops an
 * AQRWorldGenSeedActor in the level to drive it via a button.
 */
UCLASS(BlueprintType)
class QUIETRIFTENIGMA_API UQRWorldGenSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// ── Tunables (GDD §4 canonical defaults) ──────────────────────

	UPROPERTY(BlueprintReadOnly, Category = "QR|WorldGen")
	int32 WorldSeed = 1337;

	// Worldgen algorithm version. 0 = legacy (pre-2026-12-10: no seeded
	// noise offsets, original POI spacing) so v6-and-older saves rebuild
	// the exact world they were played on. New games use the current
	// version. Saved in FQRGameSaveData::WorldGenVersion.
	// 2 adds the dev crash clearing. Version 0/1 saves keep their floor
	// so previously saved players, buildings and drops are never buried.
	// 3 fits new dev runs to the test plate and protects the pod clearing.
	// 4 adds outer relief and the creek to fitted 8 km sessions.
	// 5 has caves to walk into (AQRCave) instead of marked cave mouths.
	// 6 adds a rover bay, a comms relay, a pod bank and abandoned camps, and
	// every cave keeps its own number when one before it finds no place.
	static constexpr int32 CurrentWorldGenVersion = 6;

	UPROPERTY(BlueprintReadOnly, Category = "QR|WorldGen")
	int32 WorldGenVersion = CurrentWorldGenVersion;

	UPROPERTY(BlueprintReadOnly, Category = "QR|WorldGen")
	float WorldMapSizeKm = 64.0f;

	UPROPERTY(BlueprintReadOnly, Category = "QR|WorldGen")
	float CellSizeMeters = 128.0f;

	UPROPERTY(BlueprintReadOnly, Category = "QR|WorldGen")
	int32 GridW = 0;

	UPROPERTY(BlueprintReadOnly, Category = "QR|WorldGen")
	int32 GridH = 0;

	// Hazard belt width in meters at the outer edge. Cells beyond
	// PlayableRadius - HazardBeltMeters carry an implicit "hazard"
	// flag the scatter system can read.
	UPROPERTY(BlueprintReadOnly, Category = "QR|WorldGen")
	float HazardBeltMeters = 5000.0f;

	// PlayerStart safe radius — no Remnant / faction capital POIs
	// place within this distance of world origin.
	UPROPERTY(BlueprintReadOnly, Category = "QR|WorldGen")
	float StartSafeRadiusMeters = 1500.0f;

	// Macro noise scale (GDD §4 BiomeMacroNoiseScale default 0.00055).
	UPROPERTY(BlueprintReadOnly, Category = "QR|WorldGen")
	float MacroNoiseScale = 0.00055f;

	// Micro noise scale (GDD §4 BiomeMicroNoiseScale default 0.0025).
	UPROPERTY(BlueprintReadOnly, Category = "QR|WorldGen")
	float MicroNoiseScale = 0.0025f;

	// Configurable per-band biome pools. Defaults populated in
	// Initialize() with the GDD §4 canonical lists; designer can
	// override on a per-level basis via the seed actor.
	UPROPERTY(BlueprintReadOnly, Category = "QR|WorldGen")
	TMap<EQRDepthBand, FQRBiomeBandPool> BandPools;

	// Generated data — empty until Generate() runs.
	UPROPERTY(BlueprintReadOnly, Category = "QR|WorldGen|Output")
	TArray<FQRWorldCell> Cells;

	UPROPERTY(BlueprintReadOnly, Category = "QR|WorldGen|Output")
	TArray<FQRPOIPlacement> POIPlacements;

	UPROPERTY(BlueprintReadOnly, Category = "QR|WorldGen|Output")
	bool bGenerated = false;

	// ── Events ────────────────────────────────────────────────────
	UPROPERTY(BlueprintAssignable, Category = "QR|WorldGen|Events")
	FOnWorldGenComplete OnWorldGenComplete;

	// ── API ───────────────────────────────────────────────────────

	// Full pipeline run. Idempotent — call again with a different
	// seed for a new world. Output structs are overwritten.
	// InWorldGenVersion < 0 means CurrentWorldGenVersion. Pass the saved
	// version when rebuilding a loaded world.
	UFUNCTION(BlueprintCallable, Category = "QR|WorldGen")
	void Generate(int32 InWorldSeed,
		float InWorldMapSizeKm = 64.0f,
		float InCellSizeMeters = 128.0f,
		int32 InWorldGenVersion = -1);

	// ── Staged generation (loading-screen world build, 2026-12-11) ──
	// Generate() is exactly BeginGenerate + StepGenerate(no deadline) +
	// FinishGenerate. Grid rows are independent (the noise offsets are
	// drawn in BeginGenerate, POIRng is only used by the POI pass in
	// FinishGenerate), so any split of the rows over frames gives the
	// identical grid and POI plan. bGenerated stays false until
	// FinishGenerate, so nothing reads a half-filled grid.
	void BeginGenerate(int32 InWorldSeed,
		float InWorldMapSizeKm = 64.0f,
		float InCellSizeMeters = 128.0f,
		int32 InWorldGenVersion = -1);

	// Fills grid rows until FPlatformTime::Seconds() >= DeadlineSeconds
	// (at least one row per call). True once every row is done, or when
	// no staged generation is running.
	bool StepGenerate(double DeadlineSeconds);

	// Remaining rows (if any), the POI pass, bGenerated = true and
	// OnWorldGenComplete. No-op unless a BeginGenerate is in progress.
	void FinishGenerate();

	bool IsGenerating() const { return bGenerating; }

	// 0..1 over the grid rows (1 once generated).
	float GetGenerateFraction() const;

	int32 GetGeneratedRowCount() const { return bGenerating ? GenRowCursor : GridH; }

	// Where a fresh player lands on the outer ring (XY only, Z = 0).
	// Derived from WorldSeed + WorldMapSizeKm alone, so it is known
	// before anything spawns. AQRGameMode::ComputeSurfaceStart uses it.
	UFUNCTION(BlueprintPure, Category = "QR|WorldGen")
	FVector GetSurfaceStartXY() const;

	// World-space → grid coordinates. Returns false if the position is
	// outside the playable interior.
	UFUNCTION(BlueprintPure, Category = "QR|WorldGen")
	bool WorldToCell(FVector WorldPos, int32& OutX, int32& OutY) const;

	UFUNCTION(BlueprintPure, Category = "QR|WorldGen")
	FQRWorldCell GetCellAt(FVector WorldPos) const;

	UFUNCTION(BlueprintPure, Category = "QR|WorldGen")
	FName GetBiomeAt(FVector WorldPos) const;

	UFUNCTION(BlueprintPure, Category = "QR|WorldGen")
	EQRDepthBand GetDepthBandAt(FVector WorldPos) const;

	// Returns the POI placements emitted by the last Generate() call,
	// optionally filtered by archetype id (Remnant / ArmoryWreck / …).
	// Empty Archetype matches all.
	UFUNCTION(BlueprintCallable, Category = "QR|WorldGen")
	TArray<FQRPOIPlacement> GetPOIs(FName Archetype = NAME_None) const;

	// Render a top-down minimap texture from the cell grid. Each
	// canonical biome maps to a distinctive color (palette in cpp).
	// Returns nullptr if Generate() hasn't run yet.
	UFUNCTION(BlueprintCallable, Category = "QR|WorldGen")
	UTexture2D* BuildMinimapTexture(int32 PixelsPerCell = 1) const;

	// The minimap as raw pixels (row-major, W × H). False if Generate()
	// hasn't run. The PNG export uses this directly.
	bool BuildMinimapPixels(int32 PixelsPerCell, TArray<FColor>& OutPixels,
		int32& OutW, int32& OutH) const;

	// ── UWorldSubsystem overrides ─────────────────────────────────
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

private:
	FRandomStream BiomeRng;
	FRandomStream POIRng;
	FRandomStream EcologyRng;
	FRandomStream FactionRng;
	FRandomStream LootRng;

	// Per-layer Perlin offsets drawn from BiomeRng (version 1+), so the
	// seed actually changes the biome map. Zero for version 0.
	FVector2D NoiseOffBand  = FVector2D::ZeroVector;
	FVector2D NoiseOffMacro = FVector2D::ZeroVector;
	FVector2D NoiseOffMicro = FVector2D::ZeroVector;
	FVector2D NoiseOffHab   = FVector2D::ZeroVector;

	// Staged generation state (BeginGenerate .. FinishGenerate).
	bool  bGenerating  = false;
	int32 GenRowCursor = 0;

	void PopulateDefaultBandPools();
	// Grid rows [RowBegin, RowEnd). The whole grid is GenerateCellRows(0, GridH).
	void GenerateCellRows(int32 RowBegin, int32 RowEnd);
	void PlacePOIs();

	EQRDepthBand DepthBandForDistanceKm(float DistKm) const;
	FName PickBiomeForBand(EQRDepthBand Band, float NoiseSample) const;
	FName PickMicroOverlay(const FQRWorldCell& Cell, float NoiseSample) const;
};
