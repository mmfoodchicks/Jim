#pragma once

#include "CoreMinimal.h"
#include "QRInteractable.h"
#include "QROutpostRules.h"
#include "QRRaidPartyAI.h"
#include "QRSatelliteOutpost.h"
#include "QRCapitalOutpost.generated.h"

class AQRCharacter;
class AQRGameMode;
class AQRNPCActor;
class UQRWorldGenSubsystem;
class UStaticMeshComponent;
struct FQRPostSaveData;

/**
 * A guard at one of the capital's posts. Fights like a raider, but walks a
 * round about the post, follows nobody far from it and never goes home.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRPostGuardAI : public UQRRaidPartyAI
{
	GENERATED_BODY()

public:
	// Set before it is registered.
	FVector Post = FVector::ZeroVector;
	float RoundCm = 600.0f;      // how wide the round is
	int32 Number = 0;            // which of the guards, out of
	int32 Many = 1;
	// Beaten: away from here, for good. Whoever put them there takes them out
	// of the world later.
	void RunOff(const FVector& To) { Post = To; bRunsOff = true; bPeaceful = true; }
	// This one is in charge: better than the rest, and armed. After the tier.
	void TakeCommand();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	int32 Leg = 0;
	float Rest = 0.0f;
	float Angry = 0.0f;
	float Stuck = 0.0f;
	float LastHealth = -1.0f;
	bool bGoingBack = false;
	bool bRunsOff = false;
};

/**
 * One of the posts around the Concordat capital: a body, guards while a
 * player is near, and one thing in it that keeps the capital's raids going.
 * With the guards down or gone a player can put that out of action (F, then
 * stay close for a while); each post lost makes the capital's raids rarer or
 * smaller (AQRVanguardColony::GetRaidToll). Placed by worldgen around the
 * capital (AQRWorldGenSpawner::SpawnCapitalPosts), saved by
 * UQRNeighbourDirector. Rules and numbers: QROutpostRules.h.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRCapitalOutpost : public AQRSatelliteOutpost, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRCapitalOutpost();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Outpost")
	TObjectPtr<UStaticMeshComponent> Body;

	// The relay, holding pen, armory or power tap, beside the body.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Outpost")
	TObjectPtr<UStaticMeshComponent> Works;

	// Flies while the post is held.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Outpost")
	TObjectPtr<UStaticMeshComponent> Flag;

	// The same in every session of a world: ring and number.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Outpost")
	FName PostId;

	struct FSpot
	{
		FName Id;
		FVector At = FVector::ZeroVector;   // no ground height yet
		float Yaw = 0.0f;
	};
	// Where this world's posts stand.
	static void Plan(const UQRWorldGenSubsystem& Grid, TArray<FSpot>& Out);

	int32 Tier() const { return static_cast<int32>(HardpointTier); }
	// Guards a player would have to get past: those within reach of the post
	// and those not yet in the world.
	int32 InTheWay() const;

	// Host, from UQRCampMoves. Who moves into an empty post, or back into one
	// that was put out of action.
	void Man();
	bool IsBurned() const { return bBurned; }
	bool WasDown() const { return bWasDown || bIsDestroyed; }
	// Hours since it was put out of action, counted while no player is near.
	float LostFor(float MoreHours);

	// Host. Null = this save knows nothing about the post.
	void Capture(FQRPostSaveData& Out) const;
	void Restore(const FQRPostSaveData* In);

	// IQRInteractable
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void OnRep_Tier() override { Dress(); }
	virtual void OnRep_Down() override { Dress(); }

private:
	void Dress();
	void KeepWorking(float Seconds);
	void PutOutOfAction(const AQRGameMode& Mode);
	void TendGuards(float Hours);
	void PostGuard(int32 Number);
	void CallGuardsIn();
	double NearestPlayerCm() const;
	bool EmptyAtFirst() const;

	TArray<TWeakObjectPtr<AQRNPCActor>> Guards;
	int32 GuardsLeft = -1;          // -1 = full strength, not counted yet
	float Relief = 0.0f;            // hours towards the next one
	float RoundCm = 600.0f;
	double LastHours = -1.0;
	bool bAtPeace = false;          // the capital leaves us alone (AQRFactionCamp::OnTerms)
	bool bBossGone = false;         // whoever commanded it is dead or taken
	bool bSettled = false;          // this world is known to have the post here

	TWeakObjectPtr<AQRCharacter> Worker;
	FVector WorkFrom = FVector::ZeroVector;
	float Work = 0.0f;              // 0..1
	float Burn = 0.0f;              // 0..1, of burning it out
	float LostHours = 0.0f;
	bool bWasDown = false;
	static bool HoldsTorch(const AQRCharacter* By);

	// For the prompt on every machine.
	UPROPERTY(Replicated)
	uint8 WorkPercent = 0;
	UPROPERTY(Replicated)
	bool bWorking = false;
	UPROPERTY(Replicated)
	uint8 GuardsUp = 0;
	// Burned out: nobody comes back to it.
	UPROPERTY(Replicated)
	bool bBurned = false;
};
