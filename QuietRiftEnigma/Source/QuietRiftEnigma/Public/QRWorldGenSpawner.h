#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/StreamableManager.h"
#include "Math/RandomStream.h"
#include "QRWorldGenTypes.h"
#include "QRWorldGenSpawner.generated.h"

class AQRRemnantSite;
class AQRCrashSiteActor;
class AQRCaveEntrance;
class AQRMinorPOIActor;
class AQRNPCActor;
class AQRWildlifeActor;
class AActor;
class UQRFaunaSpawnRule;
class UQRWorldGenSubsystem;
struct FQRFaunaEntry;

// One planned worldgen animal. SpawnFauna plans every placement in one pass
// (traces + one class load per species); in a game world they are then
// spawned a batch per frame. Not reflected: the class is kept alive by
// AQRWorldGenSpawner::PendingFaunaClasses.
struct FQRPendingFaunaSpawn
{
	UClass* Cls      = nullptr;
	FVector Location = FVector::ZeroVector;
	float   Yaw      = 0.0f;
	int32   HerdId   = 0;
	int32   HerdMember = 0;
};

/**
 * Consumes UQRWorldGenSubsystem's output and physically spawns every
 * world entity the GDD §4 pipeline asks for:
 *
 *   • Concordat capital (1 at world origin)
 *   • Remnant sites (one per RemnantSite POI, kind cycled across
 *     SignalSpire / PowerCore / DataArchive / ResonanceChamber)
 *   • Faction satellites (NPC actors with FactionComponent)
 *   • Crash-site wrecks (one per archetype POI, loot scattered as
 *     AQRWorldItem actors per CrashLootTemplates)
 *   • Cave entrances (per cell with Caves habitat flag, sparsified)
 *   • Wildlife — biome-aware density via FaunaRulesPerBiome
 *
 * Designer drops one in any level alongside AQRWorldGenSeedActor.
 * After Generate has run on the seed actor, click SpawnAll on the
 * spawner. Re-running clears prior spawns first (idempotent).
 *
 * Spawning is deterministic given the worldgen seed: same WorldSeed
 * = same set of actors at the same positions = shareable worlds.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWorldGenSpawner : public AActor
{
	GENERATED_BODY()

public:
	AQRWorldGenSpawner();

	// ── Actor class assignments (BP-overridable) ──────────────────

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner|Remnants")
	TSubclassOf<AQRRemnantSite> RemnantSiteClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner|Wrecks")
	TSubclassOf<AQRCrashSiteActor> CrashSiteClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner|Caves")
	TSubclassOf<AQRCaveEntrance> CaveEntranceClass;

	// Minor POI landmarks (Razorstone Ridge, Thermal Vent Field, ...).
	// Their gatherable clusters come from AQRResourceStreamer.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner|POI")
	TSubclassOf<AQRMinorPOIActor> MinorPOIClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner|Factions")
	TSubclassOf<AActor> ConcordatCapitalClass;

	// Each FactionSatellite POI placement becomes one of these. Default
	// is AQRFactionCamp (population/military/leadership sim that grows
	// + raids autonomously). Designer can swap to a simpler NPC class
	// for non-strategic camps.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner|Factions")
	TSubclassOf<AActor> FactionSatelliteClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner|Fauna")
	TSubclassOf<AQRWildlifeActor> WildlifeFallbackClass;

	// ── Data ──────────────────────────────────────────────────────

	// Biome tag → fauna rules data asset. Worldgen iterates cells,
	// looks up rules per biome, scatters wildlife by density.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner|Fauna")
	TMap<FName, TObjectPtr<UQRFaunaSpawnRule>> FaunaRulesPerBiome;

	// Archetype id → hardcoded crash-site loot template. Constructor
	// pre-fills the 7 canonical wreck archetypes; designer can
	// override per-project / per-level.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner|Wrecks")
	TMap<FName, FQRCrashLootTemplate> CrashLootTemplates;

	// Optional POI archetype DataTable (rows of FQRPOIArchetypeRow).
	// When set, overrides the hardcoded archetype-id → ActorClass map
	// and the corresponding LootTemplate per archetype. Lets designers
	// add new archetypes (caves variants, faction lookouts, etc.)
	// without recompiling C++.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner|Archetypes")
	TObjectPtr<class UDataTable> POIArchetypeTable;

	// ── Tunables ──────────────────────────────────────────────────

	// Approximate animals per square kilometer per biome. Multiplied
	// by the biome's rule SpawnDensityMultiplier.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner|Fauna",
		meta = (ClampMin = "0", ClampMax = "200"))
	float FaunaPerKm2Base = 6.0f;

	// Hard cap on the animals one SpawnFauna pass places, after the budget
	// is scaled to the level's real ground. Nothing streams wildlife: 6/km²
	// over a 64 km landscape would be ~24,600 live skinned characters.
	// 2000 sits above the default 16 km world on full ground (1,536), so
	// it only bites on the 64 km option; L_DevTest's 8 km floor gets ~384.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner|Fauna",
		meta = (ClampMin = "0", ClampMax = "20000"))
	int32 MaxFaunaPerPopulate = 2000;

	// In a game world the planned animals spawn this many per frame (timer)
	// instead of all inside the GameMode's BeginPlay. Editor-world runs
	// (the CallInEditor buttons) still spawn everything at once.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner|Fauna",
		meta = (ClampMin = "1", ClampMax = "500"))
	int32 FaunaSpawnsPerFrame = 24;

	// The rule for a worldgen biome (aliases resolved, rule assets loaded on
	// first use), or null. AQRFaunaStreamer reads the rosters through this.
	const UQRFaunaSpawnRule* FindFaunaRule(FName Biome);

	// True while a time-sliced fauna pass still has animals to spawn.
	bool IsFaunaSpawnPending() const { return FaunaSpawnCursor < PendingFauna.Num(); }

	// 1 cave entrance per N cells that carry the Caves habitat flag.
	// Higher = sparser. Default 50 keeps caves rare-feeling.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner|Caves",
		meta = (ClampMin = "1", ClampMax = "500"))
	int32 OneCavePerNFlaggedCells = 50;

	// ── API ───────────────────────────────────────────────────────

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "QR|Spawner")
	void SpawnAll();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "QR|Spawner")
	void ClearAll();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "QR|Spawner|Sections")
	void SpawnPOIsOnly();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "QR|Spawner|Sections")
	void SpawnFaunaOnly();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "QR|Spawner|Sections")
	void SpawnCavesOnly();

	// ── Remnant escalation ────────────────────────────────────────
	// Rift-family tech node ids that bump every spawned RemnantSite
	// to the next wake state when unlocked by UQRResearchComponent.
	// Order matters — first id unlocks Stirring, second Active, etc.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner|Remnants")
	TArray<FName> RiftTechNodeProgression;

	// Force-set every live AQRRemnantSite to the same wake state.
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "QR|Spawner|Remnants")
	void BumpAllRemnantsToState(EQRRemnantWakeState NewState);

	// Re-derive every site's wake state from the research tree (highest
	// unlocked RiftTechNodeProgression entry wins; nothing unlocked =
	// unchanged). Called at the end of SpawnAll, on each unlock, and by
	// the GameMode after a save's research is applied.
	UFUNCTION(BlueprintCallable, Category = "QR|Spawner|Remnants")
	void RefreshRemnantWakeFromResearch();

	// ── Staged spawn (loading-screen world build, 2026-12-11) ─────
	// SpawnAll() runs these back to back; AQRGameMode's world-build
	// pipeline runs them under a per-frame time budget instead. Same
	// order, same RNG streams -> the same actors in the same places:
	//   BeginStagedSpawn, StepPOIs*, BeginFaunaPlan, StepFaunaPlan*,
	//   BeginCaves, StepCaves*, FinishStagedSpawn; then StepFaunaSpawn*
	//   drains the planned animals (or HandOffFaunaToTimer).
	// Step* functions work until FPlatformTime::Seconds() >= the deadline
	// (at least one unit per call) and return true when their part is done.
	void  BeginStagedSpawn();
	bool  StepPOIs(double DeadlineSeconds);
	float GetPOIFraction() const;

	void  BeginFaunaPlan();
	// Plans only: never arms the per-frame timer (SpawnFauna does that).
	bool  StepFaunaPlan(double DeadlineSeconds);
	float GetFaunaPlanFraction() const;

	void  BeginCaves();
	bool  StepCaves(double DeadlineSeconds);
	float GetCaveFraction() const;

	// Remnant wake refresh + summary log. Caves still unvisited (a timed-
	// out build) are skipped with a Warning.
	void  FinishStagedSpawn();

	// Pipeline-driven fauna drain (instead of FaunaSpawnsPerFrame on a
	// timer). True once the planned queue is empty.
	bool  StepFaunaSpawn(double DeadlineSeconds);
	float GetFaunaSpawnFraction() const;
	int32 GetPlannedFaunaCount() const { return PendingFauna.Num(); }
	int32 GetSpawnedFaunaCursor() const { return FaunaSpawnCursor; }

	// Build timeout: the rest of the queue drains on this spawner's own
	// next-tick timer (still incremental) after the reveal.
	void  HandOffFaunaToTimer();

	// Async-loads every species class the FR_<Biome> rules name, so the
	// fauna plan's class resolve doesn't hitch on LoadSynchronous. Started
	// early (stage Prepare); the plan waits for it with a cap.
	void  BeginFaunaClassPreload();
	bool  IsFaunaClassPreloadDone() const;
	float GetFaunaClassPreloadProgress() const;

	// A level-placed spawner with bSpawnOnBeginPlay defers to a running
	// world build; BeginStagedSpawn clears it.
	bool  IsAwaitingWorldBuild() const { return bAwaitingWorldBuild; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void HandleTechUnlocked(FName TechNodeId);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner")
	bool bSpawnOnBeginPlay = false;

private:
	// All spawned actors tracked here so ClearAll() can destroy them.
	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<AActor>> SpawnedActors;

public:
	// True once this spawner has populated the world THIS session. A
	// level-saved spawner starts false every PIE run (bSpawnOnBeginPlay
	// defaults false), which used to make the GameMode's "spawner
	// pre-existing" check skip population entirely.
	// A time-sliced fauna pass still queued counts too (its animals are
	// on their way), so a second bootstrap can't re-run SpawnAll over it.
	bool HasPopulated() const { return SpawnedActors.Num() > 0 || IsFaunaSpawnPending(); }

	int32 GetSpawnedActorCount() const { return SpawnedActors.Num(); }

private:

	void PopulateDefaultCrashTemplates();

	void SpawnPOIs();
	// One POI placement (the body of the old SpawnPOIs loop).
	void SpawnOnePOI(const FQRPOIPlacement& P, const UQRWorldGenSubsystem* Sub);
	// The Concordat garrison camp beside the capital (after every POI).
	void SpawnConcordatGarrison();
	// The posts round it (AQRCapitalOutpost), last of all: ids follow the order.
	void SpawnCapitalPosts(const UQRWorldGenSubsystem& Sub);
	void SpawnFauna();
	// Fills an empty FaunaRulesPerBiome from the FR_<Biome> assets
	// (with aliases for biomes that have no rule of their own).
	void EnsureFaunaRulesLoaded(const class UQRWorldGenSubsystem* Sub);
	void SpawnCaves();

	// ── Time-sliced fauna (2026-12-11 New Survival hang) ──────────
	// Planned placements, spawned FaunaSpawnsPerFrame at a time.
	TArray<FQRPendingFaunaSpawn> PendingFauna;
	int32  FaunaSpawnCursor     = 0;
	int32  FaunaPlacedThisPass  = 0;
	int32  FaunaBatchesThisPass = 0;
	double FaunaPassStartSeconds = 0.0;
	FTimerHandle FaunaSpawnTimer;

	// Keeps the species classes of the planned placements alive between
	// frames (a Blueprint class with no instance yet could be collected).
	UPROPERTY(Transient)
	TArray<TObjectPtr<UClass>> PendingFaunaClasses;

	// ── Staged-spawn cursors (BeginStagedSpawn / Begin* reset them) ──
	bool  bAwaitingWorldBuild = false;
	bool  bPOIPassActive      = false;
	int32 POICursor           = 0;
	int32 RemnantCycleIdx     = 0;

	bool  bCavePassActive = false;
	int32 CaveCursor      = 0;
	int32 CaveSinceLast   = 0;
	FRandomStream CaveRng;

	// Fauna plan state (was SpawnFauna's locals; same draw order).
	bool  bFaunaPlanActive  = false;
	FRandomStream FaunaPlanRng;
	TArray<FIntPoint> FaunaGroundSquares;
	int32 FaunaProbeCursor  = 0;
	int32 FaunaPlanTotal    = -1;   // -1 until the ground probe is done
	int32 FaunaPlanned      = 0;
	int32 FaunaAttempts     = 0;
	int32 FaunaNoGround     = 0;
	int32 FaunaMaxAttempts  = 0;
	// One class resolve per species, misses included. Loaded classes are
	// also held by PendingFaunaClasses (UPROPERTY), so they can't be GC'd.
	TMap<FSoftObjectPath, UClass*> FaunaClassCache;
	UClass* ResolveFaunaClass(const FQRFaunaEntry& Entry);

	TSharedPtr<FStreamableHandle> FaunaClassPreloadHandle;

	// Spawns up to MaxCount planned animals from the cursor; returns how
	// many placements it consumed.
	int32 SpawnPendingFauna(int32 MaxCount);
	// Timer callback: one batch, then re-arms for the next frame.
	void TickFaunaSpawn();
	void FinishFaunaPass();
	void CancelPendingFauna();

	// Helpers
	AActor* SpawnAt(UClass* Cls, const FVector& Loc, const FRotator& Rot);
	// SpawnActorDeferred + configure + FinishSpawning, so fields BeginPlay
	// reads (a remnant's Kind) are set in time.
	AActor* SpawnAtDeferred(UClass* Cls, const FVector& Loc, const FRotator& Rot,
		TFunctionRef<void(AActor*)> ConfigureBeforeBeginPlay);
	bool    TraceSurface(const FVector& XY, FHitResult& Hit) const;
	bool    TraceGround(const FVector& XY, FVector& OutHit) const;
	int32   ResolveFaunaSpawnCount(const class UQRWorldGenSubsystem* Sub) const;
};
