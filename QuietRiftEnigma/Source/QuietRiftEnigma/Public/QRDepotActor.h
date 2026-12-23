#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRDepotRules.h"
#include "QRDepotActor.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UQRInventoryComponent;
class UQRItemDefinition;


/**
 * A storage depot, Master GDD 9 and 21: the colony's goods lie in depots
 * and nowhere else. Benches and building draw from every depot whose
 * PullRadius covers them, whatever its kind; porters (UQRHaulerComponent)
 * bring what is out of reach. The kind says what a depot is for: new goods
 * are carried to the nearest one made for them, else to a general store.
 * Players store and take by hand in the depot's own panel.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRDepotActor : public AActor
{
	GENERATED_BODY()

public:
	AQRDepotActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Depot")
	TObjectPtr<USphereComponent> InteractSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Depot")
	TObjectPtr<UStaticMeshComponent> DepotMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Depot")
	TObjectPtr<UQRInventoryComponent> Storage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Depot")
	FText DisplayName;

	// QRDepot::Kind. The player names it in the depot's panel; a guest's
	// copy takes its name from it.
	UPROPERTY(ReplicatedUsing = OnRep_DepotKind, BlueprintReadOnly, Category = "QR|Depot")
	uint8 DepotKind = 0;

	QRDepot::Kind GetKind() const { return QRDepot::Kind(DepotKind); }
	// The number behind the name an order or a directive uses, -1 = none.
	static int32 KindNamed(FName Id);
	// Server only.
	void SetKind(QRDepot::Kind Kind);

	// The store a thing belongs in, and how well it lies in this one
	// (QRDepot::Fit: 2 its own store, 1 may stay, 0 the wrong one).
	static QRDepot::Kind HomeOf(const UQRItemDefinition* Def);
	// Axes, picks and knives: the crew leaves them where the load goes.
	static bool IsCrewTool(const UQRItemDefinition* Def);
	int32 FitOf(const UQRItemDefinition* Def) const;
	// What still goes in. Whoever asks about many things adds it up once.
	struct FRoom { float Kg = 0.0f, Litres = 0.0f; };
	FRoom RoomLeft() const;
	bool HasRoomFor(const UQRItemDefinition* Def) const { return HasRoomFor(Def, RoomLeft()); }
	bool HasRoomFor(const UQRItemDefinition* Def, const FRoom& Left) const;
	// People bring things here. Not to a drying rack: what hangs there is no
	// ration and no bench can use it. The porters hang food up on a round of
	// their own (UQRHaulerComponent::PlanRack).
	bool TakesDeliveries() const { return PullRadiusCm > 0.0f; }
	// Where a stack is carried: the nearest store made for it, else the
	// nearest general one, else any that still has room. Rooms go with Depots.
	static AQRDepotActor* StoreFor(const TArray<AQRDepotActor*>& Depots, const UQRItemDefinition* Def, const FVector& From,
		const TArray<FRoom>* Rooms = nullptr);
	// Every depot within a distance of a place, nearest first.
	static TArray<AQRDepotActor*> Within(const UObject* WorldContext, const FVector& Place, float RadiusCm);

	// Stations within this radius (cm) can pull from the depot
	// without an extra hauler trip.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Depot",
		meta = (ClampMin = "100", ClampMax = "5000"))
	float PullRadiusCm = 2500.0f;

	// Higher = preferred when multiple depots are in range. Lets
	// designers stage materials closer to specific stations.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Depot")
	int32 PullPriority = 0;

	// Optional tag list — if set, the depot only services stations whose
	// StationTag is in this list. Empty = services any station in range.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Depot")
	TArray<FName> ServicedStationTags;

	// Listed in the colony actor index while in play.
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// The colony stockpile reach rule (QRBuildSupplyRules.h): the storage
	// of every depot whose own pull radius covers Site, nearest first.
	// Build mode pays from these after the builder's pack, and benches
	// craft from them after the crafter's pack and the bench's own storage.
	static void StoragesServing(const UWorld* World, const FVector& Site,
		TArray<UQRInventoryComponent*>& Out);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	// What it was called before it got a kind ("Colony Stores").
	UPROPERTY(Transient) FText GivenName;

	UFUNCTION() void OnRep_DepotKind();
};


/**
 * One declared material demand from a crafting station: "I need 5
 * RAW_METAL_INGOT before I can finish my queue." Hauler AI consumes
 * these to know what to fetch.
 *
 * Set by UQRCraftingComponent when a recipe queue stalls on an
 * ingredient; cleared as items are delivered.
 */
USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRStationDemand
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FName ItemId;
	UPROPERTY(BlueprintReadOnly) int32 Quantity = 0;
	UPROPERTY(BlueprintReadOnly) FName RequestingStationTag;
	UPROPERTY(BlueprintReadOnly) FVector RequestingLocation = FVector::ZeroVector;
};
