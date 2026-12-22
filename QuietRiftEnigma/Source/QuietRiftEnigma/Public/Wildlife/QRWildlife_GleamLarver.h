#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_GleamLarver.generated.h"

// ANI_GLEAM_LARVER: glossy burrowing grub that anchors on three bone hooks.
// Biomes: WetBasins, MeltlineEdges. Alone or in small groups.
// Habit: one snap away from the threat, then it is under the ground. It
// comes back up when the place has been quiet for a while.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_GleamLarver : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_GleamLarver();

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Burrowed, Category = "GleamLarver")
	bool bBurrowed = false;

	UFUNCTION()
	void OnRep_Burrowed();

	virtual void OnThreatDetected_Implementation(AActor* Threat) override;
	virtual bool SpeciesThink(AQRWildlifeAIController& Brain, float Now) override;
	virtual bool IsConcealed() const override { return bBurrowed; }
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	void SetBurrowed(bool bDown);
	double NearestPersonCm() const;

	double SnapAt = 0.0;       // server clock of the snap, 0 = none pending
	double BurrowedAt = 0.0;
};
