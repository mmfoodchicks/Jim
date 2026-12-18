#pragma once

#include "CoreMinimal.h"
#include "QRHarvestableBase.h"
#include "QRMineralNode.generated.h"

// What a ground node is made of. Decides its yields, mesh, size and
// regrowth. Brine pools are a water source and arrive with the water /
// canteen feature, not here.
UENUM(BlueprintType)
enum class EQRNodeKind : uint8
{
	Stone       UMETA(DisplayName = "Stone Outcrop"),
	Razorstone  UMETA(DisplayName = "Razorstone"),
	ClearGrit   UMETA(DisplayName = "Clear Grit Bed"),
	Fluxstone   UMETA(DisplayName = "Fluxstone"),
	Magnet      UMETA(DisplayName = "Magnetite Vein"),
	Sunwire     UMETA(DisplayName = "Sunwire Vein"),
	Frostspark  UMETA(DisplayName = "Frostspark Cluster"),
	Darkglass   UMETA(DisplayName = "Darkglass Spire"),
	Scrap       UMETA(DisplayName = "Scrap Heap"),
	TarSeep     UMETA(DisplayName = "Tar Seep"),
	BrineCrust  UMETA(DisplayName = "Brine Crust"),
	Vitrified   UMETA(DisplayName = "Vitrified Glass"),
	Fiber       UMETA(DisplayName = "Fiber Grass"),
	// Forage litter (2026-12-11): the primitive tier's raw stock. Small,
	// walk-through, picked up by hand. Appended so saved values stay put.
	Sticks      UMETA(DisplayName = "Fallen Sticks"),
	Pebbles     UMETA(DisplayName = "Loose Stones"),
};

/**
 * Gatherable ground resource: rock, ore vein, scrap, tar, fiber grass.
 * Every MAT_ input the recipes ask for that isn't a plant comes from one
 * of these. Bare hands get a little; the right tool (usually a pickaxe)
 * gets the real yield.
 *
 * Kind and Variant must be set before BeginPlay (deferred spawn), which
 * fills yields, mesh and charges from them. Level-placed nodes: set Kind
 * in the details panel. Turn bAutoConfigure off to hand-author yields.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRMineralNode : public AQRHarvestableBase
{
	GENERATED_BODY()

public:
	AQRMineralNode();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	bool bStarterShard = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Mineral")
	EQRNodeKind Kind = EQRNodeKind::Stone;

	// Picks the mesh variant and a +/-15% size jitter.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Mineral")
	int32 Variant = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mineral")
	bool bAutoConfigure = true;

	// Fill yields / mesh / charges / regrowth / name from Kind + Variant.
	UFUNCTION(BlueprintCallable, Category = "Mineral")
	void ConfigureFromKind();

	// Every mesh a kind can use (the resource streamer preloads them).
	static void GetKindMeshPaths(EQRNodeKind InKind, TArray<FSoftObjectPath>& Out);

	// Codex pickup bodies for a kind (Art/Forest Shelf01 / Shelf04), tried
	// before the kind mesh while qr.CodexArt is on. Heights before jitter.
	static void GetKindBodyVariants(EQRNodeKind InKind, TArray<FQRHarvestBodyVariant>& Out);

	virtual FText GetInteractVerb() const override;

protected:
	virtual void BeginPlay() override;
};
