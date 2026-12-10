#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRCraftingBench.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UQRCraftingComponent;

// One crafting station type (slice 6). Mirrors STATION_PIECES in
// Tools/EditorScripts/qr_seed_data_tables.py, which puts these ids in
// DT_BuildCatalog; this C++ copy lets saves restore benches and lets the
// build gate work before the catalog is reseeded.
struct FQRStationSpec
{
	FName        PieceId;            // build catalog row id
	FName        StationTag;         // "Station.Sawbench"
	FString      DisplayName;
	FString      MeshPath;           // object path of the bench mesh
	FName        RequiredTechNodeId; // research that allows building it
};

/**
 * Crafting workbench — placeable in level, interactable via F. Hosts a
 * UQRCraftingComponent that drives the actual queue, and a static mesh
 * for visuals. The character's interact path on the client opens the
 * crafting widget bound to this bench's component; the server side of
 * Server_Interact has no extra work to do because the widget queues
 * recipes through the component which RPCs internally.
 *
 * One class serves every crafting station (slice 6): StationPieceId picks
 * the station tag, name and mesh from GetStationSpecs(). The crafting
 * component loads DT_Recipes itself and lists only this station's
 * recipes. A level-placed bench with no id is a Camp Workbench.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRCraftingBench : public AActor
{
	GENERATED_BODY()

public:
	AQRCraftingBench();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Bench")
	TObjectPtr<USphereComponent> InteractSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Bench")
	TObjectPtr<UStaticMeshComponent> MeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Bench")
	TObjectPtr<UQRCraftingComponent> Crafting;

	// Bench-local storage: haulers deliver ingredients here and the
	// crafting component counts/consumes from it alongside the player's
	// pocket. Without it the bench had no inventory at all and hauler
	// deliveries had nowhere to land.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Crafting Bench")
	TObjectPtr<class UQRInventoryComponent> Storage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Bench")
	FText DisplayName;

	// Which station this bench is (a catalog piece id, e.g.
	// BLD_STATION_SAWBENCH). Stamped by the build system before
	// FinishSpawning; replicated so clients configure the same mesh/tag.
	// Empty on a level-placed bench = Camp Workbench.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_StationPieceId, Category = "QR|Bench")
	FName StationPieceId;

	// Set station tag, display name and (if none is authored) mesh.
	void ConfigureStation(FName PieceId);

	static const TArray<FQRStationSpec>& GetStationSpecs();
	static const FQRStationSpec* FindStationSpec(FName PieceId);

	static FName CampWorkbenchPieceId() { return FName(TEXT("BLD_STATION_CAMP_WORKBENCH")); }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnRep_StationPieceId();
};
