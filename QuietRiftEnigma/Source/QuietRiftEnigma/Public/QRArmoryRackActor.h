#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRArmoryRackActor.generated.h"

class UStaticMeshComponent;


/**
 * Emergency Weapon Rack (GDD placeable PLACE_EMERGENCY_WEAPON_RACK):
 * "Pre-stocked rack civilians path to during alarms to grab militia kits."
 *
 * Colonists carry no weapons. When a raid reaches the village, a colonist
 * whose morale is high enough to fight runs here first, checks out a
 * militia kit, and only then engages (UQRCivilianReactionComponent). No
 * rack in range, or none with a kit left, means the colonist hides.
 *
 * Kits are abstract stock, not inventory items: a kit goes back on the
 * rack when its holder stands down, dies or despawns, so the rack needs
 * no save state (restored racks start full).
 *
 * Placed through build mode (catalog row PLACE_EMERGENCY_WEAPON_RACK) or
 * spawned with the starter village.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRArmoryRackActor : public AActor
{
	GENERATED_BODY()

public:
	AQRArmoryRackActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Armory")
	TObjectPtr<UStaticMeshComponent> RackMesh;

	// Militia kits the rack holds when full.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Armory",
		meta = (ClampMin = "0", ClampMax = "32"))
	int32 MaxKits = 4;

	// Damage a kit's rifle deals per landed shot (replaces the fighter's
	// bare FightDamage while the kit is held).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Armory",
		meta = (ClampMin = "1", ClampMax = "100"))
	float KitDamage = 18.0f;

	// How close a colonist must stand to take a kit (cm, 2D).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Armory",
		meta = (ClampMin = "50", ClampMax = "1000"))
	float GrabRadiusCm = 220.0f;

	UFUNCTION(BlueprintPure, Category = "QR|Armory")
	int32 GetKitsAvailable() const { return FMath::Max(0, MaxKits - KitsCheckedOut); }

	// Take one kit. False when the rack is empty.
	bool CheckOutKit();

	// Put one kit back (clamped; a stray return can't overfill the rack).
	void ReturnKit();

	// Nearest rack with a kit left within MaxRangeCm (2D) of From, or null.
	static AQRArmoryRackActor* FindNearestWithKit(UWorld* World, const FVector& From, float MaxRangeCm);

private:
	UPROPERTY(VisibleInstanceOnly, Category = "QR|Armory")
	int32 KitsCheckedOut = 0;
};
