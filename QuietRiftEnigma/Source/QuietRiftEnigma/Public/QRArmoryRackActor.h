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
 * Kits are real stock (2026-12-22): the rack holds only the Militia Kits
 * (KIT_MILITIA_BASIC) someone put on it. A player with a kit in hand
 * presses F to rack it, and F with any other hand takes one back out. A
 * new rack is empty. A fighter's kit returns to the rack when they stand
 * down, flee or die; a rack removed while kits are out loses them. The
 * count is saved with the build piece (CaptureStock / ApplyStock).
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

	// Pegs: the most kits the rack holds (on it plus checked out).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Armory",
		meta = (ClampMin = "0", ClampMax = "32"))
	int32 MaxKits = 4;

	// Damage a kit's pistol deals per landed shot (replaces the fighter's
	// bare FightDamage while the kit is held).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Armory",
		meta = (ClampMin = "1", ClampMax = "100"))
	float KitDamage = 18.0f;

	// How close a colonist must stand to take a kit (cm, 2D).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Armory",
		meta = (ClampMin = "50", ClampMax = "1000"))
	float GrabRadiusCm = 220.0f;

	// The item a kit is.
	static FName KitItemId();
	static FName KitRoundsId();

	// Kits on the rack now.
	UFUNCTION(BlueprintPure, Category = "QR|Armory")
	int32 GetKitsAvailable() const { return KitsStocked; }

	// Kits a colonist is fighting with (the build menu refuses to remove
	// a rack while this is above zero).
	UFUNCTION(BlueprintPure, Category = "QR|Armory")
	int32 GetKitsCheckedOut() const { return KitsCheckedOut; }

	UFUNCTION(BlueprintPure, Category = "QR|Armory")
	int32 GetFreePegs() const { return FMath::Max(0, MaxKits - KitsStocked - KitsCheckedOut); }

	// A colonist takes one kit. False when none is on the rack. OutRounds is
	// what its magazine holds: a kit that came back empty stays empty until
	// somebody loads it again (TopUpMagazines).
	bool CheckOutKit(int32* OutRounds = nullptr);

	// A colonist's kit comes back, with this many rounds. Returns how many
	// its magazine has no room for.
	int32 ReturnKit(int32 RoundsLeft = 0);

	// Raiders help themselves. Returns how many kits went.
	int32 StealKits(int32 Count);

	// Somebody passing loads one empty magazine from the nearest locker or
	// depot. False when all are full or there are no rounds.
	bool TopUpMagazines();

	// Rounds in the magazines, those out with a fighter included: the save
	// brings every kit home.
	int32 CaptureRounds() const { return RoundsIn + RoundsOut; }
	void  SetRoundsIn(int32 Rounds);

	// Server: puts Count kits on the rack with nobody paying for them (the
	// starter village's rack, a mission reward). Returns how many fitted.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "QR|Armory")
	int32 AddKits(int32 Count);

	// Server: F on the rack. A kit in the player's hand goes on a free
	// peg; otherwise one kit comes off into their pack. OutMessage says
	// what happened or why not. True when stock moved.
	bool PlayerUse(AActor* Player, FText& OutMessage);

	// The interact prompt for this player ("Rack the Militia Kit (2/4)").
	// Safe on a guest: the counts replicate.
	FText GetUsePrompt(const AActor* Player) const;

	// Save: the kits on the rack and out with fighters, as one count (a
	// load brings every kit home). Used with FQRBuildableSaveData.
	int32 CaptureStock() const { return KitsStocked + KitsCheckedOut; }
	void  ApplyStock(int32 SavedKits);

	// Nearest rack with a kit left within MaxRangeCm (2D) of From, or null.
	static AQRArmoryRackActor* FindNearestWithKit(UWorld* World, const FVector& From, float MaxRangeCm);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UPROPERTY(VisibleInstanceOnly, Replicated, Category = "QR|Armory")
	int32 KitsStocked = 0;

	UPROPERTY(VisibleInstanceOnly, Replicated, Category = "QR|Armory")
	int32 KitsCheckedOut = 0;

	UPROPERTY(VisibleInstanceOnly, Replicated, Category = "QR|Armory")
	int32 RoundsIn = 0;

	// Handed out with the kits that are out.
	int32 RoundsOut = 0;
};
