#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_GlassjawCluster.generated.h"

// PRD_GLASSJAW_CLUSTER: small hinged jaws on one tendon cord. One actor is a
// chain of sixteen, so a group of three to five stands for the bible's swarm
// of 10 to 40. Biomes: ThermalCracks and abandoned structures.
// Habit: each chain near the same victim makes the others bite harder. Thin
// the group to about half and what is left scatters for a while.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_GlassjawCluster : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_GlassjawCluster();

	virtual bool SpeciesThink(AQRWildlifeAIController& Brain, float Now) override;
	virtual float AttackDamageAgainst(const AActor* Target, float Base) const override;

private:
	// Living chains of this group other than this one, within Range of Spot.
	int32 MatesWithin(const FVector& Spot, double Range) const;

	int32 MostSeen = 0;
	double NextCountAt = 0.0;
	double BrokenUntil = 0.0;
	FVector BrokeAt = FVector::ZeroVector;
};
