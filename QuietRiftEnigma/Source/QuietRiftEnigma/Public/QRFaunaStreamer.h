#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Wildlife/QRFaunaCells.h"
#include "QRFaunaStreamer.generated.h"

class AQRWildlifeBase;
class AQRWorldGenSpawner;
class UQRWorldGenSubsystem;
struct FStreamableHandle;

// One hunted territory slot, as the save keeps it. Only slots that have
// lost animals are stored.
struct FQRFaunaCellRecord
{
	int32  X = 0;
	int32  Y = 0;
	uint8  Slot = 0;
	uint8  Lost = 0;
	double AtHour = 0.0;   // game hour the recovery clock last moved
	uint8  Taken = 0;      // of the slot's elite; gone for good
};

struct FQRFaunaLiveGroup
{
	UClass* Cls = nullptr;
	FVector Anchor = FVector::ZeroVector;
	int32   HerdId = 0;
	int32   Size = 0;
	int32   Queued = 0;
	bool    bFarLastSweep = false;
	bool    bElite = false;
	TArray<TWeakObjectPtr<AQRWildlifeBase>> Members;
};

struct FQRFaunaQueued
{
	FIntVector Key = FIntVector::ZeroValue;
	int32 Member = 0;
};

struct FQRFaunaViewer
{
	FVector At = FVector::ZeroVector;
	FVector Eye = FVector::ZeroVector;
	FVector Facing = FVector::ForwardVector;
};

/**
 * Keeps wildlife around every player on the whole map.
 *
 *  - The map is cut into territories (three worldgen cells a side). Each
 *    has three slots; what a slot holds comes from the world seed, the
 *    cell and the biome's UQRFaunaSpawnRule, so the same valley holds the
 *    same herd every visit (QRFaunaCells.h).
 *  - Groups appear whole, out of sight, in a ring around any player, and
 *    leave when calm, unhurt, wild, far from everyone and unwatched.
 *  - Herds stand at water around dawn and dusk and near caves at night
 *    where the cell has them; hunters settle toward the nearest herd.
 *  - A slot remembers animals killed or tamed out of it and gets one
 *    back every RecoverHoursPerHead game hours.
 *  - Cost: a hard cap on live animals, a few spawns per frame, and only
 *    its own lists are walked. Nothing here scans all actors.
 *
 * Replaces AQRWorldGenSpawner's one-shot fill in game worlds while
 * qr.FaunaStream is 1. Authority only.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRFaunaStreamer : public AActor
{
	GENERATED_BODY()

public:
	AQRFaunaStreamer();

	// qr.FaunaStream: 1 = stream (default), 0 = the old one-shot fill.
	static bool IsEnabled();
	static AQRFaunaStreamer* Find(const UWorld* World);
	static AQRFaunaStreamer* Ensure(UWorld* World);

	// Save glue. Restore may run before the world is generated.
	static void Capture(UWorld* World, TArray<FQRFaunaCellRecord>& Out);
	static void Restore(UWorld* World, const TArray<FQRFaunaCellRecord>& In);

	// Animals per km2 before the biome rule's own multiplier.
	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "0"))
	float FaunaPerKm2 = 14.0f;

	// Never more streamed animals alive than this.
	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "0"))
	int32 MaxLive = 90;

	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "1", ClampMax = "16"))
	int32 SpawnsPerFrame = 2;

	// Groups are set up once their anchor is this near a player...
	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "100"))
	float AppearRangeM = 520.0f;

	// ...and may leave beyond this (hysteresis). Watched animals wait
	// until FarRangeM.
	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "150"))
	float LeaveRangeM = 720.0f;

	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "200"))
	float FarRangeM = 1000.0f;

	// Nothing appears nearer than this, seen or not.
	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "0"))
	float TooCloseM = 120.0f;

	// Inside this range a group only appears behind terrain or a player's back.
	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "0"))
	float SightRangeM = 260.0f;

	// Game hours for one lost animal to be replaced.
	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "0"))
	float RecoverHoursPerHead = 36.0f;

	UFUNCTION(BlueprintCallable, Category = "QR|Fauna")
	void ResetAll(bool bForgetHunting);

	UFUNCTION(BlueprintPure, Category = "QR|Fauna")
	int32 GetLiveCount() const { return LiveAnimals; }

	// An animal somebody feeds but has not tamed, outside any herd: should
	// they give up on it, it leaves like the rest once nobody is near.
	void Mind(AQRWildlifeBase* Animal);

	virtual void Tick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleWorldGenComplete();

	struct FRolled
	{
		QRFaunaCells::FGroup Group;
		UClass* Cls = nullptr;
		FVector Anchor = FVector::ZeroVector;
		bool    bPredator = false;
		bool    bElite = false;
	};

	float  CellCm() const;
	double NowHours() const;
	FIntPoint CellAt(const FVector& P) const;
	void   GatherViewers(TArray<FQRFaunaViewer>& Out) const;
	double NearestViewer(const TArray<FQRFaunaViewer>& Viewers, const FVector& P) const;
	bool   InFrontOfAnyone(const TArray<FQRFaunaViewer>& Viewers, const FVector& P, double Within) const;
	bool   SeenByAnyone(const TArray<FQRFaunaViewer>& Viewers, const FVector& P) const;

	bool   RollSlot(const FIntPoint& Cell, int32 Slot, bool bNight, FRolled& Out);
	// bTooEarly: the ground it depends on has not streamed in yet.
	FVector PlaceGroup(const FIntPoint& Cell, int32 Slot, const FRolled& R, bool bNight, double HourOfDay, bool& bTooEarly);
	bool   TryGroup(const FIntPoint& Cell, int32 Slot, const TArray<FQRFaunaViewer>& Viewers, bool bPriming);
	void   RefreshCells(const TArray<FQRFaunaViewer>& Viewers, bool bPriming);
	void   Sweep(const TArray<FQRFaunaViewer>& Viewers);
	void   CountLosses();
	bool   SpawnQueued(const FQRFaunaQueued& Q, const TArray<FQRFaunaViewer>& Viewers, bool bPriming);
	bool   FindGround(const FVector& XY, FHitResult& Hit) const;
	UClass* ResolveClass(const struct FQRFaunaEntry& Entry);
	void   Warm(UClass* Cls);

	TWeakObjectPtr<AQRWorldGenSpawner> RuleSource;
	TWeakObjectPtr<UQRWorldGenSubsystem> WorldGen;
	int32 KnownSeed = 0;
	bool  bSeedKnown = false;
	bool  bWasNight = false;

	TMap<FIntVector, FQRFaunaLiveGroup> Live;        // (cell x, cell y, slot)
	TMap<FIntVector, QRFaunaCells::FCellMemory> Memory;
	TMap<FIntPoint, uint8> Cells;                    // slots already settled, as bits
	TArray<TWeakObjectPtr<AQRWildlifeBase>> Strays;  // see Mind
	TArray<FQRFaunaQueued> Queue;
	int32 LiveAnimals = 0;

	TMap<FSoftObjectPath, UClass*> ClassCache;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UClass>> HeldClasses;
	TArray<TSharedPtr<FStreamableHandle>> WarmHandles;

	float RefreshCooldown = 0.0f;
	float SweepCooldown = 0.0f;
	float RuleSearchCooldown = 0.0f;
};
