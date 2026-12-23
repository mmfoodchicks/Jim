#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/StreamableManager.h"
#include "QRMineralNode.h"
#include "QRResourceStreamer.generated.h"

class AQRHarvestableBase;
class UHierarchicalInstancedStaticMeshComponent;
struct FQRChunkDelta;

// One planned spawn inside a tile (plain C++; not reflected).
struct FQRResourceSlot
{
	int32      Slot = 0;
	FVector2D  XY = FVector2D::ZeroVector;
	UClass*    FloraClass = nullptr;      // null = AQRMineralNode of Kind
	EQRNodeKind Kind = EQRNodeKind::Stone;
	int32      Variant = 0;
	float      Yaw = 0.0f;
	TOptional<double> Floor;              // in a cave: its floor here, instead of the ground outside
};

// Remembered state of a node that differs from full-grown.
struct FQRResourceMemory
{
	float  Fraction = 1.0f;       // remaining charges / max
	double RegrowAtHour = -1.0;   // game hour it refills to full; < 0 = no clock yet
	int32  Work = 0;              // strokes since the last yield
};

// Flora classes and node kinds one macro biome grows.
struct FQRResourceRoster
{
	TArray<UClass*> Flora;
	TArray<EQRNodeKind> Nodes;
	bool bMawcapPrime = false;
	// Stands in for one in so many of the plants above (QRPlantRules.h).
	UClass* Rare = nullptr;
	float RareShare = 0.0f;
};

struct FQRResourceLiveTile
{
	TArray<int32> Slots;
	TArray<TWeakObjectPtr<AQRHarvestableBase>> Nodes;
};

