#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRTypes.h"
#include "QRFarmPlotActor.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UQRWeatherComponent;
class UQRItemInstance;
class AQRCharacter;
struct FQRPlotHygieneSaveData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCropHarvested, FName, ItemId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCropMutated,   FName, MutatedCultivarId);


/**
 * One tile of cultivated soil. Master GDD §14 — Earth crops have to be
 * babysat past the planet's mutagenic pressure, and the cross-
 * contamination equation
 *
 *   CrossContamExposure =
 *     ToxicSoil + InfectedWater + SporeLoad + FarmerCrossContamScore
 *
 * (UQRMath::CrossContamExposure) is the pressure on the bed. It
 * accumulates: the crop answers to the MEAN pressure over its grow cycle
 * (QRCropRules.h). At half CropMutationThreshold the row reads
 * Contaminated; at the threshold when growth completes the cultivar
 * mutates -- its yield becomes the mutant item (FOD_POTATO_MUTATED for
 * the potato, else MUT_<original> if the item table has one). Only crops
 * with a mutant cultivar are vulnerable; native crops are not.
 *
 * Where the four terms come from:
 *   ToxicSoil   the worldgen biome under the bed, less wood-ash liming
 *   InfectedWater  the pool, creek or brine in reach (raw water), halved
 *               by Water Safety research, zero while carried clean water lasts
 *   SporeLoad   mutated beds within SporePressureRadiusCm
 *   FarmerCrossContamScore  the hands of the last farmer to tend it
 *
 * F on a bed reports all of this to the player; a safe canteen in hand
 * waters it, a Wood Ash Bag in hand limes it. The depot panel lists every
 * bed and holds the burn order.
 *
 * What grows stands on the bed in rows, on every machine, built from the
 * replicated state below: bare soil, sprouts, young, grown, ripe with the
 * crop lying at its foot. A contaminated row droops and has gaps, a mutated
 * one is crooked, overgrown and the wrong colour.
 *
 * Drop in the world via worldgen / build mode and call Plant() with a
 * seed item id. AQRGameMode advances every plot via GameHoursElapsed.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRFarmPlotActor : public AActor
{
	GENERATED_BODY()

public:
	AQRFarmPlotActor();

	// ── Configuration ───────────────────────────────────────────
	// Game-hours from Plant() to Harvestable. Tuned per seed in BP.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Farm",
		meta = (ClampMin = "1", ClampMax = "240"))
	float GrowthHours = 72.0f;

	// Default yield item id when no seed is supplied (designer fallback).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Farm")
	FName DefaultYieldItemId;

	// Exposure threshold above which the cultivar mutates each growth
	// tick (rolled once when growth completes; pressure read live).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Farm",
		meta = (ClampMin = "1", ClampMax = "20"))
	float CropMutationThreshold = 4.0f;

	// ── Environmental pressure (UQRMath::CrossContamExposure inputs) ─
	// 0 = clean Earth-grade soil; 1+ = mineral-toxic ground. Rewritten
	// from the biome and the liming each survey (RefreshSurroundings).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "QR|Farm|Pressure",
		meta = (ClampMin = "0", ClampMax = "5"))
	float ToxicSoil = 0.0f;

	// Rewritten from the water in reach each survey.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "QR|Farm|Pressure",
		meta = (ClampMin = "0", ClampMax = "5"))
	float InfectedWater = 0.0f;

	// How far a farmer carries water to the bed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Farm",
		meta = (ClampMin = "500", ClampMax = "20000"))
	float WaterReachCm = 6000.0f;

	// Live spore pressure from nearby Mutated plots (auto-updated each
	// growth tick by polling the world).
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Farm|Pressure")
	float SporeLoad = 0.0f;

	// Per-farmer hygiene score (the colonist tending this plot tracks
	// CrossContamScore; the plot reads the last care visit). 0 is clean,
	// rises with handling contaminated crops without washing.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "QR|Farm|Pressure",
		meta = (ClampMin = "0", ClampMax = "5"))
	float FarmerCrossContamScore = 0.0f;

	// Spore-spread radius — Mutated plots inside this push SporeLoad on
	// this plot every tick.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Farm",
		meta = (ClampMin = "100", ClampMax = "10000"))
	float SporePressureRadiusCm = 1500.0f;

	// ── State ───────────────────────────────────────────────────
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Crop, Category = "QR|Farm|State")
	FName PlantedSeedId;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Crop, Category = "QR|Farm|State")
	FName CurrentYieldItemId;

	// Share of this crop that storms have taken, 0 .. QRWeather::WorstCropLoss.
	// A roof over the bed keeps them off.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Crop, Category = "QR|Farm|State")
	float StormLoss = 0.0f;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Crop, Category = "QR|Farm|State")
	float GrowthProgressHours = 0.0f;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Crop, Category = "QR|Farm|State")
	EQREarthCropBaseState BaseState = EQREarthCropBaseState::Stable;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Crop, Category = "QR|Farm|State")
	bool bHarvestable = false;

	// Nobody knows yet what this crop does to people. Ripe, it gives one
	// piece and the answer; until then it dusts the beds around it.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Farm|State")
	bool bTrial = false;

	UPROPERTY(BlueprintAssignable, Category = "QR|Farm|Events")
	FOnCropHarvested OnCropHarvested;

	UPROPERTY(BlueprintAssignable, Category = "QR|Farm|Events")
	FOnCropMutated   OnCropMutated;

	// ── API ─────────────────────────────────────────────────────
	// Start a fresh grow cycle. SeedId becomes both PlantedSeedId and
	// CurrentYieldItemId (mutation may later branch the yield).
	UFUNCTION(BlueprintCallable, Category = "QR|Farm")
	void Plant(FName SeedId);

	UFUNCTION(BlueprintCallable, Category = "QR|Farm")
	void Harvest();

	// Advance the grow cycle by N game-hours. Pulls SporeLoad from
	// nearby Mutated plots, rolls a mutation check at completion.
	UFUNCTION(BlueprintCallable, Category = "QR|Farm")
	void TickGameHours(float DeltaGameHours);

	// ── Contamination (server) ──────────────────────────────────
	// The four terms as they stand now, and their mean over this cycle.
	float PressureNow() const;
	float MeanPressure() const;
	// True for a crop that has a mutant cultivar in the item table.
	bool IsVulnerable() const;
	bool AtRisk() const { return BaseState != EQREarthCropBaseState::Stable; }
	bool SoilIsToxic() const { return RawSoil > 0.0f; }
	bool IsLimed() const { return LimeHoursLeft > 0.0f; }
	bool DrawsRawWater() const { return InfectedWater > 0.0f; }
	// What is left to pick after the storms, as a share of a full harvest.
	float YieldShare() const { return FMath::Clamp(1.0f - StormLoss, 0.0f, 1.0f); }

	// A farmer in reach tended the bed: it remembers the dirtier hands.
	void NoteCareVisit(float FarmerScore);

	// The burn order: destroy the standing crop and re-sow the clean seed.
	// The only way back from Mutated; also clears a Contaminated row.
	void BurnAndReplant();
	// Sow a different crop (the caller has paid the seed).
	void Resow(FName SeedId);
	static bool CanSow(FName Food);
	// Would this food be sown as a trial?
	static bool IsUnproven(const UObject* WorldContext, FName Food);
	// What was sown, for whoever sowed it.
	FString SownLine() const;
	// Hours from seed to ripe for what stands here.
	float CycleHours() const;
	// Pieces in a ripe bed, for hands that would lift Full of a plain crop.
	float Pieces(float Full) const;
	// Wood ash: a week of relief on toxic ground. False if it would do nothing.
	bool Lime();
	// Clean water the player carried here. Returns the mL used.
	int32 PourCleanWater(int32 AvailableML);

	// One line for a prompt or a list, and the full reasons with what to do.
	FString StatusLine() const;
	FString RiskReport() const;
	// Prompt text for whoever draws the interaction prompt.
	FText GetInteractVerb(const UQRItemInstance* Held) const;
	FText GetPromptName() const;
	// F on the bed: water it, lime it, or read it. Server.
	void UseBy(AQRCharacter* Player);

	// Save v16. The crop itself is saved with the build piece; this is the
	// contamination state beside it, matched by location.
	static void CaptureAll(UWorld* World, TArray<FQRPlotHygieneSaveData>& Out);
	static void ApplyAll(UWorld* World, const TArray<FQRPlotHygieneSaveData>& Saved);

	static FName WoodAshId() { return FName(TEXT("MAT_WOOD_ASH_BAG")); }
	// The Earth crop of the starter bed and the cultivar it turns into.
	// Defined in the .cpp: qr_import_datatables.py reads world sources there.
	static FName PotatoId();
	static FName MutantPotatoId();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> PlotMesh;

	// The rows, and the ripe crop lying beside them. No collision.
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UInstancedStaticMeshComponent> Plants;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UInstancedStaticMeshComponent> Produce;

	UFUNCTION()
	void OnRep_Crop();
	// Rebuilds the rows if they no longer match the state; three compares
	// when they do.
	void ShowCrop();
	FName ShownCrop;
	uint8 ShownStage = 0;   // QRCrop::Stage, Bare
	uint8 ShownGaps = 0;    // tenths of the plants beaten down
	uint8 ShownState = 0;

	// Walk the world for Mutated plots inside SporePressureRadiusCm and
	// sum their contribution into SporeLoad.
	void RecomputeSporeLoad();

	// Re-read the biome, the water in reach, the research and the spores.
	// Every quarter game hour, not every frame.
	void RefreshSurroundings();
	float SurveyClock = 1.0f;
	// The storm hours of this step, on what is out in the open.
	void TakeWeather();
	float Overhead = 0.0f;   // QRSky::Cover, read with the surroundings

	FName MutantId() const;
	bool IsThirsty() const;
	// The trial is ripe: everybody learns what the food does.
	void SettleTrial();
	bool bDropAfter = false;   // it was poison: not sown again
	mutable FName CachedMutantFor;
	mutable FName CachedMutant;

	// Biome toxicity before liming, and the worldgen biome it came from.
	UPROPERTY(Replicated) float RawSoil = 0.0f;
	UPROPERTY(Replicated) FName SoilBiome;
	UPROPERTY(Replicated) float LimeHoursLeft = 0.0f;
	// QRCrop::Water of the last source in reach. Kept when the streamed
	// pool unloads: the bed has not moved and neither has the water.
	UPROPERTY(Replicated) uint8 WaterKind = 0;
	UPROPERTY(Replicated) bool bWaterTreated = false;
	UPROPERTY(Replicated) float CleanWaterHoursLeft = 0.0f;
	// Pressure x hours and hours over this grow cycle.
	UPROPERTY(Replicated) float ExposureSum = 0.0f;
	UPROPERTY(Replicated) float ExposureHours = 0.0f;
};
