#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "QRBuildTypes.h"
#include "QRBuildModeComponent.generated.h"

class AActor;
class UStaticMeshComponent;
class UQRInventoryComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnBuildModeEntered);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnBuildModeExited);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBuildPiecePlaced, AActor*, Piece);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBuildPlacementBlocked, FText, Reason);

/**
 * Local preview for the B > Build picker. Cabin plans use grid anchors and
 * physical supports. Other pieces keep their authored socket convention.
 * R rotates, B reopens plans, G cancels. LMB rechecks placement on the
 * host before spawning and charging inventory. Camp equipment exits after
 * placement. Bring back old mesh pivots unless the save marks a cabin anchor.
 *
 * Paying (2026-12-22): the builder's pack first, then the colony depots
 * whose pull radius covers the build site, nearest first
 * (QRBuildSupplyRules.h). A co-op guest's ghost stays local; LMB sends the
 * eye, aim and yaw to the host, which solves the same placement again and
 * checks piece, research, cost and overlap before it spawns anything.
 */
UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QUIETRIFTENIGMA_API UQRBuildModeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRBuildModeComponent();
	// Retain the chosen tab when B returns to the plans during placement.
	int32 PlanFilter=0;
	FText RequestRemoval(AActor* Piece);

	// ── Config ───────────────────────────────
	// Left unset, BeginPlay loads the shipped catalog
	// (/Game/QuietRift/Data/Build/DT_BuildCatalog) -- with no native
	// default, a BP that forgot to assign it had no build menu and a
	// load sent the whole base to "carried forward".
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build")
	TObjectPtr<UDataTable> PieceCatalog;

	// The shipped catalog, loaded on demand (null if the asset is missing).
	static UDataTable* LoadDefaultPieceCatalog();
	const FQRBuildPieceRow* FindPieceRow(FName PieceId) const;
	TArray<FName> GetPieceIds() const;
	static FName CookfireId() { return TEXT("BLD_STATION_COOKFIRE"); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build")
	TObjectPtr<UDataTable> ItemDefinitionTable;

	// Distance from camera to drop ghost when no snap surface is found.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Build",
		meta = (ClampMin = "50", ClampMax = "1000"))
	float PlacementDistance = 350.0f;

	// Search radius for snap-target sockets, centered on the trace hit.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Build",
		meta = (ClampMin = "50", ClampMax = "1000"))
	float SnapSearchRadius = 200.0f;

	// Optional translucent material applied to the ghost. If null, the
	// ghost uses the mesh's authored materials.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Build")
	TObjectPtr<UMaterialInterface> GhostMaterialValid;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Build")
	TObjectPtr<UMaterialInterface> GhostMaterialInvalid;

	// ── State ────────────────────────────────
	UPROPERTY(BlueprintReadOnly, Category = "Build")
	bool bBuildModeActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "Build")
	FName CurrentPieceId;

	UPROPERTY(BlueprintReadOnly, Category = "Build")
	bool bCurrentPlacementValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "Build")
	FText LastBlockerReason;

	UPROPERTY()
	TObjectPtr<AActor> GhostActor = nullptr;

	// ── Events ───────────────────────────────
	UPROPERTY(BlueprintAssignable, Category = "Build|Events")
	FOnBuildModeEntered OnBuildModeEntered;

	UPROPERTY(BlueprintAssignable, Category = "Build|Events")
	FOnBuildModeExited OnBuildModeExited;

	UPROPERTY(BlueprintAssignable, Category = "Build|Events")
	FOnBuildPiecePlaced OnPiecePlaced;

	UPROPERTY(BlueprintAssignable, Category = "Build|Events")
	FOnBuildPlacementBlocked OnPlacementBlocked;

	// ── API ──────────────────────────────────

	// Spawn a placed build piece + UQRBuildPieceTag. With ActorClass set
	// (gameplay pieces: depot, farm plot, weapon rack) that class is
	// spawned and Mesh is ignored; otherwise a generic AActor with a
	// static mesh root. Shared by TryConfirmPlacement (fresh placement,
	// new guid), the save-restore path (existing guid) and the starter
	// village.
	static AActor* SpawnPlacedPiece(UWorld* World, UStaticMesh* Mesh,
		FName PieceId, const FTransform& Xform, const FGuid& Guid,
		UClass* ActorClass = nullptr);

	// Gameplay pieces that work without a catalog row, so a save made
	// before DT_BuildCatalog was reseeded still restores them.
	static FName StorageDepotPieceId() { return FName(TEXT("BLD_STORAGE_DEPOT")); }
	static FName FarmPlotPieceId()     { return FName(TEXT("BLD_FARM_PLOT")); }
	static FName WeaponRackPieceId()   { return FName(TEXT("PLACE_EMERGENCY_WEAPON_RACK")); }

	// The actor class a piece spawns: the row's ActorClass, else the
	// built-in class for the ids above, else null (plain mesh piece).
	static UClass* ResolvePieceClass(const FQRBuildPieceRow* Row, FName PieceId);

	// Per-piece gameplay state for the save (depot contents, farm plot
	// crop). Capture fills Out's state fields; Apply restores them onto a
	// freshly spawned piece. Plain mesh pieces have no state.
	static void CapturePieceState(const AActor* Piece, struct FQRBuildableSaveData& Out);
	static void ApplyPieceState(AActor* Piece, const struct FQRBuildableSaveData& Saved);

	// Respawn every saved build piece. Destroys existing tagged pieces
	// first so loading mid-session doesn't duplicate the base. Returns
	// how many pieces were restored. Catalog resolves PieceId -> mesh.
	// OutUnrestored (optional) receives the entries that could NOT be
	// respawned (missing catalog row / mesh) — the caller must carry
	// them forward into the next save or they are erased forever.
	static int32 RestoreFromSave(UWorld* World, UDataTable* Catalog,
		const TArray<struct FQRBuildableSaveData>& Saved,
		TArray<struct FQRBuildableSaveData>* OutUnrestored = nullptr);

	UFUNCTION(BlueprintCallable, Category = "Build")
	void EnterBuildMode();

	UFUNCTION(BlueprintCallable, Category = "Build")
	void ExitBuildMode();

	UFUNCTION(BlueprintCallable, Category = "Build")
	void SelectPiece(FName PieceId);

	UFUNCTION(BlueprintCallable, Category = "Build")
	void RotateGhost(float DeltaYawDeg);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Build")
	bool TryConfirmPlacement();

	UFUNCTION(BlueprintPure, Category = "Build")
	bool HasMaterialsFor(FName PieceId) const;

	// The picker uses the exact same counts as ghost validation: the
	// builder's pack plus the depots that serve the build site (the ghost
	// when one is out, else where the builder stands).
	int32 CountAvailable(FName ItemId) const;
	int32 CountInPack(FName ItemId) const;
	int32 CountInDepots(FName ItemId) const;

	// "Glassbark Log  4/4  (1 carried + 3 depot)". The depot part is only
	// written when a depot is contributing.
	FString CostLine(const FQRRecipeIngredient& Cost) const;

	// First material the site cannot pay for, as "Missing 2 x Glassbark Log".
	FText MissingMaterialText(FName PieceId) const;

	static bool IsCampPiece(FName PieceId);

	// Guest -> host: place PieceId where this eye, aim and yaw put it.
	UFUNCTION(Server, Reliable)
	void Server_RequestPlace(FName PieceId, FVector Eye, FVector Aim, float Yaw, bool bCrewBuild);

	// Host -> guest: the answer to Server_RequestPlace.
	UFUNCTION(Client, Reliable)
	void Client_PlaceResult(FName PieceId, bool bPlaced, const FText& Reason);

	// Guest -> host: the F press on a piece while in build mode.
	UFUNCTION(Server, Reliable)
	void Server_RequestRemoval(AActor* Piece);

	// Host -> guest: one HUD line.
	UFUNCTION(Client, Reliable)
	void Client_Notice(const FText& Message);

	// Shared with the research screen to list stations by the live catalog gate.
	FName RequiredResearchFor(FName PieceId) const;

	// Research gate (slice 6): the row's RequiredTechNodeId, else the
	// crafting-station spec's node. True when no research component exists
	// (bare dev maps). OutReason names the missing research.
	UFUNCTION(BlueprintPure, Category = "Build")
	bool IsPieceUnlocked(FName PieceId, FText& OutReason) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	float CurrentGhostYaw = 0.0f;
	UPROPERTY(Transient) TMap<FName,FQRBuildPieceRow> FrameRows;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> PreviewTint;
	TWeakObjectPtr<AActor> RemovalTarget;
	double RemovalUntil=0.;
	int32 PreviewState=-1;
	float ReadoutDelay=0.f;
	FString PreviousStatus;
	void Readout(const FQRBuildPieceRow* Row);
	bool IsCreative() const;



	// Update ghost transform every tick: trace from camera, find snap
	// target, position ghost, run validation.
	void UpdateGhost();

	// Search for the closest SOCKET_Snap* on any nearby UQRBuildPieceTag
	// actor. Returns true if a valid snap was found.
	bool FindSnapTransform(const FVector& AroundLocation,
		FVector& OutLocation, FRotator& OutRotation) const;

	// Validate: no overlap with an existing build piece (other than the
	// one we just snapped to). Returns true if placement is allowed.
	bool ValidatePlacement(FName PieceId, const FVector& Location, const FRotator& Rotation,
		UStaticMesh* Mesh, FText& OutReason) const;

	// Where a piece lands for this eye, aim and yaw, and whether the spot
	// is allowed (surface, snap, supports, overlap). Geometry only: no
	// research or cost check. The local ghost and the host's re-check of a
	// guest request both run this.
	bool SolvePlacement(FName PieceId, const FVector& Eye, const FVector& Aim, float Yaw,
		FVector& OutLocation, FRotator& OutRotation, FText& OutReason) const;

	// Authority. Research, cost, spawn, charge and the bookkeeping that
	// follows a new piece. Null with a reason when refused.
	AActor* PlaceSolved(FName PieceId, const FTransform& Pose, bool bCrewBuild, FText& OutReason);

	// Authority. Into the builder's pack, the rest in front of their feet.
	void GiveBack(const TMap<FName,int32>& Refund);

	// Authority. The two-press dismantle.
	FText RemovePiece(AActor* Piece);

	bool HasMaterialsAt(FName PieceId, const FVector& Site) const;
	bool ConsumeMaterials(const TArray<FQRRecipeIngredient>& Cost, const FVector& Site);
	FVector SupplySite() const;
	// Depot storages serving Site, nearest first (cached for the frame).
	const TArray<TWeakObjectPtr<UQRInventoryComponent>>& DepotsFor(const FVector& Site) const;
	mutable TArray<TWeakObjectPtr<UQRInventoryComponent>> DepotCache;
	mutable FVector DepotCacheSite=FVector::ZeroVector;
	mutable uint64 DepotCacheFrame=0;
	void ShowNotice(const FText& Message) const;
	// A guest's request is with the host until this time.
	double PlacePendingUntil=0.;

	void SpawnGhost(UStaticMesh* Mesh);
	void DestroyGhost();
	void UpdateGhostMaterial(bool bValid);

	UQRInventoryComponent* GetOwnerInventory() const;
};
