#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_LatchfinMite.generated.h"

class UInstancedStaticMeshComponent;

// ANI_LATCHFIN_MITE: fingernail-sized parasite puck with adhesive fins.
// Biomes: WetBasins, and wherever livestock stands. One actor is a patch
// of mites.
// Habit: hops to the nearest large grazer or mount and stays on it. A
// tame animal under mites gains stress; a Milkbladder gives no milk.
// One hit clears the patch. The bible gives it no yields, so it drops nothing.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_LatchfinMite : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_LatchfinMite();

	// The rest of the patch: the same mite, scattered round the first.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LatchfinMite")
	TObjectPtr<UInstancedStaticMeshComponent> Patch;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LatchfinMite", meta = (ClampMin = "0", ClampMax = "40"))
	int32 PatchCount = 14;

	virtual void BeginPlay() override;
	virtual bool SpeciesThink(AQRWildlifeAIController& Brain, float Now) override;
	virtual void OnDied_Implementation(AActor* Killer) override;

private:
	TWeakObjectPtr<AQRWildlifeBase> Host;
	double NextSeekAt = 0.0;
	double LastThinkAt = 0.0;
};