/**
 * Keeps gatherable plants and ground nodes (AQRHarvestableBase /
 * AQRMineralNode) around the player, everywhere on the map.
 *
 *  - 250 m tiles in a ring around the player, one generated per 0.2 s,
 *    nearest first; tiles unload one ring further out (hysteresis).
 *  - Each slot is deterministic: hash(tile, WorldSeed) picks the point,
 *    the biome roster (UQRWorldGenSubsystem::GetBiomeAt) picks the class.
 *    A slot whose ground is not real ground (dressing canopy, wreck,
 *    another node, no hit at all) stays empty -- never Z = 0.
 *  - Node ids are stable (tile + slot), so depletion and partial harvests
 *    survive streaming and save/load (FQRChunkDelta, captured by the
 *    GameMode). Regrowth runs in game hours, so sleeping counts.
 *  - A starter cluster sits near the start anchor (wood, stone, fiber,
 *    food, and a fresh pool) whatever biome the start rolled, and minor
 *    POIs add their themed cluster as extra slots of the tile they stand in.
 *  - Wet biomes roll one water pool per tile (AQRWaterSource; brine in the
 *    thermal cracks) on its own random stream, so the other slots don't
 *    shift. Pools never deplete, so they store nothing.
 *
 * Spawned by AQRGameMode::EnsureWorldBootstrapped. Authority only.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRResourceStreamer : public AActor
{
	GENERATED_BODY()

public:
	AQRResourceStreamer();

	UPROPERTY(EditAnywhere, Category = "QR|Resources", meta = (ClampMin = "50"))
	float TileSizeM = 250.0f;

	UPROPERTY(EditAnywhere, Category = "QR|Resources", meta = (ClampMin = "1", ClampMax = "4"))
	int32 RingRadiusTiles = 2;

	UPROPERTY(EditAnywhere, Category = "QR|Resources", meta = (ClampMin = "0.02"))
	float TileGenInterval = 0.2f;

	UPROPERTY(EditAnywhere, Category = "QR|Resources", meta = (ClampMin = "0", ClampMax = "64"))
	int32 FloraPerTile = 12;

	UPROPERTY(EditAnywhere, Category = "QR|Resources", meta = (ClampMin = "0", ClampMax = "64"))
	int32 NodesPerTile = 7;

	// Fallen sticks + loose stones per tile (the primitive tier's stock),
	// on their own random stream so they shift no other slot.
	UPROPERTY(EditAnywhere, Category = "QR|Resources", meta = (ClampMin = "0", ClampMax = "64"))
	int32 ForagePerTile = 14;

	UPROPERTY(EditAnywhere, Category = "QR|Resources", meta = (ClampMin = "0", ClampMax = "80"))
	float MaxSlopeDeg = 35.0f;

	// Water pools are flat 3.5 m planes: steeper ground buries one side
	// (at 10 degrees a side sits ~30 cm under the ground).
	UPROPERTY(EditAnywhere, Category = "QR|Resources", meta = (ClampMin = "0", ClampMax = "20"))
	float MaxWaterSlopeDeg = 4.0f;

	// Save glue, called by AQRGameMode (documented module-boundary
	// exception: the streamer is a game-module actor).
	void CaptureChunkDeltas(TArray<FQRChunkDelta>& Out);
	void ApplyChunkDeltas(const TArray<FQRChunkDelta>& In);

	// Destroy every live node; optionally forget depletion (new world).
	UFUNCTION(BlueprintCallable, Category = "QR|Resources")
	void ResetAll(bool bForgetDepletion);

	UFUNCTION(BlueprintPure, Category = "QR|Resources")
	int32 GetLiveNodeCount() const;
	// The plants, ores and pools around this spot have been put down.
	bool IsLiveAt(const FVector& Spot) const { return LiveTiles.Contains(TileAt(Spot)); }

	// Loading-screen world build (AQRGameMode stage Flora). Tick idles
	// while the build runs; the build primes the ring around the play
	// spot (latching the start anchor first, so the starter cluster is
	// in it) and fills it tile by tile under its frame budget.
	void  PrimeAround(const FVector& Center);
	// Fills the nearest pending tile. False when nothing was pending.
	bool  GenerateNextPendingTile();
	int32 GetPendingTileCount() const { return PendingTiles.Num(); }

	virtual void Tick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleWorldGenComplete();

	TMap<FName, FQRResourceRoster> Rosters;

	void BuildRosters();
	void PreloadMeshes();
	void RefreshWorldInfo();

	FIntPoint TileAt(const FVector& P) const;
	float TileCm() const { return TileSizeM * 100.0f; }
	double NowGameHours() const;

	void RefreshRing(const TArray<FIntPoint>& Centers);
	void BuildTileSlots(const FIntPoint& Tile, TArray<FQRResourceSlot>& Out) const;
	void GenerateTile(const FIntPoint& Tile);
	void UnloadTile(const FIntPoint& Tile);
	AQRHarvestableBase* SpawnSlot(const FIntPoint& Tile, const FQRResourceSlot& S, double Now);
	bool TraceGround(const FVector2D& XY, FVector& OutLoc, float MaxSlope) const;
	void SyncMemory(const FIntVector& Key, AQRHarvestableBase* Node, double Now);
	void SyncAllLive(double Now);
	void TickRegrowth();

	TMap<FIntVector, FQRResourceMemory> Memory;   // (tile x, tile y, slot)
	TMap<FIntPoint, FQRResourceLiveTile> LiveTiles;
	TArray<FIntPoint> PendingTiles;
	FIntPoint CenterTile;
	// The tiles players stand in (deduplicated, host first, four at most).
	TArray<FIntPoint> RingCenters;
	void GatherViewers(TArray<FVector>& Out) const;
	float GenCooldown = 0.0f;

	// [QRBoot]: the first tile fill (it flushes the mesh preload) is timed.
	bool bBootFirstTileLogged = false;
	float RegrowCooldown = 0.0f;

	struct FForestNode
	{
		TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent> Batch;
		TWeakObjectPtr<AQRHarvestableBase> Node;
		FTransform Original;
		int32 Index = INDEX_NONE;
		bool bReduced = false;
		void Reduce(bool bEmpty);
	};
	TMap<FIntVector,FForestNode> ForestNodes;
	float ForestCooldown = 0.f;
	void RefreshForestNodes(const TArray<FVector>& Viewers);
	void ClearForestNodes();

	int32 WorldSeed = 0;
	bool bHaveStart = false;
	FVector2D StartXY = FVector2D::ZeroVector;

	TSharedPtr<FStreamableHandle> PreloadHandle;
};
