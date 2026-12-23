#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRTypes.h"
#include "TimerManager.h"
#include "QRHarvestableBase.generated.h"

class UQRItemDefinition;
class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UCapsuleComponent;

// A yield entry for a harvestable node
USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRHarvestYield
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	int32 MinQuantity = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	int32 MaxQuantity = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "1"))
	float DropChance = 1.0f;

	// Which tool tag is required to harvest this output
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGameplayTag RequiredToolTag;
};

// An alternative body (Codex art, Art/Forest). See BodyVariants.
USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRHarvestBodyVariant
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSoftObjectPtr<UStaticMesh> Mesh;

	// Height this body is scaled to (cm); 0 keeps the actor's TargetHeightCm.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	float TargetHeightCm = 0.0f;

	// Relative pick weight among the imported variants.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	float Weight = 1.0f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHarvested, AQRHarvestableBase*, Node, TArray<FQRHarvestYield>, Yields);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNodeDepleted, AQRHarvestableBase*, Node);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNodeRegrown, AQRHarvestableBase*, Node);

// Base class for all harvestable world objects: trees, rocks, plants, fungi
UCLASS(Abstract, BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRHarvestableBase : public AActor
{
	GENERATED_BODY()

public:
	AQRHarvestableBase();

	// Nearby forest instances already supply their own rendered body.
	UPROPERTY(Replicated)
	float SceneRadiusCm = 0.f;

	// F-key interact trace channel (DefaultEngine.ini: "QRInteract",
	// default Ignore). The walk-through interact sphere blocks only this,
	// so it no longer stops bullets or AI sight lines on Visibility.
	static constexpr ECollisionChannel InteractTraceChannel = ECC_GameTraceChannel1;

	// ── Body ─────────────────────────────────
	// Root at the ground point the spawner traced; the mesh base sits on it.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Harvestable|Body")
	TObjectPtr<USceneComponent> NodeRoot;

	// Blocks only the Visibility channel, so the player's E-trace finds
	// the node while pawns and ground (WorldStatic) traces pass through.
	// Sized from the mesh, capped at 90 cm so it can't wall off bullets
	// or build placement around a big plant.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Harvestable|Body")
	TObjectPtr<USphereComponent> InteractSphere;

	// Visual only (no collision) unless bBlocksPawns.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Harvestable|Body")
	TObjectPtr<UStaticMeshComponent> NodeMesh;

	// Mesh loaded at BeginPlay when NodeMesh has none (designer-set
	// meshes win). Subclasses set it in their constructor.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harvestable|Body")
	TSoftObjectPtr<UStaticMesh> DefaultMesh;

	// Used when DefaultMesh is not in the project yet (the photoreal
	// SM_FLR_* plants before qr_apply_pbr_manifest.py imports them), so
	// the plant stays visible. Subclasses set it to their previous mesh.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harvestable|Body")
	TSoftObjectPtr<UStaticMesh> FallbackMesh;

	// Optional alternative bodies, tried before DefaultMesh while
	// qr.CodexArt is on. Only imported ones count; the host picks one from
	// the actor's ground position (1 m grid), so a plant keeps its look
	// across streaming, and replicates the pick. Designer-set meshes win.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harvestable|Body")
	TArray<FQRHarvestBodyVariant> BodyVariants;

	// bBlocksPawns bodies without a simple collision hull (Codex trees ship
	// without UCX) get a trunk capsule instead. 0 = from the mesh width.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harvestable|Body", meta = (ClampMin = "0"))
	float TrunkRadiusCm = 0.0f;

	// The mesh is uniformly scaled so its height is about this (cm).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harvestable|Body", meta = (ClampMin = "10"))
	float TargetHeightCm = 120.0f;

	// Flat meshes (water planes) have no height to scale by. When > 0 the
	// mesh is scaled so its larger XY size is about this (cm) and the
	// interact sphere sits at the surface (radius 90).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harvestable|Body", meta = (ClampMin = "0"))
	float TargetWidthCm = 0.0f;

	// Lifts the mesh above the traced ground point (water: a few cm so the
	// plane doesn't z-fight the ground).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harvestable|Body")
	float MeshZOffsetCm = 0.0f;

	// Trees and big rocks: the mesh blocks pawns (players / NPCs /
	// wildlife) and Visibility (bullets, sight lines), and affects
	// navigation. Everything else is walk-through.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harvestable|Body")
	bool bBlocksPawns = false;

	// Stump scale while depleted (fraction of the full-grown scale).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harvestable|Body", meta = (ClampMin = "0.05", ClampMax = "1"))
	float DepletedScale = 0.35f;

	// Load DefaultMesh (if no mesh is set), normalise scale to
	// TargetHeightCm and size the interact sphere. BeginPlay calls it.
	UFUNCTION(BlueprintCallable, Category = "Harvestable|Body")
	void ApplyBodyMesh();

	// ── Identity ─────────────────────────────
	// Unique id. A random GUID at BeginPlay unless a spawner stamped a
	// stable key first (AQRResourceStreamer: tile + slot), which is what
	// lets depletion survive streaming and save/load.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvestable")
	FName NodeId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvestable")
	FName SpeciesId;       // e.g. PLT_SmokebarkTree

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvestable")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvestable")
	EQRBiomeType PreferredBiome = EQRBiomeType::Forest;

	// ── Yield ─────────────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvestable")
	TArray<FQRHarvestYield> HarvestYields;

	// How many harvest actions this node supports before depletion
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvestable", meta = (ClampMin = "1"))
	int32 MaxHarvestCharges = 5;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Harvestable")
	int32 RemainingCharges;

	// The part unit a study's yield bonus left over last time (server).
	float StudyCarry = 0.0f;

	// Game-hours before this node regrows (0 = never)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvestable")
	float RegrowthTimeHours = 24.0f;

	// S6-8 passive research: each successful harvest teaches the colony a
	// little. Plants feed Ecology; mineral nodes set Materials.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harvestable|Research")
	EQRResearchFamily HarvestResearchFamily = EQRResearchFamily::Ecology;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harvestable|Research", meta = (ClampMin = "0"))
	float ResearchPointsPerHarvest = 0.5f;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Harvestable")
	float RegrowthTimeRemaining = 0.0f;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_IsDepleted, Category = "Harvestable")
	bool bIsDepleted = false;

	UFUNCTION()
	void OnRep_IsDepleted() { ApplyDepletedVisual(); }   // clients: stump / regrown

	// ── Codex ────────────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvestable")
	EQRCodexDiscoveryState InitialCodexState = EQRCodexDiscoveryState::Undiscovered;

	// ── Events ───────────────────────────────
	UPROPERTY(BlueprintAssignable, Category = "Harvestable|Events")
	FOnHarvested OnHarvested;

	UPROPERTY(BlueprintAssignable, Category = "Harvestable|Events")
	FOnNodeDepleted OnNodeDepleted;

	UPROPERTY(BlueprintAssignable, Category = "Harvestable|Events")
	FOnNodeRegrown OnNodeRegrown;

	// ── Interface ────────────────────────────
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Harvestable")
	TArray<FQRHarvestYield> Harvest(FGameplayTag ToolTag, float EfficiencyMultiplier = 1.0f);

	UFUNCTION(BlueprintPure, Category = "Harvestable")
	bool CanBeHarvested() const { return !bIsDepleted && RemainingCharges > 0; }
	// One ordinary output per crew trip. No rare rolls or personal research.
	bool TakeCrewUnit(int32 Index,class UQRInventoryComponent* Pack);

	// Immediately skip the regrowth timer and restore the node. Useful for cheats/debug.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Harvestable")
	void ForceRegrow();

	// When true an owner (AQRResourceStreamer) clocks regrowth in game
	// hours and calls ForceRegrow; the node sets no real-time timer.
	// Real-time timers ignored time skips (sleep).
	UPROPERTY(BlueprintReadWrite, Category = "Harvestable")
	bool bClockedExternally = false;

	// Restore a remembered state after spawn (streaming / save). Charges
	// <= 0 = depleted (stump).
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Harvestable")
	void RestoreCharges(int32 Charges);

	// ── Physical work (2026-12-18) ───────────
	// Tool swings add work. A tree comes down once its axe work reaches
	// GetWorkToFell() and yields its logs once (every charge it had left,
	// in one batch). Other tool yields (ore under a pick, bark under a
	// blade) give one charge per WorkPerYield hits. Bare-hand gathering (F)
	// is unchanged.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harvestable|Work", meta = (ClampMin = "0"))
	int32 WorkToFell = 0;   // 0 = from the tree's height, 4..9 axe hits

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harvestable|Work", meta = (ClampMin = "1"))
	int32 WorkPerYield = 2;

	UFUNCTION(BlueprintPure, Category = "Harvestable|Work")
	int32 GetWorkToFell() const;

	// Adds work (authority) and returns the running total.
	int32 AddWork(int32 Amount);
	int32 GetWorkDone() const { return WorkDone; }
	void  ResetWork() { WorkDone = 0; }
	void  RestoreWork(int32 Done) { WorkDone = FMath::Max(0, Done); }

	// Authority: bring the tree down, toward Direction (away from the
	// chopper). Returns the one batch of yields and leaves a stump.
	TArray<FQRHarvestYield> Fell(FGameplayTag ToolTag, FVector Direction);

	// Everyone: the trunk tips over and settles, then sinks away.
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_Topple(FVector_NetQuantizeNormal Direction);

	// "Gather" / "Mine" / "Chop" for the interact prompt.
	UFUNCTION(BlueprintPure, Category = "Harvestable")
	virtual FText GetInteractVerb() const;

	UFUNCTION(BlueprintNativeEvent, Category = "Harvestable")
	void OnHarvest(AActor* Harvester);
	virtual void OnHarvest_Implementation(AActor* Harvester) {}

	UFUNCTION(BlueprintNativeEvent, Category = "Harvestable")
	void OnDepleted();
	virtual void OnDepleted_Implementation();

	UFUNCTION(BlueprintNativeEvent, Category = "Harvestable")
	void OnRegrown();
	virtual void OnRegrown_Implementation();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	// Scale/visibility for the current depleted state.
	void ApplyDepletedVisual();

