#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/TimerHandle.h"
#include "QRWorldGenTypes.h"
#include "QRCrashSiteActor.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class USphereComponent;
class AQRWorldItem;

/**
 * Hardcoded crash-site wreck — one of seven canonical archetypes
 * (ArmoryWreck / MedBayWreck / GalleyWreck / EngineeringWreck /
 * AvionicsWreck / LuggageWreck / PowerModuleWreck). The wreck mesh
 * decorates the site; items from the loot template scatter as
 * individual AQRWorldItem actors around the wreck so the player
 * sees physical debris instead of a "search container" prompt.
 *
 * "Hardcoded" means the loot CATEGORY is fixed per archetype
 * (ArmoryWreck always yields weapon/ammo, never food). Per-instance
 * quantities + chance rolls vary against a deterministic seed so
 * the same WorldSeed produces the same wreck loot every time.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRCrashSiteActor : public AActor
{
	GENERATED_BODY()

public:
	AQRCrashSiteActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|CrashSite")
	TObjectPtr<USphereComponent> ProximitySphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|CrashSite")
	TObjectPtr<UStaticMeshComponent> WreckMesh;

	// Archetype id (ArmoryWreck / MedBayWreck / …). Set by spawner.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|CrashSite")
	FName ArchetypeId;

	// Player-readable name for HUD prompts.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|CrashSite")
	FText DisplayName;

	// Width (cm) of the loot band outside the visible wreck.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|CrashSite",
		meta = (ClampMin = "100", ClampMax = "3000"))
	float ScatterRadiusCm = 600.0f;

	// World-item actor class used when scattering loot — typically
	// AQRWorldItem. Designer can swap to a subclass with custom mesh.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "QR|CrashSite")
	TSubclassOf<AQRWorldItem> WorldItemClass;

	// Tool-gated entry. When non-None, the player needs that item id in
	// their inventory before PopulateLoot will scatter the interior
	// loot. Set by the spawner from FQRPOIPlacement::RequiredToolItemId.
	// Major hero crashes leave this NAME_None (always-accessible);
	// smaller wrecks gate behind cutters/keys/pry bars.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|CrashSite")
	FName RequiredToolItemId;

	// True after the player has interacted with the right tool and the
	// interior loot has been populated. Set by UnlockWithTool.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|CrashSite")
	bool bUnlocked = false;

	// Attempt to unlock this site using whatever's in the actor's
	// inventory. Returns true if RequiredToolItemId is NAME_None (no
	// gate) or the actor's inventory holds the required item. The
	// successful unlock is one-shot -- subsequent calls just return
	// true so re-entering the radius doesn't re-scatter loot. On the
	// FIRST successful unlock, the stashed PendingLootTemplate (set by
	// the worldgen spawner for tool-gated sites) scatters its loot.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "QR|CrashSite")
	bool TryUnlockWithInventory(class UQRInventoryComponent* Inventory);

	// Loot held back until unlock. The spawner stashes the archetype's
	// template + deterministic seed here for locked sites and retrying
	// failed ground placement on open sites.
	UPROPERTY()
	FQRCrashLootTemplate PendingLootTemplate;

	UPROPERTY()
	int32 PendingLootSeed = 0;

	UPROPERTY()
	bool bHasPendingLoot = false;

	// Restore lock state from the save in either direction without
	// scattering again. RestoreWorldItems owns the actual saved drops.
	void RearmIfNotLooted();

	// Populate this wreck by scattering AQRWorldItem actors for each
	// loot template entry that passes its SpawnChance roll. Quantities
	// roll in [MinQty, MaxQty]. Each spawned actor sits on the ground
	// via downward line trace. Idempotent — calling again clears prior
	// scattered loot first.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "QR|CrashSite")
	void PopulateLoot(const FQRCrashLootTemplate& Template, int32 Seed);

	// Wipe scattered loot actors (used on regen).
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "QR|CrashSite")
	void ClearScatteredLoot();

	// Deterministic per-wreck id (archetype + placement), the key this
	// wreck's scatter is recorded under in UQRLootedRegistry.
	FGuid GetWreckGuid() const;

	// Swap WreckMesh to the SM_POI_* asset matching ArchetypeId (Armory,
	// MedBay, Galley, ...). Called by the worldgen spawner right after it
	// stamps ArchetypeId — BeginPlay runs too early for that. Without
	// this (and the ctor default) every wreck was an INVISIBLE sphere:
	// no code path ever assigned a mesh asset.
	UFUNCTION(BlueprintCallable, Category = "QR|CrashSite")
	void ApplyArchetypeVisual();
	void SetWreckVisual(UStaticMesh* Mesh);
	// Hero wrecks: the explorable salvage section. MinorCrash_Galley:
	// Codex's Ring B set (Galley Three to Whitebox) replaces the fragment
	// when imported and the terrain pad is flat.
	void TryAddMajorSection();
	bool HasMajorSection() const { return bSectionBuilt; }
	bool HasRingB() const { return bSectionBuilt && SectionKind == 3; }

	// The locked rooms of this wreck (QRWreckRules.h). Server, once the hull
	// is what it will be; tries again by itself while the ground is not there.
	void FurnishRooms();

	// What the maps call this kind of wreck.
	static FText NameOf(FName Archetype);
	// How far the hull reaches from the middle.
	double HullCm() const { return HullRadiusCm(); }
	FText GetSiteName() const { return DisplayName.IsEmpty() ? NameOf(ArchetypeId) : DisplayName; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	// 0 = original hull, 1 = command deck, 2 = machine hall, 3 = Ring B.
	UPROPERTY(ReplicatedUsing=OnRep_SectionKind)
	uint8 SectionKind = 0;

	UFUNCTION()
	void OnRep_SectionKind();

	void BuildRingB();

	// Ring B footprint radius (cm, from the site centre); loot rings outside it.
	float AssemblyRadiusCm = 0.0f;

	bool bSectionBuilt = false;

	// How far out the hull reaches from the middle of the site, cm.
	double HullRadiusCm() const;

	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<AActor>> ScatteredLoot;

	TArray<TWeakObjectPtr<class AQRWreckHatch>> Rooms;
	FTimerHandle RoomTimer;
	int32 RoomTries = 0;
};
