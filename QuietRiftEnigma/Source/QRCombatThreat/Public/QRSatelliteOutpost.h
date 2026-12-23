#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRTypes.h"
#include "QROutpostRules.h"
#include "QRSatelliteOutpost.generated.h"

class UQRFactionComponent;
class AQRVanguardColony;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnOutpostDestroyed, AQRSatelliteOutpost*, Outpost);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnOutpostTierChanged, AQRSatelliteOutpost*, Outpost, EQRVanguardHardpointTier, NewTier);

// A Vanguard satellite outpost — one of the rings of armed positions that surround the Concordat.
// Placed by world generation or the level designer; registers with its parent AQRVanguardColony
// at BeginPlay. Difficulty tier is computed from distance to the Concordat at runtime, making
// outposts naturally harder the closer the player gets to the Rift. The body, the guards and
// what a player can do there are the game module's (AQRCapitalOutpost).
UCLASS(BlueprintType, Blueprintable)
class QRCOMBATTHREAT_API AQRSatelliteOutpost : public AActor
{
	GENERATED_BODY()

public:
	AQRSatelliteOutpost();

	// ── Identity ─────────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outpost")
	FText OutpostName;

	// The parent Concordat colony. Set automatically by AQRVanguardColony::RegisterOutpost()
	// or assigned manually in the level for hand-crafted layouts.
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Outpost")
	TObjectPtr<AQRVanguardColony> ParentColony;

	// ── Difficulty ───────────────────────────
	// Tier computed at BeginPlay from distance to the Concordat.
	// Can be overridden in the editor for hand-tuned encounters.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Tier, Category = "Outpost")
	EQRVanguardHardpointTier HardpointTier = EQRVanguardHardpointTier::ListeningPost;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outpost")
	bool bOverrideTierManually = false;

	// Distance thresholds (meters from the Concordat) that define each tier:
	// a tier covers distances up to its MaxDistM (InnerSanctum <= 1 km,
	// Hardpoint <= 2.5 km, ForwardPost <= 5 km, ListeningPost beyond).
	// The numbers live in QROutpostRules.h, where worldgen reads them too.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outpost|Tiers")
	float ListeningPostMaxDistM = QROutpost::ListeningM;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outpost|Tiers")
	float ForwardPostMaxDistM   = QROutpost::ForwardM;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outpost|Tiers")
	float HardpointMaxDistM     = QROutpost::HardpointM;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outpost|Tiers")
	float InnerSanctumMaxDistM  = QROutpost::SanctumM;

	// ── State ─────────────────────────────────
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Down, Category = "Outpost")
	bool bIsDestroyed = false;

	// The capital has nobody here yet: no guards, no works, nothing to break.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Down, Category = "Outpost")
	bool bEmpty = false;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Outpost")
	EQRControlState ControlState = EQRControlState::FactionControlled;

	// Cached distance to parent colony (meters), set at BeginPlay
	UPROPERTY(BlueprintReadOnly, Category = "Outpost")
	float DistanceToConcordatM = 0.0f;

	// ── Faction ───────────────────────────────
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UQRFactionComponent> FactionComp;

	// ── Events ───────────────────────────────
	UPROPERTY(BlueprintAssignable, Category = "Outpost|Events")
	FOnOutpostDestroyed OnOutpostDestroyed;

	UPROPERTY(BlueprintAssignable, Category = "Outpost|Events")
	FOnOutpostTierChanged OnTierChanged;

	// ── Interface ────────────────────────────
	// Maps the current distance to Concordat to a hardpoint tier.
	UFUNCTION(BlueprintPure, Category = "Outpost")
	EQRVanguardHardpointTier ComputeTierFromDistance(float DistanceM) const;

	// Maps hardpoint tier to the equivalent raid experience tier.
	UFUNCTION(BlueprintPure, Category = "Outpost")
	EQRRaidExperienceTier GetRaidTier() const;

	// Mark this outpost as player-controlled (captured or destroyed). bRestored:
	// a save says so; the capital has been angry about it already.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Outpost")
	void SetDestroyed(bool bRestored = false);

	// An older save, loaded over a session in which it had fallen.
	void SetHeld();

	// (IssueRaid(AQRRaidScheduler*) removed 2026-12-10 with the dead raid
	// scheduler, audit S4-G4. Raids come from camp sims; the Concordat's
	// garrison camp is the Vanguard's raiding arm.)

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	// What a guest's machine does when these arrive; the subclass has the body.
	UFUNCTION() virtual void OnRep_Tier() {}
	UFUNCTION() virtual void OnRep_Down() {}
};
