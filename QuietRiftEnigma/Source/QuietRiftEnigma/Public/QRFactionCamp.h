#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRFactionCamp.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UQRCampSimComponent;
class UQRLeaderComponent;
class UQRFactionComponent;


/**
 * One enemy AI camp — Master GDD §30 "factions operate under the same
 * pressures as the player." Hosts:
 *
 *   • UQRCampSimComponent  : population / military / resources sim
 *                            (ticks game-hours via GameMode)
 *   • UQRLeaderComponent   : LeadershipAptitude drives raid quality
 *   • UQRFactionComponent  : faction membership + reputation
 *
 * The worldgen pipeline auto-spawns one of these at each
 * FactionSatellite POI placement so the world starts with several
 * autonomous camps that grow + raid on their own schedule.
 *
 * The Concordat itself stays as AQRVanguardColony (mega-faction
 * special-cased); these are the regular AI camps that surround it.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRFactionCamp : public AActor
{
	GENERATED_BODY()

public:
	AQRFactionCamp();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Camp")
	TObjectPtr<USphereComponent> AreaSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Camp")
	TObjectPtr<UStaticMeshComponent> CampMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Camp")
	TObjectPtr<UQRCampSimComponent> Sim;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Camp")
	TObjectPtr<UQRLeaderComponent> Leader;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Camp")
	TObjectPtr<UQRFactionComponent> Faction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp")
	FText DisplayName;

	// NPC actor class spawned for each raid-party member. Defaults to
	// AQRNPCActor; designer can swap to a faction-themed soldier.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp")
	TSubclassOf<class AQRNPCActor> RaiderClass;

	// Where an arriving raid party appears (S4-P4): this far (cm) out from
	// its target, on the camp's side. A camp closer than that spawns the
	// party at its own door, as before.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp",
		meta = (ClampMin = "2000", ClampMax = "100000"))
	float RaidStagingDistanceCm = 30000.0f;

	// Drops effective leadership to 0 and applies a hostility decay.
	// Call when the camp's leader NPC is killed by the player or in
	// faction-vs-faction combat. The sim then reads chaotic leadership
	// (poor decisions, rash raids) until the player kills the camp
	// off entirely or it recovers (recovery is a follow-up feature).
	UFUNCTION(BlueprintCallable, Category = "QR|Camp")
	void OnLeaderDied();

	// The leader walks with a raid of at least this many (0 = never).
	// That raider dying in the field is what calls OnLeaderDied.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp|Raid", meta = (ClampMin = "0"))
	int32 LeaderMarchPartySize = 5;

	// The leader's raider left the field (died, got home, or was pulled
	// by a load): they may lead a later raid if still alive.
	void NoteLeaderLeftField() { bLeaderInField = false; }

	// A loaded save says this camp's leader is already dead. Same lasting
	// state as OnLeaderDied, without the one-off hostility drop (the saved
	// hostility already carries it).
	void RestoreLeaderDead();

protected:
	virtual void BeginPlay() override;

private:
	// Launch = early-warning HUD message only; nobody spawns yet.
	UFUNCTION()
	void HandleRaidLaunched(struct FQRRaidPlan Plan);

	// March over: spawn the party at the staging point.
	UFUNCTION()
	void HandleRaidArrived(struct FQRRaidPlan Plan);

	// The last raider of a fielded party is accounted for: tell the colony.
	UFUNCTION()
	void HandleRaidEnded(int32 RaidSerial, bool bDefeated, int32 Survivors);

	// Ground under XY (WorldStatic, from far above), else FallbackZ.
	FVector GroundAt(const FVector& XY, float FallbackZ) const;

	// Track whether the leader is still alive — sim reads this via the
	// component's accessor. Cleared by OnLeaderDied.
	bool bLeaderAlive = true;
	// One leader, one raid at a time.
	bool bLeaderInField = false;
public:
	UFUNCTION(BlueprintPure, Category = "QR|Camp")
	bool IsLeaderAlive() const { return bLeaderAlive; }
};