private:
	// An imported BodyVariants mesh (and its height), or null. The host
	// picks; clients follow BodyPick.
	UStaticMesh* PickBodyVariant();

	// The host's BodyVariants pick, 1-based (0 = none). Sent with the spawn.
	UPROPERTY(ReplicatedUsing = OnRep_BodyPick)
	uint8 BodyPick = 0;

	UFUNCTION()
	void OnRep_BodyPick();

	// Created on demand for hull-less blocking bodies (see TrunkRadiusCm).
	UPROPERTY(Transient)
	TObjectPtr<UCapsuleComponent> TrunkCollision;

	FTimerHandle RegrowthTimerHandle;
	void OnRegrowthTimerFired();

	// Full-grown uniform scale and the mesh's unscaled base Z, from
	// ApplyBodyMesh. The stump re-derives its offset from these so the
	// base stays on the ground whatever the mesh pivot.
	float GrownScale = 1.0f;
	float MeshBaseLocalZ = 0.0f;

	// Swing work since the last yield / fell (authority). AQRResourceStreamer
	// remembers it until the node grows back.
	int32 WorkDone = 0;

	// Topple visual: a transient copy of the full-grown body that pivots
	// on its base, lands, then sinks. Cosmetic, never collides.
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> FallingTrunk;
	FTimerHandle ToppleTimer;
	FVector ToppleAxisLocal = FVector::RightVector;
	FVector ToppleBaseOffset = FVector::ZeroVector;
	double  ToppleStart = 0.0;
	bool    bToppleLanded = false;
	void TickTopple();
};
