#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRTypes.h"
#include "QRInventoryComponent.h"
#include "QRWorldItem.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UQRItemDefinition;
class UQRItemInstance;

/**
 * Pickupable item in the world. Spawned by:
 *   - UQRHotbarComponent::DropInstance (the drop button)
 *   - Authored Blueprints / level placement (loose loot)
 *   - Loot tables that scatter physical items
 *
 * Pickup runs through AQRCharacter's existing interaction trace: when the
 * player presses interact while this actor is the focused target, the
 * character's Server_Interact looks for AQRWorldItem and calls TryPickup
 * (same pattern as the dialogue / loot container auto-handlers).
 *
 * The instance data is intentionally minimal — ItemId + Quantity — so the
 * actor can replicate cheaply without sending the full UQRItemInstance.
 * Pickup reconstitutes a fresh instance from the definition on the server
 * side, identical to TryAddByDefinition's normal path.
 */
UCLASS(BlueprintType)
class QUIETRIFTENIGMA_API AQRWorldItem : public AActor
{
	GENERATED_BODY()

public:
	AQRWorldItem();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "World Item")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// Sphere used for the interact trace to easily land on small items.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "World Item")
	TObjectPtr<USphereComponent> InteractionVolume;

	// What this pickup represents. Set via InitializeFrom or in the editor.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing=OnRep_ItemId, Category = "World Item")
	FName ItemId;

	UFUNCTION()
	void OnRep_ItemId();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "World Item")
	int32 Quantity = 1;

	// Per-instance state carried through a drop -> pickup (and a save),
	// so a worn tool or half-spoiled food doesn't come back factory-new.
	// Only applied when bHasInstanceState (fresh loot uses the def's
	// defaults).
	UPROPERTY(BlueprintReadOnly, Category = "World Item")
	bool bHasInstanceState = false;

	UPROPERTY(BlueprintReadOnly, Category = "World Item")
	float Durability = -1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "World Item")
	float SpoilProgress = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "World Item")
	EQREdibilityState EdibilityState = EQREdibilityState::Unknown;

	// F10-9: a dropped canteen keeps its water and a dropped gun its
	// magazine (otherwise drop + pickup would empty or refill them).
	UPROPERTY(BlueprintReadOnly, Category = "World Item")
	int32 LiquidML = 0;

	UPROPERTY(BlueprintReadOnly, Category = "World Item")
	bool bLiquidSafe = false;

	UPROPERTY(BlueprintReadOnly, Category = "World Item")
	int32 LoadedRounds = -1;

	UPROPERTY(BlueprintReadOnly, Category = "World Item")
	bool bJammed = false;

	// Sights, muzzles and grips on a dropped gun.
	UPROPERTY(BlueprintReadOnly, Category = "World Item")
	TArray<FName> FittedParts;

	// Scattered at a wreck by the world: others may carry it off while nobody
	// looks (QRDaysPass.h). Never set on what a player put down.
	bool bWreckLoot = false;

	// Copy durability / spoil / edibility / liquid / loaded rounds / fitted
	// parts from an inventory instance.
	void CaptureInstanceState(const UQRItemInstance* From);

	// Optional editor-time def pointer — if set in a placed actor, BeginPlay
	// applies its mesh + ids automatically so designers don't have to keep
	// the mesh in sync with the item id manually.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World Item")
	TSoftObjectPtr<UQRItemDefinition> DefinitionForEditorPlacement;

	// Configure this actor from a definition. Sets the mesh, ids, and any
	// other visuals derived from the def. Safe to call on either authority
	// or simulated proxy — mesh setting is local.
	UFUNCTION(BlueprintCallable, Category = "World Item")
	void InitializeFrom(const UQRItemDefinition* Definition, int32 InQuantity);

	// Server-side pickup: adds to picker's inventory, destroys this actor.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "World Item")
	bool TryPickup(class AActor* Picker);

	// What the last TryPickup did: the line the player reads is built from it.
	EQRInventoryResult LastPickup = EQRInventoryResult::InvalidItem;
	int32 LastTaken = 0;
	int32 LastLeft = 0;

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	// On its flattest side, its lowest point at the actor's origin.
	void LayMeshDown();
	// Down to what is under it, along the slope. Spawners guess the height,
	// so things used to hang in the air or stand on end.
	void SettleOnGround();
};
